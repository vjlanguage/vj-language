import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { test } from "node:test";
import { mutationRequest, resetMutationFixture, validateMutationBody, validateMutationPersistence,
  validateMutationPublicRead, validateMutationResponse } from "./vjblog_mutation_contract.mjs";

const headers = ["X-Content-Type-Options", "nosniff", "X-Frame-Options", "SAMEORIGIN",
  "Referrer-Policy", "strict-origin-when-cross-origin", "Permissions-Policy", "camera=(), microphone=(), geolocation=()",
  "Cache-Control", "no-store, max-age=0, must-revalidate", "X-Request-Id", "fixture-request",
  "Content-Type", "application/json; charset=utf-8"];

test("edit descriptors cover trim, derived/explicit slugs and escaped UTF-8", () => {
  const spec = mutationRequest(1, 3);
  assert.equal(spec.method, "PATCH");
  assert.equal(spec.path, "/api/v1/admin/categories/10001");
  assert.equal(spec.expected.item.slug, "writer-000001-v000003");
  assert.equal(JSON.parse(spec.body).name.trim(), spec.expected.item.name);
  assert.equal(JSON.parse(spec.body).slug, "");
  assert.equal(JSON.parse(spec.body).description, spec.expected.item.description);
  assert.equal(mutationRequest(1, 4).expected.item.slug, "bulk-000001-000004");
  assert.throws(() => mutationRequest(-1, 0));
  assert.throws(() => mutationRequest(0, -1));
});

test("all status, headers and body fields participate in qualification", () => {
  const spec = mutationRequest(0, 1);
  const response = { statusCode: 200, rawHeaders: headers, body: JSON.stringify(spec.expected) };
  validateMutationResponse(spec, response);
  assert.throws(() => validateMutationResponse(spec, { ...response, statusCode: 201 }));
  assert.throws(() => validateMutationResponse(spec, { ...response, rawHeaders: [] }));
  assert.throws(() => validateMutationBody(spec, "{}", 200));
  assert.throws(() => validateMutationBody(spec, "not json", 200));
  for (const key of ["id", "name", "slug", "description"]) {
    const wrong = { item: { ...spec.expected.item, [key]: "wrong" } };
    assert.throws(() => validateMutationBody(spec, JSON.stringify(wrong), 200));
  }
});

test("an echoed update fails until committed, survives close/reopen, and reset preserves base data", () => {
  const directory = mkdtempSync(join(tmpdir(), "vjblog-write-contract-"));
  const path = join(directory, "fixture.db");
  let db;
  try {
    db = new DatabaseSync(path);
    db.exec(`CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT, password_hash TEXT,
      role TEXT, is_active INTEGER, auth_version INTEGER);
      INSERT INTO users VALUES(1, 'admin', '', 'admin', 1, 0);
      CREATE TABLE refresh_tokens (user_id INTEGER);
      CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT);
      INSERT INTO posts VALUES(9002, 'published');
      CREATE TABLE post_categories (post_id INTEGER, category_id INTEGER, PRIMARY KEY(post_id, category_id));
      CREATE TABLE categories (id INTEGER PRIMARY KEY, name TEXT, slug TEXT UNIQUE, description TEXT);
      INSERT INTO categories VALUES(9101, 'Engineering', 'engineering', 'Runtime performance');`);
    db.close(); db = null;
    resetMutationFixture(path, 2);
    const expected = [mutationRequest(0, 7).expected.item, mutationRequest(1, 5).expected.item];
    assert.throws(() => validateMutationPersistence(path, expected));
    db = new DatabaseSync(path);
    for (const item of expected) db.prepare("UPDATE categories SET name=?, slug=?, description=? WHERE id=?")
      .run(item.name, item.slug, item.description, Number(item.id));
    db.close(); db = null;
    assert.deepEqual(validateMutationPersistence(path, expected), {
      schema: "committed-category-state/v1", items: expected,
    });
    resetMutationFixture(path, 2);
    validateMutationPersistence(path, [mutationRequest(0, 0).expected.item, mutationRequest(1, 0).expected.item]);
    db = new DatabaseSync(path);
    assert.equal(db.prepare("SELECT slug FROM categories WHERE id=9101").get().slug, "engineering");
    db.exec("UPDATE categories SET slug='real-data' WHERE id=10000");
    db.close(); db = null;
    assert.throws(() => resetMutationFixture(path, 2));
  } finally { db?.close(); rmSync(directory, { recursive: true, force: true }); }
});

test("public read requires exact committed edits, base item, counts and ordering", () => {
  const expected = [mutationRequest(0, 3).expected.item, mutationRequest(1, 7).expected.item];
  const items = [{ id: "9101", name: "Engineering", slug: "engineering", description: "Runtime performance", public_post_count: "1" },
    ...expected.map(item => ({ ...item, public_post_count: "1" }))];
  const response = { statusCode: 200, rawHeaders: headers, body: JSON.stringify({ items }) };
  validateMutationPublicRead(response, expected);
  assert.throws(() => validateMutationPublicRead({ ...response, body: JSON.stringify({ items: [] }) }, expected));
  assert.throws(() => validateMutationPublicRead({ ...response, body: JSON.stringify({ items: items.toReversed() }) }, expected));
  assert.throws(() => validateMutationPublicRead({ ...response, body: JSON.stringify({ items: [...items, items[1]] }) }, expected));
});
