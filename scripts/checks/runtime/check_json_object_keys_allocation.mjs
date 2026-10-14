import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { resolve, join } from "node:path";
import { fileURLToPath } from "node:url";

const repo = fileURLToPath(new URL("../../../", import.meta.url));
assert.ok(process.env.VJ_ARTIFACT_ROOT, "VJ_ARTIFACT_ROOT is required");
const artifact = resolve(process.env.VJ_ARTIFACT_ROOT);
const work = mkdtempSync(join(tmpdir(), "vj-json-keys-allocation-"));
try {
    const profile = join(work, "allocation.txt");
    const result = spawnSync(join(artifact, "bin/vj"),
        ["run", "tests/misc/testJsonObjectKeysSnapshot.vj"], {
            cwd: repo,
            env: {
                ...process.env,
                VJ_ARTIFACT_ROOT: artifact,
                VJ_RUN_CACHE_DIR: join(work, "cache"),
                VJ_VM_BASELINE_TIER: "0",
                VJ_VM_MID_TIER: "0",
                VJ_VM_ALLOCATION_PROFILE_FILE: profile,
            },
            encoding: "utf8",
            timeout: 120000,
        });
    assert.equal(result.status, 0, result.stdout + result.stderr);
    assert.equal(result.stderr, "");
    const rows = readFileSync(profile, "utf8").split("\n");
    let arrays = 0;
    for (const row of rows) {
        const match = row.match(/^SITE file=<vj-object> line=1 function=.*::objectKeys total_allocs=(\d+) /);
        if (match) arrays += Number(match[1]);
    }
    // The fixture makes three setup calls and 300 repeated calls. Empty and
    // invalid inputs also own their result; none needs a second array copy.
    assert.ok(arrays > 0, "objectKeys allocation site must be observed");
    assert.ok(arrays <= 303, `objectKeys allocated ${arrays} arrays for 303 calls`);
    console.log(`JSON key snapshot semantics pass; ${arrays} arrays for 303 calls`);
} finally {
    rmSync(work, { recursive: true, force: true });
}
