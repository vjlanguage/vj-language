import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
assert.ok(process.env.VJ_ARTIFACT_ROOT);
const runtime = join(resolve(process.env.VJ_ARTIFACT_ROOT), "bin/vj");
const hash = () => createHash("sha256").update(readFileSync(runtime)).digest("hex");
const runtimeSha256 = hash();
const librarySuffix = process.platform === "darwin" ? ".dylib" : ".so";
const componentHashes = () => Object.fromEntries([
    "bin/vj", ...["vj_core", "vj_application_runtime", "vj_llvm_backend"]
        .map(name => `lib/lib${name}${librarySuffix}`),
].map(path => [path, createHash("sha256")
    .update(readFileSync(join(resolve(process.env.VJ_ARTIFACT_ROOT), path))).digest("hex")]));
const runtimeComponents = componentHashes();
const output = mkdtempSync(join(process.env.VJ_HEADER_LOOKUP_PARENT ?? tmpdir(), "vj-key-count-"));
const repo = fileURLToPath(new URL("../../", import.meta.url));
const fixture = "tests/misc/testKeyCountElision.vj";
let command = 0;
function run(binary, args, env = {}) {
    const child = spawnSync(binary, args, { cwd: repo, encoding: "utf8", timeout: 120000,
        maxBuffer: 32 * 1024 * 1024,
        env: { ...process.env, VJ_RUN_CACHE_DIR: join(output, "cache"), VJ_KEY_COUNT_ROUNDS: "20000", ...env } });
    const log = join(output, `command-${++command}.json`);
    writeFileSync(log, JSON.stringify({ args, status: child.status, stdout: child.stdout, stderr: child.stderr }) + "\n");
    assert.equal(child.error, undefined);
    assert.equal(child.signal, null);
    assert.equal(child.status, 0, log);
}
run(runtime, ["run", fixture], { VJ_VM_BASELINE_TIER: "0", VJ_VM_MID_TIER: "0" });
const rows = [];
for (const mid of ["0", "1"]) for (const rounds of [20000, 40000]) {
    const profile = join(output, `${mid}-${rounds}.txt`);
    const trace = join(output, `${mid}-${rounds}.jsonl`);
    run(runtime, ["run", fixture], { VJ_VM_BASELINE_TIER: "1", VJ_VM_MID_TIER: mid,
        VJ_KEY_COUNT_ROUNDS: String(rounds), VJ_VM_ALLOCATION_PROFILE_FILE: profile,
        VJ_VM_BASELINE_TIER_TRACE_FILE: trace });
    const lines = readFileSync(profile, "utf8").trim().split("\n");
    const summary = JSON.parse(lines[0]);
    assert.ok(summary.sites > 0 && summary.sites < 1024);
    let total = 0, arrays = 0;
    for (const line of lines.slice(1)) {
        const site = line.match(/^SITE file=(\S+) line=(\d+) function=(.*?) total_allocs=(\d+) /);
        if (!site) continue;
        total += Number(site[4]);
        if (site[1] === "<vj-object>" && site[2] === "1") arrays += Number(site[4]);
    }
    assert.equal(total, summary.total_allocs);
    const events = readFileSync(trace, "utf8").trim().split("\n").map(JSON.parse);
    const executions = Math.max(0, ...events.filter(row => row.function?.endsWith("::keyCount"))
        .map(row => row.mid_tier_executions ?? 0));
    if (mid === "1") assert.ok(executions > 0);
    rows.push({ mid: Number(mid), rounds, arrays, total, executions });
}
const native = join(output, "native");
run(runtime, ["build", "--no-cache", fixture, "--emit", "exe", "--opt", "2", "-o", native]);
run(native, []);
assert.equal(hash(), runtimeSha256);
assert.deepEqual(componentHashes(), runtimeComponents, "dynamic runtime components changed during probe");
const nativeSha256 = createHash("sha256").update(readFileSync(native)).digest("hex");
writeFileSync(join(output, "report.json"), JSON.stringify({ runtimeSha256, runtimeComponents,
    nativeSha256, rows, nativeSemantics: "passed" }, null, 2) + "\n");
console.log(JSON.stringify({ output, rows }, null, 2));
assert.ok(rows.filter(row => row.mid === 1).every(row => row.arrays / row.rounds < 0.1),
    "public source count still materializes key arrays");
