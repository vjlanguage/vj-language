import { appendFileSync, readFileSync } from "node:fs";
import { createServer } from "node:http";
import { createServer as createSecureServer } from "node:https";

export function ossFixture({ failPut = () => false, failDelete = () => false, onPut = () => {}, onRead = () => {}, tls, bucketHost } = {}) {
  const objects = new Map();
  let generation = 0;
  const handle = async (request, response) => {
    const url = new URL(request.url, "http://127.0.0.1");
    const object = bucketHost && request.headers.host === bucketHost
      ? `/${bucketHost.split(".")[0]}${url.pathname}`
      : url.pathname;
    const method = request.method;
    if (!request.headers.authorization?.startsWith("OSS4-HMAC-SHA256 ")) {
      response.writeHead(403, { "Content-Type": "text/xml" }).end("<Error><Code>AccessDenied</Code></Error>");
      return;
    }
    if (method === "PUT") {
      const chunks = [];
      for await (const part of request) chunks.push(part);
      await onPut(object, request.headers);
      const bytes = Buffer.concat(chunks);
      const etag = `"fixture-${++generation}"`;
      objects.set(object, { bytes, mime: request.headers["content-type"], etag });
      if (failPut(object)) {
        response.writeHead(500, { "Content-Type": "text/xml" }).end("<Error><Code>InternalError</Code></Error>");
        return;
      }
      response.writeHead(200, { ETag: '"fixture-etag"' }).end();
      return;
    }
    if (method === "DELETE") {
      if (failDelete(object)) {
        response.writeHead(500, { "Content-Type": "text/xml" }).end("<Error><Code>InternalError</Code></Error>");
        return;
      }
      objects.delete(object);
      response.writeHead(204).end();
      return;
    }
    onRead(method, url);
    const entry = objects.get(object);
    if (!entry) {
      response.writeHead(404, { "Content-Type": "text/xml" }).end("<Error><Code>NoSuchKey</Code></Error>");
      return;
    }
    if (request.headers["if-none-match"] === entry.etag) {
      response.writeHead(304, { ETag: entry.etag }).end();
      return;
    }
    response.writeHead(200, { "Content-Type": entry.mime, "Content-Length": entry.bytes.length, ETag: entry.etag });
    response.end(method === "HEAD" ? undefined : entry.bytes);
  };
  return tls ? createSecureServer(tls, handle) : createServer(handle);
}

if (import.meta.main) {
  const port = Number(process.argv[2] ?? 9310);
  const putLog = process.argv[3];
  const onPut = putLog ? (object) => appendFileSync(putLog, object + "\n") : undefined;
  const failedRollbacks = new Set();
  const [cert, key, bucketHost] = process.argv.slice(4);
  const tls = cert && key ? { cert: readFileSync(cert), key: readFileSync(key) } : undefined;
  ossFixture({ tls, onPut, bucketHost, failPut: (object) => object.includes("/fixture-write-failure-"),
    failDelete: (object) => {
      if (object.includes("/fixture-rollback-failure-") && !failedRollbacks.has(object)) {
        failedRollbacks.add(object);
        return true;
      }
      return object.endsWith("/fixture-delete-failure.png") || object.includes("/fixture-retire-failure-");
    } }).listen(port, "127.0.0.1", () => console.log(`OSS fixture listening on 127.0.0.1:${port}`));
}
