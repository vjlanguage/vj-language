import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { mkdir, readFile, rename, rm, writeFile } from "node:fs/promises";
import { randomUUID } from "node:crypto";
import net from "node:net";
import os from "node:os";
import { join } from "node:path";

// Dedicated acquisition VMs still share the kernel's outbound port allocator.
// A bind probe alone cannot prevent it consuming a later server's address.
export function planServerPorts(count, rangeText, unprivilegedText = "1024") {
  assert.ok(Number.isSafeInteger(count) && count > 0 && count <= 4096, "Invalid finite server-port population");
  const range = String(rangeText).trim().match(/^(\d+)\s+(\d+)$/);
  assert.ok(range, "Invalid Linux ephemeral port range");
  const low = Number(range[1]), high = Number(range[2]);
  assert.ok(Number.isSafeInteger(low) && Number.isSafeInteger(high) && low >= 1 && low <= high && high <= 65535, "Invalid Linux ephemeral port range");
  assert.match(String(unprivilegedText).trim(), /^\d+$/, "Invalid Linux unprivileged port boundary");
  const minimum = Math.max(1024, Number(String(unprivilegedText).trim()));
  assert.ok(Number.isSafeInteger(minimum) && minimum <= 65535, "Invalid Linux unprivileged port boundary");
  const preferred = Math.max(16000, minimum), ports = [];
  for (const [start, end] of [[preferred, 65535], [minimum, preferred - 1]]) {
    for (let port = start; port <= end && ports.length < count; port++) {
      if (port < low || port > high) ports.push(port);
    }
  }
  assert.equal(ports.length, count, "Insufficient server ports outside the Linux ephemeral range");
  return { schema: "vj.acquisition-server-ports/v1", policy: "unique unprivileged ports outside declared ephemeral range",
    ephemeralRange: [low, high], unprivilegedMinimum: minimum, ports };
}

export function linuxServerPortPlan(count) {
  assert.equal(process.platform, "linux", "Native Linux port policy required");
  return planServerPorts(count, readFileSync("/proc/sys/net/ipv4/ip_local_port_range", "utf8"),
    readFileSync("/proc/sys/net/ipv4/ip_unprivileged_port_start", "utf8"));
}

// macOS does not expose Linux's /proc sysctls. Keep the same invariant—ports
// are allocated outside the kernel's ephemeral range—using Apple's documented
// default ephemeral interval and still probe every port immediately before use.
export function nativeServerPortPlan(count) {
  if (process.platform === "linux") return linuxServerPortPlan(count);
  assert.equal(process.platform, "darwin", "Unsupported native benchmark platform");
  return planServerPorts(count, "49152 65535", "1024");
}

export function assertPortAvailable(port) {
  return new Promise((resolveAvailable, rejectUnavailable) => {
    const probe = net.createServer();
    probe.once("error", error => rejectUnavailable(new Error(`Server port ${port} is unavailable before process start: ${error.code}`)));
    probe.listen({ host: "127.0.0.1", port }, () => probe.close(error => error ? rejectUnavailable(error) : resolveAvailable()));
  });
}

export async function acquireServerPortLease(candidates, { leaseRoot = join(os.tmpdir(), `vj-server-port-leases-${process.getuid?.() ?? "user"}`), reserved = new Set() } = {}) {
  assert.ok(Array.isArray(candidates) && candidates.length > 0, "Server-port lease requires planned candidates");
  assert.ok(reserved instanceof Set, "Server-port lease requires this acquisition's reserved-port set");
  await mkdir(leaseRoot, { recursive: true, mode: 0o700 });
  for (const port of candidates) {
    assert.ok(Number.isSafeInteger(port) && port >= 1024 && port <= 65535, "Invalid server-port lease candidate");
    if (reserved.has(port)) continue;
    const lockPath = join(leaseRoot, `tcp-${port}.lease`);
    try { await mkdir(lockPath, { mode: 0o700 }); }
    catch (error) {
      if (error.code === "EEXIST") {
        let owner;
        try { owner = JSON.parse(await readFile(join(lockPath, "owner.json"), "utf8")); }
        catch { continue; }
        if (owner.host !== os.hostname() || !Number.isSafeInteger(owner.pid) || owner.pid <= 0 ||
            typeof owner.token !== "string" || owner.token.length === 0 || processIsAlive(owner.pid)) continue;
        // The non-empty token tombstone makes concurrent stale-lock reapers
        // fail closed instead of renaming a replacement owner's fresh lease.
        try { await rename(lockPath, `${lockPath}.stale-${owner.token}`); }
        catch (reclaimError) {
          if (["ENOENT", "EEXIST", "ENOTEMPTY"].includes(reclaimError.code)) continue;
          throw reclaimError;
        }
        try { await mkdir(lockPath, { mode: 0o700 }); }
        catch (recreateError) {
          if (recreateError.code === "EEXIST") continue;
          throw recreateError;
        }
      }
      else throw error;
    }
    const token = randomUUID();
    try {
      await writeFile(join(lockPath, "owner.json"), `${JSON.stringify({ pid: process.pid, host: os.hostname(), token, port })}\n`,
        { flag: "wx", mode: 0o600 });
      try { await assertPortAvailable(port); }
      catch (error) {
        await rm(lockPath, { recursive: true, force: true });
        if (/unavailable before process start/.test(error.message)) continue;
        throw error;
      }
      reserved.add(port);
      let released = false;
      return {
        port,
        async release() {
          if (released) return;
          const ownerPath = join(lockPath, "owner.json");
          const owner = JSON.parse(await readFile(ownerPath, "utf8"));
          assert.equal(owner.token, token, "Server-port lease ownership changed before release");
          await rm(lockPath, { recursive: true });
          released = true;
        },
      };
    } catch (error) {
      await rm(lockPath, { recursive: true, force: true });
      throw error;
    }
  }
  throw new Error("No unreserved, unleased, available server port remains in the acquisition plan");
}

export async function withServerPortLease(candidates, options, operation) {
  assert.equal(typeof operation, "function", "Server-port lease requires an operation");
  const lease = await acquireServerPortLease(candidates, options);
  try { return await operation(lease); }
  finally { await lease.release(); }
}

function processIsAlive(pid) {
  try { process.kill(pid, 0); return true; }
  catch (error) { return error.code !== "ESRCH"; }
}
