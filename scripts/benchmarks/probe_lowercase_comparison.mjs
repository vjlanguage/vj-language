import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

assert.ok(process.env.VJ_ARTIFACT_ROOT, "VJ_ARTIFACT_ROOT is required");
const artifact = resolve(process.env.VJ_ARTIFACT_ROOT);
const runtimePath = join(artifact, "bin/vj");
const runtimeHash = () => createHash("sha256").update(readFileSync(runtimePath)).digest("hex");
const runtimeSha256 = runtimeHash();
const repo = fileURLToPath(new URL("../../", import.meta.url));
const output = mkdtempSync(join(process.env.VJ_LOWER_COMPARE_PARENT ?? tmpdir(), "vj-lower-compare-"));
const fixture = "tests/misc/testLowercaseComparisonCost.vj";
function run(args, env) {
    const child = spawnSync(join(artifact, "bin/vj"), args, {
        cwd: repo, encoding: "utf8", timeout: 120000, maxBuffer: 32 * 1024 * 1024,
        env: { ...process.env, VJ_RUN_CACHE_DIR: join(output, "cache"), ...env },
    });
    assert.equal(child.error, undefined);
    assert.equal(child.signal, null);
    assert.equal(child.status, 0, child.stdout + child.stderr);
    return child;
}
const rows = [];
run(["run", fixture], { VJ_VM_BASELINE_TIER: "0", VJ_VM_MID_TIER: "0",
    VJ_LOWER_COMPARE_ESCAPE_WARMUP: "1" });
run(["run", fixture], { VJ_VM_BASELINE_TIER: "1", VJ_VM_MID_TIER: "0",
    VJ_LOWER_COMPARE_ESCAPE_WARMUP: "1" });
for (const mid of ["0", "1"]) {
    const samples = [];
    for (const rounds of [20000, 40000]) {
        const profile = join(output, `mid${mid}-${rounds}.txt`);
        run(["run", fixture], {
            VJ_VM_BASELINE_TIER: "1", VJ_VM_MID_TIER: mid,
            VJ_LOWER_COMPARE_ESCAPE_WARMUP: "0",
            VJ_LOWER_COMPARE_ROUNDS: String(rounds), VJ_VM_ALLOCATION_PROFILE_FILE: profile,
        });
        const lines = readFileSync(profile, "utf8").trim().split("\n");
        const summary = JSON.parse(lines[0]);
        assert.ok(summary.sites > 0 && summary.sites < 1024);
        let allocations = 0, strings = 0;
        for (const line of lines.slice(1)) {
            const site = line.match(/^SITE file=(\S+) line=(\d+) function=(.*?) total_allocs=(\d+) /);
            if (!site) continue;
            allocations += Number(site[4]);
            // Aggregate all string owners: forwarding/inlining can move
            // attribution between caller and callee without eliminating work.
            if (site[1] === "<vj-object>" && site[2] === "0") strings += Number(site[4]);
        }
        assert.equal(allocations, summary.total_allocs, "complete allocation report required");
        samples.push({ rounds, strings, profile });
    }
    rows.push({ midTier: Number(mid), samples,
        stringsPerComparison: (samples[1].strings - samples[0].strings) / 40000 });
}
const trace = join(output, "tier.jsonl");
run(["run", fixture], {
    VJ_VM_BASELINE_TIER: "1", VJ_VM_MID_TIER: "1", VJ_LOWER_COMPARE_ROUNDS: "40000",
    VJ_LOWER_COMPARE_ESCAPE_WARMUP: "1",
    VJ_VM_BASELINE_TIER_TRACE_FILE: trace,
});
const allEvents = readFileSync(trace, "utf8").trim().split("\n").map(line => JSON.parse(line));
const events = allEvents.filter(row => row.function?.endsWith("::sameLowercase"));
const optimizingExecutions = Math.max(0, ...events.map(row => row.mid_tier_executions ?? 0));
assert.ok(optimizingExecutions > 0, "comparison must actually execute optimizing code");
const escapingExecutions = Math.max(0, ...allEvents
    .filter(row => row.function?.endsWith("::comparedAndEscaped"))
    .map(row => row.mid_tier_executions ?? 0));
assert.ok(escapingExecutions > 0, "escaping-result guard must execute optimizing code too");
const effectExecutions = Math.max(0, ...allEvents
    .filter(row => row.function?.endsWith("::compareAcrossEffect"))
    .map(row => row.mid_tier_executions ?? 0));
assert.ok(effectExecutions > 0, "effect-ordering guard must actually execute optimizing code");
const native = join(output, "native");
run(["build", "--no-cache", fixture, "--emit", "exe", "--opt", "2", "-o", native], {});
const nativeRun = spawnSync(native, [], {
    cwd: repo, encoding: "utf8", timeout: 120000,
    env: { ...process.env, VJ_LOWER_COMPARE_ROUNDS: "40000", VJ_LOWER_COMPARE_ESCAPE_WARMUP: "1" },
});
assert.equal(nativeRun.error, undefined);
assert.equal(nativeRun.signal, null);
assert.equal(nativeRun.status, 0, nativeRun.stdout + nativeRun.stderr);
assert.equal(runtimeHash(), runtimeSha256, "runtime artifact changed during the probe");
writeFileSync(join(output, "report.json"), JSON.stringify({ artifact, runtimeSha256, rows, optimizingExecutions, escapingExecutions, effectExecutions, trace,
    interpreterSemantics: "passed", baselineSemantics: "passed", optimizingSemantics: "passed",
    nativeSemantics: "passed", native }, null, 2) + "\n");
console.log(JSON.stringify({ output, rows, optimizingExecutions }, null, 2));
// Opt-in acceptance gate bounds temporary result allocation.
// Cold compilation/warmup noise is allowed; linear per-comparison allocation is not.
if (process.env.VJ_LOWER_COMPARE_REQUIRE_ELISION === "1") {
    const optimized = rows.find(row => row.midTier === 1);
    assert.ok(Math.abs(optimized.stringsPerComparison) < 0.1 &&
        optimized.samples.every(sample => sample.strings / (2 * sample.rounds) < 0.1),
        `non-escaping ASCII comparison still allocates ${optimized.stringsPerComparison} strings per call`);
}
