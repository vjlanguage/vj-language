import { readFile } from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { loadConfigFromFile } from "vite";

const clientDir = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const configFile = path.join(clientDir, "vite.config.ts");
const apiSource = await readFile(path.join(clientDir, "src", "api.ts"), "utf8");

process.env.VJBLOG_API_URL = "http://development-api.test:4101";
process.env.VITE_API_BASE_URL = "https://production-api.test";

const loaded = await loadConfigFromFile({ command: "serve", mode: "development" }, configFile);
const server = loaded?.config?.server;
const proxy = server?.proxy;

function assert(condition, message) {
  if (!condition) throw new Error(message);
  console.log(`[PASS] ${message}`);
}

function proxyTarget(value) {
  return typeof value === "string" ? value : value?.target;
}

assert(server?.port === 5173, "development client listens on port 5173");
assert(proxyTarget(proxy?.["/api"]) === process.env.VJBLOG_API_URL, "development /api proxy uses VJBLOG_API_URL");
assert(proxyTarget(proxy?.["/health"]) === process.env.VJBLOG_API_URL, "development /health proxy uses VJBLOG_API_URL");
assert(apiSource.includes("import.meta.env.VITE_API_BASE_URL"), "production client API base uses VITE_API_BASE_URL");
assert(!apiSource.includes("VJBLOG_API_URL"), "production client API module does not use the development proxy variable");
