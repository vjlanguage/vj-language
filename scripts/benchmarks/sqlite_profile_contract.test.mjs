import assert from "node:assert/strict";
import { test } from "node:test";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { sqliteProfileRequest, sqliteProfileArguments, qualifySqliteProfile, prepareSqliteFixture } from "./sqlite_profile_contract.mjs";

test("profile comparison uses normal CLI options and rejects adjacent artifact lanes", () => {
  assert.equal(sqliteProfileRequest(undefined), null);
  for (const profile of ["rollback-full", "rollback-persist-full", "wal-full-local"]) {
    assert.equal(sqliteProfileRequest(profile), profile);
    for (const lane of ["default", "source", "program", "aot", "node-equivalent"]) {
      assert.deepEqual(sqliteProfileArguments(profile, lane, "app.vj"), ["run", `--sqlite-profile=${profile}`, "app.vj"]);
    }
    for (const lane of ["prepared", "linked", "native", "run-cache"]) {
      assert.throws(() => sqliteProfileArguments(profile, lane, "app.vj"), /ordinary source/);
    }
  }
  for (const value of ["auto", "", "WAL", "wal-full-local ", "__proto__", "constructor", null, {}, 1]) {
    assert.throws(() => sqliteProfileRequest(value));
    if (value !== null) assert.throws(() => sqliteProfileArguments(value, "source", "app.vj"));
  }
  assert.deepEqual(sqliteProfileArguments(null, "prepared", "app.vj"), ["run", "app.vj"]);
});

test("each runtime receives an identically configured persisted fixture before spawn", () => {
  const root = mkdtempSync(join(tmpdir(), "sqlite-profile-fixture-"));
  const path = join(root, "fixture.db");
  try {
    let db = new DatabaseSync(path);
    try { db.exec("CREATE TABLE items(id INTEGER); INSERT INTO items VALUES(7)"); }
    finally { db.close(); }
    for (const profile of ["wal-full-local", "rollback-persist-full", "rollback-full", "wal-full-local"]) {
      for (let runtime = 0; runtime < 2; runtime++) {
        const prepared = prepareSqliteFixture(profile, path);
        db = new DatabaseSync(path, { readOnly: true });
        try {
          assert.equal(db.prepare("PRAGMA journal_mode").get().journal_mode, prepared.preparationJournal);
          assert.equal(prepared.applicationJournal, profile === "wal-full-local" ? "wal" : profile === "rollback-persist-full" ? "persist" : "delete");
          assert.equal(prepared.applicationConfigurationBoundary, "measured-startup");
          assert.equal(prepared.journalModeScope, profile === "wal-full-local" ? "database" : "connection");
          assert.equal(db.prepare("SELECT id FROM items").get().id, 7);
          assert.equal(prepared.boundary, "fixture-preparation-before-child-spawn");
        } finally { db.close(); }
      }
    }
    assert.equal(prepareSqliteFixture(null, "unused"), null);
    assert.throws(() => prepareSqliteFixture("auto", path));
    assert.throws(() => prepareSqliteFixture("wal-full-local", ":memory:"));
  } finally { rmSync(root, { recursive: true, force: true }); }
});

test("effective connection diagnostics gate every reported setting and connection count", () => {
  const wal = "SQLite storage: profile=wal-full-local journal=wal synchronous=2 autocheckpoint=1000 ephemeral=0";
  const rollback = "SQLite storage: profile=rollback-full journal=delete synchronous=2 autocheckpoint=0 ephemeral=0";
  const persist = "SQLite storage: profile=rollback-persist-full journal=persist synchronous=2 autocheckpoint=0 ephemeral=0";
  assert.equal(qualifySqliteProfile("rollback-persist-full", persist, 1).journal, "persist");
  assert.throws(() => qualifySqliteProfile("rollback-persist-full", rollback, 1));
  for (const count of [0, -1, 1.5, NaN, "1", Infinity]) {
    assert.throws(() => qualifySqliteProfile("rollback-persist-full", persist, count), /count/);
  }
  assert.equal(qualifySqliteProfile("wal-full-local", `${wal}\n${wal}\n`, 2).verifiedConnectionCount, 2);
  assert.equal(qualifySqliteProfile("rollback-full", rollback, 1).journal, "delete");
  for (const output of ["", rollback, wal.replace("synchronous=2", "synchronous=1"),
    wal.replace("autocheckpoint=1000", "autocheckpoint=0"), wal.replace("ephemeral=0", "ephemeral=1"),
    `${wal}\n${rollback}`, `${wal} trailing`]) {
    assert.throws(() => qualifySqliteProfile("wal-full-local", output), /diagnostics/);
  }
  assert.throws(() => qualifySqliteProfile("wal-full-local", wal, 2), /diagnostics/);
  assert.equal(qualifySqliteProfile("rollback-full", "", null,
    { requireDiagnostics: false }).diagnosticsAvailable, false);
  assert.throws(() => qualifySqliteProfile("rollback-full", rollback.replace("journal=delete", "journal=wal"), null,
    { requireDiagnostics: false }), /diagnostics/);
  assert.equal(qualifySqliteProfile(null, ""), null);
});
