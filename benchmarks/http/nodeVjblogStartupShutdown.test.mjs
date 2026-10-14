import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { mkdirSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { test } from "node:test";
import storageOwner from "./nodeVjblogSqliteStorage.cjs";

test("SIGTERM during actual worker readiness drains and closes every startup owner", { timeout: 15_000 }, async () => {
  const root = mkdtempSync(join(tmpdir(), "node-startup-stop-"));
  mkdirSync(join(root, "data"));
  const connection = storageOwner.openConfiguredDatabase(join(root, "data/vjblog.db"));
  try {
    connection.db.exec(`
      CREATE TABLE users(id INTEGER, username TEXT, display_name TEXT, role TEXT);
      CREATE TABLE media(id INTEGER, storage_path TEXT, alt_text TEXT, mime_type TEXT);
      CREATE TABLE posts(id INTEGER, title TEXT, slug TEXT, excerpt TEXT, published_at TEXT,
        created_at TEXT, cover_media_id INTEGER, author_id INTEGER, updated_at TEXT, status TEXT);
      CREATE TABLE pages(id INTEGER);
      CREATE TABLE site_settings(key TEXT, value TEXT);
      CREATE TABLE vjblog_schema_migrations(id INTEGER, version INTEGER);
    `);
  } finally { storageOwner.closeConfiguredDatabase(connection.db, connection.storage); }
  const preload = fileURLToPath(new URL("../../tests/debug/nodeComparatorStartupBarrier.mjs", import.meta.url));
  const server = fileURLToPath(new URL("./nodeVjblogExpressEquivalentServer.mjs", import.meta.url));
  const child = spawn(process.execPath, ["--import", preload, server], {
    env: { ...process.env, VJBLOG_ROOT: root, VJBLOG_NODE_DB_MODE: "workers", VJBLOG_DB_WORKERS: "1",
      VJBLOG_SQLITE_PROFILE: "wal-full-local", VJBLOG_PORT: "0" },
    stdio: ["ignore", "pipe", "pipe", "pipe"],
  });
  const exited = new Promise(resolve => child.once("close", (code, signal) => resolve({ code, signal })));
  let stderr = "", text = "";
  child.stderr.on("data", chunk => { stderr += chunk; });
  child.stdout.resume();
  let readyResolve, readyReject;
  const ready = new Promise((resolve, reject) => { readyResolve = resolve; readyReject = reject; });
  child.once("error", readyReject);
  child.stdio[3].on("data", chunk => { text += chunk; if (text.includes("READY\n")) readyResolve(); });
  exited.then(() => readyReject(new Error("Server exited before startup barrier: " + stderr)));
  let timer;
  const bounded = promise => Promise.race([promise, new Promise((_, reject) => {
    timer = setTimeout(() => reject(new Error("Startup shutdown exceeded five seconds: " + stderr)), 5_000);
  })]).finally(() => clearTimeout(timer));
  try {
    await bounded(ready);
    assert.equal(child.kill("SIGTERM"), true);
    assert.deepEqual(await bounded(exited), { code: 0, signal: null });
    assert.deepEqual(text.trim().split("\n"), ["READY", "POOL_CLOSED", "MAIN_CLOSED"]);
    assert.equal(text.includes("LISTENED"), false);
    assert.match(stderr, /profile=wal-full-local journal=wal synchronous=2/);
  } finally {
    if (child.exitCode === null && child.signalCode === null) child.kill("SIGKILL");
    await exited;
    rmSync(root, { recursive: true, force: true });
  }
});
