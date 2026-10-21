import { createRequire } from "node:module";

const require = createRequire(new URL("./package.json", import.meta.url));
const express = require("express");

const port = Number(process.env.BENCHMARK_PORT ?? 39223);
const app = express();
let middlewareRequestCount = 0;

function sendJsonError(response, status, body) {
  response.writeHead(status, { "content-type": "application/json" });
  response.end(JSON.stringify(body));
}

app.use((request, _response, next) => {
  if (request.path !== "/middleware/count") middlewareRequestCount += 1;
  next();
});
app.get("/health", (_request, response) => response.json({ status: "ok" }));
app.get("/api/items/:id", (request, response) => response.json({ id: request.params.id, status: "ok" }));
// VJ validates the buffered body only in the echo handler. Keep parsing
// route-scoped so ignored bodies on health/item/count have the same behavior.
app.post("/api/echo", express.json({ limit: "1mb", type: "*/*" }), (request, response) => {
  if (request.body === undefined || request.body === null || typeof request.body !== "object") {
    sendJsonError(response, 400, { error: "invalid_request" });
    return;
  }
  const name = typeof request.body.name === "string" ? request.body.name : "";
  return response.json({ echo: name, status: "ok" });
});
app.get("/middleware/count", (_request, response) => response.json({ count: middlewareRequestCount }));
app.use((error, _request, response, next) => {
  if (error?.type === "entity.parse.failed") {
    sendJsonError(response, 400, { error: "invalid_request" });
    return;
  }
  if (error?.type === "entity.too.large") {
    sendJsonError(response, 413, { error: "request_too_large" });
    return;
  }
  next(error);
});

const server = app.listen(port, "127.0.0.1");

function stop() {
  server.close(() => process.exit(0));
}

process.on("SIGTERM", stop);
process.on("SIGINT", stop);
