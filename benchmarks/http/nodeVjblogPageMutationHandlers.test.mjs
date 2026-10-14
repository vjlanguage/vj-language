import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { after, before, test } from "node:test";
import { registerPageMutationHandlers } from "./nodeVjblogPageMutationHandlers.mjs";

let tempDirectory;
let database;
let routes;

before(() => {
  tempDirectory = mkdtempSync(join(tmpdir(), "vjblog-node-page-mutations-"));
  database = new DatabaseSync(join(tempDirectory, "pages.db"));
  database.exec(`CREATE TABLE pages (
    id INTEGER PRIMARY KEY, title TEXT NOT NULL, slug TEXT NOT NULL UNIQUE, excerpt TEXT NOT NULL DEFAULT '',
    body_source TEXT NOT NULL DEFAULT '', body_html TEXT NOT NULL DEFAULT '', status TEXT NOT NULL DEFAULT 'draft',
    show_in_nav INTEGER NOT NULL DEFAULT 0, nav_order INTEGER NOT NULL DEFAULT 0, nav_label TEXT NOT NULL DEFAULT '',
    cover_media_id INTEGER NOT NULL DEFAULT 0, seo_title TEXT NOT NULL DEFAULT '', seo_description TEXT NOT NULL DEFAULT '',
    created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
  ); INSERT INTO pages (id, title, slug) VALUES (7, 'Existing', 'existing');`);
  routes = new Map();
  const app = Object.fromEntries(["post", "patch", "delete"].map(method => [method,
    (path, handler) => routes.set(`${method} ${path}`, handler)]));
  registerPageMutationHandlers(app, {
    readOne: async (sql, params = []) => database.prepare(sql).get(...params),
    write: async (sql, params = []) => database.prepare(sql).run(...params),
    requireAuthenticatedUser(request, response) {
      if (request.authenticated) return { id: 1, role: "editor" };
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

const form = { title: "  About  ", slug: "about", excerpt: "Excerpt", body_source: "## About\n\nA\nB",
  status: "published", show_in_nav: "1", nav_order: "4", nav_label: "About us", cover_media_id: "0",
  seo_title: "SEO", seo_description: "Description" };

test("page create validates input and writes VJ-compatible form and Markdown fields", async () => {
  assert.equal((await call("post", "/api/v1/admin/pages", { authenticated: false, body: form })).statusCode, 401);
  assert.deepEqual((await call("post", "/api/v1/admin/pages", { body: [] })).body,
    { error: "invalid_request", message: "A JSON object is required." });
  assert.deepEqual((await call("post", "/api/v1/admin/pages", { body: { ...form, title: " " } })).body,
    { error: "validation_error", message: "Title is required." });
  assert.deepEqual((await call("post", "/api/v1/admin/pages", { body: { ...form, slug: "existing" } })).body,
    { error: "validation_error", message: "Slug already in use." });
  const created = await call("post", "/api/v1/admin/pages", { body: form });
  assert.equal(created.statusCode, 201);
  assert.deepEqual(created.body, { page: { id: "8", slug: "about", status: "published" } });
  assert.deepEqual({ ...database.prepare("SELECT title, body_html, show_in_nav, nav_order, nav_label, seo_title FROM pages WHERE id = 8").get() }, {
    title: "About", body_html: "<h2 id=\"about\">About</h2><p>A<br>\nB</p>",
    show_in_nav: 1, nav_order: 4, nav_label: "About us", seo_title: "SEO",
  });
});

test("page update and delete preserve VJ response and missing-page behavior", async () => {
  const updated = await call("patch", "/api/v1/admin/pages/:id", { id: "7", body: { ...form, slug: "updated" } });
  assert.deepEqual(updated.body, { page: { id: "7", slug: "updated", status: "published" } });
  assert.equal((await call("patch", "/api/v1/admin/pages/:id", { id: "7", body: { ...form, slug: "updated" } })).statusCode, 200);
  assert.deepEqual((await call("delete", "/api/v1/admin/pages/:id", { id: "invalid" })).body,
    { error: "not_found", message: "Page not found." });
  assert.deepEqual((await call("delete", "/api/v1/admin/pages/:id", { id: "7" })).body, { ok: true, id: "7" });
  assert.deepEqual((await call("delete", "/api/v1/admin/pages/:id", { id: "7" })).body,
    { error: "not_found", message: "Page not found." });
});
