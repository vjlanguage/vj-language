import assert from "node:assert/strict";
import { test } from "node:test";
import {
  benchmarkRoundRejectionReasons,
  classifyRatioGate,
  groupPairsByVjExecutionPath,
  qualifyBenchmarkPairs,
  vjBenchmarkExecutionContract,
} from "./benchmark_qualification.mjs";

const validRun = (lane, executionMode) => ({
  lane,
  executionMode,
  equivalenceValidated: true,
  validatedResponseBodies: 30,
  validatedResponseHeaders: 30,
  artifactSelectionEvidence: "startup-trace",
});

test("a pair qualifies only when both lanes validate every response and path", () => {
  const [pair] = qualifyBenchmarkPairs([
    { id: 1, vj: validRun("source", "source-compiled"), node: validRun("node-equivalent", "node-process") },
  ], 30);
  assert.equal(pair.qualified, true);
  assert.deepEqual(pair.rejectionReasons, { vj: [], node: [] });
});

test("disabled response validation rejects otherwise complete-looking pairs", () => {
  const invalid = {
    ...validRun("source", "source-compiled"),
    equivalenceValidated: false,
    validatedResponseBodies: 0,
    validatedResponseHeaders: 0,
  };
  const [pair] = qualifyBenchmarkPairs([
    { id: 1, vj: invalid, node: validRun("node-equivalent", "node-process") },
  ], 30);
  assert.equal(pair.qualified, false);
  assert.deepEqual(pair.rejectionReasons.vj, [
    "response-equivalence-not-validated",
    "response-body-count-mismatch",
    "response-header-count-mismatch",
  ]);
});

test("unverified execution paths cannot enter a performance comparison", () => {
  assert.deepEqual(benchmarkRoundRejectionReasons({
    ...validRun("source", "source-compiled"),
    artifactSelectionEvidence: "unverified",
  }, 30), ["execution-path-unverified"]);
});

test("pair qualification rejects missing lanes and invalid expected counts", () => {
  const [pair] = qualifyBenchmarkPairs([{ id: 1, vj: validRun("source", "source-compiled") }], 30);
  assert.equal(pair.qualified, false);
  assert.deepEqual(pair.rejectionReasons.node, ["missing-run"]);
  assert.throws(() => benchmarkRoundRejectionReasons(validRun("source", "source-compiled"), 0), /positive integer/);
});

test("requested cold-source and Node lanes must actually execute their named paths", () => {
  assert.deepEqual(benchmarkRoundRejectionReasons({
    ...validRun("source", "linked-artifact"),
  }, 30), ["source-lane-did-not-execute-source"]);
  assert.deepEqual(benchmarkRoundRejectionReasons({
    ...validRun("node-equivalent", "source-compiled"),
  }, 30), ["node-lane-did-not-execute-node-process"]);
});

const artifactApplication = "/ordinary/application";
const artifactContract = vjBenchmarkExecutionContract(artifactApplication, Buffer.from("VJCPpayload"));
const validArtifact = () => ({
  ...validRun("source", "checked-program-artifact"),
  cacheMode: "explicit-artifact",
  artifactSelection: "explicit-checked-program",
  artifactSelectionEvidence: "cli-output",
  invocation: { arguments: ["run", "--sqlite-profile=rollback-full", artifactApplication] },
});

test("ordinary execution expectation follows input bytes, including extensionless artifacts", () => {
  assert.deepEqual(artifactContract, { mode: "checked-program-artifact", application: artifactApplication });
  assert.equal(vjBenchmarkExecutionContract("source.vjp", Buffer.from("fn main() {}" )).mode, "source-compiled");
  assert.equal(vjBenchmarkExecutionContract("empty.vj", Buffer.alloc(0)).mode, "source-compiled");
  assert.equal(vjBenchmarkExecutionContract("highBit.vj", Buffer.from([0xd6, 0xca, 0xc3, 0xd0])).mode, "source-compiled");
  assert.throws(() => vjBenchmarkExecutionContract("", Buffer.from("VJCP")), /application path/);
});

