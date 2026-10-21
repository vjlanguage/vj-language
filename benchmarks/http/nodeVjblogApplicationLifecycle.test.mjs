import assert from "node:assert/strict";
import { test } from "node:test";
import { spawn } from "node:child_process";
import { DatabaseSync } from "node:sqlite";
import { mkdtempSync, mkdirSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { request as httpRequest } from "node:http";
import { connect } from "node:net";
import { setTimeout as delay } from "node:timers/promises";
import bcrypt from "bcryptjs";

async function fixture(run, longRead = false, fatalDuringDrain = false) {
  const root = mkdtempSync(join(tmpdir(), "blog-app-lifecycle-"));
  for (const name of ["data"]) mkdirSync(join(root, name), { recursive: true });
  const filename = join(root, "data/vjblog.db"), db = new DatabaseSync(filename);
  db.exec(`
    CREATE TABLE users(id INTEGER PRIMARY KEY, username TEXT, display_name TEXT, role TEXT, password_hash TEXT,
      bio TEXT DEFAULT '', website_url TEXT DEFAULT '', github_url TEXT DEFAULT '', x_url TEXT DEFAULT '',
      avatar_media_id INTEGER DEFAULT 0, is_active INTEGER DEFAULT 1, auth_version INTEGER DEFAULT 0);
    CREATE TABLE media(id INTEGER PRIMARY KEY, storage_path TEXT, alt_text TEXT, mime_type TEXT);
    CREATE TABLE posts(id INTEGER PRIMARY KEY, title TEXT, slug TEXT, excerpt TEXT, published_at TEXT,
      created_at TEXT, cover_media_id INTEGER, author_id INTEGER, updated_at TEXT, status TEXT);
    CREATE TABLE pages(id INTEGER PRIMARY KEY);
    CREATE TABLE site_settings(key TEXT, value TEXT);
    CREATE TABLE categories(id INTEGER PRIMARY KEY, name TEXT, slug TEXT UNIQUE, description TEXT);
    CREATE TABLE refresh_tokens(id INTEGER PRIMARY KEY, token_hash TEXT UNIQUE, family_id TEXT, user_id INTEGER,
      expires_at TEXT, used_at TEXT DEFAULT '', revoked_at TEXT DEFAULT '', replaced_by_hash TEXT DEFAULT '',
      created_ip TEXT, user_agent TEXT);
    CREATE TABLE vjblog_schema_migrations(id INTEGER, version INTEGER);
    INSERT INTO site_settings VALUES('site_title','Fixture');
    INSERT INTO vjblog_schema_migrations VALUES(1,1);
    INSERT INTO posts VALUES(1,'Title','title','Excerpt',NULL,'2025-01-01',NULL,1,'2025-01-01','published');
  `);
  db.prepare("INSERT INTO users(id,username,display_name,role,password_hash) VALUES(1,'admin','Admin','admin',?)").run(bcrypt.hashSync("correct-horse", 4));
  const child = spawn(process.execPath, ["--import", fileURLToPath(new URL("../../tests/debug/nodeBlogNativeObserver.mjs", import.meta.url)),
    ...(fatalDuringDrain ? ["--import", fileURLToPath(new URL("../../tests/debug/nodeComparatorFatalDuringDrain.mjs", import.meta.url))] : []),
    fileURLToPath(new URL("./nodeVjblogExpressEquivalentServer.mjs", import.meta.url))], {
    env: { ...process.env, VJBLOG_ROOT: root, VJBLOG_PORT: "0", VJ_ENV: "test", VJBLOG_SQLITE_PROFILE: "rollback-full" },
    stdio: ["ignore", "pipe", "pipe", "pipe"],
  });
  let observed = "", stderr = "";
  child.stdout.resume(); child.stderr.on("data", chunk => { stderr += chunk; });
  child.stdio[3].on("data", chunk => { observed += chunk; });
  const exited = new Promise(resolve => child.once("close", (code, signal) => resolve({ code, signal })));
  let spawnError; child.once("error", error => { spawnError = error; });
  const wait = async pattern => {
    const end = Date.now() + 5000;
    while (!pattern.test(observed)) {
      if (spawnError) throw spawnError;
      if (child.exitCode !== null || child.signalCode !== null || Date.now() >= end) {
        throw new Error(`Child observation missing ${pattern}: ${observed}\n${stderr}`);
      }
      await delay(5);
    }
    return observed.match(pattern);
  };
  try {
    const port = Number((await wait(/LISTENING (\d+)/))[1]);
    if (longRead) db.exec(`ALTER TABLE posts RENAME TO post_data;
      CREATE VIEW posts AS SELECT id,
      (WITH RECURSIVE count(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM count WHERE n<${typeof longRead === "number" ? longRead : 1000000000}) SELECT sum(n) FROM count) AS title,
      slug, excerpt, published_at, created_at, cover_media_id, author_id, updated_at, status FROM post_data`);
    await run({ port, child, db, wait, exited, observed: () => observed });
    if (child.exitCode === null && child.signalCode === null) child.kill("SIGTERM");
    const outcome = await Promise.race([exited, delay(5000, undefined, { ref: false }).then(() => { throw new Error("Application close timed out"); })]);
    assert.deepEqual(outcome, { code: fatalDuringDrain ? 1 : 0, signal: null });
    assert.match(observed, /DATABASE_CLOSED/);
    if (fatalDuringDrain) assert.match(stderr, /Injected fatal listener failure during drain/);
  } finally {
    if (child.exitCode === null && child.signalCode === null) child.kill("SIGKILL");
    await exited; db.close(); rmSync(root, { recursive: true, force: true });
  }
}
async function jsonRequest(port, path, { method = "GET", body, token } = {}) {
  const response = await fetch(`http://127.0.0.1:${port}${path}`, {
    method, headers: { "x-request-id": "fixture-request", ...(body ? { "content-type": "application/json" } : {}),
      ...(token ? { authorization: `Bearer ${token}` } : {}) },
    body: body ? JSON.stringify(body) : undefined, signal: AbortSignal.timeout(5000),
  });
  assert.equal(response.headers.get("x-request-id"), "fixture-request");
  assert.match(response.headers.get("content-type"), /^application\/json/);
  return { status: response.status, body: await response.json() };
}
function activeRead(port, respond = response => response.resume()) {
  const request = httpRequest({ host: "127.0.0.1", port, path: "/api/posts", agent: false,
    headers: { "x-request-id": "drain-read" } }, respond);
  request.on("error", () => {}); request.end(); return request;
}

test("ordinary Blog app reads, authenticates and persists mutation through the unified owner", { timeout: 15_000 }, async () => {
  await fixture(async ({ port, db }) => {
    const health = await jsonRequest(port, "/health"); assert.equal(health.status, 200); assert.equal(health.body.status, "ok");
    const metadata = await jsonRequest(port, "/api/metadata"); assert.equal(metadata.status, 200); assert.equal(metadata.body.site_title, "Fixture");
    const login = await jsonRequest(port, "/api/auth/login", { method: "POST", body: { username: "admin", password: "correct-horse" } });
    assert.equal(login.status, 200); assert.ok(login.body.access_token); assert.ok(login.body.refresh_token);
    assert.equal(db.prepare("SELECT count(*) AS n FROM refresh_tokens").get().n, 1);
    const token = login.body.access_token;
    const session = await jsonRequest(port, "/api/auth/session", { token }); assert.equal(session.status, 200); assert.equal(session.body.user.id, "1");
    const created = await jsonRequest(port, "/api/v1/admin/categories", { method: "POST", token,
      body: { name: "Category", slug: "category", description: "Persisted" } });
    assert.equal(created.status, 201); assert.deepEqual(created.body.item, { id: "1", name: "Category", slug: "category", description: "Persisted" });
    assert.deepEqual({ ...db.prepare("SELECT name,slug,description FROM categories WHERE id=1").get() },
      { name: "Category", slug: "category", description: "Persisted" });
    const updated = await jsonRequest(port, "/api/v1/admin/categories/1", { method: "PATCH", token,
      body: { name: "Changed", slug: "changed", description: "Updated" } });
    assert.equal(updated.status, 200); assert.equal(db.prepare("SELECT name FROM categories WHERE id=1").get().name, "Changed");
  });
});

test("HTTP disconnect interrupts observed native Blog read and subsequent requests succeed", { timeout: 15_000 }, async () => {
  await fixture(async ({ port, wait }) => {
    const request = activeRead(port);
    try {
      await wait(/SQL_STARTED/); request.destroy(); await wait(/SQL_RESULT SQLITE_INTERRUPT/);
      const result = await jsonRequest(port, "/api/metadata"); assert.equal(result.status, 200); assert.equal(result.body.site_title, "Fixture");
    } finally { request.destroy(); }
  }, true);
});

async function listenerRefused(port) {
  const deadline = Date.now() + 5000;
  while (Date.now() < deadline) {
    const refused = await new Promise((resolve, reject) => {
      const socket = connect({ host: "127.0.0.1", port });
      socket.once("connect", () => { socket.destroy(); resolve(false); });
      socket.once("error", error => error.code === "ECONNREFUSED" ? resolve(true) : reject(error));
    });
    if (refused) return;
    await delay(5);
  }
  throw new Error("Listener still accepts during drain");
}

test("client disconnect during SIGTERM drain interrupts native work and closes handles", { timeout: 15_000 }, async () => {
  await fixture(async ({ port, child, wait }) => {
    const request = activeRead(port);
    try {
      await wait(/SQL_STARTED/); child.kill("SIGTERM"); await listenerRefused(port);
      request.destroy(); await wait(/SQL_RESULT SQLITE_INTERRUPT/);
    } finally { request.destroy(); }
  }, true);
});

test("SIGTERM drains an observed finite Blog query and delivers its complete response", { timeout: 15_000 }, async () => {
  await fixture(async ({ port, child, wait, observed }) => {
    let settle, fail;
    const completed = new Promise((resolve, reject) => { settle = resolve; fail = reject; });
    const request = activeRead(port, response => {
      let body = "";
      response.setEncoding("utf8"); response.on("data", chunk => { body += chunk; });
      response.once("error", fail);
      response.once("end", () => settle({ status: response.statusCode, headers: response.headers, body: JSON.parse(body) }));
    });
    request.once("error", fail);
    try {
      await wait(/SQL_STARTED/);
      assert.doesNotMatch(observed(), /SQL_RESULT/);
      child.kill("SIGTERM"); await listenerRefused(port);
      const result = await completed;
      assert.equal(result.status, 200);
      assert.equal(result.headers["x-request-id"], "drain-read");
      assert.match(result.headers["content-type"], /^application\/json/);
      assert.equal(result.body.items.length, 1);
      assert.equal(result.body.items[0].title, 200000010000000);
      await wait(/SQL_RESULT ok/);
      assert.doesNotMatch(observed(), /SQL_RESULT SQLITE_INTERRUPT/);
    } finally { request.destroy(); }
  }, 20000000);
});

test("fatal listener error escalates an existing graceful drain and fails after native close", { timeout: 15_000 }, async () => {
  await fixture(async ({ port, child, wait }) => {
    const request = activeRead(port);
    try {
      await wait(/SQL_STARTED/); child.kill("SIGTERM"); await listenerRefused(port);
      child.kill("SIGUSR2"); await wait(/SQL_RESULT SQLITE_INTERRUPT/);
    } finally { request.destroy(); }
  }, true, true);
});
