import { createReadStream } from "node:fs";
import { extname, resolve } from "node:path";

const uploadPrefix = "/media/uploads/";
const uploadTypes = {
  ".png": "image/png", ".jpg": "image/jpeg", ".jpeg": "image/jpeg",
  ".gif": "image/gif", ".webp": "image/webp", ".pdf": "application/pdf",
  ".zip": "application/zip", ".txt": "text/plain", ".json": "application/json",
  ".csv": "text/csv", ".mp3": "audio/mpeg", ".wav": "audio/wav", ".ogg": "audio/ogg",
  ".mp4": "video/mp4", ".webm": "video/webm", ".mov": "video/quicktime",
};

export function serveUpload(root, pathname, request, response) {
  if (!pathname.startsWith(uploadPrefix)) return false;
  const name = pathname.slice(uploadPrefix.length);
  if (!root || !/^[a-zA-Z0-9_-][a-zA-Z0-9_.-]*\.[a-zA-Z0-9]+$/.test(name)) {
    response.writeHead(404).end();
    return true;
  }
  if (request.method !== "GET" && request.method !== "HEAD") {
    response.writeHead(405, { Allow: "GET, HEAD" }).end();
    return true;
  }
  const file = createReadStream(resolve(root, "media/uploads", name));
  file.on("error", () => {
    if (!response.headersSent) response.writeHead(404).end();
    else response.destroy();
  });
  file.on("open", () => {
    response.setHeader("Content-Type", uploadTypes[extname(name).toLowerCase()] ?? "application/octet-stream");
    response.setHeader("X-Content-Type-Options", "nosniff");
    if (request.method === "HEAD") {
      file.destroy();
      response.end();
    } else {
      file.pipe(response);
    }
  });
  response.on("close", () => file.destroy());
  return true;
}
