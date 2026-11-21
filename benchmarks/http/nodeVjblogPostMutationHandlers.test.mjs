import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { after, before, test } from "node:test";
import transactionOwner from "./nodeVjblogTransaction.cjs";
import { registerPostMutationHandlers } from "./nodeVjblogPostMutationHandlers.mjs";

let tempDirectory;
let database;
let routes;

before(() => {
  tempDirectory = mkdtempSync(join(tmpdir(), "vjblog-node-post-mutations-"));
  database = new DatabaseSync(join(tempDirectory, "posts.db"));
  database.exec(`
    CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT NOT NULL, display_name TEXT NOT NULL DEFAULT '');
    CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL);
    CREATE TABLE posts (
      id INTEGER PRIMARY KEY, title TEXT NOT NULL, slug TEXT NOT NULL UNIQUE, excerpt TEXT NOT NULL DEFAULT '',
      body_source TEXT NOT NULL DEFAULT '', body_html TEXT NOT NULL DEFAULT '', status TEXT NOT NULL DEFAULT 'draft',
      cover_media_id INTEGER, seo_title TEXT NOT NULL DEFAULT '', seo_description TEXT NOT NULL DEFAULT '',
      author_id INTEGER, published_at TEXT, updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
    );
    CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY);
    CREATE TABLE post_categories (post_id INTEGER NOT NULL, category_id INTEGER NOT NULL, PRIMARY KEY(post_id, category_id));
    CREATE TABLE post_tags (post_id INTEGER NOT NULL, tag_id INTEGER NOT NULL, PRIMARY KEY(post_id, tag_id));
    CREATE TABLE post_revisions (
      id INTEGER PRIMARY KEY, post_id INTEGER NOT NULL, title TEXT NOT NULL DEFAULT '', slug TEXT NOT NULL DEFAULT '',
      excerpt TEXT NOT NULL DEFAULT '', body_source TEXT NOT NULL DEFAULT '', body_html TEXT NOT NULL DEFAULT '',
      status TEXT NOT NULL DEFAULT 'draft', cover_media_id INTEGER NOT NULL DEFAULT 0, seo_title TEXT NOT NULL DEFAULT '',
      seo_description TEXT NOT NULL DEFAULT '', published_at TEXT NOT NULL DEFAULT '', category_ids_csv TEXT NOT NULL DEFAULT '',
      tag_ids_csv TEXT NOT NULL DEFAULT '', editor_user_id INTEGER NOT NULL DEFAULT 0, editor_username TEXT NOT NULL DEFAULT '',
      editor_display_name TEXT NOT NULL DEFAULT '', previous_status TEXT, created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
    );
    INSERT INTO users VALUES (1, 'admin', 'Administrator');
    INSERT INTO users VALUES (2, 'editor', 'Editor');
    INSERT INTO media VALUES (3, 'media/cover.png');
    INSERT INTO posts (id, title, slug) VALUES (9, 'Existing', 'existing');
  `);
  routes = new Map();
  const app = Object.fromEntries(["post", "patch", "delete"].map(method => [method,
    (path, handler) => routes.set(`${method} ${path}`, handler)]));
  registerPostMutationHandlers(app, {
    transaction: async steps => transactionOwner.runTransactionBatch(database, steps),
    withTransaction: async callback => {
      database.exec("BEGIN IMMEDIATE");
      try {
        const result = await callback({
          get: (sql, params) => database.prepare(sql).get(...params),
          run: (sql, params) => database.prepare(sql).run(...params),
        });
        database.exec("COMMIT");
        return result;
      } catch (error) {
        database.exec("ROLLBACK");
        throw error;
      }
    },
    readOne: async (sql, params = []) => database.prepare(sql).get(...params),
    write: async (sql, params = []) => database.prepare(sql).run(...params),
    requireAuthenticatedUser(request, response) {
      if (request.authenticated) return { id: 2, role: "editor" };
      response.status(401).json({ error: "unauthorized", message: "Authentication required." });
      return null;
    },
  });
  assert.equal(routes.size, 3);
});

after(() => {
  database?.close();
  if (tempDirectory) rmSync(tempDirectory, { recursive: true, force: true });
});

function response() {
  return { statusCode: 200, body: undefined,
    status(code) { this.statusCode = code; return this; },
    json(value) { this.body = value; return this; } };
}

async function call(method, path, { id, body, authenticated = true } = {}) {
  const result = response();
  const handler = routes.get(`${method} ${path}`);
  assert.ok(handler);
  await handler({ params: { id }, body, authenticated }, result);
  return result;
}

