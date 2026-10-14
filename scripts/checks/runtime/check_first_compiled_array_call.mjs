import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

assert.ok(process.env.VJ_ARTIFACT_ROOT, "VJ_ARTIFACT_ROOT is required");
const artifact = resolve(process.env.VJ_ARTIFACT_ROOT);
const repo = fileURLToPath(new URL("../../../", import.meta.url));
const work = mkdtempSync(join(tmpdir(), "vj-first-compiled-array-"));
try {
    for (const fixture of ["testFirstCompiledArrayCall", "testJsonObjectKeysSnapshot",
        "testCompiledArgumentTransfer", "testJsonBinaryKeySnapshot"]) {
        for (const mid of ["0", "1"]) {
            const result = spawnSync(join(artifact, "bin/vj"),
                ["run", `tests/misc/${fixture}.vj`], {
                    cwd: repo,
                    env: {
                        ...process.env,
                        VJ_ARTIFACT_ROOT: artifact,
                        VJ_RUN_CACHE_DIR: join(work, fixture + mid),
                        VJ_VM_BASELINE_TIER: "1",
                        VJ_VM_MID_TIER: mid,
                    },
                    encoding: "utf8",
                    timeout: 120000,
                });
            assert.equal(result.status, 0, result.stdout + result.stderr);
            assert.equal(result.stderr, "");
            console.log(`${fixture}: baseline enabled, mid-tier ${mid}: PASS`);
        }
    }
} finally {
    rmSync(work, { recursive: true, force: true });
}
