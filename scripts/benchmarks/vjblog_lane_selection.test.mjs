import assert from "node:assert/strict";
import { test } from "node:test";
import { configuration } from "./run_vjblog_api_baseline.mjs";

const base = {
  VJ_BINARY: "/fixture/vj",
  BENCHMARK_OUTPUT: "/fixture/module/result.json",
  BENCHMARK_RUN_ROOT_PARENT: "/fixture/module/products",
  BENCHMARK_FIXTURE_MANIFEST: "/fixture/input.json"
};

test("one acquisition can select exactly one lane while default keeps the full lane set", () => {
  assert.deepEqual(configuration(base).lanes, ["node-equivalent", "source", "program", "aot"]);
  assert.deepEqual(configuration({ ...base, BENCHMARK_LANE: "source" }).lanes, ["source"]);
  assert.throws(() => configuration({ ...base, BENCHMARK_LANE: "all" }), /Unknown benchmark lane/);
});

