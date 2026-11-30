import { execFileSync } from "node:child_process";
import os from "node:os";
import { parsePsCpuTime } from "./process_metrics.mjs";

export function hostSnapshot() {
  const cpuTimesMs = { user: 0, nice: 0, sys: 0, idle: 0, irq: 0 };
  const cpus = os.cpus();
  for (const cpu of cpus) {
    for (const key of Object.keys(cpuTimesMs)) cpuTimesMs[key] += cpu.times[key];
  }
  return {
    capturedAtUtc: new Date().toISOString(),
    logicalCpuCount: cpus.length,
    loadAverage: os.loadavg(),
    freeMemoryBytes: os.freemem(),
    totalMemoryBytes: os.totalmem(),
    cpuTimesMs,
  };
}

export function hostDelta(before, after) {
  if (before.logicalCpuCount !== after.logicalCpuCount || before.logicalCpuCount < 1) {
    throw new Error("host logical CPU count changed during measurement");
  }
  const cpuDeltaMs = Object.fromEntries(Object.keys(before.cpuTimesMs).map(key => {
    const delta = after.cpuTimesMs[key] - before.cpuTimesMs[key];
    if (!Number.isFinite(delta) || delta < 0) throw new Error(`invalid host CPU delta: ${key}`);
    return [key, delta];
  }));
  const elapsedMs = Date.parse(after.capturedAtUtc) - Date.parse(before.capturedAtUtc);
  const totalCpuMs = Object.values(cpuDeltaMs).reduce((sum, value) => sum + value, 0);
  if (!Number.isFinite(elapsedMs) || elapsedMs <= 0 || totalCpuMs <= 0) {
    throw new Error("invalid host CPU measurement interval");
  }
  return {
    intervalStartUtc: before.capturedAtUtc,
    intervalEndUtc: after.capturedAtUtc,
    elapsedMs,
    logicalCpuCount: before.logicalCpuCount,
    loadAverageStart: before.loadAverage,
    loadAverageEnd: after.loadAverage,
    freeMemoryStartBytes: before.freeMemoryBytes,
    freeMemoryEndBytes: after.freeMemoryBytes,
    cpuDeltaMs,
    aggregateBusyPercent: (totalCpuMs - cpuDeltaMs.idle) / totalCpuMs * 100,
  };
}

export function externalBusyCpuCapacityShare(hostCpuDeltaMs, applicationCpuMs, collectorCpuMs) {
  if (!hostCpuDeltaMs || !Number.isFinite(applicationCpuMs) ||
      !Number.isFinite(collectorCpuMs) || applicationCpuMs < 0 || collectorCpuMs < 0) {
    return { complete: false, reason: "application or collector CPU delta is unavailable" };
  }
  const intervalMs = hostCpuDeltaMs.elapsedMs;
  const logicalCpuCount = hostCpuDeltaMs.logicalCpuCount;
  if (!Number.isFinite(intervalMs) || intervalMs <= 0 ||
      !Number.isSafeInteger(logicalCpuCount) || logicalCpuCount <= 0) {
    throw new Error("invalid host-quality interval or CPU count");
  }
  const cpu = hostCpuDeltaMs.cpuDeltaMs;
  if (!cpu || !["user", "nice", "sys", "irq", "idle"].every(key =>
    Number.isFinite(cpu[key]) && cpu[key] >= 0)) {
    return { complete: false, reason: "host CPU counters are missing or invalid" };
  }
  const busyCpuMs = cpu.user + cpu.nice + cpu.sys + cpu.irq;
  const externalBusyCpuMs = busyCpuMs - applicationCpuMs - collectorCpuMs;
  if (externalBusyCpuMs < 0) {
    return {
      complete: false,
      reason: "application and collector CPU deltas exceed host busy CPU",
      busyCpuMs,
      applicationCpuMs,
      collectorCpuMs,
      residualBusyCpuMs: externalBusyCpuMs,
    };
  }
  return {
    complete: true,
    busyCpuMs,
    applicationCpuMs,
    collectorCpuMs,
    externalBusyCpuMs,
    externalBusyCpuCapacityShare: externalBusyCpuMs / (logicalCpuCount * intervalMs),
  };
}

