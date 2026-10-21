import assert from "node:assert/strict";
import { test } from "node:test";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import sqlite3 from "@appthreat/sqlite3";
import { VjblogDatabase } from "./nodeVjblogDatabase.mjs";

const longSql = `WITH RECURSIVE count(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM count WHERE n<1000000000) SELECT sum(n) AS n FROM count`;
async function fixture(run, options = {}) {
  const root = mkdtempSync(join(tmpdir(), "blog-async-db-"));
  const db = new VjblogDatabase(join(root, "blog.db"), { readConnections: 1, ...options });
  try { await db.ready(); await db.write("CREATE TABLE entries(n INTEGER PRIMARY KEY)"); await run(db); }
  finally { await db.close(); rmSync(root, { recursive: true, force: true }); }
}
// Observe SQLite's actual statement trace, not merely JavaScript admission.
function traced(sql) {
  let resolve;
  const promise = new Promise(done => { resolve = done; });
  const original = sqlite3.Database.prototype.get;
  sqlite3.Database.prototype.get = function (query, ...args) {
    if (query === sql) {
      const listener = statement => {
        if (statement === sql) { this.off("trace", listener); resolve(); }
      };
      this.on("trace", listener);
    }
    return original.call(this, query, ...args);
  };
  return { promise, restore: () => { sqlite3.Database.prototype.get = original; } };
}
for (const storageProfile of ["rollback-full", "rollback-persist-full", "wal-full-local"]) {
  test("effective storage and serialized writes: " + storageProfile, { timeout: 10_000 }, async () => {
    await fixture(async db => {
      const settings = await db.ready();
      assert.equal(settings.length, 2);
      for (const setting of settings) {
        assert.equal(setting.profile, storageProfile); assert.equal(setting.synchronous, 2);
        assert.equal(setting.busyTimeout, 100); assert.equal(setting.locking, "normal");
      }
      await Promise.all(Array.from({ length: 20 }, (_, n) => db.write("INSERT INTO entries VALUES(?)", [n])));
      assert.deepEqual((await db.readAll("SELECT n FROM entries ORDER BY n")).map(row => row.n), Array.from({ length: 20 }, (_, n) => n));
      await assert.rejects(db.readOne("INSERT INTO entries VALUES(999) RETURNING n"), { code: "SQLITE_READONLY" });
    }, { storageProfile });
  });
}

test("queued cancellation has no effects; queue is bounded; stale abort cannot hit a reused lease", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    let release, entered;
    const gate = new Promise(resolve => { release = resolve; });
    const admitted = new Promise(resolve => { entered = resolve; });
    const holding = db.withTransaction(async lease => { await lease.run("INSERT INTO entries VALUES(1)"); entered(); await gate; });
    await admitted;
    const cancel = new AbortController();
    const canceled = assert.rejects(db.write("INSERT INTO entries VALUES(2)", [], { signal: cancel.signal }), { name: "AbortError" });
    await assert.rejects(db.write("INSERT INTO entries VALUES(3)"), /queue is full/);
    cancel.abort(); await canceled; release(); await holding;
    const stale = new AbortController();
    await db.write("INSERT INTO entries VALUES(4)", [], { signal: stale.signal });
    stale.abort(); await db.write("INSERT INTO entries VALUES(5)");
    await assert.rejects(db.write("INSERT INTO entries VALUES(6)", [], { signal: stale.signal }), { name: "AbortError" });
    assert.deepEqual((await db.readAll("SELECT n FROM entries ORDER BY n")).map(row => row.n), [1, 4, 5]);
  }, { queueCapacity: 1 });
});

test("active native SQL interruption acknowledges SQLITE_INTERRUPT and reader reuse", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    const cancel = new AbortController(), trace = traced(longSql);
    try {
      const interrupted = assert.rejects(db.readOne(longSql, [], { signal: cancel.signal }), { code: "SQLITE_INTERRUPT" });
      await trace.promise; cancel.abort(); await interrupted;
      assert.equal((await db.readOne("SELECT 7 AS n")).n, 7);
    } finally { trace.restore(); }
  });
});

