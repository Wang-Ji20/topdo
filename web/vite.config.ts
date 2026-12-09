// Builds the web page into dist/, which the Worker serves as static assets (docs/design/web.md).
// In development, the sync requests go to a local Worker started with `wrangler dev`.
import tailwindcss from "@tailwindcss/vite";
import react from "@vitejs/plugin-react";
import { defineConfig } from "vite";

export default defineConfig({
  plugins: [react(), tailwindcss()],
  build: { target: "es2022" },
  server: { proxy: { "/todo.txt": "http://127.0.0.1:8787" } },
});
