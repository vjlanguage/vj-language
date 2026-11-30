import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { createInterface } from "node:readline";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

const lockPath = join(tmpdir(), "vj-runtime-backend-performance-comparison-arm64.lock");
const pythonLockProgram = String.raw`
import fcntl
import json
import os
import sys
from datetime import datetime, timezone

path, label = sys.argv[1:]
fd = os.open(path, os.O_CREAT | os.O_RDWR, 0o600)
fcntl.flock(fd, fcntl.LOCK_EX)
owner = {
    "pid": os.getpid(),
    "label": label,
    "acquiredAt": datetime.now(timezone.utc).isoformat(),
}
os.ftruncate(fd, 0)
os.write(fd, json.dumps(owner).encode())
os.fsync(fd)
print(json.dumps(owner), flush=True)
sys.stdin.buffer.read()
`;

export async function withComparisonLock(label, operation) {
  assert.equal(typeof label, "string");
  assert.equal(typeof operation, "function");
  const child = spawn("python3", ["-u", "-c", pythonLockProgram, lockPath, label], {
    stdio: ["pipe", "pipe", "pipe"],
  });
  let stdout = "";
  let stderr = "";
  child.stdout.setEncoding("utf8");
  child.stderr.setEncoding("utf8");
  child.stdout.on("data", chunk => { stdout += chunk; });
  child.stderr.on("data", chunk => { stderr += chunk; });

  const owner = await new Promise((resolve, reject) => {
    let settled = false;
    const fail = error => {
      if (settled) return;
      settled = true;
      reject(error);
    };
    const lines = createInterface({ input: child.stdout });
    lines.once("line", line => {
      if (settled) return;
      settled = true;
      try {
        resolve(JSON.parse(line));
      } catch (error) {
        reject(new Error(`Invalid comparison-lock owner record: ${line}`, { cause: error }));
      }
    });
    child.once("error", fail);
    child.once("close", code => {
      if (!settled) fail(new Error(`Comparison lock exited before acquisition (${code}): ${stderr.trim()}`));
    });
  });

  console.error(`[comparison-lock] acquired ${label}; waiting peers are serialized`);
  try {
    return await operation({ lockPath, ...owner });
  } finally {
    child.stdin.end();
    const code = await new Promise((resolve, reject) => {
      child.once("error", reject);
      child.once("close", resolve);
    });
    if (code !== 0) throw new Error(`Comparison lock helper exited with ${code}: ${stderr.trim()}`);
    console.error(`[comparison-lock] released ${label}`);
  }
}
