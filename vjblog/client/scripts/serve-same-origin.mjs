import { createReadStream } from "node:fs";
import { readFile, stat } from "node:fs/promises";
import { extname, join, relative, resolve } from "node:path";
import { createServer, request as httpRequest } from "node:http";
import { request as httpsRequest } from "node:https";
import { pipeline } from "node:stream/promises";
import { serveUpload } from "./serve-upload.mjs";
import { discoveryPaths, getPublicMetadata, hasPublicMetadata, legacyRedirectTarget, publicOrigin, withArticleMetadata } from "./public-ingress.mjs";
import { loadPackageEnv } from "../../scripts/env-file.mjs";

const packageRoot = resolve(import.meta.dirname, "../..");
loadPackageEnv(packageRoot);

const clientRoot = resolve(process.env.VJBLOG_CLIENT_DIST ?? "dist");
const apiOrigin = process.env.VJBLOG_API_URL ?? "http://127.0.0.1:3101";
const dataRoot = process.env.VJBLOG_ROOT;
const ossOrigin = process.env.VJBLOG_OSS_WORKER_URL ||
  (process.env.VJBLOG_OSS_BUCKET?.trim() ? `http://127.0.0.1:${process.env.VJBLOG_OSS_PORT || 3102}` : undefined);
const canonicalOrigin = publicOrigin(process.env);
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
  return pathname === "/health" || pathname === "/api" || pathname.startsWith("/api/") || discoveryPaths.test(pathname);
}

async function proxyRequest(request, response, origin, privateMedia = false) {
  const target = new URL(request.url, origin);
  const { connection, ...headers } = request.headers;
  const send = target.protocol === "https:" ? httpsRequest : httpRequest;
  const upstream = await new Promise((resolve, reject) => {
    const outgoing = send(target, { method: request.method, headers }, resolve);
    outgoing.on("error", reject);
    request.pipe(outgoing);
  });
  const { connection: upstreamConnection, ...responseHeaders } = upstream.headers;
  if (privateMedia) responseHeaders["cache-control"] = "private, no-store";
  response.writeHead(upstream.statusCode ?? 502, responseHeaders);
  await pipeline(upstream, response);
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
  const url = new URL(request.url, "http://same-origin");
  const { pathname } = url;
  let filename = await fileForPath(pathname);
  if (!filename && (request.method === "GET" || request.method === "HEAD")) {
    const target = await legacyRedirectTarget(pathname, apiOrigin);
    if (target) {
      response.writeHead(301, { Location: `${target}${url.search}`, "Cache-Control": "no-cache" }).end();
      return;
    }
  }
  if (!filename && (!extname(pathname) || hasPublicMetadata(pathname))) filename = await fileForPath("/index.html");
  if (!filename) {
    response.writeHead(404, { "content-type": "text/plain; charset=utf-8" });
    response.end("Not found");
    return;
  }
  response.setHeader("content-type", contentTypes[extname(filename)] ?? "application/octet-stream");
  if ((request.method === "GET" || request.method === "HEAD") &&
      filename === resolve(clientRoot, "index.html") && hasPublicMetadata(pathname)) {
    const article = await getPublicMetadata(url, apiOrigin);
    if (article.redirect) {
      response.writeHead(301, { Location: `${article.redirect}${url.search}`, "Cache-Control": "no-cache" }).end();
      return;
    }
    response.statusCode = article.status;
    response.setHeader("Cache-Control", "no-cache");
    if (request.method === "HEAD") response.end();
    else response.end(withArticleMetadata(await readFile(filename, "utf8"), article, canonicalOrigin));
    return;
  }
  if (request.method === "HEAD") {
    response.end();
    return;
  }
  createReadStream(filename).pipe(response);
}

const server = createServer(async (request, response) => {
  let privateMedia = false;
  let ossMedia = false;
  try {
    const pathname = new URL(request.url, "http://same-origin").pathname;
    privateMedia = pathname.startsWith("/media/private/");
    ossMedia = pathname.startsWith("/media/oss/");
    if (serveUpload(dataRoot, pathname, request, response)) return;
    if (isApiPath(pathname)) {
      await proxyRequest(request, response, apiOrigin);
    } else if (privateMedia) {
      if (ossOrigin) await proxyRequest(request, response, ossOrigin, privateMedia);
      else response.writeHead(404, { "Cache-Control": "private, no-store" }).end();
    } else if (ossMedia) {
      if (ossOrigin) await proxyRequest(request, response, ossOrigin);
      else response.writeHead(503, { "Cache-Control": "no-store" }).end();
    } else {
      await serveStatic(request, response);
    }
  } catch (error) {
    if (privateMedia || ossMedia) {
      if (response.headersSent) response.destroy();
      else response.writeHead(502, { "Cache-Control": "private, no-store" }).end();
      return;
    }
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
