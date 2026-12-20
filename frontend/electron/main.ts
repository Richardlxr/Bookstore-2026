import { app, BrowserWindow, dialog, ipcMain } from "electron";
import path from "node:path";
import {
  BackendProcessManager,
  BackendRuntimeInfo,
  resolveDataDir,
  resolveServerBinary,
} from "./backend";

const backendManager = new BackendProcessManager();
let mainWindow: BrowserWindow | null = null;
let runtimeInfo: BackendRuntimeInfo | null = null;
let isQuitting = false;

function createMainWindow(): BrowserWindow {
  const win = new BrowserWindow({
    width: 1320,
    height: 860,
    minWidth: 1024,
    minHeight: 680,
    title: "墨韵书局 · Folio Bookstore",
    backgroundColor: "#F9F5EC",
    webPreferences: {
      preload: path.join(__dirname, "preload.js"),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
    },
  });

  const devUrl = process.env.ELECTRON_RENDERER_URL;
  if (devUrl) {
    void win.loadURL(devUrl);
  } else {
    void win.loadFile(path.join(__dirname, "..", "dist", "index.html"));
  }

  win.on("closed", () => {
    mainWindow = null;
  });

  return win;
}

ipcMain.handle("bookstore:get-runtime", () => {
  return runtimeInfo;
});

ipcMain.handle("bookstore:quit", () => {
  app.quit();
});

app.on("before-quit", (event) => {
  if (isQuitting) {
    return;
  }
  event.preventDefault();
  isQuitting = true;
  void backendManager.stop().finally(() => {
    app.quit();
  });
});

app.on("window-all-closed", () => {
  // Quit cleanly across macOS, Windows, and Linux so the local bookstore_server flushes and exits.
  app.quit();
});

app.on("activate", () => {
  if (!mainWindow && runtimeInfo) {
    mainWindow = createMainWindow();
  }
});

app
  .whenReady()
  .then(async () => {
    const frontendDir = path.resolve(__dirname, "..");
    const serverBinary = resolveServerBinary(app.isPackaged, process.resourcesPath, frontendDir);
    const dataDir = resolveDataDir(app.isPackaged, app.getPath("userData"));

    runtimeInfo = await backendManager.start(serverBinary, dataDir);
    mainWindow = createMainWindow();
  })
  .catch((err: unknown) => {
    const message = err instanceof Error ? err.message : String(err);
    console.error("[main] Startup failed:", message);
    dialog.showErrorBox("Bookstore-2026 启动失败", message);
    isQuitting = true;
    app.quit();
  });
