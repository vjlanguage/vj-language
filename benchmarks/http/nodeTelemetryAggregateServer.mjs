import http from "node:http";

const services = ["api", "worker", "scheduler"];
const headers = {
  "content-type": "application/json; charset=utf-8",
  "cache-control": "no-store",
  "x-content-type-options": "nosniff",
};

function aggregate(value) {
  if (!value || typeof value !== "object" || Array.isArray(value)
      || typeof value.batchId !== "string" || value.batchId.length < 1 || value.batchId.length > 64
      || /[^A-Za-z0-9_-]/.test(value.batchId)
      || !Array.isArray(value.events) || value.events.length < 1 || value.events.length > 256) {
    return null;
  }
  const totals = services.map(service => ({ service, count: 0, totalDurationMs: 0, failures: 0 }));
  for (const event of value.events) {
    if (!event || typeof event !== "object" || Array.isArray(event)
        || typeof event.service !== "string" || typeof event.durationMs !== "string"
        || event.durationMs.length < 1 || event.durationMs.length > 7 || /[^0-9]/.test(event.durationMs)
        || (event.durationMs.length > 1 && event.durationMs[0] === "0") || typeof event.failed !== "boolean") {
      return null;
    }
    const index = services.indexOf(event.service);
    const duration = Number(event.durationMs);
    if (index < 0 || duration > 1_000_000) return null;
    totals[index].count += 1;
    totals[index].totalDurationMs += duration;
    if (event.failed) totals[index].failures += 1;
  }
  return { batchId: value.batchId, accepted: value.events.length, totals };
}

function jsonMediaType(request) {
  const values = [];
  for (let index = 0; index < request.rawHeaders.length; index += 2) {
    if (request.rawHeaders[index].toLowerCase() === "content-type") {
      values.push(request.rawHeaders[index + 1]);
    }
  }
  return values.length === 1 && values[0].split(";")[0].trim().toLowerCase() === "application/json";
}

const port = Number(process.env.BENCHMARK_PORT);
if (!Number.isInteger(port) || port <= 0 || port > 65535) throw new Error("Invalid BENCHMARK_PORT");
const server = http.createServer((request, response) => {
  const send = (status, body) => response.writeHead(status, headers).end(JSON.stringify(body));
  const path = request.url.split("?")[0];
  if (request.method === "GET" && path === "/health") {
    request.resume();
    send(200, { status: "ok", service: "telemetry-aggregate" });
    return;
  }
  if (request.method !== "POST" || path !== "/v1/aggregate") {
    request.resume();
    send(404, { error: "not_found" });
    return;
  }
  if (!jsonMediaType(request)) {
    request.resume();
    send(415, { error: "unsupported_media_type" });
    return;
  }
  const chunks = [];
  let size = 0;
  request.on("data", chunk => {
    size += chunk.length;
    if (size > 65536) { request.destroy(); return; }
    chunks.push(chunk);
  });
  request.on("end", () => {
    let value;
    try { value = JSON.parse(Buffer.concat(chunks).toString("utf8")); }
    catch { send(400, { error: "invalid_batch" }); return; }
    const result = aggregate(value);
    send(result ? 200 : 400, result ?? { error: "invalid_batch" });
  });
  request.on("error", () => { response.destroy(); });
});
server.on("error", error => { process.stderr.write(`${error.stack}\n`); process.exitCode = 1; });
server.listen(port, "127.0.0.1");
for (const signal of ["SIGTERM", "SIGINT"]) {
  process.on(signal, () => { server.close(() => { process.exitCode = 0; }); });
}
