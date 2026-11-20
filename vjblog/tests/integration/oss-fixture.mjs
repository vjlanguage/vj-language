import { appendFileSync } from "node:fs";
import { createServer } from "node:http";

export function ossFixture({ failPut = () => false, onPut = () => {} } = {}) {
  const objects = new Map();
  return createServer(async (request, response) => {
    const object = new URL(request.url, "http://127.0.0.1").pathname;
    const method = request.method;
    if (!request.headers.authorization?.startsWith("OSS4-HMAC-SHA256 ")) {
      response.writeHead(403, { "Content-Type": "text/xml" }).end("<Error><Code>AccessDenied</Code></Error>");
      return;
    }
    if (method === "PUT") {
      onPut(object);
      const chunks = [];
      for await (const part of request) chunks.push(part);
      objects.set(object, { bytes: Buffer.concat(chunks), mime: request.headers["content-type"] });
      if (failPut(object)) {
        response.writeHead(500, { "Content-Type": "text/xml" }).end("<Error><Code>InternalError</Code></Error>");
        return;
      }
      response.writeHead(200, { ETag: '"fixture-etag"' }).end();
      return;
    }
    if (method === "DELETE") {
      objects.delete(object);
      response.writeHead(204).end();
      return;
    }
    const entry = objects.get(object);
    if (!entry) {
      response.writeHead(404, { "Content-Type": "text/xml" }).end("<Error><Code>NoSuchKey</Code></Error>");
      return;
    }
    response.writeHead(200, { "Content-Type": entry.mime, "Content-Length": entry.bytes.length });
    response.end(method === "HEAD" ? undefined : entry.bytes);
  });
}

if (import.meta.main) {
  const port = Number(process.argv[2] ?? 9310);
  const putLog = process.argv[3];
  const onPut = putLog ? (object) => appendFileSync(putLog, object + "\n") : undefined;
  ossFixture({ onPut }).listen(port, "127.0.0.1", () => console.log(`OSS fixture listening on 127.0.0.1:${port}`));
}
