import http from "node:http";
import { gzip, gunzip } from "node:zlib";
import { promisify } from "node:util";

const compress = promisify(gzip);
const decompress = promisify(gunzip);

export class ResponseContractError extends Error {}

export function validateJsonHeaders(response, context) {
  if (!/^application\/json(?:;|$)/i.test(response.headers?.["content-type"] ?? "")) {
    throw new ResponseContractError(`missing required JSON content type for ${context}`);
  }
}

export function validateJsonResponse(response, expectedBody, context) {
  if (response.statusCode !== 200) throw new ResponseContractError(`unexpected status for ${context}: ${response.statusCode}`);
  if (response.body !== expectedBody) throw new ResponseContractError(`unexpected body for ${context}: ${response.body}`);
  validateJsonHeaders(response, context);
}

export function qualifiedHealth(response) {
  if (response.statusCode !== 200) return false;
  validateJsonResponse(response, '{"status":"ok"}', "readiness GET /health");
  return true;
}

export async function encodeResponseEvidence(record) {
  return compress(Buffer.from(JSON.stringify(record) + "\n"));
}

export async function decodeResponseEvidence(bytes) {
  return JSON.parse((await decompress(bytes)).toString("utf8"));
}

function nowNs() { return process.hrtime.bigint(); }
function milliseconds(start, end = nowNs()) { return Number(end - start) / 1_000_000; }

export function cpuPerValidatedResponse(cpuMs, count) {
  return Number.isFinite(cpuMs) && cpuMs >= 0 && Number.isInteger(count) && count > 0 ? cpuMs / count : null;
}

export function requestOnce(port, path, options = {}) {
  const method = options.method ?? "GET";
  const body = options.body ?? "";
  const headers = options.headers ?? {};
  return new Promise((resolveRequest, reject) => {
    let settled = false;
    let deadline;
    const finish = (error, value) => {
      if (settled) return;
      settled = true;
      clearTimeout(deadline);
      if (error) reject(error); else resolveRequest(value);
    };
    const started = nowNs();
    const request = http.request({ hostname: "127.0.0.1", port, path, method, headers, agent: options.agent }, response => {
      response.once("aborted", () => finish(new Error("HTTP response aborted before completion")));
      response.once("error", error => finish(error));
      response.once("close", () => {
        if (!response.complete) finish(new Error("HTTP response closed before completion"));
      });
      let body = "";
      response.setEncoding("utf8");
      response.on("data", chunk => { body += chunk; });
      response.on("end", () => {
        const completedAtNs = nowNs();
        finish(null, {
        statusCode: response.statusCode,
        body,
        headers: Object.fromEntries(Object.entries(response.headers).map(([name, value]) => [
          name.toLowerCase(), Array.isArray(value) ? value.join(", ") : String(value ?? ""),
        ])),
        latencyMs: milliseconds(started, completedAtNs),
        completedAtNs,
        reusedSocket: request.reusedSocket === true,
        });
      });
    });
    const timeoutMs = Number(options.timeoutMs ?? process.env.BENCHMARK_REQUEST_TIMEOUT_MS ?? 10_000);
    deadline = setTimeout(() => {
      const error = new Error("HTTP request deadline exceeded");
      request.destroy(error);
      finish(error);
    }, timeoutMs);
    request.once("error", error => finish(error));
    request.end(body);
  });
}

