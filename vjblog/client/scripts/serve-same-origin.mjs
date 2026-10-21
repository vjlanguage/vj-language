import { createReadStream } from "node:fs";
import { stat } from "node:fs/promises";
import { extname, join, normalize, relative, resolve } from "node:path";
import { createServer } from "node:http";
import { loadPackageEnv } from "../../scripts/env-file.mjs";

const packageRoot = resolve(import.meta.dirname, "../..");
loadPackageEnv(packageRoot);

const clientRoot = resolve(process.env.VJBLOG_CLIENT_DIST ?? "dist");
const apiOrigin = process.env.VJBLOG_API_URL ?? "http://127.0.0.1:3101";
const port = Number(process.env.VJBLOG_CLIENT_PORT ?? 4173);

const contentTypes = {
  ".css": "text/css; charset=utf-8",
  ".html": "text/html; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".json": "application/json; charset=utf-8",
  ".svg": "image/svg+xml",
  ".txt": "text/plain; charset=utf-8",
};

function isApiPath(pathname) {
  return pathname === "/health" || pathname === "/api" || pathname.startsWith("/api/");
}

function copyResponseHeaders(upstream, response) {
  const setCookies = typeof upstream.headers.getSetCookie === "function"
    ? upstream.headers.getSetCookie()
    : [];
  for (const [name, value] of upstream.headers) {
    if (name.toLowerCase() !== "set-cookie") response.setHeader(name, value);
  }
  if (setCookies.length > 0) response.setHeader("set-cookie", setCookies);
}

async function proxyApi(request, response) {
  const target = new URL(request.url, apiOrigin);
  const headers = new Headers(request.headers);
  headers.delete("host");
  headers.delete("connection");
  const body = ["GET", "HEAD"].includes(request.method ?? "GET")
    ? undefined
    : request;
  const upstream = await fetch(target, { method: request.method, headers, body, duplex: body ? "half" : undefined });
  copyResponseHeaders(upstream, response);
  response.writeHead(upstream.status, upstream.statusText);
  if (request.method === "HEAD") {
    response.end();
    return;
  }
  response.end(Buffer.from(await upstream.arrayBuffer()));
}

async function fileForPath(pathname) {
  const requested = pathname === "/" ? "/index.html" : pathname;
  const candidate = resolve(join(clientRoot, requested.slice(1)));
  const pathRelativeToRoot = relative(clientRoot, candidate);
  if (pathRelativeToRoot.startsWith("..") || pathRelativeToRoot.includes("..")) return null;
  try {
    const info = await stat(candidate);
    return info.isFile() ? candidate : null;
  } catch {
    return null;
  }
}

async function serveStatic(request, response) {
  const pathname = new URL(request.url, "http://same-origin").pathname;
  let filename = await fileForPath(pathname);
  if (!filename && !extname(pathname)) filename = await fileForPath("/index.html");
  if (!filename) {
    response.writeHead(404, { "content-type": "text/plain; charset=utf-8" });
    response.end("Not found");
    return;
  }
  response.setHeader("content-type", contentTypes[extname(filename)] ?? "application/octet-stream");
  if (request.method === "HEAD") {
    response.end();
    return;
  }
  createReadStream(filename).pipe(response);
}

const server = createServer(async (request, response) => {
  try {
    if (isApiPath(new URL(request.url, "http://same-origin").pathname)) {
      await proxyApi(request, response);
    } else {
      await serveStatic(request, response);
    }
  } catch (error) {
    if (!response.headersSent) response.writeHead(502, { "content-type": "application/json; charset=utf-8" });
    response.end(JSON.stringify({ error: "bad_gateway", message: error instanceof Error ? error.message : "Proxy failed" }));
  }
});

server.listen(port, "127.0.0.1", () => {
  console.log(`VJ Blog same-origin fixture listening on http://127.0.0.1:${port}`);
  console.log(`Static client: ${clientRoot}`);
  console.log(`API upstream: ${apiOrigin}`);
});

function shutdown() {
  server.close(() => process.exit(0));
}
process.on("SIGINT", shutdown);
process.on("SIGTERM", shutdown);
