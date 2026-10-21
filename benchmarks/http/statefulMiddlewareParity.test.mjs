import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import http from "node:http";
import { test } from "node:test";

const repoRoot = new URL("../..", import.meta.url).pathname;
const vjBinary = process.env.VJ_BINARY;

function request(port, path, options = {}) {
  return new Promise((resolve, reject) => {
    const request = http.request({
      host: "127.0.0.1",
      port,
      path,
      method: options.method ?? "GET",
      headers: options.headers,
    }, response => {
      let body = "";
      response.setEncoding("utf8");
      response.on("data", chunk => { body += chunk; });
      response.on("end", () => resolve({
        status: response.statusCode,
        body,
        contentType: response.headers["content-type"] ?? "",
      }));
    });
    request.on("error", reject);
    request.end(options.body ?? "");
  });
}

async function start(command, args, port) {
  const child = spawn(command, args, {
    cwd: repoRoot,
    env: { ...process.env, BENCHMARK_PORT: String(port) },
    stdio: ["ignore", "pipe", "pipe"],
  });
  let stderr = "";
  child.stderr.on("data", chunk => { stderr += chunk; });
  const deadline = Date.now() + 10_000;
  while (Date.now() < deadline) {
    if (child.exitCode !== null) throw new Error(`${command} exited ${child.exitCode}: ${stderr}`);
    try {
      const response = await request(port, "/health");
      if (response.status === 200 && response.body === "{\"status\":\"ok\"}") return child;
    } catch {
      // The listener is still starting.
    }
    await new Promise(resolve => setTimeout(resolve, 25));
  }
  child.kill("SIGKILL");
  throw new Error(`${command} did not become ready: ${stderr}`);
}

async function stop(child) {
  if (child.exitCode !== null || child.signalCode !== null) return;
  child.kill("SIGTERM");
  await new Promise(resolve => child.once("close", resolve));
}

test("stateful middleware keeps request/error behavior equivalent", { timeout: 20_000 }, async t => {
  if (!vjBinary) {
    t.skip("set VJ_BINARY to run the VJ parity process");
    return;
  }
  const node = await start(process.execPath, ["benchmarks/http/nodeExpressStatefulMiddlewareBenchmarkServer.mjs"], 39341);
  const vj = await start(vjBinary, ["run", "benchmarks/http/vjExpressStatefulMiddlewareBenchmarkServer.vj"], 39342);
  try {
    const cases = [
      ["valid", "/api/echo", "POST", '{"name":"x"}', { "content-type": "text/plain" }],
      ["missing-name", "/api/echo", "POST", "{}", { "content-type": "application/json" }],
      ["non-string", "/api/echo", "POST", '{"name":42}', { "content-type": "application/json" }],
      ["invalid-json", "/api/echo", "POST", '{"name":', { "content-type": "application/json" }],
    ];
    for (const [name, path, method, body, headers] of cases) {
      const nodeResponse = await request(39341, path, { method, body, headers });
      const vjResponse = await request(39342, path, { method, body, headers });
      assert.deepEqual(vjResponse, nodeResponse, name);
    }
  } finally {
    await Promise.all([stop(node), stop(vj)]);
  }
});