export function parseHostProcessSnapshot(text, capturedAtUtc = new Date().toISOString(), requiredPids = []) {
  const processes = [];
  for (const line of String(text).split("\n")) {
    const match = line.trim().match(/^(\d+)\s+(\d+)\s+([\d.]+)\s+(\d+)\s+(\S+)\s+(\S+)\s+(.+)$/);
    if (!match) continue;
    const [, rawPid, rawPpid, rawCpuPercent, rawRssKb, elapsed, rawCpuTime, command] = match;
    const pid = Number(rawPid);
    const ppid = Number(rawPpid);
    const lifetimeCpuPercent = Number(rawCpuPercent);
    const rssBytes = Number(rawRssKb) * 1024;
    let cpuTimeSeconds;
    try {
      cpuTimeSeconds = parsePsCpuTime(rawCpuTime) / 1000;
    } catch {
      continue;
    }
    if (!Number.isSafeInteger(pid) || !Number.isSafeInteger(ppid) ||
        !Number.isFinite(lifetimeCpuPercent) || !Number.isSafeInteger(rssBytes) ||
        pid <= 0 || ppid < 0 || lifetimeCpuPercent < 0 || rssBytes < 0 ||
        !Number.isFinite(cpuTimeSeconds)) continue;
    processes.push({ pid, ppid, lifetimeCpuPercent, rssBytes, elapsed, cpuTimeSeconds,
      command: command.trim().slice(0, 96) });
  }
  processes.sort((left, right) =>
    right.lifetimeCpuPercent - left.lifetimeCpuPercent || left.pid - right.pid);
  return {
    capturedAtUtc,
    processCount: processes.length,
    requiredPids: requiredPids.filter(pid => processes.some(process => process.pid === pid)),
    processes,
  };
}

export function compareHostProcessSnapshots(before, after) {
  const previous = new Map(before.processes.map(process => [process.pid, process]));
  const expectedRequiredPids = new Set([...(before.requiredPids ?? []), ...(after.requiredPids ?? [])]);
  const cpuDeltas = [];
  for (const process of after.processes) {
    const prior = previous.get(process.pid);
    if (!prior || prior.command !== process.command || process.cpuTimeSeconds < prior.cpuTimeSeconds) continue;
    cpuDeltas.push({
      pid: process.pid,
      ppid: process.ppid,
      command: process.command,
      cpuTimeDeltaSeconds: process.cpuTimeSeconds - prior.cpuTimeSeconds,
      rssBeforeBytes: prior.rssBytes,
      rssAfterBytes: process.rssBytes,
      lifetimeCpuPercentBefore: prior.lifetimeCpuPercent,
      lifetimeCpuPercentAfter: process.lifetimeCpuPercent,
    });
  }
  cpuDeltas.sort((left, right) =>
    right.cpuTimeDeltaSeconds - left.cpuTimeDeltaSeconds || left.pid - right.pid);
  return {
    intervalStartUtc: before.capturedAtUtc,
    intervalEndUtc: after.capturedAtUtc,
    matchedProcessCount: cpuDeltas.length,
    requiredPids: [...expectedRequiredPids].filter(pid => cpuDeltas.some(process => process.pid === pid)),
    missingRequiredPids: [...expectedRequiredPids].filter(pid => !cpuDeltas.some(process => process.pid === pid)),
    cpuTimeDeltas: cpuDeltas,
  };
}

export function hostProcessSnapshot(requiredPids) {
  const output = execFileSync("ps", ["-A", "-o", "pid=", "-o", "ppid=", "-o", "%cpu=", "-o", "rss=",
    "-o", "etime=", "-o", "time=", "-o", "comm="], {
    encoding: "utf8", timeout: 5000, maxBuffer: 4 * 1024 * 1024,
  });
  return parseHostProcessSnapshot(output, new Date().toISOString(), requiredPids);
}
