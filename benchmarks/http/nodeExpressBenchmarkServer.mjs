import { createRequire } from "node:module";

const require = createRequire(new URL("../../website/package.json", import.meta.url));
const express = require("express");

const port = Number(process.env.BENCHMARK_PORT ?? 39223);

const app = express();
app.use(express.json());
app.get("/health", (_request, response) => response.json({ status: "ok" }));
app.get("/api/items/:id", (request, response) => response.json({ id: request.params.id, status: "ok" }));
app.post("/api/echo", (request, response) => response.json({ echo: request.body?.name, status: "ok" }));

// Keep unmatched routes on the same explicit transport contract as VJ's
// typed router instead of depending on Express's HTML development fallback.
app.use((request, response) => {
  const knownPath = request.path === "/health" || request.path === "/api/echo" ||
    request.path.startsWith("/api/items/");
  if (knownPath) return response.status(405).type("text").send("method not allowed");
  return response.status(404).type("text").send("not found");
});

// Keep malformed JSON on the same explicit product contract as VJ. Express's
// default parser error page is implementation-specific and is not a stable
// workload oracle.
app.use((error, _request, response, _next) => {
  if (error instanceof SyntaxError && error.status === 400 && "body" in error) {
    return response.status(400).json({ error: "invalid_request" });
  }
  return response.status(500).json({ error: "internal_error" });
});

const server = app.listen(port, "127.0.0.1");

function stop() {
  server.close(() => process.exit(0));
}

process.on("SIGTERM", stop);
process.on("SIGINT", stop);
