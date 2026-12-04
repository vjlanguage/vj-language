/// <reference types="vitest/config" />
import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import tailwindcss from "@tailwindcss/vite";
import { resolve } from "node:path";
import { readFile } from "node:fs/promises";
import { discoveryPaths, getPublicMetadata, hasPublicMetadata, legacyRedirectTarget, publicOrigin, withArticleMetadata } from "./scripts/public-ingress.mjs";
import { loadPackageEnv } from "../scripts/env-file.mjs";

loadPackageEnv(resolve(import.meta.dirname, ".."));

// Use IPv4 by default so the proxy reaches the VJ listener consistently on
// macOS hosts where localhost can resolve to IPv6.
const apiTarget = process.env.VJBLOG_API_URL ?? "http://127.0.0.1:3101";
const canonicalOrigin = publicOrigin(process.env);
export default defineConfig({
  resolve: { alias: { "@": resolve(import.meta.dirname, "src") } },
  plugins: [
    react(),
    tailwindcss(),
    {
      name: "vjblog-local-content",
      configureServer(server) {
        // Run article metadata after Vite's proxy and host checks, and before
        // its index.html handler. SPA fallback may have rewritten request.url.
        return () => server.middlewares.use(async (request, response, next) => {
          try {
            const url = request.originalUrl ?? request.url ?? "/";
            const parsed = new URL(url, "http://localhost");
            if (hasPublicMetadata(parsed.pathname) &&
              (request.method === "GET" || request.method === "HEAD")) {
              const article = await getPublicMetadata(parsed, apiTarget);
              if (article.redirect) {
                response.writeHead(301, { Location: `${article.redirect}${parsed.search}`, "Cache-Control": "no-cache" }).end();
                return;
              }
              response.statusCode = article.status;
              response.setHeader("Content-Type", "text/html; charset=utf-8");
              response.setHeader("Cache-Control", "no-cache");
              if (request.method === "HEAD") {
                response.end();
              } else {
                const template = await readFile(resolve(server.config.root, "index.html"), "utf8");
                const html = await server.transformIndexHtml("/index.html", template, url);
                response.end(withArticleMetadata(html, article, canonicalOrigin));
              }
              return;
            }
            if (request.method === "GET" || request.method === "HEAD") {
              const target = await legacyRedirectTarget(parsed.pathname, apiTarget);
              if (target) {
                response.writeHead(301, { Location: `${target}${parsed.search}`, "Cache-Control": "no-cache" }).end();
                return;
              }
            }
            next();
          } catch (error) {
            next(error);
          }
        });
      },
    },
  ],
  test: { server: { deps: { inline: [/@uiw\/(react-md-editor|react-markdown-preview)/] } } },
  server: {
    port: 5173,
    proxy: {
      "/api": { target: apiTarget, changeOrigin: false },
      "/health": apiTarget,
      [discoveryPaths.source]: { target: apiTarget, changeOrigin: false },
      "/media/": { target: apiTarget, changeOrigin: false },
    },
  },
});
