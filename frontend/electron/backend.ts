import { ChildProcess, spawn } from "node:child_process";
import fs from "node:fs";
import path from "node:path";

export interface BackendRuntimeInfo {
  apiBaseUrl: string;
  port: number;
  dataDir: string;
  serverBinary: string;
  platform: NodeJS.Platform;
}

const READY_LINE_PATTERN = /BOOKSTORE_SERVER_READY\s+port=(\d+)\s+host=([^\s]+)/;

/**
 * Locate the platform-specific bookstore_server binary across dev and packaged layouts.
 */
export function resolveServerBinary(
  isPackaged: boolean,
  resourcesPath: string,
  frontendDir: string,
): string {
  const envOverride = process.env.BOOKSTORE_SERVER_BIN;
  if (envOverride && fs.existsSync(envOverride)) {
    return path.resolve(envOverride);
  }

  const exeName = process.platform === "win32" ? "bookstore_server.exe" : "bookstore_server";
  const repoRoot = path.resolve(frontendDir, "..");

  const candidates: string[] = isPackaged
    ? [path.join(resourcesPath, "bin", exeName)]
    : [
        path.join(repoRoot, "build", "server-release", exeName),
        path.join(repoRoot, "build", "server-release", "Release", exeName),
        path.join(repoRoot, "build", "server-dev", exeName),
        path.join(repoRoot, "build", "server-dev", "Debug", exeName),
        path.join(repoRoot, "build", exeName),
        path.join(repoRoot, "build", "Release", exeName),
      ];

  for (const candidate of candidates) {
    if (fs.existsSync(candidate)) {
      return candidate;
    }
  }

  throw new Error(
    `Could not find ${exeName}. Checked:\n${candidates.map((c) => `  - ${c}`).join("\n")}\n` +
      `Build it first with: cmake --preset server-dev && cmake --build --preset server-dev --target bookstore_server`,
  );
}

/**
 * Resolve a writable, OS-appropriate directory for bookstore persistent database files.
 */
export function resolveDataDir(isPackaged: boolean, userDataPath: string): string {
  const envOverride = process.env.BOOKSTORE_DATA_DIR;
  if (envOverride) {
    return path.resolve(envOverride);
  }
  return path.join(userDataPath, isPackaged ? "bookstore-data" : "bookstore-dev-data");
}

/**
 * Manages the cross-platform lifecycle of the local C++ bookstore_server child process.
 */
export class BackendProcessManager {
  private child: ChildProcess | null = null;
  private info: BackendRuntimeInfo | null = null;
  private stopping = false;

  get runtimeInfo(): BackendRuntimeInfo | null {
    return this.info;
  }

  async start(serverBinary: string, dataDir: string): Promise<BackendRuntimeInfo> {
    if (this.child && this.info) {
      return this.info;
    }

    fs.mkdirSync(dataDir, { recursive: true });

    const args = ["--host", "127.0.0.1", "--port", "0", "--data-dir", dataDir];
    const child = spawn(serverBinary, args, {
      stdio: ["ignore", "pipe", "pipe"],
      windowsHide: true,
    });
    this.child = child;
    this.stopping = false;

    const boundPort = await this.waitForReadyLine(child);
    const apiBaseUrl = `http://127.0.0.1:${boundPort}`;
    await this.waitForHealthCheck(apiBaseUrl);

    this.info = {
      apiBaseUrl,
      port: boundPort,
      dataDir,
      serverBinary,
      platform: process.platform,
    };

    child.on("exit", (code, signal) => {
      if (!this.stopping) {
        console.error(
          `[backend] bookstore_server exited unexpectedly (code=${code}, signal=${signal})`,
        );
      }
      this.child = null;
    });

    return this.info;
  }

  async stop(): Promise<void> {
    const child = this.child;
    const info = this.info;
    if (!child) {
      return;
    }

    this.stopping = true;

    const exitPromise = new Promise<void>((resolve) => {
      if (child.exitCode !== null || child.killed) {
        resolve();
        return;
      }
      child.once("exit", () => resolve());
    });

    // Prefer HTTP graceful shutdown so C++ destructors flush all disk buffers cleanly on every OS.
    if (info) {
      const controller = new AbortController();
      const timer = setTimeout(() => controller.abort(), 2000);
      try {
        await fetch(`${info.apiBaseUrl}/api/v1/system/shutdown`, {
          method: "POST",
          headers: { "Content-Length": "0" },
          signal: controller.signal,
        });
      } catch {
        // Fallback to OS signal termination below if HTTP shutdown fails.
      } finally {
        clearTimeout(timer);
      }
    }

    const exitedCleanly = await Promise.race([
      exitPromise.then(() => true),
      new Promise<boolean>((resolve) => setTimeout(() => resolve(false), 3000)),
    ]);

    if (!exitedCleanly && child.exitCode === null) {
      child.kill();
      await Promise.race([
        exitPromise,
        new Promise<void>((resolve) => setTimeout(resolve, 1000)),
      ]);
    }

    this.child = null;
    this.info = null;
  }

  private waitForReadyLine(child: ChildProcess, timeoutMs = 10000): Promise<number> {
    return new Promise<number>((resolve, reject) => {
      let stdoutBuf = "";
      let stderrBuf = "";
      let settled = false;

      const finish = (fn: () => void) => {
        if (settled) return;
        settled = true;
        clearTimeout(timer);
        fn();
      };

      const timer = setTimeout(() => {
        finish(() => {
          child.kill();
          reject(
            new Error(
              `Timed out waiting for bookstore_server startup.\nstderr:\n${stderrBuf.trim()}`,
            ),
          );
        });
      }, timeoutMs);

      child.stdout?.on("data", (chunk: Buffer) => {
        stdoutBuf += chunk.toString("utf8");
        const match = stdoutBuf.match(READY_LINE_PATTERN);
        if (match) {
          const port = Number.parseInt(match[1], 10);
          finish(() => resolve(port));
        }
      });

      child.stderr?.on("data", (chunk: Buffer) => {
        stderrBuf += chunk.toString("utf8");
      });

      child.once("error", (err) => {
        finish(() => reject(err));
      });

      child.once("exit", (code, signal) => {
        finish(() =>
          reject(
            new Error(
              `bookstore_server exited before ready (code=${code}, signal=${signal}).\nstderr:\n${stderrBuf.trim()}`,
            ),
          ),
        );
      });
    });
  }

  private async waitForHealthCheck(apiBaseUrl: string, timeoutMs = 5000): Promise<void> {
    const deadline = Date.now() + timeoutMs;
    while (Date.now() < deadline) {
      try {
        const res = await fetch(`${apiBaseUrl}/api/v1/system/health`);
        if (res.ok) {
          return;
        }
      } catch {
        // Server socket not accepting requests yet.
      }
      await new Promise((r) => setTimeout(r, 60));
    }
    throw new Error(`Health check timed out for ${apiBaseUrl}/api/v1/system/health`);
  }
}
