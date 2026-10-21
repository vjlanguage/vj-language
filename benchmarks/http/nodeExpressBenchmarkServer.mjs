import express from "express";
import { parseJsonDocument } from "./strictJsonDocument.mjs";
import { identityContentCoding, rejectContentCoding } from "./httpIdentityCoding.mjs";

const port = Number(process.env.BENCHMARK_PORT ?? 39223);

const app = express();
app.enable("case sensitive routing");
app.enable("strict routing");
app.use(identityContentCoding);
// The transport limits raw bytes before route dispatch. JSON is an echo
// handler concern, including requests without a JSON Content-Type header.
app.use(express.raw({ type: () => true, limit: 1048576, inflate: false }));
const methodNotAllowed = (_request, response) => response.status(405).type("text").send("method not allowed");
// Express otherwise automatically treats HEAD as GET.
app.head(["/health", "/api/items/:id", "/api/echo"], methodNotAllowed);
app.get("/health", (_request, response) => response.json({ status: "ok" }));
app.get("/api/items/:id", (request, response) => response.json({ id: request.params.id, status: "ok" }));
app.post("/api/echo", (request, response) => {
  let value;
  try {
    value = parseJsonDocument(request.body ?? Buffer.alloc(0));
  } catch {
    return response.status(400).json({ error: "invalid_request" });
  }
  const name = value !== null && typeof value === "object" && typeof value.name === "string" ? value.name : "";
  return response.json({ echo: name, status: "ok" });
});
app.all(["/health", "/api/items/:id", "/api/echo"], methodNotAllowed);

// Keep unmatched routes on the same explicit transport contract as VJ's
// typed router instead of depending on Express's HTML development fallback.
app.use((_request, response) => {
  return response.status(404).type("text").send("not found");
});

// Keep malformed JSON on the same explicit product contract as VJ. Express's
// default parser error page is implementation-specific and is not a stable
// workload oracle.
app.use((error, _request, response, _next) => {
  if (error.type === "entity.too.large") {
    return response.status(413).end("request body limit exceeded");
  }
  if (error.type === "encoding.unsupported") {
    return rejectContentCoding(response);
  }
  if (error instanceof URIError && error.status === 400) {
    return response.status(400).type("text").send("bad request");
  }
  return response.status(500).json({ error: "internal_error" });
});

const server = app.listen(port, "127.0.0.1");

function stop() {
  server.close(() => process.exit(0));
}

process.on("SIGTERM", stop);
process.on("SIGINT", stop);
