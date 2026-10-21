import assert from "node:assert/strict";
import { test } from "node:test";
import { spawn } from "node:child_process";
import { DatabaseSync } from "node:sqlite";
import { mkdtempSync, mkdirSync, readFileSync, readdirSync, statSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { request as httpRequest } from "node:http";
import { Socket } from "node:net";
import { setTimeout as delay } from "node:timers/promises";
import bcrypt from "bcryptjs";

function seed(root) {
  mkdirSync(join(root, "data"), { recursive: true });
  const db = new DatabaseSync(join(root, "data/vjblog.db"));
  db.exec(`
    CREATE TABLE users(id INTEGER PRIMARY KEY, username TEXT, display_name TEXT, role TEXT, password_hash TEXT,
      bio TEXT DEFAULT '', website_url TEXT DEFAULT '', github_url TEXT DEFAULT '', x_url TEXT DEFAULT '',
      avatar_media_id INTEGER DEFAULT 0, is_active INTEGER DEFAULT 1, auth_version INTEGER DEFAULT 0);
    CREATE TABLE media(id INTEGER PRIMARY KEY, storage_path TEXT, original_name TEXT, mime_type TEXT,
      size_bytes INTEGER, alt_text TEXT, created_at TEXT DEFAULT CURRENT_TIMESTAMP);
    CREATE TABLE posts(id INTEGER PRIMARY KEY, title TEXT, slug TEXT, excerpt TEXT, published_at TEXT,
      created_at TEXT, cover_media_id INTEGER, author_id INTEGER, updated_at TEXT, status TEXT);
    CREATE TABLE pages(id INTEGER PRIMARY KEY, cover_media_id INTEGER DEFAULT 0, updated_at TEXT);
    CREATE TABLE site_settings(key TEXT, value TEXT, updated_at TEXT);
    CREATE TABLE categories(id INTEGER PRIMARY KEY, name TEXT, slug TEXT UNIQUE, description TEXT);
    CREATE TABLE tags(id INTEGER PRIMARY KEY, name TEXT, slug TEXT UNIQUE);
    CREATE TABLE post_categories(post_id INTEGER, category_id INTEGER);
    CREATE TABLE post_tags(post_id INTEGER, tag_id INTEGER);
    CREATE TABLE post_revisions(id INTEGER PRIMARY KEY, cover_media_id INTEGER DEFAULT 0);
    CREATE TABLE page_revisions(id INTEGER PRIMARY KEY, cover_media_id INTEGER DEFAULT 0);
    CREATE TABLE refresh_tokens(id INTEGER PRIMARY KEY, token_hash TEXT UNIQUE, family_id TEXT, user_id INTEGER,
      expires_at TEXT, used_at TEXT DEFAULT '', revoked_at TEXT DEFAULT '', replaced_by_hash TEXT DEFAULT '',
      created_ip TEXT, user_agent TEXT);
    CREATE TABLE vjblog_schema_migrations(id INTEGER, version INTEGER);
    INSERT INTO site_settings(key,value) VALUES('site_title','Upload cancellation fixture');
    INSERT INTO vjblog_schema_migrations VALUES(1,1);
    INSERT INTO posts VALUES(1,'Title','title','Excerpt',NULL,'2025-01-01',0,1,'2025-01-01','published');
  `);
  db.prepare("INSERT INTO users(id,username,display_name,role,password_hash) VALUES(1,'admin','Admin','admin',?)")
    .run(bcrypt.hashSync("admin", 4));
  return db;
}

function snapshot(root, db) {
  const rows = db.prepare("SELECT id,storage_path,original_name,mime_type,size_bytes,alt_text FROM media ORDER BY id").all();
  const files = [];
  function visit(directory) {
    for (const name of readdirSync(directory).sort()) {
      const path = join(directory, name), relative = path.slice(root.length + 1);
      const info = statSync(path);
      if (info.isDirectory()) visit(path);
      else files.push({ path: relative, size: info.size, bytes: readFileSync(path).toString("base64") });
    }
  }
  visit(root);
  return { media: rows, files: files.filter(item => !/\.db(-wal|-shm)?$/.test(item.path)) };
}

async function json(port, path, options = {}) {
  const response = await fetch(`http://127.0.0.1:${port}${path}`, {
    ...options, headers: { ...(options.body ? { "content-type": "application/json" } : {}), ...(options.headers ?? {}) },
  });
  return { status: response.status, body: await response.json() };
}

test("client cancellation during media upload releases the database and leaves no side effects", { timeout: 30_000 }, async () => {
  const resultPath = process.env.VJBLOG_UPLOAD_CANCEL_RESULT;
  const root = mkdtempSync(join(tmpdir(), "vjblog-node-upload-cancel-"));
  const db = seed(root);
  db.exec("CREATE TRIGGER pending_media_insert BEFORE INSERT ON media BEGIN SELECT (WITH RECURSIVE counter(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM counter WHERE n<20000000) SELECT sum(n) FROM counter); END;");
  const child = spawn(process.execPath, ["--import", fileURLToPath(new URL("../../tests/debug/nodeBlogNativeObserver.mjs", import.meta.url)), fileURLToPath(new URL("./nodeVjblogExpressEquivalentServer.mjs", import.meta.url))], {
    env: { ...process.env, VJBLOG_ROOT: root, VJBLOG_PORT: "0", VJ_ENV: "test", VJBLOG_SQLITE_PROFILE: "rollback-full" },
    stdio: ["ignore", "pipe", "pipe", "pipe"],
  });
  let output = "", stderr = "", observed = "";
  child.stdout.on("data", chunk => { output += chunk; });
  child.stderr.on("data", chunk => { stderr += chunk; });
  child.stdio[3].on("data", chunk => { observed += chunk; });
  const exited = new Promise(resolve => child.once("close", (code, signal) => resolve({ code, signal })));
  const wait = async pattern => { const end = Date.now() + 7000; while (!pattern.test(observed)) { if (Date.now() >= end || child.exitCode !== null) throw new Error(`missing ${pattern}: ${observed}\n${output}\n${stderr}`); await delay(5); } return observed.match(pattern); };
  let record = { status: "failed" };
  try {
    const port = Number((await wait(/LISTENING (\d+)/))[1]);
    const health = await json(port, "/health"); assert.equal(health.status, 200); assert.equal(health.body.status, "ok");
    const login = await json(port, "/api/auth/login", { method: "POST", body: JSON.stringify({ username: "admin", password: "admin" }) });
    assert.equal(login.status, 200); const token = login.body.access_token;
    const before = snapshot(root, db);
    const boundary = "vj-upload-cancel-probe";
    const body = Buffer.concat([Buffer.from(`--${boundary}\r\nContent-Disposition: form-data; name="file"; filename="cancel-probe.png"\r\nContent-Type: image/png\r\n\r\n`), Buffer.from("PNG"), Buffer.from(`\r\n--${boundary}--\r\n`)]);
    const socket = new Socket();
    await new Promise((resolve, reject) => { socket.once("connect", resolve); socket.once("error", reject); socket.connect(port, "127.0.0.1"); });
    socket.write(Buffer.concat([Buffer.from(`POST /api/v1/admin/media HTTP/1.1\r\nHost: 127.0.0.1:${port}\r\nContent-Type: multipart/form-data; boundary=${boundary}\r\nContent-Length: ${body.length}\r\nConnection: close\r\nAuthorization: Bearer ${token}\r\n\r\n`), body]));
    let busy = 0, probes = [], deadline = Date.now() + 15_000;
    while (busy < 3) {
      assert.ok(Date.now() < deadline, "missing pending media INSERT");
      try { db.exec("BEGIN IMMEDIATE"); db.exec("ROLLBACK"); busy = 0; }
      catch (error) { if (error.code !== "ERR_SQLITE_BUSY" && !/locked|busy/i.test(error.message)) throw error; busy += 1; }
      probes.push(busy); await delay(20);
    }
    socket.destroy();
    while (Date.now() < deadline) { try { db.exec("BEGIN IMMEDIATE"); db.exec("ROLLBACK"); break; } catch { await delay(20); } }
    await delay(200);
    child.kill("SIGTERM"); assert.deepEqual(await exited, { code: 0, signal: null });
    const after = snapshot(root, db);
    record = { status: "passed-scoped", busyProbes: probes, dbUnchanged: JSON.stringify(before.media) === JSON.stringify(after.media), filesUnchanged: JSON.stringify(before.files) === JSON.stringify(after.files), stdout: output, stderr };
    assert.equal(record.dbUnchanged, true); assert.equal(record.filesUnchanged, true);
  } finally {
    if (child.exitCode === null && child.signalCode === null) child.kill("SIGKILL");
    if (child.exitCode === null && child.signalCode === null) await exited;
    db.close();
    if (resultPath) { const { writeFileSync } = await import("node:fs"); writeFileSync(resultPath, JSON.stringify(record, null, 2) + "\n"); }
    rmSync(root, { recursive: true, force: true });
  }
});
