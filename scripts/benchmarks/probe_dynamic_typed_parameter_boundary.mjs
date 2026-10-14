import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

assert.ok(process.env.VJ_ARTIFACT_ROOT, "VJ_ARTIFACT_ROOT is required");
const root = resolve(process.env.VJ_ARTIFACT_ROOT);
const repo = fileURLToPath(new URL("../../", import.meta.url));
const output = mkdtempSync(join(
    process.env.VJ_DYNAMIC_BOUNDARY_PROBE_PARENT ?? tmpdir(), "vj-dynamic-boundary-"));
const fixtures = [
    "tests/misc/testDynamicTypedParameterBoundary.vj",
    "tests/misc/testDynamicNamedTypedParameterBoundary.vj",
    "tests/misc/testDynamicZeroCaptureTypedParameterBoundary.vj",
    "tests/misc/testStringAccumulationDynamicInput.vj",
    "tests/misc/testStringAccumulationSnapshots.vj",
    "tests/misc/testPromiseTypedParameterBoundary.vj",
    "tests/misc/testStringAccumulationRegions.vj",
    "tests/misc/testDynamicNegativeIntegerParameter.vj",
    "tests/misc/testManagedArrayCallRecovery.vj",
];
const rows = [];

function run(label, binary, args, extraEnv = {}) {
    const started = performance.now();
    const result = spawnSync(binary, args, {
        cwd: repo, encoding: "utf8", timeout: 30000,
        maxBuffer: 16 * 1024 * 1024,
        env: { ...process.env, VJ_ARTIFACT_ROOT: root, ...extraEnv },
    });
    const stdout = result.stdout ?? "";
    const stderr = result.stderr ?? "";
    const log = join(output, `${label}.log`);
    writeFileSync(log, `${stdout}\n--- stderr ---\n${stderr}`);
    const row = {
        label, status: result.status, signal: result.signal,
        error: result.error?.message ?? null,
        elapsedMs: performance.now() - started, log,
        passed: !result.error && result.status === 0 && result.signal === null,
    };
    rows.push(row);
    return { row, stdout };
}

for (const [fixtureIndex, fixture] of fixtures.entries()) {
    const labelPrefix = `fixture${fixtureIndex}-`;
    // Configurations are not claims that this short fixture promoted into a tier.
    for (const [baseline, mid] of [["0", "0"], ["1", "0"], ["1", "1"]]) {
        const lane = `${labelPrefix}source-b${baseline}-m${mid}`;
        const env = {
            VJ_VM_BASELINE_TIER: baseline, VJ_VM_MID_TIER: mid,
            VJ_RUN_CACHE_DIR: join(output, `${lane}-cache`),
        };
        for (const phase of ["cold", "warm"]) {
            const { row, stdout } = run(`${lane}-${phase}`, join(root, "bin/vj"),
                ["run", fixture], env);
            row.cacheHitObserved = /Cache hit \(/.test(stdout);
            row.cacheExpectationPassed = phase === "warm"
                ? row.cacheHitObserved : !row.cacheHitObserved;
            row.passed &&= row.cacheExpectationPassed;
        }
    }

    for (const metadata of ["minimal", "standard", "full"]) {
        const executable = join(output, `${labelPrefix}native-${metadata}`);
        const { row } = run(`${labelPrefix}build-${metadata}`, join(root, "bin/vj"), [
            "build", "--no-cache", "--emit", "exe", "--opt", "2",
            "--metadata", metadata, "-o", executable, fixture,
        ]);
        if (row.passed) run(`${labelPrefix}native-${metadata}`, executable, []);
    }
}

// No expected-failure exemption: this becomes green only when the same source
// contract passes every required configuration and artifact profile.
const passed = rows.length === fixtures.length * 12 && rows.every(row => row.passed);
const report = { fixtures, output, passed, rows };
writeFileSync(join(output, "report.json"), JSON.stringify(report, null, 2) + "\n");
console.log(JSON.stringify(report, null, 2));
process.exitCode = passed ? 0 : 1;
