import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import test from "node:test";
import { fileURLToPath, pathToFileURL } from "node:url";

const lockModule = pathToFileURL(fileURLToPath(new URL("./comparison_lock.mjs", import.meta.url))).href;

function runContender(label, events) {
  const source = `
    import { withComparisonLock } from ${JSON.stringify(lockModule)};
    await withComparisonLock(${JSON.stringify(label)}, async () => {
      console.log(JSON.stringify({ event: "enter", label: ${JSON.stringify(label)}, at: process.hrtime.bigint().toString() }));
      await new Promise(resolve => setTimeout(resolve, 150));
      console.log(JSON.stringify({ event: "exit", label: ${JSON.stringify(label)}, at: process.hrtime.bigint().toString() }));
    });
  `;
  const child = spawn(process.execPath, ["--input-type=module", "-e", source], { stdio: ["ignore", "pipe", "pipe"] });
  let stdout = "";
  let stderr = "";
  child.stdout.setEncoding("utf8");
  child.stderr.setEncoding("utf8");
  child.stdout.on("data", chunk => {
    stdout += chunk;
    const lines = stdout.split("\n");
    stdout = lines.pop();
    for (const line of lines.filter(Boolean)) events.push(JSON.parse(line));
  });
  child.stderr.on("data", chunk => { stderr += chunk; });
  return new Promise((resolve, reject) => {
    child.once("error", reject);
    child.once("close", code => {
      if (code !== 0) return reject(new Error(`Contender ${label} failed (${code}): ${stderr}`));
      if (stdout.trim()) events.push(JSON.parse(stdout));
      resolve();
    });
  });
}

test("comparison suites hold one host-wide lease for their full duration", async () => {
  const events = [];
  await Promise.all([runContender("lock-test-a", events), runContender("lock-test-b", events)]);
  events.sort((left, right) => Number(BigInt(left.at) - BigInt(right.at)));
  assert.equal(events.length, 4);
  assert.deepEqual(events.map(({ event }) => event), ["enter", "exit", "enter", "exit"]);
  assert.equal(events[0].label, events[1].label);
  assert.equal(events[2].label, events[3].label);
  assert.notEqual(events[0].label, events[2].label);
});
