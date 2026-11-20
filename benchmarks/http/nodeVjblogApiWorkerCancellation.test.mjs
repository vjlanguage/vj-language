import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { DatabaseSync } from "node:sqlite";
import { mkdtempSync, mkdirSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { setTimeout as delay } from "node:timers/promises";
import { test } from "node:test";
import bcrypt from "bcryptjs";

function seed(root) {
  mkdirSync(join(root, "data"), { recursive: true });
  const db = new DatabaseSync(join(root, "data/vjblog.db"));
  db.exec(`CREATE TABLE users(id INTEGER PRIMARY KEY,username TEXT,display_name TEXT,role TEXT,password_hash TEXT,bio TEXT DEFAULT '',website_url TEXT DEFAULT '',github_url TEXT DEFAULT '',x_url TEXT DEFAULT '',avatar_media_id INTEGER DEFAULT 0,is_active INTEGER DEFAULT 1,auth_version INTEGER DEFAULT 0);
    CREATE TABLE media(id INTEGER PRIMARY KEY,storage_path TEXT,alt_text TEXT,mime_type TEXT,original_name TEXT,size_bytes INTEGER DEFAULT 0,caption TEXT DEFAULT '');
    CREATE TABLE posts(id INTEGER PRIMARY KEY,title TEXT,slug TEXT,excerpt TEXT,published_at TEXT,created_at TEXT,cover_media_id INTEGER,author_id INTEGER,updated_at TEXT,status TEXT,body_source TEXT DEFAULT '',body_html TEXT DEFAULT '',seo_title TEXT DEFAULT '',seo_description TEXT DEFAULT '');
    CREATE TABLE pages(id INTEGER PRIMARY KEY); CREATE TABLE site_settings(key TEXT,value TEXT); CREATE TABLE categories(id INTEGER PRIMARY KEY,name TEXT,slug TEXT UNIQUE,description TEXT); CREATE TABLE tags(id INTEGER PRIMARY KEY,name TEXT,slug TEXT UNIQUE); CREATE TABLE post_categories(post_id INTEGER,category_id INTEGER); CREATE TABLE post_tags(post_id INTEGER,tag_id INTEGER); CREATE TABLE post_revisions(id INTEGER PRIMARY KEY,post_id INTEGER,cover_media_id INTEGER DEFAULT 0); CREATE TABLE page_revisions(id INTEGER PRIMARY KEY,cover_media_id INTEGER DEFAULT 0);
    CREATE TABLE refresh_tokens(id INTEGER PRIMARY KEY,token_hash TEXT UNIQUE,family_id TEXT,user_id INTEGER,expires_at TEXT,used_at TEXT DEFAULT '',revoked_at TEXT DEFAULT '',replaced_by_hash TEXT DEFAULT '',created_ip TEXT,user_agent TEXT); CREATE TABLE vjblog_schema_migrations(id INTEGER,version INTEGER);
    INSERT INTO site_settings VALUES('site_title','Cancellation fixture'); INSERT INTO vjblog_schema_migrations VALUES(1,1); INSERT INTO posts VALUES(1,'Due','due','', '2000-01-01','2025-01-01',0,1,'2025-01-01','scheduled','','','','');`);
  db.prepare("INSERT INTO users(id,username,display_name,role,password_hash) VALUES(1,'admin','Admin','admin',?)").run(bcrypt.hashSync("admin", 4));
  return db;
}

function launch(script, root, observer = false, observerFile = "nodeBlogNativeObserver.mjs") {
  const args = [...(observer ? ["--import", fileURLToPath(new URL(`../../tests/debug/${observerFile}`, import.meta.url))] : []), script];
  const child = spawn(process.execPath, args, { env: { ...process.env, VJBLOG_ROOT: root, VJBLOG_PORT: "0", VJ_ENV: "test", VJBLOG_SQLITE_PROFILE: "rollback-full", VJBLOG_WORKER_INTERVAL_MS: "60000" }, stdio: ["ignore", "pipe", "pipe", ...(observer ? ["pipe"] : [])] });
  let stdout = "", stderr = "", observed = "";
  child.stdout.on("data", chunk => { stdout += chunk; }); child.stderr.on("data", chunk => { stderr += chunk; }); child.stdio[3]?.on("data", chunk => { observed += chunk; });
  const exited = new Promise(resolve => child.once("close", (code, signal) => resolve({ code, signal })));
  return { child, exited, stdout: () => stdout, stderr: () => stderr, observed: () => observed };
}

async function waitFor(predicate, state, timeout = 7000) {
  const end = Date.now() + timeout;
  while (!predicate()) { if (Date.now() >= end) throw new Error(`timeout waiting for ${state}`); await delay(5); }
}

test("API observes rollback after SIGTERM cancels an active publication worker", { timeout: 30_000 }, async () => {
  const resultPath = process.env.VJBLOG_API_WORKER_CANCEL_RESULT;
  const root = mkdtempSync(join(tmpdir(), "vjblog-api-worker-cancel-"));
  const db = seed(root);
  db.exec("CREATE TRIGGER slow_publication BEFORE UPDATE ON posts BEGIN SELECT (WITH RECURSIVE counter(n) AS (SELECT 1 UNION ALL SELECT n+1 FROM counter WHERE n<1000000000) SELECT sum(n) FROM counter); END;");
  const api = launch(fileURLToPath(new URL("./nodeVjblogExpressEquivalentServer.mjs", import.meta.url)), root, true);
  let worker;
  let record = { status: "failed" };
  try {
    await waitFor(() => /LISTENING (\d+)/.test(api.observed()), "API readiness");
    const port = Number(api.observed().match(/LISTENING (\d+)/)[1]);
    const login = await fetch(`http://127.0.0.1:${port}/api/auth/login`, { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify({ username: "admin", password: "admin" }) });
    assert.equal(login.status, 200); const token = (await login.json()).access_token;
    worker = launch(fileURLToPath(new URL("./nodeVjblogPublishWorker.mjs", import.meta.url)), root, true, "nodePublicationNativeObserver.mjs");
    await waitFor(() => worker.observed().includes("SQL_STARTED\n"), "worker SQL start");
    assert.equal(worker.child.kill("SIGTERM"), true);
    assert.deepEqual(await worker.exited, { code: 0, signal: null });
    const view = await fetch(`http://127.0.0.1:${port}/api/v1/admin/posts`, { headers: { authorization: `Bearer ${token}`, "x-request-id": "cancel-observation" } });
    assert.equal(view.status, 200);
    assert.equal(view.headers.get("x-request-id"), "cancel-observation");
    assert.match(view.headers.get("content-type") ?? "", /^application\/json\b/);
    const body = await view.json();
    assert.ok(Array.isArray(body.items));
    const post = body.items.find(item => item.slug === "due");
    db.exec("BEGIN EXCLUSIVE"); db.exec("ROLLBACK");
    record = { status: "passed-scoped", workerExit: { code: 0, signal: null }, workerCompletedResult: worker.stdout().includes('"published_count"'), apiStatus: post?.status, apiResponse: { status: view.status, requestId: view.headers.get("x-request-id"), contentType: view.headers.get("content-type"), itemCount: body.items.length }, databaseStatus: db.prepare("SELECT status FROM posts WHERE id=1").get().status, exclusiveLockRecovered: true, workerEvents: worker.observed() };
    assert.equal(record.workerCompletedResult, false); assert.equal(record.apiStatus, "scheduled"); assert.equal(record.databaseStatus, "scheduled");
  } finally {
    if (worker?.child.exitCode === null && worker?.child.signalCode === null) worker.child.kill("SIGKILL");
    if (api.child.exitCode === null && api.child.signalCode === null) api.child.kill("SIGTERM");
    await Promise.allSettled([worker?.exited, api.exited]);
    db.close();
    if (resultPath) { const { writeFileSync } = await import("node:fs"); writeFileSync(resultPath, JSON.stringify(record, null, 2) + "\n"); }
    rmSync(root, { recursive: true, force: true });
  }
});
