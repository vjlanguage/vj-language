import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { after, before, test } from "node:test";
import { registerTaxonomyMutationHandlers } from "./nodeVjblogTaxonomyMutationHandlers.mjs";

let tempDirectory;
let database;
let routes;

before(() => {
  tempDirectory = mkdtempSync(join(tmpdir(), "vjblog-node-taxonomy-mutations-"));
  database = new DatabaseSync(join(tempDirectory, "taxonomy.db"));
  database.exec(`
    CREATE TABLE categories (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, slug TEXT NOT NULL UNIQUE, description TEXT NOT NULL DEFAULT '');
    CREATE TABLE tags (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, slug TEXT NOT NULL UNIQUE);
    CREATE TABLE post_categories (post_id INTEGER NOT NULL, category_id INTEGER NOT NULL);
    CREATE TABLE post_tags (post_id INTEGER NOT NULL, tag_id INTEGER NOT NULL);
    INSERT INTO categories VALUES (4, 'News', 'news', 'Current events');
    INSERT INTO tags VALUES (5, 'Featured', 'featured');
    INSERT INTO post_categories VALUES (20, 4);
    INSERT INTO post_tags VALUES (20, 5);
  `);
  routes = new Map();
  const app = Object.fromEntries(["post", "patch", "delete"].map(method => [method, (path, handler) => routes.set(`${method} ${path}`, handler)]));
  registerTaxonomyMutationHandlers(app, {
    readOne: async (sql, params = []) => database.prepare(sql).get(...params),
    write: async (sql, params = []) => database.prepare(sql).run(...params),
    requireAuthenticatedUser(request, response) {
      if (request.get("authorization") === "Bearer valid") return { id: 1, role: "admin" };
      response.status(401).json({ error: "unauthorized", message: "Authentication required." });
      return null;
    },
  });
  assert.equal(routes.size, 6, "all category and tag mutation routes must be registered");
});

after(() => {
  database?.close();
  if (tempDirectory) rmSync(tempDirectory, { recursive: true, force: true });
});

function response() {
  return {
    statusCode: 200,
    body: undefined,
    status(code) { this.statusCode = code; return this; },
    json(value) { this.body = value; return this; },
  };
}

async function call(method, kind, { id, body, authenticated = true } = {}) {
  const result = response();
  const path = `/api/v1/admin/${kind}${id === undefined ? "" : "/:id"}`;
  const handler = routes.get(`${method} ${path}`);
  assert.ok(handler, `missing handler for ${method} ${path}`);
  await handler({ params: { id }, body, get: name => name.toLowerCase() === "authorization" && authenticated ? "Bearer valid" : "" }, result);
  return result;
}

test("taxonomy create validates bodies and returns VJ-compatible category and tag records", async () => {
  const createdCategory = await call("post", "categories", { body: { name: "World News", description: "Global" } });
  assert.equal(createdCategory.statusCode, 201);
  assert.deepEqual(createdCategory.body.item, { id: "5", name: "World News", slug: "world-news", description: "Global" });
  const createdTag = await call("post", "tags", { body: { name: "Top_Story", slug: "top_story", description: "ignored" } });
  assert.equal(createdTag.statusCode, 201);
  assert.deepEqual(createdTag.body.item, { id: "6", name: "Top_Story", slug: "top_story", description: "" });
  assert.deepEqual((await call("post", "categories", { body: { name: "Other", slug: "news" } })).body,
    { error: "conflict", message: "Slug already in use." });
  assert.equal((await call("post", "categories", { body: { name: " " } })).statusCode, 400);
  assert.equal((await call("post", "categories", { body: { name: 12 } })).statusCode, 400);
  assert.equal((await call("post", "categories", { body: [] })).statusCode, 400);
});

test("taxonomy update checks existence and conflicts, then updates the proper schema fields", async () => {
  const updated = await call("patch", "categories", { id: "4", body: { name: "News & Events", slug: "news-events", description: "Updated" } });
  assert.equal(updated.statusCode, 200);
  assert.deepEqual(updated.body.item, { id: "4", name: "News & Events", slug: "news-events", description: "Updated" });
  const unchangedTag = await call("patch", "tags", { id: "5", body: { name: "Spotlight", slug: "spotlight", description: "ignored" } });
  assert.deepEqual(unchangedTag.body.item, { id: "5", name: "Spotlight", slug: "spotlight", description: "" });
  assert.equal((await call("patch", "tags", { id: "5", body: { name: "Spotlight", slug: "top_story" } })).statusCode, 409);
  assert.equal((await call("patch", "tags", { id: "bad", body: { name: "X" } })).statusCode, 404);
  assert.equal((await call("patch", "tags", { id: "999", body: { name: "X" } })).statusCode, 404);
});

test("taxonomy deletion detaches post links before deleting and requires authentication", async () => {
  const denied = await call("delete", "categories", { id: "4", authenticated: false });
  assert.equal(denied.statusCode, 401);
  assert.equal(Number(database.prepare("SELECT COUNT(*) AS n FROM post_categories WHERE category_id = 4").get().n), 1);
  const category = await call("delete", "categories", { id: "4" });
  assert.deepEqual(category.body, { ok: true, id: "4" });
  assert.equal(Number(database.prepare("SELECT COUNT(*) AS n FROM post_categories WHERE category_id = 4").get().n), 0);
  const tag = await call("delete", "tags", { id: "5" });
  assert.deepEqual(tag.body, { ok: true, id: "5" });
  assert.equal(Number(database.prepare("SELECT COUNT(*) AS n FROM post_tags WHERE tag_id = 5").get().n), 0);
  assert.equal((await call("delete", "tags", { id: "5" })).statusCode, 404);
});