test("canceled transaction rolls back its earlier write and permits writer reuse", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    const cancel = new AbortController(), trace = traced(longSql);
    try {
      const interrupted = assert.rejects(db.withTransaction(async lease => {
        await lease.run("INSERT INTO entries VALUES(1)"); await lease.get(longSql);
      }, { signal: cancel.signal }), { code: "SQLITE_INTERRUPT" });
      await trace.promise; cancel.abort(); await interrupted;
      await db.write("INSERT INTO entries VALUES(2)");
      assert.deepEqual((await db.readAll("SELECT n FROM entries")).map(row => row.n), [2]);
    } finally { trace.restore(); }
  });
});

test("transaction result references, rollback on error and expired lease", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    const rows = await db.transaction([
      { kind: "run", sql: "INSERT INTO entries VALUES(12)", params: [] },
      { kind: "queryOne", sql: "SELECT n FROM entries WHERE n=?", params: [{ step: 0, column: "lastInsertRowid" }] },
    ]);
    assert.equal(rows[1].n, 12);
    await assert.rejects(db.transaction([
      { kind: "run", sql: "INSERT INTO entries VALUES(13)", params: [] },
      { kind: "run", sql: "INSERT INTO entries VALUES(12)", params: [] },
    ]), { code: "SQLITE_CONSTRAINT_PRIMARYKEY" });
    let expired;
    await db.withTransaction(async lease => { expired = lease; });
    await assert.rejects(expired.get("SELECT 1"), /lease expired/);
    await db.withTransaction(async lease => {
      await lease.run("INSERT INTO entries VALUES(14)");
      await assert.rejects(expired.rollback(), /lease expired/);
    });
    assert.deepEqual((await db.readAll("SELECT n FROM entries")).map(row => row.n), [12, 14]);
  });
});

test("close interrupts actual active work, cancels queued writes and awaits native close", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    const trace = traced(longSql);
    try {
      const active = assert.rejects(db.withTransaction(async lease => {
        await lease.run("INSERT INTO entries VALUES(1)"); await lease.get(longSql);
      }), { code: "SQLITE_INTERRUPT" });
      await trace.promise;
      const queued = assert.rejects(db.write("INSERT INTO entries VALUES(2)"), { name: "AbortError" });
      const closing = db.close(); assert.strictEqual(db.close(), closing);
      await Promise.all([active, queued, closing]);
      assert.ok(db.slots.every(slot => slot.closed));
      await assert.rejects(db.readOne("SELECT 1"), /closed/);
    } finally { trace.restore(); }
  });
});

test("failed initialization rejects queued work and shared close", { timeout: 10_000 }, async () => {
  const db = new VjblogDatabase("/nonexistent-parent-vj-fixture/blog.sqlite", { readConnections: 1 });
  const queued = assert.rejects(db.readOne("SELECT 1"), { code: "SQLITE_CANTOPEN" });
  await assert.rejects(db.ready(), { code: "SQLITE_CANTOPEN" }); await queued;
  const close = db.close(); assert.strictEqual(db.close(), close); await assert.rejects(close);
  assert.equal(db.slots.length, 0);
});

test("cancellation between transaction statements rolls back before commit", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    const cancel = new AbortController();
    await assert.rejects(db.withTransaction(async lease => {
      await lease.run("INSERT INTO entries VALUES(1)"); cancel.abort();
    }, { signal: cancel.signal }), { name: "AbortError" });
    assert.deepEqual(await db.readAll("SELECT n FROM entries"), []);
    await db.write("INSERT INTO entries VALUES(2)");
  });
});

