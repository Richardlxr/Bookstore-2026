# Bookstore-2026 Frontend (Electron + OpenAPI GUI)

Cross-platform desktop GUI for **Bookstore-2026**, built with **Electron + Vite + React + TypeScript + Tailwind CSS** and driven by the OpenAPI 3.0.3 contract at [../api/openapi.yaml](../api/openapi.yaml).

## Architecture

- **Renderer (`src/`)**: Pure React + TypeScript UI communicating with the local C++ `bookstore_server` exclusively over HTTP/JSON via `openapi-fetch` and auto-generated types in [`src/api/schema.d.ts`](./src/api/schema.d.ts). Includes a built-in live **HTTP Inspector** drawer powered by `openapi-fetch` middleware.
- **Main & Preload (`electron/`)**: Cross-platform process manager (`backend.ts`, `main.ts`, `preload.ts`) that locates `bookstore_server` / `bookstore_server.exe`, starts it on an OS-assigned loopback port (`127.0.0.1:0`) with an OS-standard `userData` directory, waits for `/api/v1/system/health`, and performs graceful HTTP shutdown (`POST /api/v1/system/shutdown`) before quitting so C++ destructors flush all disk buffers cleanly.
- **TypeScript Project References**:
  - [`tsconfig.json`](./tsconfig.json): Root solution file referencing both sub-projects.
  - [`tsconfig.app.json`](./tsconfig.app.json): Renderer (`src/` + `vite.config.ts`, DOM/ESNext).
  - [`tsconfig.electron.json`](./tsconfig.electron.json): Electron Main & Preload (`electron/`, Node/CommonJS → `dist-electron/`).

## Common Commands

Run from `frontend/` (after compiling `bookstore_server` from the repo root):

```bash
# Install dependencies
npm install

# Regenerate src/api/schema.d.ts after editing ../api/openapi.yaml
npm run api:gen

# Strict typecheck across both tsconfig.app.json and tsconfig.electron.json
npm run typecheck

# Launch Electron desktop app with Vite hot reload (cross-platform)
npm run dev

# Build static web bundle + Electron main/preload JS
npm run build

# Build and launch Electron against production static assets
npm start

# Standalone browser preview (requires bookstore_server running on 127.0.0.1:18080)
npm run dev:web
```

For full cross-platform installation and usage instructions, see [../docs/系统安装手册.md](../docs/系统安装手册.md) and [../docs/用户手册.md](../docs/用户手册.md).