const postForm = { title: "Hello & Good?", excerpt: " ", body_source: "# Intro\n\nA **bold** [link](https://example.test) ![alt](image.png)\n\n<!--more-->\nIgnore this", status: "published", published_at: "2026-09-28T10:00:00Z", cover_media_id: "3", category_ids: [4, 5], tag_ids: [6], seo_title: "SEO" };

test("post create validates normalized records and writes content, taxonomy, and revision", async () => {
  assert.equal((await call("post", "/api/v1/admin/posts", { authenticated: false, body: postForm })).statusCode, 401);
  assert.deepEqual((await call("post", "/api/v1/admin/posts", { body: [] })).body,
    { error: "invalid_request", message: "A JSON object is required." });
  assert.deepEqual((await call("post", "/api/v1/admin/posts", { body: { ...postForm, cover_media_id: "999" } })).body,
    { error: "validation_error", message: "Cover media id does not exist in the media library." });
  assert.deepEqual((await call("post", "/api/v1/admin/posts", { body: { ...postForm, status: "scheduled", published_at: "" } })).body,
    { error: "validation_error", message: "Scheduled posts require a publish timestamp." });
  assert.deepEqual((await call("post", "/api/v1/admin/posts", { body: { ...postForm, slug: "existing" } })).body,
    { error: "validation_error", message: "Slug is already in use. Choose another." });
  const created = await call("post", "/api/v1/admin/posts", { body: postForm });
  assert.equal(created.statusCode, 201);
  assert.deepEqual(created.body, { post: { id: "10", slug: "hello-and-good", status: "published" } });
  assert.deepEqual({ ...database.prepare("SELECT excerpt, body_html, author_id, published_at FROM posts WHERE id = 10").get() }, {
    excerpt: "Intro A bold link alt", body_html: "<h1 id=\"intro\">Intro</h1><p>A <strong>bold</strong> <a href=\"https://example.test\" target=\"_blank\" rel=\"noreferrer\">link</a> <img src=\"image.png\" alt=\"alt\" loading=\"lazy\" decoding=\"async\"></p><p>Ignore this</p>",
    author_id: 1, published_at: "2026-09-28T10:00:00Z",
  });
  assert.equal(Number(database.prepare("SELECT COUNT(*) AS count FROM post_categories WHERE post_id = 10").get().count), 2);
  assert.equal(Number(database.prepare("SELECT COUNT(*) AS count FROM post_tags WHERE post_id = 10").get().count), 1);
  assert.deepEqual({ ...database.prepare("SELECT category_ids_csv, tag_ids_csv, editor_user_id, editor_username FROM post_revisions WHERE post_id = 10").get() }, {
    category_ids_csv: "4,5", tag_ids_csv: "6", editor_user_id: 2, editor_username: "editor",
  });
});

test("post update replaces taxonomy and delete detaches all associations", async () => {
  database.prepare("UPDATE posts SET status = 'published' WHERE id = 9").run();
  const updated = await call("patch", "/api/v1/admin/posts/:id", { id: "9", body: { ...postForm, title: "Updated", slug: "updated", status: "draft", category_ids: [8], tag_ids: [] } });
  const version = database.prepare("SELECT updated_at FROM posts WHERE id = 9").get().updated_at;
  assert.match(version, /^\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}$/);
  assert.deepEqual(updated.body, { post: { id: "9", slug: "updated", status: "draft", updated_at: version } });
  const stale = await call("patch", "/api/v1/admin/posts/:id", {
    id: "9", body: { ...postForm, slug: "stale-edit", expected_updated_at: "2000-01-01 00:00:00.000" },
  });
  assert.equal(stale.statusCode, 409);
  assert.equal(stale.body.error, "content_conflict");
  const revisions = database.prepare("SELECT previous_status FROM post_revisions WHERE post_id = 9").all();
  assert.deepEqual(revisions.map(row => row.previous_status), ["published"]);
  assert.equal(database.prepare("SELECT published_at FROM posts WHERE id = 9").get().published_at, null);
  assert.deepEqual((await call("delete", "/api/v1/admin/posts/:id", { id: "invalid" })).body,
    { error: "not_found", message: "Post not found." });
  assert.deepEqual((await call("delete", "/api/v1/admin/posts/:id", { id: "9" })).body, { ok: true, id: "9" });
  assert.equal(Number(database.prepare("SELECT COUNT(*) AS count FROM post_categories WHERE post_id = 9").get().count), 0);
  assert.equal(Number(database.prepare("SELECT COUNT(*) AS count FROM post_tags WHERE post_id = 9").get().count), 0);
});
