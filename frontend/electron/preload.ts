import { contextBridge, ipcRenderer } from "electron";

export interface DesktopRuntime {
  apiBaseUrl: string;
  port: number;
  dataDir: string;
  serverBinary: string;
  platform: string;
}

contextBridge.exposeInMainWorld("bookstoreDesktop", {
  getRuntime: (): Promise<DesktopRuntime | null> => ipcRenderer.invoke("bookstore:get-runtime"),
  quitApp: (): Promise<void> => ipcRenderer.invoke("bookstore:quit"),
});
