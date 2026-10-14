import assert from "node:assert/strict";
import { DatabaseSync } from "node:sqlite";
import { test } from "node:test";
import owner from "./nodeVjblogTransaction.cjs";

test("transaction batch commits references on one connection and resets ownership", () => {
  const db = new DatabaseSync(":memory:");
  try {
    db.exec("CREATE TABLE posts(id INTEGER PRIMARY KEY, title TEXT UNIQUE); CREATE TABLE links(post_id INTEGER, label TEXT)");
    const results = owner.runTransactionBatch(db, [
      { kind: "queryOne", sql: "INSERT INTO posts(title) VALUES (?) RETURNING id", params: ["first"] },
      { kind: "run", sql: "INSERT INTO links VALUES (?, ?)", params: [{ step: 0, column: "id" }, "tag"] },
    ]);
    assert.equal(results[0].id, 1);
    assert.deepEqual({ ...db.prepare("SELECT * FROM links").get() }, { post_id: 1, label: "tag" });
    assert.equal(db.isTransaction, false);
  } finally { db.close(); }
});

test("late failures and invalid references roll back earlier writes", () => {
  const db = new DatabaseSync(":memory:");
  try {
    db.exec("CREATE TABLE entries(id INTEGER PRIMARY KEY)");
    for (const failing of [
      { kind: "run", sql: "INSERT INTO entries VALUES (?)", params: [1] },
      { kind: "run", sql: "INSERT INTO entries VALUES (?)", params: [{ step: 9, column: "id" }] },
      { kind: "unknown", sql: "SELECT 1", params: [] },
    ]) {
      assert.throws(() => owner.runTransactionBatch(db, [
        { kind: "run", sql: "INSERT INTO entries VALUES (?)", params: [1] }, failing,
      ]));
      assert.equal(db.prepare("SELECT COUNT(*) AS n FROM entries").get().n, 0);
      assert.equal(db.isTransaction, false);
    }
    db.exec("BEGIN");
    assert.throws(() => owner.runTransactionBatch(db, [{ kind: "run", sql: "SELECT 1", params: [] }]), /Nested/);
    assert.equal(db.isTransaction, true);
    db.exec("ROLLBACK");
  } finally { db.close(); }
});
