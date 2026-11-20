import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { after, before, test } from "node:test";
import { registerPublicReadHandlers } from "./nodeVjblogPublicReadHandlers.mjs";

let tempDirectory;
let database;
let routes;
let reads;

before(() => {
  tempDirectory = mkdtempSync(join(tmpdir(), "vjblog-node-public-reads-"));
  database = new DatabaseSync(join(tempDirectory, "public.db"));
  database.exec(`
    CREATE TABLE posts (id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT);
    CREATE TABLE tags (id INTEGER PRIMARY KEY, name TEXT NOT NULL, slug TEXT NOT NULL);
    CREATE TABLE categories (id INTEGER PRIMARY KEY, name TEXT NOT NULL, slug TEXT NOT NULL, description TEXT NOT NULL);
    CREATE TABLE post_tags (tag_id INTEGER NOT NULL, post_id INTEGER NOT NULL);
    CREATE TABLE post_categories (category_id INTEGER NOT NULL, post_id INTEGER NOT NULL);
    INSERT INTO posts VALUES
      (1, 'published', NULL), (2, 'scheduled', '2000-01-01 00:00:00'),
      (3, 'draft', NULL), (4, 'scheduled', '2999-01-01 00:00:00');
    INSERT INTO tags VALUES (10, 'beta', 'beta'), (11, 'Alpha', 'alpha'), (12, 'Hidden', 'hidden');
    INSERT INTO categories VALUES (20, 'News', 'news', 'Public category'), (21, 'Hidden', 'hidden', 'Private category');
    INSERT INTO post_tags VALUES (10, 1), (10, 2), (10, 3), (10, 4), (11, 1), (12, 3);
    INSERT INTO post_categories VALUES (20, 1), (20, 2), (21, 3);
  `);
  routes = new Map();
  reads = 0;
  registerPublicReadHandlers({ get(path, handler) { routes.set(path, handler); } }, {
    readAll: async (sql, params = []) => { reads++; return database.prepare(sql).all(...params); },
    readOne: async (sql, params = []) => { reads++; return database.prepare(sql).get(...params); },
  });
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

test("public tag list matches the VJ JSON contract and filters scheduled posts by visibility", async () => {
  const result = response();
  const handler = routes.get("/api/tags");
  assert.ok(handler, "public tag route must be registered");
  await handler({}, result);
  assert.equal(result.statusCode, 200);
  assert.deepEqual(result.body, {
    items: [
      { id: "11", name: "Alpha", slug: "alpha", description: "", public_post_count: "1" },
      { id: "10", name: "beta", slug: "beta", description: "", public_post_count: "2" },
    ],
  });
  assert.equal(reads, 1, "the route should use one aggregate query");
});

test("public category list preserves descriptions and filters scheduled posts by visibility", async () => {
  const result = response();
  const handler = routes.get("/api/categories");
  assert.ok(handler, "public category route must be registered");
  await handler({}, result);
  assert.equal(result.statusCode, 200);
  assert.deepEqual(result.body, {
    items: [
      { id: "20", name: "News", slug: "news", description: "Public category", public_post_count: "2" },
    ],
  });
  assert.equal(reads, 2, "the category route should use one aggregate query");
});

test("public archive index and period routes preserve visibility, order, pagination, and errors", async () => {
  const archiveDatabase = new DatabaseSync(join(tempDirectory, "archive.db"));
  archiveDatabase.exec(`
    CREATE TABLE posts (
      id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL,
      title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, author_id INTEGER
    );
    CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT NOT NULL, display_name TEXT NOT NULL);
    INSERT INTO users VALUES (1, 'writer', 'Writer Name');
    INSERT INTO posts VALUES
      (1, 'published', '2025-03-20 12:00:00', '2025-03-20 12:00:00', 'March A', 'march-a', 'A', 1),
      (2, 'scheduled', '2025-03-10 12:00:00', '2025-03-10 12:00:00', 'March B', 'march-b', 'B', 1),
      (3, 'draft', NULL, '2025-03-05 12:00:00', 'Draft', 'draft', 'D', 1),
      (4, 'scheduled', '2999-01-01 00:00:00', '2025-03-01 12:00:00', 'Future', 'future', 'F', 1),
      (5, 'published', NULL, '2025-02-15 12:00:00', 'February', 'february', 'E', 1),
      (6, 'published', NULL, '2024-12-31 12:00:00', 'Last Year', 'last-year', 'Y', 1);
  `);
  const archiveRoutes = new Map();
  registerPublicReadHandlers({ get(path, handler) { archiveRoutes.set(path, handler); } }, {
    readAll: async (sql, params = []) => archiveDatabase.prepare(sql).all(...params),
    readOne: async (sql, params = []) => archiveDatabase.prepare(sql).get(...params),
  });
  const invoke = async (path, request = {}) => {
    const result = response();
    await archiveRoutes.get(path)(request, result);
    return result;
  };

  try {
    assert.deepEqual((await invoke("/api/archive")).body, {
      items: [
        { year: "2025", month: "03", post_count: "2", label: "2025-03" },
        { year: "2025", month: "02", post_count: "1", label: "2025-02" },
        { year: "2024", month: "12", post_count: "1", label: "2024-12" },
      ],
    });
    const year = await invoke("/api/archive/:year", {
      params: { year: "2025" }, query: { page: "99" },
    });
    assert.equal(year.statusCode, 200);
    assert.deepEqual(year.body, {
      items: [
        { id: "1", title: "March A", slug: "march-a", excerpt: "A", published_at: "2025-03-20 12:00:00", author_username: "writer", author_display_name: "Writer Name" },
        { id: "2", title: "March B", slug: "march-b", excerpt: "B", published_at: "2025-03-10 12:00:00", author_username: "writer", author_display_name: "Writer Name" },
        { id: "5", title: "February", slug: "february", excerpt: "E", published_at: "2025-02-15 12:00:00", author_username: "writer", author_display_name: "Writer Name" },
      ], page: "1", page_size: "10", total_items: "3", total_pages: "1", year: "2025", month: "",
    });
    const trimmedYear = await invoke("/api/archive/:year", {
      params: { year: " 2025 " }, query: { page: "1" },
    });
    assert.equal(trimmedYear.statusCode, 200);
    assert.equal(trimmedYear.body.year, "2025");
    const month = await invoke("/api/archive/:year/:month", {
      params: { year: "2025", month: "3" }, query: { page: "1" },
    });
    assert.deepEqual(month.body, {
      items: [
        { id: "1", title: "March A", slug: "march-a", excerpt: "A", published_at: "2025-03-20 12:00:00", author_username: "writer", author_display_name: "Writer Name" },
        { id: "2", title: "March B", slug: "march-b", excerpt: "B", published_at: "2025-03-10 12:00:00", author_username: "writer", author_display_name: "Writer Name" },
      ], page: "1", page_size: "10", total_items: "2", total_pages: "1", year: "2025", month: "03",
    });
    const invalid = await invoke("/api/archive/:year/:month", {
      params: { year: "2025", month: "13" }, query: {},
    });
    assert.equal(invalid.statusCode, 400);
    assert.deepEqual(invalid.body, { error: "invalid_archive", message: "Archive year or month is invalid." });
  } finally {
    archiveDatabase.close();
  }
});

test("public feed uses metadata precedence and the ordered visible-post summary contract", async () => {
  const feedDatabase = new DatabaseSync(join(tempDirectory, "feed.db"));
  feedDatabase.exec(`
    CREATE TABLE posts (
      id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL,
      title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, author_id INTEGER,
      cover_media_id INTEGER, updated_at TEXT
    );
    CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT NOT NULL, display_name TEXT NOT NULL);
    CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL, alt_text TEXT NOT NULL, mime_type TEXT NOT NULL);
    CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL);
    INSERT INTO users VALUES (1, 'writer', 'Writer Name');
    INSERT INTO media VALUES (7, 'uploads/cover.webp', 'Cover text', 'image/webp');
    INSERT INTO site_settings VALUES ('site_title', 'Example Site'), ('site_tagline', 'Fallback tagline'), ('site_description', 'Primary description');
    INSERT INTO posts VALUES
      (1, 'published', '2025-03-20 12:00:00', '2025-03-20 12:00:00', 'March A', 'march-a', 'A', 1, 7, '2025-03-21 12:00:00'),
      (2, 'scheduled', '2025-03-10 12:00:00', '2025-03-10 12:00:00', 'March B', 'march-b', 'B', 1, NULL, '2025-03-11 12:00:00'),
      (3, 'draft', NULL, '2025-03-05 12:00:00', 'Draft', 'draft', 'D', 1, NULL, '2025-03-06 12:00:00'),
      (4, 'scheduled', '2999-01-01 00:00:00', '2025-03-01 12:00:00', 'Future', 'future', 'F', 1, NULL, '2025-03-02 12:00:00');
  `);
  const feedRoutes = new Map();
  registerPublicReadHandlers({ get(path, handler) { feedRoutes.set(path, handler); } }, {
    readAll: async (sql, params = []) => feedDatabase.prepare(sql).all(...params),
    readOne: async (sql, params = []) => feedDatabase.prepare(sql).get(...params),
  });
  const result = response();
  try {
    await feedRoutes.get("/api/feed")({}, result);
    assert.equal(result.statusCode, 200);
    assert.deepEqual(result.body, {
      site_title: "Example Site",
      site_description: "Primary description",
      limit: "20",
      items: [
        {
          id: "1", title: "March A", slug: "march-a", excerpt: "A",
          published_at: "2025-03-20 12:00:00", author_username: "writer",
          author_display_name: "Writer Name", cover_media_id: "7",
          cover_storage_path: "uploads/cover.webp", cover_alt_text: "Cover text",
          cover_mime_type: "image/webp", updated_at: "2025-03-21 12:00:00",
        },
        {
          id: "2", title: "March B", slug: "march-b", excerpt: "B",
          published_at: "2025-03-10 12:00:00", author_username: "writer",
          author_display_name: "Writer Name", cover_media_id: "0",
          cover_storage_path: "", cover_alt_text: "", cover_mime_type: "",
          updated_at: "2025-03-11 12:00:00",
        },
      ],
    });
    const metadata = response();
    await feedRoutes.get("/api/metadata")({}, metadata);
    assert.equal(metadata.statusCode, 200);
    assert.deepEqual(metadata.body, {
      site_title: "Example Site", site_tagline: "Fallback tagline",
      site_description: "Primary description", site_about_url: "",
      site_github_url: "", site_x_url: "", site_footer_text: "", site_logo_storage_path: "",
      site_logo_alt_text: "", site_favicon_storage_path: "", home_page_slug: "", public_theme: "default",
    });
  } finally {
    feedDatabase.close();
  }
});

test("public post list clamps an out-of-range page and preserves its complete summary shape", async () => {
  const postsDatabase = new DatabaseSync(join(tempDirectory, "posts.db"));
  postsDatabase.exec(`
    CREATE TABLE posts (
      id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL,
      title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, author_id INTEGER,
      cover_media_id INTEGER, updated_at TEXT
    );
    CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT NOT NULL, display_name TEXT NOT NULL);
    CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL, alt_text TEXT NOT NULL, mime_type TEXT NOT NULL);
    INSERT INTO users VALUES (1, 'writer', 'Writer Name');
    INSERT INTO media VALUES (7, 'uploads/cover.webp', 'Cover text', 'image/webp');
  `);
  const insert = postsDatabase.prepare(`INSERT INTO posts VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`);
  for (let id = 1; id <= 12; id++) {
    const date = `2025-03-${String(id).padStart(2, "0")} 12:00:00`;
    insert.run(id, "published", date, date, `Post ${id}`, `post-${id}`, `Excerpt ${id}`, 1,
      id === 12 ? 7 : null, date);
  }
  insert.run(13, "draft", null, "2025-03-13 12:00:00", "Draft", "draft", "Hidden", 1, null, "2025-03-13 12:00:00");
  insert.run(14, "scheduled", "2999-01-01 00:00:00", "2025-03-14 12:00:00", "Future", "future", "Hidden", 1, null, "2025-03-14 12:00:00");
  const postRoutes = new Map();
  registerPublicReadHandlers({ get(path, handler) { postRoutes.set(path, handler); } }, {
    readAll: async (sql, params = []) => postsDatabase.prepare(sql).all(...params),
    readOne: async (sql, params = []) => postsDatabase.prepare(sql).get(...params),
  });
  try {
    const result = response();
    await postRoutes.get("/api/posts")({ query: { page: "999", limit: "5" } }, result);
    assert.equal(result.statusCode, 200);
    assert.deepEqual(result.body, {
      items: [
        {
          id: "2", title: "Post 2", slug: "post-2", excerpt: "Excerpt 2",
          published_at: "2025-03-02 12:00:00", author_username: "writer",
          author_display_name: "Writer Name", cover_media_id: "0",
          cover_storage_path: "", cover_alt_text: "", cover_mime_type: "",
          updated_at: "2025-03-02 12:00:00",
        },
        {
          id: "1", title: "Post 1", slug: "post-1", excerpt: "Excerpt 1",
          published_at: "2025-03-01 12:00:00", author_username: "writer",
          author_display_name: "Writer Name", cover_media_id: "0",
          cover_storage_path: "", cover_alt_text: "", cover_mime_type: "",
          updated_at: "2025-03-01 12:00:00",
        },
      ], page: "3", page_size: "5", total_items: "12", total_pages: "3",
    });
    const duplicatePage = response();
    await postRoutes.get("/api/posts")({ query: { page: ["2", "3"], limit: "5" } }, duplicatePage);
    assert.equal(duplicatePage.body.page, "1");
    assert.equal(duplicatePage.body.items[0].id, "12");
  } finally {
    postsDatabase.close();
  }
});

test("public post and page details preserve response shape, related taxonomies, and errors", async () => {
  const detailDatabase = new DatabaseSync(join(tempDirectory, "details.db"));
  detailDatabase.exec(`
    CREATE TABLE posts (
      id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT,
      title TEXT, slug TEXT, excerpt TEXT, author_id INTEGER, cover_media_id INTEGER,
      updated_at TEXT, body_html TEXT, body_source TEXT
    );
    CREATE TABLE pages (
      id INTEGER PRIMARY KEY, title TEXT, slug TEXT, excerpt TEXT, body_html TEXT,
      show_in_nav INTEGER, nav_order INTEGER, nav_label TEXT, cover_media_id INTEGER,
      seo_title TEXT, seo_description TEXT, created_at TEXT, updated_at TEXT, status TEXT
    );
    CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT, display_name TEXT);
    CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT, alt_text TEXT, mime_type TEXT, original_name TEXT, size_bytes INTEGER, caption TEXT);
    CREATE TABLE categories (id INTEGER PRIMARY KEY, name TEXT, slug TEXT, description TEXT);
    CREATE TABLE tags (id INTEGER PRIMARY KEY, name TEXT, slug TEXT);
    CREATE TABLE post_categories (category_id INTEGER, post_id INTEGER);
    CREATE TABLE post_tags (tag_id INTEGER, post_id INTEGER);
    INSERT INTO users VALUES (1, 'writer', 'Writer Name');
    INSERT INTO media VALUES (7, 'uploads/cover.webp', 'Cover text', 'image/webp', 'cover.webp', 1234, 'Overlooking the valley');
    INSERT INTO posts VALUES (1, 'published', NULL, '2025-03-01', 'Hello', 'hello', 'Excerpt', 1, 7, '2025-03-02', '<p>Body</p>', 'Body');
    INSERT INTO pages VALUES (2, 'About', 'about', 'About excerpt', '<p>About body</p>', 1, 2, 'About us', 7, 'SEO title', 'SEO description', '2025-02-01', '2025-02-02', 'published');
    INSERT INTO categories VALUES (20, 'News', 'news', 'Public category');
    INSERT INTO tags VALUES (10, 'VJ', 'vj');
    INSERT INTO post_categories VALUES (20, 1);
    INSERT INTO post_tags VALUES (10, 1);
  `);
  const detailRoutes = new Map();
  registerPublicReadHandlers({ get(path, handler) { detailRoutes.set(path, handler); } }, {
    readAll: async (sql, params = []) => detailDatabase.prepare(sql).all(...params),
    readOne: async (sql, params = []) => detailDatabase.prepare(sql).get(...params),
  });
  const invoke = async (path, slug) => {
    const result = response();
    await detailRoutes.get(path)({ params: { slug } }, result);
    return result;
  };
  try {
    const post = await invoke("/api/posts/:slug", "hello");
    assert.equal(post.statusCode, 200);
    assert.deepEqual(post.body, { post: {
      id: "1", title: "Hello", slug: "hello", excerpt: "Excerpt", published_at: "2025-03-01",
      author_username: "writer", author_display_name: "Writer Name", cover_media_id: "7",
      cover_storage_path: "uploads/cover.webp", cover_alt_text: "Cover text", cover_mime_type: "image/webp",
      cover_caption: "Overlooking the valley",
      updated_at: "2025-03-02", body_html: "<p>Body</p>", created_at: "2025-03-01",
      cover_original_name: "cover.webp", cover_size_bytes: "1234",
      categories: [{ id: "20", name: "News", slug: "news", description: "Public category" }],
      tags: [{ id: "10", name: "VJ", slug: "vj", description: "" }],
    } });
    const page = await invoke("/api/pages/:slug", "about");
    assert.equal(page.statusCode, 200);
    assert.deepEqual(page.body, { page: {
      id: "2", title: "About", slug: "about", excerpt: "About excerpt", body_html: "<p>About body</p>",
      show_in_nav: "1", nav_order: "2", nav_label: "About us", cover_media_id: "7",
      cover_storage_path: "uploads/cover.webp", cover_alt_text: "Cover text", cover_mime_type: "image/webp",
      cover_caption: "Overlooking the valley",
      seo_title: "SEO title", seo_description: "SEO description", created_at: "2025-02-01", updated_at: "2025-02-02",
    } });
    assert.equal((await invoke("/api/posts/:slug", "missing")).statusCode, 404);
    assert.deepEqual((await invoke("/api/pages/:slug", " ")).body,
      { error: "invalid_slug", message: "Page slug is required." });
  } finally {
    detailDatabase.close();
  }
});

test("public search trims and stringifies query values, filters visibility, and clamps pagination", async () => {
  const searchDatabase = new DatabaseSync(join(tempDirectory, "search.db"));
  searchDatabase.exec(`
    CREATE TABLE posts (
      id INTEGER PRIMARY KEY, status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL,
      title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL, author_id INTEGER,
      cover_media_id INTEGER, updated_at TEXT, body_source TEXT, body_html TEXT
    );
    CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT, display_name TEXT);
    CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT, alt_text TEXT, mime_type TEXT);
    INSERT INTO users VALUES (1, 'writer', 'Writer Name');
    INSERT INTO posts VALUES
      (1, 'published', '2025-03-03', '2025-03-03', 'Rust runtime', 'rust-runtime', 'Engine', 1, NULL, '2025-03-03', 'A virtual machine', '<p>Source code</p>'),
      (2, 'published', '2025-03-02', '2025-03-02', 'Runtime notes', 'runtime-notes', 'Rust internals', 1, NULL, '2025-03-02', 'Notes', '<p>Details</p>'),
      (3, 'scheduled', '2999-01-01', '2025-03-01', 'Rust future', 'rust-future', 'Hidden', 1, NULL, '2025-03-01', 'Hidden', 'Hidden'),
      (4, 'draft', NULL, '2025-02-28', 'Rust draft', 'rust-draft', 'Hidden', 1, NULL, '2025-02-28', 'Hidden', 'Hidden');
  `);
  const searchRoutes = new Map();
  registerPublicReadHandlers({ get(path, handler) { searchRoutes.set(path, handler); } }, {
    readAll: async (sql, params = []) => searchDatabase.prepare(sql).all(...params),
    readOne: async (sql, params = []) => searchDatabase.prepare(sql).get(...params),
  });
  const invoke = async query => {
    const result = response();
    await searchRoutes.get("/api/search")({ query }, result);
    return result;
  };
  try {
    const result = await invoke({ q: " Rust ", limit: "1", page: "99" });
    assert.equal(result.statusCode, 200);
    assert.deepEqual(result.body, {
      query: "Rust",
      items: [{
        id: "2", title: "Runtime notes", slug: "runtime-notes", excerpt: "Rust internals",
        published_at: "2025-03-02", author_username: "writer", author_display_name: "Writer Name",
        cover_media_id: "0", cover_storage_path: "", cover_alt_text: "", cover_mime_type: "",
        updated_at: "2025-03-02",
      }],
      page: "2", page_size: "1", total_items: "2", total_pages: "2",
    });
    const partialPage = await invoke({ q: "Rust", limit: "10", page: "99" });
    assert.equal(partialPage.body.page, "1");
    assert.equal(partialPage.body.total_pages, "1");
    assert.equal(partialPage.body.items.length, 2);
    assert.deepEqual((await invoke({ q: ["rust", "runtime"] })).body, {
      query: "rust,runtime", items: [], page: "1", page_size: "10", total_items: "0", total_pages: "1",
    });
    const invalid = await invoke({ q: "  " });
    assert.equal(invalid.statusCode, 400);
    assert.deepEqual(invalid.body, { error: "invalid_query", message: "Search query is required." });
  } finally {
    searchDatabase.close();
  }
});
