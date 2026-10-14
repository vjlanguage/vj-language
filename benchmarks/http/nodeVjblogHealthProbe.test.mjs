import assert from "node:assert/strict";
import { DatabaseSync } from "node:sqlite";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { test } from "node:test";
import { VjblogDbWorkerPool } from "./nodeVjblogDbWorkerPool.mjs";
import { healthSchemaSql, healthCountsSql, prepareHealthQueries, readHealthProbe } from "./nodeVjblogHealthProbe.mjs";

function prepare(db) {
  db.exec(`
    CREATE TABLE users(id INTEGER PRIMARY KEY, username TEXT, display_name TEXT, role TEXT);
    CREATE TABLE media(id INTEGER PRIMARY KEY, storage_path TEXT, alt_text TEXT, mime_type TEXT);
    CREATE TABLE posts(id INTEGER PRIMARY KEY, title TEXT, slug TEXT, excerpt TEXT, published_at TEXT,
      created_at TEXT, cover_media_id INTEGER, author_id INTEGER, updated_at TEXT, status TEXT);
    CREATE TABLE pages(id INTEGER PRIMARY KEY);
    CREATE TABLE site_settings(key TEXT, value TEXT);
    CREATE TABLE vjblog_schema_migrations(id INTEGER, version INTEGER);
    INSERT INTO users VALUES(1, 'admin', 'Admin', 'admin');
    INSERT INTO site_settings VALUES('site_title', 'Fixture');
    INSERT INTO vjblog_schema_migrations VALUES(1, 1);
    INSERT INTO posts(id, status, published_at) VALUES
      (1, 'published', NULL), (2, 'draft', NULL),
      (3, 'scheduled', '2000-01-01 00:00:00'),
      (4, 'scheduled', '9999-01-01 00:00:00');
  `);
}

test("health awaits schema before counts and propagates either query failure", async () => {
  const tables = { users_table: 1, posts_table: 1, pages_table: 1, settings_table: 1, migrations_table: 1 };
  const calls = [];
  const result = await readHealthProbe(async sql => {
    calls.push(sql);
    return sql === healthSchemaSql ? tables : { admin_user_count: 1, published_post_count: 2,
      site_title_present: 1, schema_version: 1 };
  });
  assert.deepEqual(calls, [healthSchemaSql, healthCountsSql]);
  assert.equal(result.published_post_count, 2);
  for (const failingSql of [healthSchemaSql, healthCountsSql]) {
    const error = new Error("injected storage failure");
    await assert.rejects(readHealthProbe(async sql => {
      if (sql === failingSql) throw error;
      return tables;
    }), error);
  }
});

for (const mode of ["sync", "workers"]) {
  for (const missingTable of ["users", "posts", "pages", "site_settings", "vjblog_schema_migrations"]) {
    test(`health ${mode} skips aggregates after ${missingTable} removal and recovers`, { timeout: 10_000 }, async () => {
      const root = mkdtempSync(join(tmpdir(), "health-probe-"));
      const db = new DatabaseSync(join(root, "health.sqlite"));
      let pool;
      try {
        prepare(db);
        if (mode === "workers") {
          pool = new VjblogDbWorkerPool(join(root, "health.sqlite"), { size: 2 });
          await pool.ready();
        }
        const queries = prepareHealthQueries(db);
        const calls = [];
        const readOne = async sql => {
          calls.push(sql);
          return pool ? pool.execute(sql === healthSchemaSql ? "healthSchema" : "healthCounts")
            : (sql === healthSchemaSql ? queries.schema : queries.counts).get();
        };
        const healthy = await readHealthProbe(readOne);
        assert.equal(healthy.published_post_count, 2);
        assert.equal(healthy.admin_user_count, 1);
        assert.equal(healthy.schema_version, 1);
        assert.equal(healthy.site_title_present, 1);
        const schema = db.prepare("SELECT sql FROM sqlite_master WHERE name = ?").get(missingTable).sql;
        db.exec(`DROP TABLE ${missingTable}`);
        calls.length = 0;
        const unhealthy = await readHealthProbe(readOne);
        assert.deepEqual(calls, [healthSchemaSql]);
        for (const field of ["admin_user_count", "published_post_count", "schema_version", "site_title_present"]) {
          assert.equal(unhealthy[field], 0);
        }
        db.exec(schema);
        calls.length = 0;
        await readHealthProbe(readOne);
        assert.deepEqual(calls, [healthSchemaSql, healthCountsSql]);
      } finally {
        try { if (pool) await pool.close(); }
        finally { db.close(); rmSync(root, { recursive: true, force: true }); }
      }
    });
  }
}
