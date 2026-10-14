import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

assert.ok(process.env.VJ_ARTIFACT_ROOT);
const runtime = join(resolve(process.env.VJ_ARTIFACT_ROOT), "bin/vj");
const hash = path => createHash("sha256").update(readFileSync(path)).digest("hex");
const runtimeSha256 = hash(runtime);
const output = mkdtempSync(join(process.env.VJ_HEADER_LOOKUP_PARENT ?? tmpdir(), "vj-key-semantics-"));
const repo = fileURLToPath(new URL("../../", import.meta.url));
const fixture = "tests/misc/testKeySnapshotMaterialization.vj";
let commandIndex = 0;
function run(binary, args, env = {}) {
    const child = spawnSync(binary, args, { cwd: repo, encoding: "utf8", timeout: 120000,
        maxBuffer: 32 * 1024 * 1024,
        env: { ...process.env, VJ_RUN_CACHE_DIR: join(output, "cache"), ...env } });
    const log = join(output, `command-${++commandIndex}.json`);
    writeFileSync(log, JSON.stringify({ binary, args, status: child.status, signal: child.signal,
        stdout: child.stdout, stderr: child.stderr, error: child.error?.message }, null, 2) + "\n");
    assert.equal(child.error, undefined);
    assert.equal(child.signal, null);
    assert.equal(child.status, 0, `command failed; full output: ${log}`);
}
const trace = join(output, "tier.jsonl");
for (const [baseline, mid] of [["0", "0"], ["1", "0"], ["1", "1"]]) {
    run(runtime, ["run", fixture], { VJ_VM_BASELINE_TIER: baseline, VJ_VM_MID_TIER: mid,
        VJ_VM_BASELINE_TIER_TRACE_FILE: mid === "1" ? trace : "" });
}
const events = readFileSync(trace, "utf8").trim().split("\n").map(line => JSON.parse(line));
const optimizingExecutions = Math.max(0, ...events
    .filter(row => row.function?.endsWith("::keysAcrossMutation"))
    .map(row => row.mid_tier_executions ?? 0));
assert.ok(optimizingExecutions > 0, "mutation/escape function must execute optimizing code");
const native = join(output, "native");
run(runtime, ["build", "--no-cache", fixture, "--emit", "exe", "--opt", "2", "-o", native]);
run(native, []);
assert.equal(hash(runtime), runtimeSha256, "runtime changed during probe");
const report = { runtime, runtimeSha256, fixtureSha256: hash(join(repo, fixture)), native,
    nativeSha256: hash(native), optimizingExecutions,
    interpreter: "passed", baseline: "passed", optimizing: "passed", nativeSemantics: "passed" };
writeFileSync(join(output, "report.json"), JSON.stringify(report, null, 2) + "\n");
console.log(JSON.stringify({ output, ...report }, null, 2));
