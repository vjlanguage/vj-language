import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const guard = fileURLToPath(new URL("./node_execution_contract.py", import.meta.url));

export function requireNodeExecution(pid, command, args, { normalizeScript = false } = {}) {
  return JSON.parse(execFileSync("python3", [guard, "--pid", String(pid),
    "--command", command, ...(normalizeScript ? ["--normalize-script"] : []), "--", ...args],
  { encoding: "utf8", timeout: 10_000, maxBuffer: 1024 * 1024 }));
}

export function requireCollectorExecution(entrypoint) {
  return requireNodeExecution(process.pid, process.execPath, [fileURLToPath(entrypoint)],
    { normalizeScript: true });
}