test("explicit artifacts qualify independently of the source lane name", () => {
  const [pair] = qualifyBenchmarkPairs([
    { id: 1, vj: validArtifact(), node: validRun("node-equivalent", "node-process") },
  ], 30, artifactContract);
  assert.equal(pair.qualified, true);
  assert.deepEqual(pair.rejectionReasons, { vj: [], node: [] });
  assert.deepEqual(benchmarkRoundRejectionReasons({
    ...validArtifact(), invocation: { arguments: ["run", artifactApplication] },
  }, 30, artifactContract), []);
});

test("source expectations reject artifacts and artifact expectations reject source execution", () => {
  assert.deepEqual(benchmarkRoundRejectionReasons(validArtifact(), 30), ["source-lane-did-not-execute-source"]);
  assert.ok(benchmarkRoundRejectionReasons(validRun("source", "source-compiled"), 30, artifactContract)
    .includes("artifact-input-did-not-execute-artifact"));
  assert.throws(() => benchmarkRoundRejectionReasons(validArtifact(), 30, { mode: "prepared-image" }), /Unsupported/);
  assert.throws(() => benchmarkRoundRejectionReasons(validArtifact(), 30, { mode: "checked-program-artifact" }), /application path/);
});

test("artifact qualification retains response checks and requires admission and exact input", () => {
  for (const update of [
    { cacheMode: "warm-cache" },
    { artifactSelection: "prepared-image" },
    { artifactSelectionEvidence: "requested-explicit-lane" },
    { invocation: { arguments: ["run", "/different/application"] } },
    { invocation: { arguments: ["prepared", artifactApplication] } },
    { invocation: { arguments: ["run", "--prepared", artifactApplication] } },
    { validatedResponseBodies: 29 },
    { validatedResponseHeaders: 29 },
    { equivalenceValidated: false },
  ]) {
    assert.notDeepEqual(benchmarkRoundRejectionReasons({ ...validArtifact(), ...update }, 30, artifactContract), []);
  }
  assert.deepEqual(benchmarkRoundRejectionReasons(validRun("node-equivalent", "source-compiled"), 30, artifactContract),
    ["node-lane-did-not-execute-node-process"]);
});

test("paired runs are kept separate by observed execution mode and cache state", () => {
  const grouped = groupPairsByVjExecutionPath([
    { id: 1, vj: { executionMode: "source-compiled", cacheMode: "cold-cache" } },
    { id: 2, vj: { executionMode: "run-cache-module-graph", cacheMode: "warm-cache" } },
    { id: 3, vj: { executionMode: "source-compiled", cacheMode: "cold-cache", promotionWarmupRequired: true } },
    { id: 4 },
  ]);
  assert.deepEqual([...grouped.keys()], [
    "source-compiled:cold-cache:ordinary",
    "run-cache-module-graph:warm-cache:ordinary",
    "source-compiled:cold-cache:promoted",
    "unclassified:unverified",
  ]);
  assert.equal(grouped.get("source-compiled:cold-cache:ordinary").length, 1);
  assert.equal(grouped.get("run-cache-module-graph:warm-cache:ordinary").length, 1);
  assert.equal(grouped.get("source-compiled:cold-cache:promoted").length, 1);
});

test("ratio gates require enough pairs and confidence intervals entirely beyond the threshold", () => {
  assert.equal(classifyRatioGate("latencyP95Ms", {
    n: 9,
    confidence95: { low: 1.0, high: 1.5 },
  }), "Incomplete");
  assert.equal(classifyRatioGate("latencyP95Ms", {
    n: 10,
    confidence95: { low: 1.2, high: 2.0 },
  }), "Pass");
  assert.equal(classifyRatioGate("latencyP95Ms", {
    n: 10,
    confidence95: { low: 1.9, high: 2.1 },
  }), "Unstable");
  assert.equal(classifyRatioGate("throughputRequestsPerSecond", {
    n: 10,
    confidence95: { low: 0.5, high: 0.9 },
  }), "Pass");
  assert.equal(classifyRatioGate("throughputRequestsPerSecond", {
    n: 10,
    confidence95: { low: 0.3, high: 0.49 },
  }), "Fail");
  assert.equal(classifyRatioGate("latencyP95Ms", null), "Unknown");
});
