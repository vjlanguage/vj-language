import { createRequire } from "node:module";

// Resolve the checked-in benchmark dependency set next to this fixture. The
// website package has no installed runtime dependency tree in the migrated
// checkout, so using its package.json makes the ordinary middleware lane fail
// before readiness even though benchmarks/http/node_modules contains Express.
const require = createRequire(new URL("./package.json", import.meta.url));
const express = require("express");

const port = Number(process.env.BENCHMARK_PORT ?? 39223);
const app = express();

app.use((_request, _response, next) => next());
app.use(express.json());
app.get("/health", (_request, response) => response.json({ status: "ok" }));
app.get("/api/items/:id", (request, response) => response.json({ id: request.params.id, status: "ok" }));
app.post("/api/echo", (request, response) => response.json({ echo: request.body?.name, status: "ok" }));

const server = app.listen(port, "127.0.0.1");

function stop() {
  server.close(() => process.exit(0));
}

process.on("SIGTERM", stop);
process.on("SIGINT", stop);
