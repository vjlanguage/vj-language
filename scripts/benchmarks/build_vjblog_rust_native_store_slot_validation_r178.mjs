#!/usr/bin/env node
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { copyFile, mkdir, readFile, stat, writeFile } from "node:fs/promises";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { sourceRoots, writeSourceManifest } from "./bench_vjblog_rust_native_store_slot_validation_r178.mjs";

const repository = resolve(dirname(fileURLToPath(import.meta.url)), "../..");
const evidenceRoot = join(repository, "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-store-slot-validation-arm64-20261128-r178");
const producerRoot = join(evidenceRoot, "producer");
const executionPath = join(repository, "engine/rust/src/execution.rs");
const benchmarkPath = join(repository, "scripts/benchmarks/bench_vjblog_rust_native_store_slot_validation_r178.mjs");
const target = "aarch64-apple-darwin";

function hash(bytes) {
  return createHash("sha256").update(bytes).digest("hex");
}

function buildInfo(binary) {
  return JSON.parse(execFileSync(binary, ["build-info"], { cwd: repository, encoding: "utf8" }));
}

async function binarySha256(path) {
  return hash(await readFile(path));
}

async function captureManifest(directory) {
  await mkdir(directory, { recursive: true });
  await writeSourceManifest(directory);
  return JSON.parse(await readFile(join(directory, "source-manifest.json"), "utf8"));
}

async function writeProducer(role, source, sourceManifest, binaryPath) {
  const sourceCopy = join(producerRoot, role, "execution.rs");
  await writeFile(sourceCopy, source);
  const binary = join(producerRoot, role, "vj");
  await copyFile(binaryPath, binary);
  await writeFile(join(producerRoot, role, "source-manifest.json"),
    `${JSON.stringify(sourceManifest, null, 2)}\n`);
  const info = buildInfo(binary);
  assert.equal(info.executionSolution, "native-baseline", `${role} execution backend`);
  const record = {
    schema: "vj.runtime-backend-producer/v1",
    role,
    target,
    executionSolution: "native-baseline",
    sourceManifestSha256: sourceManifest.manifestSha256,
    sourceSha256: hash(source),
    binarySha256: await binarySha256(binary),
    binaryBytes: (await stat(binary)).size,
    buildInfo: info,
  };
  await writeFile(join(producerRoot, role, "producer.json"), `${JSON.stringify(record, null, 2)}\n`);
  return record;
}

