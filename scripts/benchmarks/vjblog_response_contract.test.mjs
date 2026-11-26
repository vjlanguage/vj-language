import test from "node:test";
import assert from "node:assert/strict";
import { mkdtemp, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { isReadyResponse, qualifyHealthReadiness, seedResponseFixture, validateFixtureHeaders, validateFixtureResponse } from "./vjblog_response_contract.mjs";

async function createBootstrapDatabase() {
  const root = await mkdtemp(join(tmpdir(), "vjblog-response-fixture-"));
  const databasePath = join(root, "fixture.db");
  const db = new DatabaseSync(databasePath);
  db.exec(`
    CREATE TABLE posts (
      id INTEGER PRIMARY KEY, title TEXT, slug TEXT UNIQUE, excerpt TEXT,
      status TEXT, author_id INTEGER DEFAULT 1, cover_media_id INTEGER, published_at TEXT,
      created_at TEXT, updated_at TEXT
    );
    CREATE TABLE pages (
      id INTEGER PRIMARY KEY, title TEXT NOT NULL, slug TEXT NOT NULL UNIQUE,
      excerpt TEXT DEFAULT '', body_html TEXT DEFAULT '', status TEXT DEFAULT 'draft',
      show_in_nav INTEGER DEFAULT 0, nav_order INTEGER DEFAULT 0, nav_label TEXT DEFAULT '',
      cover_media_id INTEGER DEFAULT 0, seo_title TEXT DEFAULT '', seo_description TEXT DEFAULT '',
      created_at TEXT DEFAULT CURRENT_TIMESTAMP, updated_at TEXT DEFAULT CURRENT_TIMESTAMP
    );
    CREATE TABLE users (
      id INTEGER PRIMARY KEY, username TEXT, password_hash TEXT, role TEXT,
      display_name TEXT
    );
    CREATE TABLE media (
      id INTEGER PRIMARY KEY, storage_path TEXT, original_name TEXT,
      mime_type TEXT, alt_text TEXT
    );
    CREATE TABLE categories (id INTEGER PRIMARY KEY, name TEXT, slug TEXT, description TEXT);
    CREATE TABLE tags (id INTEGER PRIMARY KEY, name TEXT, slug TEXT);
    CREATE TABLE post_categories (post_id INTEGER, category_id INTEGER);
    CREATE TABLE post_tags (post_id INTEGER, tag_id INTEGER);
    CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT);
    INSERT INTO posts VALUES
      (1, 'Hello', 'hello-vjblog', '', 'published', 1, NULL,
       '2020-01-01', '2020-01-01', '2020-01-01'),
      (2, 'Scheduled', 'scheduled-example', '', 'scheduled', 1, NULL,
       '2099-01-01', '2020-01-01', '2020-01-01');
  `);
  db.close();
  return { root, databasePath };
}

async function readDatabase(databasePath) {
  const db = new DatabaseSync(databasePath);
  try {
    const tables = ["posts", "pages", "users", "media", "categories", "tags",
      "post_categories", "post_tags", "site_settings"];
    return Object.fromEntries(tables.map(table => [table,
      db.prepare(`SELECT * FROM ${table} ORDER BY 1`).all()]));
  } finally {
    db.close();
  }
}

test("fixture seeding is idempotent only for the complete fixed fixture", async () => {
  const { root, databasePath } = await createBootstrapDatabase();
  try {
    await seedResponseFixture(databasePath);
    const seeded = await readDatabase(databasePath);
    await seedResponseFixture(databasePath);
    assert.deepStrictEqual(await readDatabase(databasePath), seeded);
  } finally {
    await rm(root, { recursive: true, force: true });
  }
});

test("fixture seeding refuses partial content without changing it", async () => {
  const { root, databasePath } = await createBootstrapDatabase();
  try {
    const db = new DatabaseSync(databasePath);
    db.prepare(`INSERT INTO posts VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`)
      .run(9001, 'Quoted "post"', "fixture-one", "", "published", 9001, 9001,
        "2020-02-01 00:00:00", "2020-01-01 00:00:00", "2020-02-02 00:00:00");
    db.close();
    const before = await readDatabase(databasePath);
    await assert.rejects(seedResponseFixture(databasePath), /bootstrap-only corpus/);
    assert.deepStrictEqual(await readDatabase(databasePath), before);
  } finally {
    await rm(root, { recursive: true, force: true });
  }
});

test("populated HTTP oracle requires one complete security and transport header set", () => {
  const headers = [
    "Content-Type", "application/json; charset=utf-8",
    "X-Content-Type-Options", "nosniff",
    "X-Frame-Options", "SAMEORIGIN",
    "Referrer-Policy", "strict-origin-when-cross-origin",
    "Permissions-Policy", "camera=(), microphone=(), geolocation=()",
    "X-XSS-Protection", "1; mode=block",
    "X-Request-ID", "req-1-1",
    "Cache-Control", "no-store, max-age=0, must-revalidate",
  ];
  assert.doesNotThrow(() => validateFixtureHeaders("/health", headers));
  for (const name of ["X-Content-Type-Options", "X-Frame-Options", "X-Request-ID"]) {
    const index = headers.indexOf(name);
    assert.throws(() => validateFixtureHeaders("/health", headers.toSpliced(index, 2)));
  }
  assert.throws(() => validateFixtureHeaders("/health", [
    ...headers, "x-content-type-options", "nosniff",
  ]));
  assert.throws(() => validateFixtureHeaders("/health", [
    ...headers, "Access-Control-Allow-Origin", "*",
  ]));
  assert.throws(() => validateFixtureHeaders("/health", [
    ...headers, "X-Powered-By", "Express",
  ]));
});

test("readiness rejects top-level error even when the database reports ok", () => {
  assert.equal(isReadyResponse({statusCode: 200,
    body: '{"status":"error","database":{"status":"ok"}}'}), false);
  assert.equal(isReadyResponse({statusCode: 200, body: '{"status":"ok"}'}), true);
  assert.equal(isReadyResponse({statusCode: 500, body: '{"status":"ok"}'}), false);
  assert.equal(isReadyResponse({statusCode: 200, body: "not json"}), false);
});

test("populated posts rejects an empty success response", () => {
  assert.throws(() => validateFixtureResponse("/api/posts", JSON.stringify({
    items: [], page: "1", page_size: "10", total_items: "0", total_pages: "1",
  })));
});

test("metadata requires persisted values rather than defaults or malformed JSON", () => {
  const metadata = {
    site_title: 'Fixture "title"', site_tagline: "line one\nline two",
    site_description: "Escapes: \\ / < > &", site_about_url: "/about",
    site_github_url: "", site_x_url: "",
  };
  assert.doesNotThrow(() => validateFixtureResponse("/api/metadata", JSON.stringify(metadata)));
  assert.throws(() => validateFixtureResponse("/api/metadata", JSON.stringify({...metadata, site_title: "VJ Blog"})));
  assert.throws(() => validateFixtureResponse("/api/metadata", "{broken"));
});

test("unrecognized workload paths cannot silently bypass validation", () => {
  assert.throws(() => validateFixtureResponse("/api/posts?page=2", "{}"));
});

test("posts preserves row order, string identifiers, joined fields and null defaults", () => {
  const body = {
    items: [
      { id: "9001", title: 'Quoted "post"', slug: "fixture-one", excerpt: "line one\nline two",
        published_at: "2020-02-01 00:00:00", author_username: "fixture-author",
        author_display_name: "Fixture Author", cover_media_id: "9001",
        cover_storage_path: "media/fixture.png", cover_alt_text: 'An "image"',
        cover_mime_type: "image/png", updated_at: "2020-02-02 00:00:00" },
      { id: "9002", title: "Second post", slug: "fixture-two", excerpt: "Backslash: \\ end",
        published_at: "2020-01-01 00:00:00", author_username: "", author_display_name: "",
        cover_media_id: "0", cover_storage_path: "", cover_alt_text: "",
        cover_mime_type: "", updated_at: "2020-01-02 00:00:00" },
    ], page: "1", page_size: "10", total_items: "2", total_pages: "1",
  };
  assert.doesNotThrow(() => validateFixtureResponse("/api/posts", JSON.stringify(body)));
  for (const mutate of [
    value => value.items.reverse(),
    value => { value.items[0].id = 9001; },
    value => { value.items[0].author_username = ""; },
    value => { value.items[1].cover_media_id = null; },
    value => { value.items.push({...value.items[0], id: "9003"}); },
  ]) {
    const changed = structuredClone(body);
    mutate(changed);
    assert.throws(() => validateFixtureResponse("/api/posts", JSON.stringify(changed)));
  }
});

test("cms-v2 public posts require the documented intrinsic-width field", () => {
  const body = {
    items: [
      { id: "9001", title: 'Quoted "post"', slug: "fixture-one", excerpt: "line one\nline two",
        published_at: "2020-02-01 00:00:00", author_username: "fixture-author",
        author_display_name: "Fixture Author", cover_media_id: "9001",
        cover_storage_path: "media/fixture.png", cover_alt_text: 'An "image"',
        cover_mime_type: "image/png", cover_intrinsic_width: "", updated_at: "2020-02-02 00:00:00" },
      { id: "9002", title: "Second post", slug: "fixture-two", excerpt: "Backslash: \\ end",
        published_at: "2020-01-01 00:00:00", author_username: "", author_display_name: "",
        cover_media_id: "0", cover_storage_path: "", cover_alt_text: "",
        cover_mime_type: "", cover_intrinsic_width: "", updated_at: "2020-01-02 00:00:00" },
    ], page: "1", page_size: "10", total_items: "2", total_pages: "1",
  };
  assert.doesNotThrow(() => validateFixtureResponse("/api/posts", JSON.stringify(body), 200, "site-v2", "cms-v2"));
  const missingWidth = structuredClone(body);
  delete missingWidth.items[0].cover_intrinsic_width;
  assert.throws(() => validateFixtureResponse("/api/posts", JSON.stringify(missingWidth), 200, "site-v2", "cms-v2"));
});

test("health rejects a successful HTTP body reporting a disconnected database", () => {
  const body = { status: "ok", app: { name: "vjblog", env: "development", root_dir: "/tmp/vjblog",
    content_dir_ready: true, media_dir_ready: true, uploads_dir_ready: true,
    derived_dir_ready: true, status: "ok" },
  database: { engine: "sqlite", url: "sqlite:/tmp/vjblog/data/vjblog.db", connected: true,
    schema_ready: true, status: "ok", required_tables_present: true, schema_version: 1,
    admin_user_count: 1, published_post_count: 2, site_title_present: true } };
  assert.doesNotThrow(() => validateFixtureResponse("/health", JSON.stringify(body)));
  body.database.connected = false;
  assert.throws(() => validateFixtureResponse("/health", JSON.stringify(body)));
});

test("paginated posts validates the clamped page and rejects stale first-page data", () => {
  const secondPage = {
    items: [{ id: "9002", title: "Second post", slug: "fixture-two", excerpt: "Backslash: \\ end",
      published_at: "2020-01-01 00:00:00", author_username: "", author_display_name: "",
      cover_media_id: "0", cover_storage_path: "", cover_alt_text: "",
      cover_mime_type: "", updated_at: "2020-01-02 00:00:00" }],
    page: "2", page_size: "1", total_items: "2", total_pages: "2",
  };
  for (const path of ["/api/posts?limit=1&page=2", "/api/posts?limit=1&page=99"]) {
    assert.doesNotThrow(() => validateFixtureResponse(path, JSON.stringify(secondPage)));
    for (const changed of [
      { ...secondPage, items: [] },
      { ...secondPage, page: "99" },
      { ...secondPage, total_items: "0" },
      { ...secondPage, items: [{ ...secondPage.items[0], id: "9001" }] },
    ]) assert.throws(() => validateFixtureResponse(path, JSON.stringify(changed)));
  }
});

test("missing and private posts require the exact 404 contract", () => {
  const body = JSON.stringify({ error: "not_found", message: "Post not found." });
  for (const path of ["/api/posts/fixture-absent", "/api/posts/fixture-hidden"]) {
    assert.doesNotThrow(() => validateFixtureResponse(path, body, 404));
    assert.throws(() => validateFixtureResponse(path, body, 200));
    assert.throws(() => validateFixtureResponse(path, body, 500));
    assert.throws(() => validateFixtureResponse(path, '{"error":"not_found","message":"Not found."}', 404));
    assert.throws(() => validateFixtureResponse(path, '{"post":{"title":"Hidden draft"}}', 404));
  }
  assert.throws(() => validateFixtureResponse("/api/posts", body, 404));
});

test("published detail requires its own slug and joined fields", () => {
  const body = { post: {
    id: "9001", title: 'Quoted "post"', slug: "fixture-one", excerpt: "line one\nline two",
    published_at: "2020-02-01 00:00:00", author_username: "fixture-author",
    author_display_name: "Fixture Author", cover_media_id: "9001",
    cover_storage_path: "media/fixture.png", cover_alt_text: 'An "image"', cover_mime_type: "image/png",
    updated_at: "2020-02-02 00:00:00", created_at: "2020-01-01 00:00:00", body_html: "",
    cover_original_name: "fixture.png", cover_size_bytes: "0",
    categories: [{ id: "9101", name: "Engineering", slug: "engineering", description: "Runtime performance" }],
    tags: [{ id: "9101", name: "Native", slug: "native", description: "" }],
  } };
  assert.doesNotThrow(() => validateFixtureResponse("/api/posts/fixture-one", JSON.stringify(body), 200));
  assert.throws(() => validateFixtureResponse("/api/posts/fixture-one", JSON.stringify(body), 404));
  body.post.slug = "fixture-hidden";
  assert.throws(() => validateFixtureResponse("/api/posts/fixture-one", JSON.stringify(body), 200));
});

function qualifiedHealthResponse() {
  return {
    statusCode: 200,
    rawHeaders: [
      "Content-Type", "application/json; charset=utf-8",
      "X-Content-Type-Options", "nosniff", "X-Frame-Options", "SAMEORIGIN",
      "Referrer-Policy", "strict-origin-when-cross-origin",
      "Permissions-Policy", "camera=(), microphone=(), geolocation=()",
      "X-Request-ID", "req-health", "Cache-Control", "no-store, max-age=0, must-revalidate",
    ],
    body: JSON.stringify({
      status: "ok",
      app: { name: "vjblog", env: "development", root_dir: "/fixture",
        content_dir_ready: true, media_dir_ready: true, uploads_dir_ready: true,
        derived_dir_ready: true, status: "ok" },
      database: { engine: "sqlite", url: "sqlite:/fixture/data/vjblog.db", connected: true,
        schema_ready: true, status: "ok", required_tables_present: true,
        schema_version: 1, admin_user_count: 1, published_post_count: 2, site_title_present: true },
    }),
  };
}

test("first populated health readiness requires the exact successful response contract", () => {
  const response = qualifiedHealthResponse();
  assert.equal(qualifyHealthReadiness(response, true), true);
  assert.throws(() => qualifyHealthReadiness({ ...response, body: '{"status":"ok"}' }, true));
  const body = JSON.parse(response.body);
  body.database.connected = false;
  assert.throws(() => qualifyHealthReadiness({ ...response, body: JSON.stringify(body) }, true));
  body.database.connected = true;
  body.database.url = "sqlite:/different/data/vjblog.db";
  assert.throws(() => qualifyHealthReadiness({ ...response, body: JSON.stringify(body) }, true));
});

test("first populated health readiness rejects missing, duplicate and incorrect headers", () => {
  const response = qualifiedHealthResponse();
  const index = response.rawHeaders.indexOf("X-Frame-Options");
  assert.throws(() => qualifyHealthReadiness({ ...response,
    rawHeaders: response.rawHeaders.toSpliced(index, 2) }, true));
  assert.throws(() => qualifyHealthReadiness({ ...response,
    rawHeaders: [...response.rawHeaders, "X-Frame-Options", "SAMEORIGIN"] }, true));
  assert.throws(() => qualifyHealthReadiness({ ...response,
    rawHeaders: response.rawHeaders.toSpliced(index + 1, 1, "DENY") }, true));
});

test("non-ready health is retryable and migration-only readiness discloses its predicate", () => {
  for (const response of [ { statusCode: 503, body: '{"status":"ok"}' },
    { statusCode: 200, body: '{"status":"error"}' }, { statusCode: 200, body: "not JSON" } ]) {
    assert.equal(qualifyHealthReadiness(response, true), false);
  }
  assert.equal(qualifyHealthReadiness({ statusCode: 200, body: '{"status":"ok"}' }, false), true);
});
