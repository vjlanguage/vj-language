import assert from "node:assert/strict";
import test from "node:test";
import { fileURLToPath } from "node:url";
import { dirname, resolve } from "node:path";
import { configuration } from "./run_vjblog_api_promotion_lanes_vj_only_current.mjs";

const repositoryRoot = resolve(dirname(fileURLToPath(import.meta.url)), "../..");
const base = {
  VJ_BINARY: "/fixture/bin/vj",
  BENCHMARK_OUTPUT: "/fixture/evidence/report.json",
  BENCHMARK_RUN_ROOT_PARENT: "/fixture/run",
  BENCHMARK_FIXTURE_MANIFEST: "/fixture/public-read.json",
};

test("source lane defaults to the collector repository root", () => {
  assert.equal(configuration(base).sourceRoot, repositoryRoot);
});

test("source lane accepts an explicit frozen workspace root", () => {
  const frozenWorkspace = "/fixture/frozen-workspace";
  const config = configuration({ ...base, BENCHMARK_SOURCE_ROOT: frozenWorkspace });
  assert.equal(config.sourceRoot, frozenWorkspace);
  assert.equal(config.application, resolve(frozenWorkspace, "vjblog/api.vj"));
});
