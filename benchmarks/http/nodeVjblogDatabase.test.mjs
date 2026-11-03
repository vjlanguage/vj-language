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
  const db = new VjblogDatabase(join(root, "blog.db"), { connections: 2, ...options });
  try { await db.ready(); await db.write("CREATE TABLE entries(n INTEGER PRIMARY KEY)"); await run(db); }
  finally { await db.close(); rmSync(root, { recursive: true, force: true }); }
}
// Observe SQLite's actual statement trace, not merely JavaScript admission.
function traced(sql) {
  let resolve;
  const promise = new Promise(done => { resolve = done; });
  const originals = new Map();
  for (const method of ["prepare", "get"]) {
    const original = sqlite3.Database.prototype[method]; originals.set(method, original);
    sqlite3.Database.prototype[method] = function (query, ...args) {
      if (query === sql) {
        const listener = statement => {
          if (statement === sql) { this.off("trace", listener); resolve(); }
        };
        this.on("trace", listener);
      }
      return original.call(this, query, ...args);
    };
  }
  return { promise, restore: () => { for (const [method, original] of originals) sqlite3.Database.prototype[method] = original; } };
}
test("default database uses two shared connections and rejects writes through reads", { timeout: 10_000 }, async () => {
  const root = mkdtempSync(join(tmpdir(), "blog-shared-db-"));
  const db = new VjblogDatabase(join(root, "blog.db"));
  try {
    await db.ready();
    assert.equal(db.slots.length, 2);
    assert.ok(db.slots.every(slot => !slot.readOnly));
    await db.write("CREATE TABLE items(n INTEGER)");
    await assert.rejects(db.readOne("INSERT INTO items VALUES(1) RETURNING n"), { code: "SQLITE_READONLY" });
    assert.equal((await db.readOne("SELECT COUNT(*) AS n FROM items")).n, 0);
  } finally { await db.close(); rmSync(root, { recursive: true, force: true }); }
});
test("cancellation during read preparation finalizes the statement before lease reuse", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    const original = sqlite3.Database.prototype.prepare;
    let release, entered;
    const ready = new Promise(resolve => { entered = resolve; });
    sqlite3.Database.prototype.prepare = function (sql, callback) {
      if (sql !== "SELECT 123 AS n /* preparing */") return original.call(this, sql, callback);
      return original.call(this, sql, function (error) { release = () => callback.call(this, error); entered(); });
    };
    try {
      const controller = new AbortController();
      const result = assert.rejects(db.readOne("SELECT 123 AS n /* preparing */", [], { signal: controller.signal }),
                                    { name: "AbortError" });
      await ready; controller.abort(); release(); await result;
      assert.equal((await db.readOne("SELECT 456 AS n")).n, 456);
    } finally { sqlite3.Database.prototype.prepare = original; }
  });
});
for (const storageProfile of ["rollback-full", "rollback-persist-full", "wal-full-local"]) {
  test("effective storage and serialized writes: " + storageProfile, { timeout: 10_000 }, async () => {
    await fixture(async db => {
      const settings = await db.ready();
      assert.equal(settings.length, 2);
      for (const setting of settings) {
        assert.equal(setting.profile, storageProfile); assert.equal(setting.synchronous, 2);
        assert.equal(setting.busyTimeout, 5000); assert.equal(setting.locking, "normal");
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
  const db = new VjblogDatabase("/nonexistent-parent-vj-fixture/blog.sqlite", { connections: 2 });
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
  const db = new VjblogDatabase(join(root, "blog.db"), { connections: 2 });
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
  const db = new VjblogDatabase(join(root, "blog.db"), { connections: 2 });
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
  const db = new VjblogDatabase(join(root, "blog.db"), { connections: 2 });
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
    const reopened = new VjblogDatabase(join(root, "blog.db"), { connections: 2 });
    try { await reopened.ready(); assert.deepEqual(await reopened.readAll("SELECT n FROM entries"), []); }
    finally { await reopened.close(); }
  } finally {
    sqlite3.Database.prototype.exec = exec;
    await db.close().catch(() => {}); rmSync(root, { recursive: true, force: true });
  }
});

test("a real native busy failure retains safe owner context and recovers after the external lock", { timeout: 10_000 }, async t => {
  const diagnostics = []; t.mock.method(console, "error", (...args) => diagnostics.push(args.join(" ")));
  await fixture(async db => {
    await db.write("ALTER TABLE entries ADD COLUMN marker TEXT");
    await db.write("INSERT INTO entries VALUES(1,'original')");
    const external = await new Promise((resolve, reject) => {
      const handle = new sqlite3.Database(db.filename, error => error ? reject(error) : resolve(handle));
    });
    const exec = sql => new Promise((resolve, reject) => external.exec(sql, error => error ? reject(error) : resolve()));
    try {
      await exec("BEGIN; SELECT * FROM entries;");
      await assert.rejects(db.write("UPDATE entries SET marker=? WHERE n=1 /* confidential SQL */", ["private parameter"]), { code: "SQLITE_BUSY" });
      const rows = diagnostics.filter(line => line.startsWith("SQLite operation failure: "));
      assert.equal(rows.length, 1);
      const diagnostic = JSON.parse(rows[0].slice("SQLite operation failure: ".length));
      assert.equal(diagnostic.code, "SQLITE_BUSY"); assert.equal(diagnostic.errno, 5);
      assert.equal(diagnostic.lastNativeOperation, "run"); assert.equal(diagnostic.writer, true);
      assert.match(diagnostic.leaseId, /^\d+$/);
      assert.ok(!rows[0].includes("confidential") && !rows[0].includes("private parameter"));
      await exec("ROLLBACK");
      await db.write("UPDATE entries SET marker=? WHERE n=1", ["recovered"]);
      assert.equal((await db.readOne("SELECT marker FROM entries WHERE n=1")).marker, "recovered");
    } finally {
      await exec("ROLLBACK").catch(error => { if (!/no transaction is active/.test(error.message)) throw error; });
      await new Promise((resolve, reject) => external.close(error => error ? reject(error) : resolve()));
    }
  }, { connections: 8 });
});

test("database failure diagnostics are bounded and preserve the original rejection", { timeout: 10_000 }, async t => {
  const diagnostics = []; t.mock.method(console, "error", (...args) => diagnostics.push(args.join(" ")));
  await fixture(async db => {
    for (let index = 0; index < 40; index++) {
      const failure = Object.assign(new Error("private exception text"), { code: `SQLITE_TEST_${index}`, errno: index });
      await assert.rejects(db.withTransaction(() => { throw failure; }), error => error === failure);
    }
    const rows = diagnostics.filter(line => line.startsWith("SQLite operation failure: "));
    assert.equal(rows.length, 32);
    assert.ok(rows.every(line => !line.includes("private exception text") && line.length < 256));
    await db.write("INSERT INTO entries VALUES(1)");
    assert.equal((await db.readOne("SELECT n FROM entries")).n, 1);
  });
});

test("diagnostic getters and sinks cannot strand or replace a transaction rejection", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    for (const field of ["code", "name", "errno"]) {
      const primary = Object.defineProperty(new Error("primary failure"), field, { get() { throw new Error("diagnostic getter failure"); } });
      await assert.rejects(db.withTransaction(() => { throw primary; }), error => error === primary);
    }
    const original = console.error;
    try {
      console.error = () => { throw new Error("diagnostic output failure"); };
      const primary = Object.assign(new Error("primary failure"), { code: "SQLITE_ERROR", errno: 1 });
      await assert.rejects(db.withTransaction(() => { throw primary; }), error => error === primary);
    } finally { console.error = original; }
    await db.write("INSERT INTO entries VALUES(77)");
    assert.equal((await db.readOne("SELECT n FROM entries")).n, 77);
  });
});

