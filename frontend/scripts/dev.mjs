import { spawn } from "node:child_process";
import path from "node:path";
import process from "node:process";
import { fileURLToPath } from "node:url";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const frontendDir = path.resolve(__dirname, "..");
const isWin = process.platform === "win32";
const npmCmd = isWin ? "npm.cmd" : "npm";
const npxCmd = isWin ? "npx.cmd" : "npx";
const rendererUrl = "http://127.0.0.1:5173";

function runSyncLike(command, args) {
  return new Promise((resolve, reject) => {
    const child = spawn(command, args, {
      cwd: frontendDir,
      stdio: "inherit",
      shell: isWin,
    });
    child.on("error", reject);
    child.on("exit", (code) => {
      if (code === 0) resolve();
      else reject(new Error(`${command} ${args.join(" ")} exited with code ${code}`));
    });
  });
}

async function waitForVite(url, timeoutMs = 20000) {
  const deadline = Date.now() + timeoutMs;
  while (Date.now() < deadline) {
    try {
      const res = await fetch(url);
      if (res.ok) return;
    } catch {
      // Vite not ready yet.
    }
    await new Promise((r) => setTimeout(r, 150));
  }
  throw new Error(`Timed out waiting for Vite dev server at ${url}`);
}

async function main() {
  console.log("[dev] Building Electron main/preload TypeScript...");
  await runSyncLike(npmCmd, ["run", "build:electron"]);

  console.log("[dev] Starting Vite dev server...");
  const viteProc = spawn(npmCmd, ["run", "dev:web"], {
    cwd: frontendDir,
    stdio: "inherit",
    shell: isWin,
  });

  const cleanup = () => {
    if (!viteProc.killed) {
      viteProc.kill();
    }
  };
  process.on("SIGINT", cleanup);
  process.on("SIGTERM", cleanup);

  await waitForVite(rendererUrl);
  console.log("[dev] Launching Electron...");

  const electronProc = spawn(npxCmd, ["electron", "."], {
    cwd: frontendDir,
    stdio: "inherit",
    shell: isWin,
    env: {
      ...process.env,
      ELECTRON_RENDERER_URL: rendererUrl,
    },
  });

  electronProc.on("exit", (code) => {
    cleanup();
    process.exit(code ?? 0);
  });
}

main().catch((err) => {
  console.error("[dev] Fatal:", err);
  process.exit(1);
});
