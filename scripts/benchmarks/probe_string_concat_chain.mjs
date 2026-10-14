import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

assert.ok(process.env.VJ_ARTIFACT_ROOT, "VJ_ARTIFACT_ROOT is required");
const root = resolve(process.env.VJ_ARTIFACT_ROOT);
const repo = fileURLToPath(new URL("../../", import.meta.url));
const output = mkdtempSync(join(process.env.VJ_CONCAT_PROBE_PARENT ?? tmpdir(), "vj-concat-chain-"));
const isChainOwner = functionName => functionName === "renderHeaderChain"
    || functionName.endsWith("::renderHeaderChain") || functionName.endsWith("::concat");
const rows = [];
for (const mid of ["0", "1"]) {
    for (const headers of [4, 16, 64]) {
        const samples = [];
        for (const rounds of [100, 200]) {
            const profile = join(output, `mid${mid}-headers${headers}-rounds${rounds}.txt`);
            const run = spawnSync(join(root, "bin/vj"), ["run", "tests/misc/testStringConcatChainCost.vj"], {
                cwd: repo, encoding: "utf8", maxBuffer: 32 * 1024 * 1024,
                env: { ...process.env, VJ_ARTIFACT_ROOT: root,
                    VJ_VM_BASELINE_TIER: "1", VJ_VM_MID_TIER: mid,
                    VJ_RUN_CACHE_DIR: join(output, "cache"),
                    VJ_CONCAT_CHAIN_HEADERS: String(headers), VJ_CONCAT_CHAIN_ROUNDS: String(rounds),
                    VJ_VM_ALLOCATION_PROFILE_FILE: profile },
            });
            assert.equal(run.error, undefined);
            assert.equal(run.status, 0, run.stdout + run.stderr);
            assert.equal(run.signal, null);
            const lines = readFileSync(profile, "utf8").trim().split("\n");
            const summary = JSON.parse(lines[0]);
            assert.ok(summary.sites > 0 && summary.sites < 1024, "complete allocation attribution required");
            let allocations = 0;
            let bytes = 0;
            let chainAllocations = 0;
            let chainBytes = 0;
            for (const line of lines.slice(1)) {
                const site = line.match(/^SITE file=(.*?) line=(\d+) function=(.*?) total_allocs=(\d+) total_bytes=(\d+)/);
                if (!site) continue;
                allocations += Number(site[4]);
                bytes += Number(site[5]);
                // The fixture contains no other concat callers. Compiled
                // forwarding can attribute native work to the chain owner.
                if (isChainOwner(site[3])) {
                    chainAllocations += Number(site[4]);
                    chainBytes += Number(site[5]);
                }
            }
            assert.equal(allocations, summary.total_allocs);
            assert.equal(bytes, summary.total_bytes);
            assert.ok(chainAllocations > 0, "chain/native allocation owner must be observed");
            samples.push({ rounds, profile, allocations, bytes, chainAllocations, chainBytes });
        }
        const allocations = (samples[1].chainAllocations - samples[0].chainAllocations) / 100;
        const bytes = (samples[1].chainBytes - samples[0].chainBytes) / 100;
        assert.ok(allocations >= 0 && bytes > 0, "real repeated-work allocation delta required");
        rows.push({ midTier: Number(mid), headers, outputBytes: headers * 15, allocations, bytes, samples });
    }
}
const growth = [0, 1].flatMap(mid => {
    const lane = rows.filter(row => row.midTier === mid);
    return lane.slice(1).map((row, index) => ({ midTier: mid,
        fromHeaders: lane[index].headers, toHeaders: row.headers,
        allocatedByteRatio: row.bytes / lane[index].bytes }));
});
// A tier flag is not execution evidence. Keep a separate traced run so a
// baseline-only workload cannot silently count as optimizing-tier acceptance.
const traceFile = join(output, "tier-trace.jsonl");
const traceRun = spawnSync(join(root, "bin/vj"), ["run", "tests/misc/testStringConcatChainCost.vj"], {
    cwd: repo, encoding: "utf8", maxBuffer: 32 * 1024 * 1024,
    env: { ...process.env, VJ_ARTIFACT_ROOT: root,
        VJ_VM_BASELINE_TIER: "1", VJ_VM_MID_TIER: "1",
        VJ_RUN_CACHE_DIR: join(output, "cache"),
        // Keep the allocation samples short, but give the asynchronous
        // compiler a real long-lived hot window for tier-up evidence.
        VJ_CONCAT_CHAIN_HEADERS: "64", VJ_CONCAT_CHAIN_ROUNDS: "2000",
        VJ_VM_BASELINE_TIER_TRACE_FILE: traceFile },
});
assert.equal(traceRun.error, undefined);
assert.equal(traceRun.status, 0, traceRun.stdout + traceRun.stderr);
assert.equal(traceRun.signal, null);
const traceRows = readFileSync(traceFile, "utf8").trim().split("\n").map(line => JSON.parse(line))
    .filter(row => typeof row.function === "string" && isChainOwner(row.function));
assert.ok(traceRows.length > 0, "real chain tier trace required");
const maximum = key => Math.max(0, ...traceRows.map(row => row[key] ?? 0));
const tierEvidence = { traceFile, invocations: maximum("invocations"),
    executions: maximum("executions"), osrExecutions: maximum("osr_executions"),
    optimizingExecutions: maximum("mid_tier_executions"),
    scheduled: traceRows.some(row => row.event === "mid_tier_scheduled"),
    rejections: traceRows.filter(row => row.event === "mid_tier_rejected").map(row => row.reason) };
assert.ok(tierEvidence.executions > 0, "compiled baseline execution required");
writeFileSync(join(output, "report.json"), JSON.stringify({ artifactRoot: root, rows, growth, tierEvidence }, null, 2) + "\n");
console.log(JSON.stringify({ output, rows, growth, tierEvidence }, null, 2));
if (process.env.VJ_CONCAT_CHAIN_REQUIRE_OPTIMIZING === "1") {
    assert.ok(tierEvidence.optimizingExecutions > 0,
        "hot source chain must actually enter the optimizing tier, not merely enable it");
}
if (process.env.VJ_CONCAT_CHAIN_LINEAR_GATE === "1") {
    for (const row of growth) {
        assert.ok(row.allocatedByteRatio <= 5,
            `mid${row.midTier} ${row.fromHeaders}->${row.toHeaders} headers: ` +
            `4x output grew allocated bytes ${row.allocatedByteRatio.toFixed(3)}x; target <=5x`);
    }
}
