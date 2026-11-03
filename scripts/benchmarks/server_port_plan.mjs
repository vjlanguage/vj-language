import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import net from "node:net";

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
