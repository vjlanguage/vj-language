import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

assert.ok(process.env.VJ_ARTIFACT_ROOT, "explicit runtime artifact required");
const runtime = join(resolve(process.env.VJ_ARTIFACT_ROOT), "bin/vj");
const hash = () => createHash("sha256").update(readFileSync(runtime)).digest("hex");
const runtimeSha256 = hash();
const repo = fileURLToPath(new URL("../../", import.meta.url));
const output = mkdtempSync(join(process.env.VJ_HEADER_LOOKUP_PARENT ?? tmpdir(), "vj-header-lookup-"));
const rows = [];
for (const mid of ["0", "1"]) {
    for (const mode of ["direct", "mixed", "missing", "empty"]) {
        const samples = [];
        for (const rounds of [2000, 4000]) {
            const profile = join(output, `${mid}-${mode}-${rounds}.txt`);
            const trace = join(output, `${mid}-${mode}-${rounds}.jsonl`);
            const child = spawnSync(runtime, ["run", "tests/misc/testHeaderLookupCost.vj"], {
                cwd: repo, encoding: "utf8", timeout: 120000, maxBuffer: 32 * 1024 * 1024,
                env: { ...process.env, VJ_VM_BASELINE_TIER: "1", VJ_VM_MID_TIER: mid,
                    VJ_RUN_CACHE_DIR: join(output, "cache"), VJ_HEADER_LOOKUP_CASE: mode,
                    VJ_HEADER_LOOKUP_ROUNDS: String(rounds), VJ_VM_ALLOCATION_PROFILE_FILE: profile,
                    VJ_VM_BASELINE_TIER_TRACE_FILE: trace },
            });
            assert.equal(child.error, undefined);
            assert.equal(child.signal, null);
            assert.equal(child.status, 0, child.stdout + child.stderr);
            const lines = readFileSync(profile, "utf8").trim().split("\n");
            const summary = JSON.parse(lines[0]);
            assert.ok(summary.sites > 0 && summary.sites < 1024);
            let total = 0, headerAllocations = 0, arrays = 0;
            const owners = [];
            for (const line of lines.slice(1)) {
                const site = line.match(/^SITE file=(\S+) line=(\d+) function=(.*?) total_allocs=(\d+) /);
                if (!site) continue;
                total += Number(site[4]);
                // Count across all owners: inlining must not masquerade as elision.
                if (site[1] === "<vj-object>" && site[2] === "1") arrays += Number(site[4]);
                if (site[3].endsWith("::headerValue")) {
                    headerAllocations += Number(site[4]);
                    owners.push({ file: site[1], line: Number(site[2]), allocations: Number(site[4]) });
                }
            }
            assert.equal(total, summary.total_allocs, "complete allocation report required");
            const events = readFileSync(trace, "utf8").trim().split("\n").map(line => JSON.parse(line));
            const optimizingExecutions = Math.max(0, ...events
                .filter(row => row.function?.endsWith("::headerValue"))
                .map(row => row.mid_tier_executions ?? 0));
            if (mid === "1") assert.ok(optimizingExecutions > 0, "header lookup must execute optimizing code");
            samples.push({ rounds, total, arrays, headerAllocations, owners, optimizingExecutions, profile, trace });
        }
        rows.push({ midTier: Number(mid), mode, samples,
            arrayDeltaPerLookup: (samples[1].arrays - samples[0].arrays) / 2000,
            totalAllocationDeltaPerLookup: (samples[1].total - samples[0].total) / 2000,
            headerAllocationDeltaPerLookup: (samples[1].headerAllocations - samples[0].headerAllocations) / 2000 });
    }
}
assert.equal(hash(), runtimeSha256, "runtime changed during diagnostic");
writeFileSync(join(output, "report.json"), JSON.stringify({ runtime, runtimeSha256, rows,
    scope: "Allocation diagnostic with tier tracing; not a timing or native-parity result." }, null, 2) + "\n");
console.log(JSON.stringify({ output, rows: rows.map(({ samples, ...row }) => ({ ...row,
    optimizingExecutions: samples.map(sample => sample.optimizingExecutions) })) }, null, 2));
if (process.env.VJ_HEADER_LOOKUP_REQUIRE_ELISION === "1") {
    for (const row of rows.filter(row => row.midTier === 1 && row.mode !== "direct")) {
        assert.ok(Math.abs(row.arrayDeltaPerLookup) < 0.1 &&
            row.samples.every(sample => sample.arrays / sample.rounds < 0.1),
            `${row.mode} lookup still materializes ${row.arrayDeltaPerLookup} arrays per call`);
    }
}
