import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { test } from "node:test";
import { VjblogDbWorkerPool } from "./nodeVjblogDbWorkerPool.mjs";
import storageOwner from "./nodeVjblogSqliteStorage.cjs";

function prepare(filename) {
  const connection = storageOwner.openConfiguredDatabase(filename);
  try {
    connection.db.exec(`
      CREATE TABLE users(id INTEGER PRIMARY KEY, username TEXT, display_name TEXT, role TEXT);
      CREATE TABLE media(id INTEGER PRIMARY KEY, storage_path TEXT, alt_text TEXT, mime_type TEXT);
      CREATE TABLE posts(id INTEGER PRIMARY KEY, title TEXT, slug TEXT, excerpt TEXT, published_at TEXT,
        created_at TEXT, cover_media_id INTEGER, author_id INTEGER, updated_at TEXT, status TEXT);
      CREATE TABLE pages(id INTEGER PRIMARY KEY);
      CREATE TABLE site_settings(key TEXT, value TEXT);
      CREATE TABLE vjblog_schema_migrations(id INTEGER, version INTEGER);
      CREATE TABLE entries(n INTEGER PRIMARY KEY);
      INSERT INTO users VALUES(1,'admin','Admin','admin');
      INSERT INTO site_settings VALUES('site_title','Fixture');
      INSERT INTO vjblog_schema_migrations VALUES(1,1);
    `);
  } finally { storageOwner.closeConfiguredDatabase(connection.db, connection.storage); }
}

for (const profile of ["rollback-full", "rollback-persist-full", "wal-full-local"]) {
  test("worker pool drains accepted work and shares successful close: " + profile, { timeout: 10_000 }, async () => {
    const directory = mkdtempSync(join(tmpdir(), "node-pool-"));
    let pool;
    try {
      const filename = join(directory, "app.sqlite"); prepare(filename);
      pool = new VjblogDbWorkerPool(filename, { size: 1, storageProfile: profile });
      const storage = await pool.ready();
      assert.equal(storage.length, 1); assert.equal(storage[0].profile, profile);
      assert.equal(storage[0].synchronous, 2); assert.equal(storage[0].busyTimeout, 100);
      assert.equal(storage[0].journal, profile === "wal-full-local" ? "wal" : profile === "rollback-persist-full" ? "persist" : "delete");
      assert.equal(storage[0].autocheckpoint, profile === "wal-full-local" ? 1000 : 0);
      const jobs = Array.from({ length: 20 }, (_, n) => pool.execute("queryRun", { sql: "INSERT INTO entries VALUES(?)", params: [n] }));
      const completed = Promise.all(jobs);
      const closing = pool.close(); assert.strictEqual(pool.close(), closing);
      await assert.rejects(pool.execute("queryOne", { sql: "SELECT 1", params: [] }), /closed/);
      await completed; await closing;
      assert.strictEqual(pool.close(), closing);
      assert.ok(pool.slots.every(slot => slot.exited && slot.exitCode === 0 && slot.closeAcknowledged));
      const reopened = storageOwner.openConfiguredDatabase(filename, profile);
      try { assert.deepEqual(reopened.db.prepare("SELECT n FROM entries ORDER BY n").all().map(row => row.n), Array.from({ length: 20 }, (_, n) => n)); }
      finally { storageOwner.closeConfiguredDatabase(reopened.db, reopened.storage); }
    } finally {
      if (pool) await pool.close().catch(() => {});
      rmSync(directory, { recursive: true, force: true });
    }
  });
}

test("worker initialization failure rejects readiness, queued jobs and shared close", { timeout: 10_000 }, async () => {
  const directory = mkdtempSync(join(tmpdir(), "node-pool-invalid-"));
  const pool = new VjblogDbWorkerPool(join(directory, "empty.sqlite"), { size: 1 });
  const pending = Promise.allSettled([pool.execute("queryOne", { sql: "SELECT 1", params: [] })]);
  try {
    await assert.rejects(pool.ready());
    assert.equal((await pending)[0].status, "rejected");
    const closing = pool.close(); assert.strictEqual(pool.close(), closing);
    await assert.rejects(closing);
    assert.ok(pool.slots.every(slot => slot.exited));
  } finally { await pool.close().catch(() => {}); rmSync(directory, { recursive: true, force: true }); }
});

test("unexpected worker exit remains a failure even when close follows", { timeout: 10_000 }, async () => {
  const directory = mkdtempSync(join(tmpdir(), "node-pool-exit-"));
  let pool;
  try {
    const filename = join(directory, "app.sqlite"); prepare(filename);
    pool = new VjblogDbWorkerPool(filename, { size: 1 }); await pool.ready();
    await pool.slots[0].worker.terminate();
    await assert.rejects(pool.execute("queryOne", { sql: "SELECT 1", params: [] }), /exited/);
    await assert.rejects(pool.close(), /exited/);
    assert.equal(pool.slots[0].exited, true);
  } finally { if (pool) await pool.close().catch(() => {}); rmSync(directory, { recursive: true, force: true }); }
});