test("default read pool and writer preserve all independent concurrent updates", { timeout: 30_000 }, async () => {
  await fixture(async db => {
    await db.write("ALTER TABLE entries ADD COLUMN marker TEXT");
    await db.write("CREATE UNIQUE INDEX entries_marker ON entries(marker)");
    for (let client = 0; client < 16; client++) await db.write("INSERT INTO entries VALUES(?,?)", [client, `client-${client}-v0`]);
    await Promise.all(Array.from({ length: 16 }, async (_, client) => {
      for (let version = 1; version <= 128; version++) {
        const marker = `client-${client}-v${version}`;
        assert.equal((await db.readOne("SELECT n FROM entries WHERE n=?", [client])).n, client);
        assert.equal(await db.readOne("SELECT n FROM entries WHERE marker=? AND n!=? LIMIT 1", [marker, client]), undefined);
        assert.equal((await db.write("UPDATE entries SET marker=? WHERE n=?", [marker, client])).changes, 1);
      }
    }));
    assert.deepEqual(await db.readAll("SELECT n,marker FROM entries ORDER BY n"),
      Array.from({ length: 16 }, (_, client) => ({ n: client, marker: `client-${client}-v128` })));
  }, { connections: 8 });
});

function holdReadCallbacks(sql, count) {
  const original = sqlite3.Statement.prototype.get; const releases = [];
  let scheduled = 0, completed = 0;
  let entered; const ready = new Promise(resolve => { entered = resolve; });
  sqlite3.Statement.prototype.get = function (...args) {
    if (this.sql !== sql) return original.call(this, ...args);
    const callback = args.pop();
    const index = scheduled++;
    return original.call(this, ...args, function (...values) {
      let released = false;
      releases[index] = () => { if (!released) { released = true; callback.apply(this, values); } };
      if (++completed === count) entered();
    });
  };
  return { ready, release: index => releases[index](), releaseAll: () => releases.forEach(release => release()),
    restore: () => { sqlite3.Statement.prototype.get = original; } };
}