async function main() {
  assert.equal(process.arch, "arm64", "R178 producers are built only on native ARM64");
  assert.equal(execFileSync("uname", ["-s"], { encoding: "utf8" }).trim(), "Darwin");
  const cargo = execFileSync("which", ["cargo"], { encoding: "utf8" }).trim();
  const originalBytes = await readFile(executionPath);
  const controlBytes = await readFile(join(producerRoot, "control/execution.rs"));
  const candidateBytes = await readFile(join(producerRoot, "candidate/execution.rs"));
  const control = controlBytes.toString("utf8");
  const candidate = candidateBytes.toString("utf8");
  assert.equal(hash(originalBytes), hash(controlBytes),
    "Worktree must match the archived control before rebuilding the rejected candidate");
  for (const [role, source] of [["control", controlBytes], ["candidate", candidateBytes]]) {
    const metadata = JSON.parse(await readFile(join(producerRoot, role, "producer.json"), "utf8"));
    assert.equal(hash(source), metadata.sourceSha256, `${role} source snapshot identity`);
  }
  const binaryPath = join(repository, "engine/target", target, "release/vj");
  const buildArgs = ["--config", "engine/rust/.cargo/config.toml", "build", "--manifest-path", "engine/rust/Cargo.toml", "--target", target,
    "--release", "--no-default-features", "--features", "solution-native-baseline", "--bin", "vj"];
  const benchmarkSource = await readFile(benchmarkPath, "utf8");
  const hashPattern = /sha256: "[0-9a-f]{64}"/g;
  assert.equal([...benchmarkSource.matchAll(hashPattern)].length, 2, "Benchmark must contain exactly two producer hashes");

  await mkdir(join(producerRoot, "control"), { recursive: true });
  await mkdir(join(producerRoot, "candidate"), { recursive: true });
  await mkdir(join(evidenceRoot, "build"), { recursive: true });
  const originalHash = hash(originalBytes);
  let controlSourceManifest;
  let controlRecord;
  let candidateRecord;
  try {
    await writeFile(executionPath, control);
    execFileSync(cargo, buildArgs, { cwd: repository, stdio: "inherit" });
    const controlManifestDirectory = join(evidenceRoot, "build/control-manifest");
    const observedControlManifest = await captureManifest(controlManifestDirectory);
    controlSourceManifest = observedControlManifest;
    controlRecord = await writeProducer("control", control, observedControlManifest, binaryPath);
    await writeFile(join(evidenceRoot, "build/control-command.json"), `${JSON.stringify({ cargo, arguments: buildArgs }, null, 2)}\n`);
  } finally {
    await writeFile(executionPath, originalBytes);
  }
  assert.equal(hash(await readFile(executionPath)), originalHash, "Control build restores the worktree source");

  let candidateSourceManifest;
  try {
    await writeFile(executionPath, candidateBytes);
    execFileSync(cargo, buildArgs, { cwd: repository, stdio: "inherit" });
    const candidateManifestDirectory = join(evidenceRoot, "build/candidate-manifest");
    candidateSourceManifest = await captureManifest(candidateManifestDirectory);
    candidateRecord = await writeProducer("candidate", candidate, candidateSourceManifest, binaryPath);
  } finally {
    await writeFile(executionPath, originalBytes);
  }

  const controlFiles = new Map(controlSourceManifest.files.map(file => [file.path, file.sha256]));
  const candidateFiles = new Map(candidateSourceManifest.files.map(file => [file.path, file.sha256]));
  assert.deepEqual([...controlFiles.keys()].sort(), [...candidateFiles.keys()].sort(), "Producer source scopes match");
  assert.deepEqual([...controlFiles.keys()].filter(path => controlFiles.get(path) !== candidateFiles.get(path)),
    ["engine/rust/src/execution.rs"], "Only the owning heap-handle boundary may differ");
  assert.deepEqual(controlSourceManifest.dirtyPaths, candidateSourceManifest.dirtyPaths, "Producer dirty paths match");

  const controlMetadata = controlRecord.binarySha256;
  const candidateMetadata = candidateRecord.binarySha256;
  let runner = await readFile(benchmarkPath, "utf8");
  const hashes = [...runner.matchAll(hashPattern)];
  runner = runner.slice(0, hashes[1].index) + `sha256: "${candidateMetadata}"` +
    runner.slice(hashes[1].index + hashes[1][0].length);
  runner = runner.slice(0, hashes[0].index) + `sha256: "${controlMetadata}"` +
    runner.slice(hashes[0].index + hashes[0][0].length);
  await writeFile(benchmarkPath, runner);

  const provenance = {
    schema: "vj.runtime-backend-producer-provenance/v1",
    changedSourcePaths: ["engine/rust/src/execution.rs"],
    controlSourceManifestSha256: controlSourceManifest.manifestSha256,
    candidateSourceManifestSha256: candidateSourceManifest.manifestSha256,
    producers: { control: controlRecord, candidate: candidateRecord },
  };
  await writeFile(join(producerRoot, "provenance.json"), `${JSON.stringify(provenance, null, 2)}\n`);
  assert.equal(hash(await readFile(executionPath)), originalHash, "Worktree source is restored after producer builds");
  console.log(JSON.stringify({ target, control: controlRecord, candidate: candidateRecord,
    changedSourcePaths: provenance.changedSourcePaths }, null, 2));
}

main().catch(error => {
  console.error(error.stack ?? error);
  process.exitCode = 1;
});