test("signed 64-bit values and blobs preserve exact bind/read/result identities", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    const high = 9_223_372_036_854_775_807n, low = -9_223_372_036_854_775_808n;
    const insert = await db.write("INSERT INTO entries VALUES(?)", [high]);
    assert.equal(insert.lastInsertRowid, high);
    await db.write("INSERT INTO entries VALUES(?)", [low]);
    assert.deepEqual((await db.readAll("SELECT n FROM entries ORDER BY n")).map(row => row.n), [low, high]);
    const blob = Buffer.from([0, 255, 128, 65]);
    const row = await db.readOne("SELECT ? AS n, ? AS data", [high, blob]);
    assert.equal(row.n, high); assert.deepEqual(Buffer.from(row.data), blob);
    await assert.rejects(db.write("INSERT INTO entries VALUES(?)", [high + 1n]), RangeError);
  });
});

test("outstanding transaction work is interrupted and its owner poisoned before reuse", { timeout: 10_000 }, async () => {
  const root = mkdtempSync(join(tmpdir(), "blog-expired-work-"));
  const db = new VjblogDatabase(join(root, "blog.db"), { readConnections: 1 });
  const trace = traced(longSql);
  let nativeResult;
  try {
    await db.ready();
    await assert.rejects(db.withTransaction(async lease => {
      nativeResult = lease.get(longSql).then(() => "completed", error => error.code);
      await trace.promise;
    }), /Outstanding native work/);
    assert.equal(await nativeResult, "SQLITE_INTERRUPT");
    await assert.rejects(db.write("CREATE TABLE unexpected(n)"), /poisoned/);
    await assert.rejects(db.close(), /Database close failed/);
    assert.ok(db.slots.every(slot => slot.closed));
  } finally { trace.restore(); await db.close().catch(() => {}); rmSync(root, { recursive: true, force: true }); }
});

test("partial startup failure closes both the failed handle and earlier owners", { timeout: 10_000 }, async () => {
  const root = mkdtempSync(join(tmpdir(), "blog-start-failure-"));
  const configure = sqlite3.Database.prototype.configure, close = sqlite3.Database.prototype.close;
  let configured = 0, closed = 0;
  sqlite3.Database.prototype.configure = function (key, ...values) {
    if (key === "integerMode" && ++configured === 2) throw new Error("injected reader initialization failure");
    return configure.call(this, key, ...values);
  };
  sqlite3.Database.prototype.close = function (callback) {
    return close.call(this, function (error) { if (!error) closed++; callback.call(this, error); });
  };
  const db = new VjblogDatabase(join(root, "blog.db"), { readConnections: 1 });
  try {
    await assert.rejects(db.ready(), /reader initialization failure/);
    assert.equal(closed, 2);
    await assert.rejects(db.close());
  } finally {
    sqlite3.Database.prototype.configure = configure; sqlite3.Database.prototype.close = close;
    await db.close().catch(() => {}); rmSync(root, { recursive: true, force: true });
  }
});

test("rollback failure poisons admission and native close still retires every handle", { timeout: 10_000 }, async () => {
  const root = mkdtempSync(join(tmpdir(), "blog-rollback-failure-"));
  const db = new VjblogDatabase(join(root, "blog.db"), { readConnections: 1 });
  const exec = sqlite3.Database.prototype.exec;
  try {
    await db.ready(); await db.write("CREATE TABLE entries(n INTEGER)");
    sqlite3.Database.prototype.exec = function (sql, callback) {
      if (sql === "ROLLBACK") { queueMicrotask(() => callback(new Error("injected rollback failure"))); return this; }
      return exec.call(this, sql, callback);
    };
    await assert.rejects(db.withTransaction(async lease => {
      await lease.run("INSERT INTO entries VALUES(1)"); throw new Error("application failure");
    }), /rollback failed/);
    await assert.rejects(db.write("INSERT INTO entries VALUES(2)"), /poisoned/);
    await assert.rejects(db.close(), /Database close failed/);
    assert.ok(db.slots.every(slot => slot.closed));
    const reopened = new VjblogDatabase(join(root, "blog.db"), { readConnections: 1 });
    try { await reopened.ready(); assert.deepEqual(await reopened.readAll("SELECT n FROM entries"), []); }
    finally { await reopened.close(); }
  } finally {
    sqlite3.Database.prototype.exec = exec;
    await db.close().catch(() => {}); rmSync(root, { recursive: true, force: true });
  }
});
