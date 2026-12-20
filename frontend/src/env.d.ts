/// <reference types="vite/client" />

export interface DesktopRuntime {
  apiBaseUrl: string;
  port: number;
  dataDir: string;
  serverBinary: string;
  platform: string;
}

declare global {
  interface Window {
    bookstoreDesktop?: {
      getRuntime: () => Promise<DesktopRuntime | null>;
      quitApp: () => Promise<void>;
    };
  }
}
