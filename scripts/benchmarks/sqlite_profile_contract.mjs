import { DatabaseSync } from "node:sqlite";
import storagePolicy from "../../benchmarks/http/sqliteStoragePolicy.cjs";

const { getStoragePolicy, formatStorageDiagnostic } = storagePolicy;
const lanes = new Set(["default", "source", "program", "aot", "node-equivalent"]);

export function sqliteProfileRequest(value) {
  if (value === undefined) return null;
  return getStoragePolicy(value).name;
}

export function sqliteProfileArguments(profile, lane, app) {
  if (profile !== null) getStoragePolicy(profile);
  if (profile !== null && !lanes.has(lane)) {
    throw new Error("Explicit SQLite comparison requires an ordinary source, checked-program, AOT, or Node application lane");
  }
  return ["run", ...(profile === null ? [] : [`--sqlite-profile=${profile}`]), app];
}

export function prepareSqliteFixture(profile, databasePath) {
  if (profile === null) return null;
  sqliteProfileRequest(profile);
  if (databasePath === ":memory:") throw new Error("Profile comparisons require a persisted fixture");
  const policy = getStoragePolicy(profile);
  const journal = policy.fixtureJournal;
  const db = new DatabaseSync(databasePath, { timeout: 100 });
  let result, failure;
  try {
    const observed = Object.values(db.prepare(`PRAGMA journal_mode=${journal}`).get());
    if (observed.length !== 1 || observed[0] !== journal) throw new Error("Fixture journal profile was not applied");
    result = { profile, preparationJournal: journal, boundary: "fixture-preparation-before-child-spawn",
      applicationJournal: policy.journal, applicationConfigurationBoundary: "measured-startup",
      journalModeScope: policy.journalModeScope };
  } catch (error) { failure = error; }
  try { db.close(); }
  catch (error) { throw failure ? new AggregateError([failure, error], "Fixture setup and close failed") : error; }
  if (failure) throw failure;
  return result;
}

export function qualifySqliteProfile(profile, stderr, expectedConnections = null, { requireDiagnostics = true } = {}) {
  if (profile === null) return null;
  sqliteProfileRequest(profile);
  if (expectedConnections !== null && (!Number.isSafeInteger(expectedConnections) || expectedConnections <= 0)) {
    throw new RangeError("Expected SQLite connection count must be a positive safe integer or null");
  }
  const policy = getStoragePolicy(profile);
  const lines = stderr.split(/\r?\n/).filter(line => line.startsWith("SQLite storage:"));
  if (lines.length === 0 && !requireDiagnostics) {
    return { requested: profile, diagnosticsAvailable: false, verifiedConnectionCount: 0,
      expectedConnectionCount: expectedConnections, journal: policy.journal, synchronous: 2,
      autocheckpoint: policy.autocheckpoint, diagnostics: [] };
  }
  const expected = formatStorageDiagnostic({ profile, journal: policy.journal, synchronous: 2,
    autocheckpoint: policy.autocheckpoint, ephemeral: false });
  if (lines.length === 0 || lines.some(line => line !== expected) ||
      (expectedConnections !== null && lines.length !== expectedConnections)) {
    throw new Error("SQLite effective storage diagnostics do not match the requested comparison contract");
  }
  return { requested: profile, diagnosticsAvailable: true, verifiedConnectionCount: lines.length, expectedConnectionCount: expectedConnections,
    journal: policy.journal, synchronous: 2,
    autocheckpoint: policy.autocheckpoint, diagnostics: lines };
}

const databaseAsyncTimings = [
  ["queue", "queue_ms"],
  ["acquire", "acquire_ms"],
  ["worker", "worker_ms"],
  ["ownerAfter", "owner_after_ms"],
  ["publishToSignal", "publish_to_signal_ms"],
  ["signalCall", "signal_call_ms"],
  ["signalToCallback", "signal_to_callback_ms"],
];
const requiredDatabaseTimings = ["queue_ms", "acquire_ms", "worker_ms", "owner_after_ms"];

function isDatabaseTiming(value) {
  return value !== undefined && /^-?\d+(?:\.\d+)?$/.test(value);
}

function summarizeDiagnosticSamples(values) {
  if (values.length === 0) return null;
  const sorted = [...values].sort((a, b) => a - b);
  const percentile = p => sorted[Math.min(sorted.length - 1, Math.floor(sorted.length * p))];
  return {
    count: sorted.length,
    meanMs: sorted.reduce((sum, value) => sum + value, 0) / sorted.length,
    p50Ms: percentile(.50),
    p95Ms: percentile(.95),
    p99Ms: percentile(.99),
    maxMs: sorted.at(-1),
  };
}

export function parseDatabaseAsyncProfile(text) {
  const queue = [], acquire = [], worker = [], ownerAfter = [];
  const generic = new Map();
  for (const line of String(text ?? "").split("\n")) {
    const pair = line.match(/\[VJ_HTTP_PROFILE\] native_db_i64_pair queue_ms=([0-9.]+) acquire_ms=([0-9.]+) worker_ms=([0-9.]+)/);
    if (pair && queue.length < 4096) {
      queue.push(Number(pair[1])); acquire.push(Number(pair[2])); worker.push(Number(pair[3]));
      continue;
    }
    const async = line.match(/^\[VJ_HTTP_PROFILE\] (?:native_db_async|component_db_async) (.+)$/);
    if (async) {
      const fields = new Map(Array.from(async[1].matchAll(/(?:^| )([a-z_]+)=([^ ]+)/g),
        ([, key, value]) => [key, value]));
      const owner = fields.get("owner");
      if (!owner || !/^[a-z_]+$/.test(owner) || (!generic.has(owner) && generic.size >= 8)) continue;
      const values = generic.get(owner) ?? new Map();
      if (!requiredDatabaseTimings.every(field => isDatabaseTiming(fields.get(field)))) continue;
      if ((values.get("queue")?.length ?? 0) >= 4096) continue;
      for (const [metric, field] of databaseAsyncTimings) {
        const sample = fields.get(field);
        if (!isDatabaseTiming(sample)) continue;
        const samples = values.get(metric) ?? [];
        samples.push(Number(sample));
        values.set(metric, samples);
      }
      generic.set(owner, values);
      continue;
    }
    const after = line.match(/\[VJ_HTTP_PROFILE\] native_db_i64_pair owner_after_ms=([0-9.]+)/);
    if (after && ownerAfter.length < 4096) ownerAfter.push(Number(after[1]));
  }
  const profile = {
    queue: summarizeDiagnosticSamples(queue),
    acquire: summarizeDiagnosticSamples(acquire),
    worker: summarizeDiagnosticSamples(worker),
    ownerAfter: summarizeDiagnosticSamples(ownerAfter),
  };
  for (const [owner, values] of generic) {
    profile[owner] = Object.fromEntries(Array.from(values,
      ([metric, samples]) => [metric, summarizeDiagnosticSamples(samples)]));
  }
  return Object.values(profile).some(Boolean) ? profile : null;
}
