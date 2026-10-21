import assert from "node:assert/strict";
import { test } from "node:test";
import { DatabaseSync } from "node:sqlite";
import sqlite3 from "@appthreat/sqlite3";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { publicationSchemaReady, publishOnce, publicationLoop, workerIntervalMs, publicationJson, publicationCancelled, publishSql } from "./nodeVjblogPublishService.mjs";

async function fixture(run) {
  const root = mkdtempSync(join(tmpdir(), "blog-publication-"));
  const filename = join(root, "blog.db"), db = new DatabaseSync(filename);
  db.exec(`CREATE TABLE users(id INTEGER); CREATE TABLE pages(id INTEGER);
    CREATE TABLE site_settings(key TEXT); CREATE TABLE vjblog_schema_migrations(id INTEGER);
    CREATE TABLE posts(id INTEGER PRIMARY KEY, status TEXT, published_at TEXT, updated_at TEXT);
    INSERT INTO posts VALUES
      (1,'scheduled','2000-01-01 00:00:00','2025-01-01 00:00:00'),
      (2,'scheduled','2999-01-01 00:00:00','2025-01-01 00:00:00'),
      (3,'scheduled',NULL,'2025-01-01 00:00:00'),
      (4,'draft','2000-01-01 00:00:00','2025-01-01 00:00:00'),
      (5,'archived','2000-01-01 00:00:00','2025-01-01 00:00:00'),
      (6,'published','2000-01-01 00:00:00','2025-01-01 00:00:00');`);
  try { await run(filename, db); }
  finally { db.close(); rmSync(root, { recursive: true, force: true }); }
}

function tracePublication() {
  let resolve;
  const started = new Promise(done => { resolve = done; });
  const original = sqlite3.Database.prototype.run;
  sqlite3.Database.prototype.run = function (sql, ...args) {
    if (sql === publishSql) {
      const listener = actual => { if (actual === sql) { this.off("trace", listener); resolve(); } };
      this.on("trace", listener);
    }
    return original.call(this, sql, ...args);
  };
  return { started, restore: () => { sqlite3.Database.prototype.run = original; } };
}

test("worker readiness only reads schema and publishing filters/idempotence/reconnect preserve effects", { timeout: 10_000 }, async () => {
  await fixture(async (filename, db) => {
    const before = db.prepare("SELECT name,sql FROM sqlite_master ORDER BY name").all();
    assert.equal(await publicationSchemaReady(filename), true);
    assert.deepEqual(db.prepare("SELECT name,sql FROM sqlite_master ORDER BY name").all(), before);
    assert.deepEqual(await publishOnce(filename), { status: "ok", published_count: 1, message: "" });
    assert.deepEqual(db.prepare("SELECT id,status FROM posts ORDER BY id").all().map(row => [row.id, row.status]),
      [[1,"published"],[2,"scheduled"],[3,"scheduled"],[4,"draft"],[5,"archived"],[6,"published"]]);
    assert.equal(db.prepare("SELECT updated_at FROM posts WHERE id=1").get().updated_at === "2025-01-01 00:00:00", false);
    assert.equal(db.prepare("SELECT count(*) AS n FROM posts WHERE id!=1 AND updated_at='2025-01-01 00:00:00'").get().n, 5);
    assert.deepEqual(await publishOnce(filename), { status: "ok", published_count: 0, message: "" });
    db.exec("UPDATE posts SET published_at='2000-01-01 00:00:00' WHERE id=2");
    assert.equal((await publishOnce(filename)).published_count, 1);
    db.exec("BEGIN EXCLUSIVE; ROLLBACK");
  });
});

test("missing schema stays missing and SQL failure remains observable with closed owners", { timeout: 10_000 }, async () => {
  await fixture(async (filename, db) => {
    db.exec("DROP TABLE posts");
    assert.equal(await publicationSchemaReady(filename), false);
    assert.deepEqual(await publishOnce(filename), { status: "error", published_count: 0, message: "Failed to publish due scheduled posts." });
    assert.equal(db.prepare("SELECT count(*) AS n FROM sqlite_master WHERE name='posts'").get().n, 0);
    db.exec("BEGIN EXCLUSIVE; ROLLBACK");
  });
});

test("native publication cancellation rolls back its atomic UPDATE and closes before rejection", { timeout: 10_000 }, async () => {
  await fixture(async (filename, db) => {
    db.exec(`CREATE TRIGGER slow_publication BEFORE UPDATE ON posts BEGIN
      SELECT (WITH RECURSIVE count(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM count WHERE n<1000000000) SELECT sum(n) FROM count);
      END;`);
    const signal = new AbortController(), trace = tracePublication();
    try {
      const stopped = assert.rejects(publishOnce(filename, { signal: signal.signal }), { code: "SQLITE_INTERRUPT" });
      await trace.started; signal.abort(); await stopped;
      assert.equal(db.prepare("SELECT status FROM posts WHERE id=1").get().status, "scheduled");
      assert.equal(db.prepare("SELECT updated_at FROM posts WHERE id=1").get().updated_at, "2025-01-01 00:00:00");
      db.exec("DROP TRIGGER slow_publication; BEGIN EXCLUSIVE; ROLLBACK");
      assert.equal((await publishOnce(filename)).published_count, 1);
    } finally { trace.restore(); }
  });
});

test("continuous publication does not overlap and aborts its sleep after settled work", { timeout: 10_000 }, async () => {
  await fixture(async (filename, db) => {
    const signal = new AbortController(), outputs = [];
    const stopped = assert.rejects(publicationLoop(filename, 1000n, result => {
      outputs.push(result);
      if (outputs.length === 1) db.exec("UPDATE posts SET published_at='2000-01-01 00:00:00' WHERE id=2");
      if (outputs.length === 2) signal.abort();
    }, { signal: signal.signal }), { name: "AbortError" });
    await stopped;
    assert.deepEqual(outputs.map(row => row.published_count), [1, 1]);
    assert.equal(db.prepare("SELECT count(*) AS n FROM posts WHERE id IN(1,2) AND status='published'").get().n, 2);
    db.exec("BEGIN EXCLUSIVE; ROLLBACK");
  });
});

test("close failure cannot be hidden by a concurrently aborted request", { timeout: 10_000 }, async () => {
  await fixture(async filename => {
    const close = sqlite3.Database.prototype.close, signal = new AbortController();
    sqlite3.Database.prototype.close = function (callback) {
      return close.call(this, function (error) { signal.abort(); callback.call(this, error ?? new Error("injected close failure")); });
    };
    try {
      await assert.rejects(publishOnce(filename, { signal: signal.signal }), error => {
        assert.equal(error instanceof AggregateError, true);
        assert.equal(publicationCancelled(error, signal.signal), false); return true;
      });
    } finally { sqlite3.Database.prototype.close = close; }
  });
});

test("interval and integer output retain declared signed-width and timer semantics", () => {
  assert.equal(workerIntervalMs(), 0n); assert.equal(workerIntervalMs(" 1000 "), 1000n);
  assert.equal(workerIntervalMs("no"), 0n); assert.equal(workerIntervalMs("-1"), 0n);
  assert.equal(workerIntervalMs("9223372036854775808"), -9223372036854775808n);
  assert.equal(publicationJson({ published_count: 9223372036854775807n }), '{"published_count":9223372036854775807}');
  const signal = new AbortController(); signal.abort();
  assert.equal(publicationCancelled(new Error("unrelated failure"), signal.signal), false);
});
