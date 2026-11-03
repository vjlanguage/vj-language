import assert from "node:assert/strict";
import { test } from "node:test";
import net from "node:net";
import { planServerPorts, assertPortAvailable } from "./server_port_plan.mjs";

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
