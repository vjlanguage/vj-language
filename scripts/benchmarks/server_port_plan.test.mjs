import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { test } from "node:test";
import net from "node:net";
import { mkdir, mkdtemp, readdir, rm, writeFile } from "node:fs/promises";
import os from "node:os";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { planServerPorts, assertPortAvailable, acquireServerPortLease, withServerPortLease } from "./server_port_plan.mjs";

test("every planned listener is unique and outside the actual ephemeral range", () => {
  for (const [range, minimum] of [["32768 60999", "1024"], ["15000 20000", "1024"], ["1024 64000", "1024"], ["30000 40000", "20000"]]) {
    const plan = planServerPorts(160, range, minimum);
    assert.equal(new Set(plan.ports).size, 160);
    assert.ok(plan.ports.every(port => port >= Number(minimum) && port >= 1024 && port <= 65535 && (port < plan.ephemeralRange[0] || port > plan.ephemeralRange[1])));
  }
  assert.equal(planServerPorts(80, "32768 60999").ports[0], 16000);
});

test("missing kernel policy, exhaustion and invalid populations fail before spawn", () => {
  for (const range of ["", "unknown", "1 65536", "0 10", "2000 1000", "1 2 3"]) assert.throws(() => planServerPorts(80, range));
  for (const count of [0, -1, .5, 4097, NaN]) assert.throws(() => planServerPorts(count, "32768 60999"));
  assert.throws(() => planServerPorts(1, "1024 65535"), /Insufficient/);
  assert.throws(() => planServerPorts(1, "32768 60999", "missing"));
});

test("a real competing listener is rejected and the probe releases its own handle", async () => {
  const owner = net.createServer(); await new Promise(done => owner.listen({ host: "127.0.0.1", port: 0 }, done));
  const port = owner.address().port;
  try { await assert.rejects(assertPortAvailable(port), /unavailable/); }
  finally { await new Promise(done => owner.close(done)); }
  await assertPortAvailable(port);
});

test("a separate acquisition process cannot lease a port already owned by this module", async () => {
  const leaseRoot = await mkdtemp(join(tmpdir(), "vj-port-lease-test-"));
  const reservation = new Set();
  const probe = net.createServer();
  await new Promise(done => probe.listen({ host: "127.0.0.1", port: 0 }, done));
  const port = probe.address().port;
  await new Promise(done => probe.close(done));
  try {
    const owner = await acquireServerPortLease([port], { leaseRoot, reserved: reservation });
    const moduleUrl = pathToFileURL(fileURLToPath(new URL("./server_port_plan.mjs", import.meta.url))).href;
    const source = `import { acquireServerPortLease } from ${JSON.stringify(moduleUrl)};\n` +
      `try { await acquireServerPortLease([${port}], { leaseRoot: ${JSON.stringify(leaseRoot)} }); process.exitCode = 2; }\n` +
      `catch (error) { if (error.message.includes("No unreserved, unleased")) console.log("blocked"); else throw error; }`;
    const contender = spawnSync(process.execPath, ["--input-type=module", "-e", source], { encoding: "utf8" });
    assert.equal(contender.status, 0, contender.stderr);
    assert.equal(contender.stdout.trim(), "blocked");
    await owner.release();
    const afterRelease = await acquireServerPortLease([port], { leaseRoot, reserved: new Set() });
    await afterRelease.release();
  } finally { await rm(leaseRoot, { recursive: true, force: true }); }
});

test("a lease from an exited local owner is reclaimed without replacing a live lease", async () => {
  const leaseRoot = await mkdtemp(join(tmpdir(), "vj-port-stale-lease-test-"));
  const probe = net.createServer();
  await new Promise(done => probe.listen({ host: "127.0.0.1", port: 0 }, done));
  const port = probe.address().port;
  await new Promise(done => probe.close(done));
  const exited = spawnSync(process.execPath, ["-e", "process.exit(0)"], { encoding: "utf8" });
  assert.equal(exited.status, 0);
  const stalePath = join(leaseRoot, `tcp-${port}.lease`);
  await mkdir(stalePath);
  await writeFile(join(stalePath, "owner.json"), `${JSON.stringify({ pid: exited.pid, host: os.hostname(), token: "previous-owner", port })}\n`);
  try {
    const lease = await acquireServerPortLease([port], { leaseRoot });
    assert.equal(lease.port, port);
    await lease.release();
    assert.ok((await readdir(leaseRoot)).includes(`tcp-${port}.lease.stale-previous-owner`));
  } finally { await rm(leaseRoot, { recursive: true, force: true }); }
});

test("a lease is released when its operation throws during setup", async () => {
  const leaseRoot = await mkdtemp(join(tmpdir(), "vj-port-lease-setup-failure-test-"));
  const probe = net.createServer();
  await new Promise(done => probe.listen({ host: "127.0.0.1", port: 0 }, done));
  const port = probe.address().port;
  await new Promise(done => probe.close(done));
  try {
    await assert.rejects(withServerPortLease([port], { leaseRoot }, async () => {
      throw new Error("simulated setup failure");
    }), /simulated setup failure/);
    const reacquired = await acquireServerPortLease([port], { leaseRoot });
    assert.equal(reacquired.port, port);
    await reacquired.release();
  } finally { await rm(leaseRoot, { recursive: true, force: true }); }
});
