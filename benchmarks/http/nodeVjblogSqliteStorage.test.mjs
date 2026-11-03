import assert from "node:assert/strict";
import { existsSync, mkdtempSync, readFileSync, rmSync, statSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { test } from "node:test";
import storageOwner from "./nodeVjblogSqliteStorage.cjs";

test("all storage profiles verify actual settings and committed data after close", () => {
  const directory = mkdtempSync(join(tmpdir(), "node-storage-"));
  try {
    for (const profile of ["rollback-full", "rollback-persist-full", "wal-full-local"]) {
      const filename = join(directory, profile + ".sqlite");
      const first = storageOwner.openConfiguredDatabase(filename, profile);
      try {
        assert.equal(first.storage.journal, profile === "wal-full-local" ? "wal" : profile === "rollback-persist-full" ? "persist" : "delete");
        assert.equal(first.storage.synchronous, 2);
        assert.equal(first.storage.busyTimeout, 5000);
        assert.equal(first.storage.autocheckpoint, profile === "wal-full-local" ? 1000 : 0);
        assert.equal(first.db.prepare("PRAGMA locking_mode").get().locking_mode, "normal");
        first.db.exec("CREATE TABLE entries(n INTEGER); BEGIN; INSERT INTO entries VALUES(1); COMMIT; BEGIN; INSERT INTO entries VALUES(2); ROLLBACK");
        first.db.exec("BEGIN; INSERT INTO entries VALUES(3)");
      } finally { storageOwner.closeConfiguredDatabase(first.db, first.storage); }
      const reopened = storageOwner.openConfiguredDatabase(filename, profile);
      try {
        assert.deepEqual(reopened.db.prepare("SELECT n FROM entries ORDER BY n").all().map(row => row.n), [1]);
        assert.equal(Object.values(reopened.db.prepare("PRAGMA integrity_check").get())[0], "ok");
      } finally { storageOwner.closeConfiguredDatabase(reopened.db, reopened.storage); }
    }
  } finally { rmSync(directory, { recursive: true, force: true }); }
});

test("invalid policy and memory WAL reject; default memory is ephemeral FULL", () => {
  for (const value of ["normal", "__proto__", "constructor", "toString", "rollback-full ", null, {}, 1]) {
    assert.throws(() => storageOwner.resolveStorageProfile(value), /SQLite profile/);
  }
  assert.equal(storageOwner.resolveStorageProfile("auto"), "rollback-full");
  assert.throws(() => storageOwner.openConfiguredDatabase(":memory:", "wal-full-local"), /requires a file/);
  const memory = storageOwner.openConfiguredDatabase(":memory:");
  try {
    assert.equal(memory.storage.ephemeral, true);
    assert.equal(memory.storage.journal, "memory");
    assert.equal(memory.storage.synchronous, 2);
  } finally { storageOwner.closeConfiguredDatabase(memory.db, memory.storage); }
  const persistMemory = storageOwner.openConfiguredDatabase(":memory:", "rollback-persist-full");
  try { assert.equal(persistMemory.storage.journal, "memory"); assert.equal(persistMemory.storage.synchronous, 2); }
  finally { storageOwner.closeConfiguredDatabase(persistMemory.db, persistMemory.storage); }
});

test("PERSIST reuses invalidated journals and interoperates with independent DELETE connections", () => {
  const directory = mkdtempSync(join(tmpdir(), "node-persist-"));
  let writer, reader;
  try {
    const filename = join(directory, "app.sqlite");
    writer = storageOwner.openConfiguredDatabase(filename, "rollback-persist-full");
    writer.db.exec("CREATE TABLE entries(n INTEGER); INSERT INTO entries VALUES(1)");
    const journal = filename + "-journal";
    const inode = statSync(journal).ino;
    for (let n = 2; n <= 20; n++) {
      writer.db.prepare("INSERT INTO entries VALUES(?)").run(n);
      assert.equal(statSync(journal).ino, inode);
      assert.ok(readFileSync(journal).subarray(0, 28).equals(Buffer.alloc(28)));
    }
    reader = storageOwner.openConfiguredDatabase(filename, "rollback-persist-full");
    reader.db.exec("BEGIN");
    assert.equal(reader.db.prepare("SELECT COUNT(*) AS n FROM entries").get().n, 20);
    assert.throws(() => writer.db.exec("INSERT INTO entries VALUES(21)"), /locked/);
    reader.db.exec("ROLLBACK");
    writer.db.exec("INSERT INTO entries VALUES(21)");
    storageOwner.closeConfiguredDatabase(reader.db, reader.storage); reader = null;
    storageOwner.closeConfiguredDatabase(writer.db, writer.storage); writer = null;
    reader = storageOwner.openConfiguredDatabase(filename, "rollback-full");
    reader.db.exec("INSERT INTO entries VALUES(22)");
    assert.equal(existsSync(journal), false);
    storageOwner.closeConfiguredDatabase(reader.db, reader.storage); reader = null;
    writer = storageOwner.openConfiguredDatabase(filename, "rollback-persist-full");
    writer.db.exec("INSERT INTO entries VALUES(23)");
    assert.equal(existsSync(journal), true);
    assert.equal(writer.db.prepare("SELECT COUNT(*) AS n FROM entries").get().n, 23);
    assert.equal(writer.db.prepare("PRAGMA integrity_check").get().integrity_check, "ok");
  } finally {
    if (writer) storageOwner.closeConfiguredDatabase(writer.db, writer.storage);
    if (reader) storageOwner.closeConfiguredDatabase(reader.db, reader.storage);
    rmSync(directory, { recursive: true, force: true });
  }
});

test("WAL close preserves data when an independent reader leaves checkpoint pending", () => {
  const directory = mkdtempSync(join(tmpdir(), "node-pending-checkpoint-"));
  let writer, reader;
  try {
    const filename = join(directory, "app.sqlite");
    writer = storageOwner.openConfiguredDatabase(filename, "wal-full-local");
    writer.db.exec("CREATE TABLE entries(n INTEGER); INSERT INTO entries VALUES(1)");
    reader = storageOwner.openConfiguredDatabase(filename, "wal-full-local");
    reader.db.exec("BEGIN");
    assert.equal(reader.db.prepare("SELECT COUNT(*) AS n FROM entries").get().n, 1);
    writer.db.exec("INSERT INTO entries VALUES(2)");
    const outcome = storageOwner.closeConfiguredDatabase(writer.db, writer.storage); writer = null;
    assert.ok(outcome.checkpoint.log > outcome.checkpoint.checkpointed);
    assert.equal(reader.db.prepare("SELECT COUNT(*) AS n FROM entries").get().n, 1);
    reader.db.exec("ROLLBACK");
    assert.equal(reader.db.prepare("SELECT COUNT(*) AS n FROM entries").get().n, 2);
  } finally {
    if (writer) storageOwner.closeConfiguredDatabase(writer.db, writer.storage);
    if (reader) storageOwner.closeConfiguredDatabase(reader.db, reader.storage);
    rmSync(directory, { recursive: true, force: true });
  }
});
