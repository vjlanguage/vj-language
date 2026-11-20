import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import { resolve } from "node:path";
import { readFile } from "node:fs/promises";
import { discoveryPaths, getPublicMetadata, hasPublicMetadata, legacyRedirectTarget, publicOrigin, withArticleMetadata } from "./scripts/public-ingress.mjs";
import { loadPackageEnv } from "../scripts/env-file.mjs";
import { serveUpload } from "./scripts/serve-upload.mjs";

loadPackageEnv(resolve(import.meta.dirname, ".."));

// Use IPv4 by default so the proxy reaches the VJ listener consistently on
// macOS hosts where localhost can resolve to IPv6.
const apiTarget = process.env.VJBLOG_API_URL ?? "http://127.0.0.1:3101";
const dataRoot = process.env.VJBLOG_ROOT;
const canonicalOrigin = publicOrigin(process.env);
const ossTarget = process.env.VJBLOG_OSS_WORKER_URL ||
  (process.env.VJBLOG_OSS_BUCKET?.trim() ? `http://127.0.0.1:${process.env.VJBLOG_OSS_PORT || 3102}` : undefined);

export default defineConfig({
  plugins: [
    react(),
    {
      name: "vjblog-local-content",
      configureServer(server) {
        server.middlewares.use((request, response, next) => {
          const pathname = new URL(request.url ?? "/", "http://localhost").pathname;
          if (!serveUpload(dataRoot, pathname, request, response)) next();
        });
        // Run article metadata after Vite's proxy and host checks, and before
        // its index.html handler. SPA fallback may have rewritten request.url.
        return () => server.middlewares.use(async (request, response, next) => {
          try {
            const url = request.originalUrl ?? request.url ?? "/";
            const parsed = new URL(url, "http://localhost");
            if (hasPublicMetadata(parsed.pathname) &&
              (request.method === "GET" || request.method === "HEAD")) {
              const article = await getPublicMetadata(parsed, apiTarget);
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
                response.writeHead(301, { Location: target, "Cache-Control": "no-cache" }).end();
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
  server: {
    port: 5173,
    proxy: {
      "/api": { target: apiTarget, changeOrigin: false },
      "/health": apiTarget,
      [discoveryPaths.source]: { target: apiTarget, changeOrigin: false },
      ...(ossTarget ? { "/media/oss/": ossTarget } : {}),
    },
  },
});
