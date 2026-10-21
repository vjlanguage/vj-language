import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { mkdirSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { test } from "node:test";
import { fileURLToPath } from "node:url";

const worker = fileURLToPath(new URL("./nodeVjblogPublishWorker.mjs", import.meta.url));
const observer = fileURLToPath(new URL("../../tests/debug/nodePublicationNativeObserver.mjs", import.meta.url));

async function fixture(run, { migrated = true } = {}) {
  const root = mkdtempSync(join(tmpdir(), "publication-process-"));
  mkdirSync(join(root, "data"));
  const db = new DatabaseSync(join(root, "data/vjblog.db"));
  if (migrated) db.exec(`CREATE TABLE users(id INTEGER); CREATE TABLE pages(id INTEGER);
    CREATE TABLE site_settings(key TEXT); CREATE TABLE vjblog_schema_migrations(id INTEGER);
    CREATE TABLE posts(id INTEGER PRIMARY KEY,status TEXT,published_at TEXT,updated_at TEXT);
    INSERT INTO posts VALUES(1,'scheduled','2000-01-01 00:00:00','2025-01-01 00:00:00');`);
  try { await run(root, db); }
  finally { db.close(); rmSync(root, { recursive: true, force: true }); }
}

function launch(root, extra = {}, observe = false) {
  const child = spawn(process.execPath, [...(observe ? ["--import", observer] : []), worker], {
    env: { PATH: process.env.PATH, HOME: process.env.HOME, VJ_ENV: "production", VJBLOG_ROOT: root, ...extra },
    stdio: ["ignore", "pipe", "pipe", ...(observe ? ["pipe"] : [])],
  });
  let stdout = "", stderr = "", events = "";
  child.stdout.on("data", chunk => { stdout += chunk; });
  child.stderr.on("data", chunk => { stderr += chunk; });
  child.stdio[3]?.on("data", chunk => { events += chunk; });
  const exited = new Promise((resolve, reject) => {
    child.once("error", reject);
    child.once("close", (code, signal) => resolve({ code, signal }));
  });
  const bounded = async promise => {
    let timer;
    try {
      return await Promise.race([promise, new Promise((_, reject) => {
        timer = setTimeout(() => reject(new Error(`Worker timeout: ${stdout}\n${stderr}\n${events}`)), 5_000);
      })]);
    } finally { clearTimeout(timer); }
  };
  return { child, exited, bounded, stdout: () => stdout, events: () => events,
    async until(predicate) {
      await bounded(new Promise((resolve, reject) => {
        const poll = setInterval(() => { if (predicate(stdout, events)) { clearInterval(poll); resolve(); } }, 5);
        exited.then(() => {
          clearInterval(poll);
          if (predicate(stdout, events)) resolve();
          else reject(new Error(`Worker exited before expected observation: ${stdout}\n${stderr}`));
        }, error => { clearInterval(poll); reject(error); });
      }));
    },
    async dispose() {
      if (child.exitCode === null && child.signalCode === null) child.kill("SIGKILL");
      await exited;
    } };
}

test("ordinary one-shot process needs no provisioning credentials and closes with validated effects", { timeout: 10_000 }, async () => {
  await fixture(async (root, db) => {
    const child = launch(root);
    try {
      assert.deepEqual(await child.bounded(child.exited), { code: 0, signal: null });
      const lines = child.stdout().trim().split("\n");
      assert.deepEqual(lines.slice(0, 2), ["=== VJ Blog Publish Worker ===", "Root: " + root]);
      assert.deepEqual(JSON.parse(lines[2].slice("[publish-worker] ".length)), { status: "ok", published_count: 1, message: "" });
      assert.equal(lines.length, 3);
      assert.equal(db.prepare("SELECT status FROM posts").get().status, "published");
      db.exec("BEGIN EXCLUSIVE; ROLLBACK");
    } finally { await child.dispose(); }
  });
});

test("missing schema process reports failure and leaves migration ownership intact", { timeout: 10_000 }, async () => {
  await fixture(async (root, db) => {
    const child = launch(root);
    try {
      assert.deepEqual(await child.bounded(child.exited), { code: 1, signal: null });
      assert.match(child.stdout(), /schema is not ready/);
      assert.deepEqual(db.prepare("SELECT name FROM sqlite_master").all(), []);
      db.exec("BEGIN EXCLUSIVE; ROLLBACK");
    } finally { await child.dispose(); }
  }, { migrated: false });
});

test("SIGTERM while ordinary worker sleeps drains cleanly without a later publication", { timeout: 10_000 }, async () => {
  await fixture(async (root, db) => {
    const child = launch(root, { VJBLOG_WORKER_INTERVAL_MS: "60000" });
    try {
      await child.until(stdout => stdout.includes('"published_count":1'));
      db.exec("UPDATE posts SET status='scheduled'");
      assert.equal(child.child.kill("SIGTERM"), true);
      assert.deepEqual(await child.bounded(child.exited), { code: 0, signal: null });
      assert.equal(db.prepare("SELECT status FROM posts").get().status, "scheduled");
      db.exec("BEGIN EXCLUSIVE; ROLLBACK");
    } finally { await child.dispose(); }
  });
});

test("SIGTERM during observed native UPDATE waits for rollback and database close", { timeout: 10_000 }, async () => {
  await fixture(async (root, db) => {
    db.exec(`CREATE TRIGGER slow_publication BEFORE UPDATE ON posts BEGIN
      SELECT (WITH RECURSIVE count(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM count WHERE n<1000000000) SELECT sum(n) FROM count);
      END;`);
    const child = launch(root, {}, true);
    try {
      await child.until((_stdout, events) => events.includes("SQL_STARTED\n"));
      assert.equal(child.child.kill("SIGTERM"), true);
      assert.deepEqual(await child.bounded(child.exited), { code: 0, signal: null });
      assert.deepEqual(child.events().trim().split("\n"), ["DATABASE_CLOSED", "SQL_STARTED", "SQL_RESULT SQLITE_INTERRUPT", "DATABASE_CLOSED"]);
      assert.equal(child.stdout().includes("[publish-worker]"), false);
      assert.deepEqual({ ...db.prepare("SELECT status,updated_at FROM posts").get() },
        { status: "scheduled", updated_at: "2025-01-01 00:00:00" });
      db.exec("BEGIN EXCLUSIVE; ROLLBACK");
    } finally { await child.dispose(); }
  });
});
