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

export function qualifySqliteProfile(profile, stderr, expectedConnections = null) {
  if (profile === null) return null;
  sqliteProfileRequest(profile);
  if (expectedConnections !== null && (!Number.isSafeInteger(expectedConnections) || expectedConnections <= 0)) {
    throw new RangeError("Expected SQLite connection count must be a positive safe integer or null");
  }
  const policy = getStoragePolicy(profile);
  const lines = stderr.split(/\r?\n/).filter(line => line.startsWith("SQLite storage:"));
  const expected = formatStorageDiagnostic({ profile, journal: policy.journal, synchronous: 2,
    autocheckpoint: policy.autocheckpoint, ephemeral: false });
  if (lines.length === 0 || lines.some(line => line !== expected) ||
      (expectedConnections !== null && lines.length !== expectedConnections)) {
    throw new Error("SQLite effective storage diagnostics do not match the requested comparison contract");
  }
  return { requested: profile, verifiedConnectionCount: lines.length, expectedConnectionCount: expectedConnections,
    journal: policy.journal, synchronous: 2,
    autocheckpoint: policy.autocheckpoint, diagnostics: lines };
}
