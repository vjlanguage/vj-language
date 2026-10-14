import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import test from "node:test";

const repoRoot = resolve(dirname(fileURLToPath(import.meta.url)), "../..");

// Exercise the installed CLI + shared application runtime + network plugin.
// A unit test with only one shutdown-state copy cannot catch a DSO-local
// wakeup pipe diverging from the executable's signal-handler state.
for (const signal of ["SIGTERM", "SIGINT"]) {
  test(`source VJBlog exits gracefully on ${signal} with cold and warm caches`, () => {
    assert.ok(process.env.VJ_ARTIFACT_ROOT, "VJ_ARTIFACT_ROOT must select the tested build");
    const scratch = mkdtempSync(join(tmpdir(), "vj-source-shutdown-test-"));
    const reportPath = join(scratch, "report.json");
    try {
      const run = spawnSync(process.execPath, ["scripts/benchmarks/run_vjblog_api_baseline.mjs"], {
        cwd: repoRoot,
        env: {
          ...process.env,
          BENCHMARK_VJBLOG_LANE: "source",
          BENCHMARK_ROUNDS: "2",
          BENCHMARK_REQUESTS: "12",
          BENCHMARK_CONCURRENCIES: "1",
          BENCHMARK_WORKLOAD_PATHS: "/health,/api/posts,/api/metadata",
          BENCHMARK_POPULATED_FIXTURE: "1",
          BENCHMARK_SOURCE_CACHE: "1",
          BENCHMARK_SOURCE_LAZY_BYTECODE: "1",
          BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN: "1",
          BENCHMARK_SHUTDOWN_SIGNAL: signal,
          BENCHMARK_TIER_TRACE: "0",
          BENCHMARK_OUTPUT: reportPath,
        },
        // The runner saves full evidence in report.json. Do not duplicate its
        // potentially large startup trace in the test protocol output.
        stdio: ["ignore", "ignore", "pipe"],
        encoding: "utf8",
      });
      assert.ifError(run.error);
      const report = JSON.parse(readFileSync(reportPath, "utf8"));
      assert.equal(report.results.length, 2, "both cache modes must execute");
      assert.deepEqual(report.results.map(row => row.cacheMode), ["cold-cache", "warm-cache"]);
      console.log(JSON.stringify({ signal, results: report.results.map(row => ({
        cacheMode: row.cacheMode, validated: row.validatedResponseBodies,
        shutdownMs: row.shutdownMs, forced: row.shutdownForced,
        exitCode: row.childExitCode, exitSignal: row.childSignalCode,
      })) }));
      for (const row of report.results) {
        assert.equal(row.validatedResponseBodies, 12);
        assert.deepEqual(row.statusCodes, { "200": 12 });
        assert.equal(row.shutdownForced, false, `${row.cacheMode} required forced termination`);
        assert.equal(row.childExitCode, 0);
        assert.equal(row.childSignalCode, null);
      }
      assert.equal(run.status, 0, run.stderr);
    } finally {
      rmSync(scratch, { recursive: true, force: true });
    }
  });
}
