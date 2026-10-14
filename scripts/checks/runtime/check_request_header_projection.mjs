import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { resolve, join } from "node:path";
import { fileURLToPath } from "node:url";

assert.ok(process.env.VJ_ARTIFACT_ROOT, "VJ_ARTIFACT_ROOT is required");
const artifact = resolve(process.env.VJ_ARTIFACT_ROOT);
const repo = fileURLToPath(new URL("../../../", import.meta.url));
const work = mkdtempSync(join(tmpdir(), "vj-request-projection-"));
try {
    const profile = join(work, "allocation.txt");
    const result = spawnSync(join(artifact, "bin/vj"),
        ["run", "tests/express/testRequestMixedCaseDerivedFields.vj"], {
            cwd: repo, encoding: "utf8", timeout: 120000,
            env: { ...process.env, VJ_ARTIFACT_ROOT: artifact,
                VJ_RUN_CACHE_DIR: join(work, "cache"),
                VJ_VM_BASELINE_TIER: "0", VJ_VM_MID_TIER: "0",
                VJ_VM_ALLOCATION_PROFILE_FILE: profile },
        });
    assert.equal(result.status, 0, result.stdout + result.stderr);
    assert.equal(result.stderr, "");
    const rows = readFileSync(profile, "utf8").split("\n");
    const summary = JSON.parse(rows[0]);
    assert.ok(summary.total_allocs > 0, "real allocation profile required");
    assert.ok(summary.sites < 1024, "allocation attribution must not hit the site cap");
    let projections = 0;
    let keys = 0;
    let total = 0;
    for (const row of rows) {
        const match = row.match(/^SITE file=.*? line=\d+ function=(.*?) total_allocs=(\d+) /);
        if (!match) continue;
        total += Number(match[2]);
        if (match[1].endsWith("::objectStringFields")) projections += Number(match[2]);
        if (match[1].endsWith("::objectKeys")) keys += Number(match[2]);
    }
    assert.equal(total, summary.total_allocs, "all allocations must have site attribution");
    assert.ok(keys > 0, "key snapshots must still be observed");
    assert.equal(projections, 0, `header operations constructed ${projections} projection allocations`);
    console.log("Request header semantics pass; no StringField projection allocations");
} finally {
    rmSync(work, { recursive: true, force: true });
}
