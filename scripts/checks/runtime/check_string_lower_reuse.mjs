import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

assert.ok(process.env.VJ_ARTIFACT_ROOT, "VJ_ARTIFACT_ROOT is required");
const artifact = resolve(process.env.VJ_ARTIFACT_ROOT);
const repo = fileURLToPath(new URL("../../../", import.meta.url));
const work = mkdtempSync(join(tmpdir(), "vj-string-lower-"));
const fixture = "tests/misc/testStringLowerReuse.vj";
function run(binary, args, env) {
    const result = spawnSync(binary, args, {
        cwd: repo, env: { ...process.env, ...env }, encoding: "utf8", timeout: 120000,
    });
    assert.equal(result.status, 0, result.stdout + result.stderr);
    assert.equal(result.stderr, "");
}
try {
    const profile = join(work, "allocation.txt");
    run(join(artifact, "bin/vj"), ["run", fixture], {
        VJ_VM_BASELINE_TIER: "0", VJ_VM_MID_TIER: "0",
        VJ_RUN_CACHE_DIR: join(work, "interpreter"),
        VJ_VM_ALLOCATION_PROFILE_FILE: profile,
    });
    let strings = 0;
    for (const row of readFileSync(profile, "utf8").split("\n")) {
        const match = row.match(/^SITE file=<vj-object> line=0 function=.*::toLower total_allocs=(\d+) /);
        if (match) strings += Number(match[1]);
    }
    // Changed ASCII results are now cached by value after the first conversion.
    // The 600 Unicode calls still allocate because their complete mapping path
    // remains intentionally uncached. Function-attributed profiling is broader
    // than result allocation; allow the two extra observed strings.
    assert.ok(strings >= 600 && strings <= 602,
        `expected 600 Unicode conversions plus at most two attributed strings, observed ${strings}`);
    console.log(`Interpreter Unicode semantics and allocation gate: ${strings}/1500`);
    for (const mid of ["0", "1"]) {
        run(join(artifact, "bin/vj"), ["run", fixture], {
            VJ_VM_BASELINE_TIER: "1", VJ_VM_MID_TIER: mid,
            VJ_RUN_CACHE_DIR: join(work, "compiled" + mid),
        });
        console.log(`Source baseline=1 mid=${mid}: PASS`);
    }
    const native = join(work, "lower");
    run(join(artifact, "bin/vj"), ["build", "--no-cache", fixture,
        "--emit", "exe", "--opt", "2", "-o", native], {});
    run(native, [], {});
    console.log("Fresh native Unicode semantic parity: PASS");
} finally {
    rmSync(work, { recursive: true, force: true });
}