test("two shared slots both serve reads and a waiting writer drains them", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    await db.write("INSERT INTO entries VALUES(1)");
    const held = holdReadCallbacks("SELECT n FROM entries /* two readers */", 2);
    const readers = Array.from({ length: 2 }, () => db.readOne("SELECT n FROM entries /* two readers */"));
    let writer;
    try {
      await held.ready;
      assert.equal(db.active.size, 2);
      writer = db.write("UPDATE entries SET n=2");
      assert.equal(db.queue.length, 1);
      held.release(0); await Promise.race(readers);
      assert.equal(db.queue.length, 1);
      held.release(1); await Promise.all(readers); await writer;
      assert.equal((await db.readOne("SELECT n FROM entries")).n, 2);
    } finally {
      held.releaseAll(); await Promise.allSettled([...readers, writer].filter(Boolean)); held.restore();
    }
  });
});

test("rollback admission drains the read prefix before the writer and its later readers", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    await db.write("INSERT INTO entries VALUES(1)");
    const held = holdReadCallbacks("SELECT n FROM entries /* held */", 7);
    const readers = Array.from({ length: 7 }, () => db.readOne("SELECT n FROM entries /* held */"));
    let writer, later; const run = sqlite3.Database.prototype.run; let writerStarted = false;
    sqlite3.Database.prototype.run = function (sql, ...args) {
      if (sql === "UPDATE entries SET n=2") writerStarted = true;
      return run.call(this, sql, ...args);
    };
    try {
      await held.ready;
      writer = db.write("UPDATE entries SET n=2");
      later = db.readOne("SELECT n FROM entries");
      assert.equal(writerStarted, false);
      let completed = 0, signalSix;
      const sixCompleted = new Promise(resolve => { signalSix = resolve; });
      for (const reader of readers) reader.then(() => { if (++completed === 6) signalSix(); });
      for (let index = 0; index < 6; index++) held.release(index);
      await sixCompleted;
      assert.equal(writerStarted, false, "The final active read lease still owns its phase");
      held.release(6); await Promise.all(readers); await writer;
      assert.equal(writerStarted, true); assert.equal((await later).n, 2);
    } finally {
      held.releaseAll(); await Promise.allSettled([...readers, writer, later].filter(Boolean));
      held.restore(); sqlite3.Database.prototype.run = run;
    }
  }, { connections: 8 });
});

test("canceling a queued writer immediately admits later compatible readers", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    await db.write("INSERT INTO entries VALUES(1)");
    const held = holdReadCallbacks("SELECT n FROM entries /* held */", 1);
    const reader = db.readOne("SELECT n FROM entries /* held */"); let later, rejected;
    const original = sqlite3.Statement.prototype.get; let laterStarted = false;
    sqlite3.Statement.prototype.get = function (...args) {
      if (this.sql === "SELECT n FROM entries /* later */") laterStarted = true;
      return original.call(this, ...args);
    };
    try {
      await held.ready; const cancel = new AbortController();
      rejected = assert.rejects(db.write("UPDATE entries SET n=2", [], { signal: cancel.signal }), { name: "AbortError" });
      later = db.readOne("SELECT n FROM entries /* later */");
      assert.equal(laterStarted, false);
      cancel.abort(); await rejected; assert.equal((await later).n, 1);
      assert.equal(laterStarted, true, "A removed writer must release its queue barrier");
    } finally {
      held.releaseAll(); await Promise.allSettled([reader, later, rejected].filter(Boolean)); held.restore();
    }
  }, { connections: 8 });
});

test("WAL retains legal concurrent read and write admission", { timeout: 10_000 }, async () => {
  await fixture(async db => {
    await db.write("INSERT INTO entries VALUES(1)");
    const held = holdReadCallbacks("SELECT n FROM entries /* held */", 1);
    const reader = db.readOne("SELECT n FROM entries /* held */");
    try {
      await held.ready; await db.write("UPDATE entries SET n=2");
      assert.equal((await db.readOne("SELECT n FROM entries")).n, 2);
      held.releaseAll(); assert.equal((await reader).n, 1);
    } finally { held.releaseAll(); await Promise.allSettled([reader]); held.restore(); }
  }, { storageProfile: "wal-full-local", connections: 8 });
});
