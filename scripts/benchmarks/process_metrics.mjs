import { execFileSync } from "node:child_process";
import { readFileSync } from "node:fs";

let linuxClockTicks = null;

function linuxProcessCpuTimeMs(pid) {
  if (process.platform !== "linux") return null;
  try {
    // The comm field may contain spaces and parentheses. Split only after its
    // closing delimiter so utime/stime retain their procfs field positions.
    const stat = readFileSync(`/proc/${pid}/stat`, "utf8");
    const closingParen = stat.lastIndexOf(")");
    if (closingParen < 0) return null;
    const fields = stat.slice(closingParen + 2).trim().split(/\s+/);
    // fields[11] and fields[12] are procfs fields 14 and 15: utime/stime.
    const userTicks = Number(fields[11]);
    const systemTicks = Number(fields[12]);
    if (!Number.isSafeInteger(userTicks) || !Number.isSafeInteger(systemTicks) ||
        userTicks < 0 || systemTicks < 0) return null;
    if (linuxClockTicks === null) {
      const value = Number(execFileSync("getconf", ["CLK_TCK"], { encoding: "utf8" }).trim());
      linuxClockTicks = Number.isFinite(value) && value > 0 ? value : 0;
    }
    if (!linuxClockTicks) return null;
    return (userTicks + systemTicks) * 1000 / linuxClockTicks;
  } catch {
    return null;
  }
}

export function parseProcessResourceSnapshot(text, expectedPid) {
  const raw = JSON.parse(text);
  if (raw.schema !== "darwin-task-info/v1" || raw.pid !== expectedPid ||
      !Number.isSafeInteger(expectedPid) || expectedPid <= 0) {
    throw new Error("process resource snapshot schema or PID mismatch");
  }
  for (const key of ["timebaseNumer", "timebaseDenom"]) {
    if (!Number.isInteger(raw[key]) || raw[key] <= 0 || raw[key] > 0xffff_ffff) {
      throw new Error(`invalid Mach timebase ${key}`);
    }
  }
  const integer = key => {
    if (typeof raw[key] !== "string" || !/^(0|[1-9][0-9]*)$/.test(raw[key])) {
      throw new Error(`invalid resource integer ${key}`);
    }
    const value = BigInt(raw[key]);
    if (value > (1n << 64n) - 1n) throw new Error(`resource integer overflow ${key}`);
    return value;
  };
  const toNumber = (value, key) => {
    if (value > BigInt(Number.MAX_SAFE_INTEGER)) throw new Error(`unsafe resource value ${key}`);
    return Number(value);
  };
  const milliseconds = ticks => {
    const ns = ticks * BigInt(raw.timebaseNumer) / BigInt(raw.timebaseDenom);
    return toNumber(ns, "nanoseconds") / 1_000_000;
  };
  const start = integer("processStartTicks");
  const begin = integer("snapshotBeginTicks");
  const end = integer("snapshotEndTicks");
  const user = integer("userTicks");
  const system = integer("systemTicks");
  const resident = integer("residentSetBytes");
  const peak = integer("peakResidentSetBytes");
  if (start === 0n || end <= begin || resident === 0n || peak < resident) {
    throw new Error("inconsistent process resource snapshot");
  }
  const queryDurationMs = milliseconds(end - begin);
  if (queryDurationMs <= 0) throw new Error("process resource query duration rounds to zero");
  return {
    raw,
    cpuUserMs: milliseconds(user),
    cpuSystemMs: milliseconds(system),
    cpuTotalMs: milliseconds(user + system),
    residentSetBytes: toNumber(resident, "resident bytes"),
    peakResidentSetBytes: toNumber(peak, "peak resident bytes"),
    queryDurationMs,
  };
}

export function validateProcessResourceSequence(snapshots) {
  if (!Array.isArray(snapshots) || snapshots.length === 0) {
    throw new Error("empty process resource sequence");
  }
  for (let index = 1; index < snapshots.length; index++) {
    const prior = snapshots[index - 1];
    const current = snapshots[index];
    if (current.raw.pid !== prior.raw.pid ||
        current.raw.processStartTicks !== prior.raw.processStartTicks ||
        current.raw.timebaseNumer !== prior.raw.timebaseNumer ||
        current.raw.timebaseDenom !== prior.raw.timebaseDenom ||
        BigInt(current.raw.snapshotBeginTicks) < BigInt(prior.raw.snapshotEndTicks) ||
        BigInt(current.raw.userTicks) < BigInt(prior.raw.userTicks) ||
        BigInt(current.raw.systemTicks) < BigInt(prior.raw.systemTicks) ||
        current.peakResidentSetBytes < prior.peakResidentSetBytes) {
      throw new Error("process resource identity, time or accounting regressed");
    }
  }
}

export function readProcessResourceSnapshot(pid, observer) {
  return parseProcessResourceSnapshot(execFileSync(observer, [String(pid)], {
    encoding: "utf8", timeout: 5000, maxBuffer: 16_384,
  }), pid);
}

// Admit measurement infrastructure before launching any measured application.
// The first executable launch can be much slower than its accounting query.
export function prepareProcessResourceObserver(observer) {
  const started = process.hrtime.bigint();
  const snapshot = readProcessResourceSnapshot(process.pid, observer);
  return {
    command: [observer, String(process.pid)],
    snapshot,
    durationMs: Number(process.hrtime.bigint() - started) / 1_000_000,
    scope: "Measurement helper admission before application launch",
  };
}

export function parsePsCpuTime(value) {
  const text = String(value).trim();
  if (!text) throw new Error("empty ps CPU time");

  const parts = text.split(":");
  if (parts.length < 2 || parts.length > 3 || parts.some(part => part === "")) {
    throw new Error(`invalid ps CPU time: ${text}`);
  }
  const seconds = Number(parts.at(-1));
  const minutes = Number(parts.at(-2));
  const hours = parts.length === 3 ? Number(parts[0]) : 0;
  if (![hours, minutes, seconds].every(Number.isFinite) ||
      hours < 0 || minutes < 0 || minutes >= 60 || seconds < 0 || seconds >= 60) {
    throw new Error(`invalid ps CPU time: ${text}`);
  }
  return ((hours * 60 + minutes) * 60 + seconds) * 1000;
}

export function readProcessCpuTimeMs(pid) {
  const linuxTime = linuxProcessCpuTimeMs(pid);
  if (linuxTime !== null) return linuxTime;
  try {
    return parsePsCpuTime(execFileSync(
      "ps",
      ["-o", "time=", "-p", String(pid)],
      { encoding: "utf8" },
    ));
  } catch {
    return null;
  }
}

export function summarizeProcessCpu(startMs, endMs, wallMs) {
  if (![startMs, endMs, wallMs].every(Number.isFinite) || endMs < startMs || wallMs <= 0) {
    return { processTimeMs: null, utilizationPercent: null };
  }
  const processTimeMs = endMs - startMs;
  return {
    processTimeMs,
    utilizationPercent: processTimeMs / wallMs * 100,
  };
}
