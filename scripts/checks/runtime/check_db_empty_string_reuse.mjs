import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

assert.ok(process.env.VJ_ARTIFACT_ROOT, "VJ_ARTIFACT_ROOT is required");
const artifact = resolve(process.env.VJ_ARTIFACT_ROOT);
const repo = fileURLToPath(new URL("../../../", import.meta.url));
const work = mkdtempSync(join(tmpdir(), "vj-db-empty-string-"));
const fixture = "tests/misc/testDbEmptyStringReuse.vj";
const binary = join(artifact, "bin/vj");

function run(command, args, env = {}) {
    const result = spawnSync(command, args, {
        cwd: repo,
        env: { ...process.env, ...env },
        encoding: "utf8",
        timeout: 120000,
    });
    assert.equal(result.error, undefined, result.stdout + result.stderr);
    assert.equal(result.status, 0, result.stdout + result.stderr);
    assert.equal(result.signal, null);
    assert.equal(result.stderr, "", result.stdout + result.stderr);
    return result;
}

try {
    const profile = join(work, "interpreter.alloc.txt");
    run(binary, ["run", fixture], {
        VJ_VM_BASELINE_TIER: "0",
        VJ_VM_MID_TIER: "0",
        VJ_RUN_CACHE_DIR: join(work, "interpreter-cache"),
        VJ_VM_ALLOCATION_PROFILE_FILE: profile,
    });

    const lines = readFileSync(profile, "utf8").trim().split("\n");
    const summary = JSON.parse(lines[0]);
    const getStr = lines
        .map(line => line.match(/^SITE file=.* function=stdlib\/std\/db\.vj::getStr total_allocs=(\d+) /))
        .filter(Boolean)
        .reduce((total, match) => total + Number(match[1]), 0);
    assert.ok(summary.total_allocs > 0, "allocation profile must contain real VM allocations");
    assert.ok(getStr >= 1 && getStr <= 2,
        `repeated empty db.getStr calls must reuse the immutable value, observed ${getStr}`);
    console.log(`Interpreter empty database string reuse: ${getStr}/1500 getStr allocations`);

    for (const mid of ["0", "1"]) {
        run(binary, ["run", fixture], {
            VJ_VM_BASELINE_TIER: "1",
            VJ_VM_MID_TIER: mid,
            VJ_RUN_CACHE_DIR: join(work, `compiled-cache-${mid}`),
        });
        console.log(`Source baseline=1 mid=${mid}: PASS`);
    }

    const native = join(work, "db-empty-string-reuse");
    run(binary, ["build", "--no-cache", fixture, "--emit", "exe", "--opt", "2", "-o", native]);
    run(native, []);
    console.log("Fresh native empty database string parity: PASS");
} finally {
    rmSync(work, { recursive: true, force: true });
}
