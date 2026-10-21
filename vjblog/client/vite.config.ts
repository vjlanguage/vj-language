import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import { resolve } from "node:path";
import { loadPackageEnv } from "../scripts/env-file.mjs";

loadPackageEnv(resolve(import.meta.dirname, ".."));

// Use IPv4 by default so the proxy reaches the VJ listener consistently on
// macOS hosts where `localhost` resolves to IPv6 before falling back to IPv4.
const apiTarget = process.env.VJBLOG_API_URL ?? "http://127.0.0.1:3101";

export default defineConfig({
  plugins: [react()],
  server: {
    port: 5173,
    proxy: {
      "/api": apiTarget,
      "/health": apiTarget,
    },
  },
});
