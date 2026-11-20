import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { after, before, test } from "node:test";
import { registerAdminReadHandlers } from "./nodeVjblogAdminReadHandlers.mjs";

let tempDirectory;
let database;
let routes;
let reads = 0;

before(() => {
  tempDirectory = mkdtempSync(join(tmpdir(), "vjblog-node-admin-reads-"));
  database = new DatabaseSync(join(tempDirectory, "admin.db"));
  database.exec(`
    CREATE TABLE media (
      id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL, original_name TEXT NOT NULL,
      mime_type TEXT NOT NULL, size_bytes INTEGER NOT NULL, alt_text TEXT NOT NULL,
      created_at TEXT NOT NULL
    );
    CREATE TABLE users (id INTEGER PRIMARY KEY, username TEXT, display_name TEXT);
    CREATE TABLE posts (
      id INTEGER PRIMARY KEY, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL,
      status TEXT NOT NULL, published_at TEXT, created_at TEXT NOT NULL, updated_at TEXT NOT NULL,
      body_source TEXT NOT NULL, body_html TEXT NOT NULL, cover_media_id INTEGER,
      seo_title TEXT NOT NULL, seo_description TEXT NOT NULL, author_id INTEGER
    );
    CREATE TABLE pages (
      id INTEGER PRIMARY KEY, title TEXT NOT NULL, slug TEXT NOT NULL, excerpt TEXT NOT NULL,
      body_source TEXT NOT NULL, body_html TEXT NOT NULL, status TEXT NOT NULL,
      show_in_nav INTEGER NOT NULL, nav_order INTEGER NOT NULL, nav_label TEXT NOT NULL,
      cover_media_id INTEGER, seo_title TEXT NOT NULL, seo_description TEXT NOT NULL,
      created_at TEXT NOT NULL, updated_at TEXT NOT NULL
    );
    CREATE TABLE categories (id INTEGER PRIMARY KEY, name TEXT NOT NULL, slug TEXT NOT NULL, description TEXT NOT NULL);
    CREATE TABLE tags (id INTEGER PRIMARY KEY, name TEXT NOT NULL, slug TEXT NOT NULL);
    CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL);
    INSERT INTO media VALUES (8, 'media/logo.png', 'logo.png', 'image/png', 23, 'site logo', '2026-01-01 00:00:00');
    INSERT INTO users VALUES (3, 'writer', 'Writer');
    INSERT INTO posts VALUES (4, 'Post', 'post', 'Excerpt', 'draft', NULL,
      '2026-02-01 00:00:00', '2026-02-02 00:00:00', 'source', '<p>body</p>', 8,
      'SEO title', 'SEO description', 3);
    CREATE TABLE post_trash (post_id INTEGER PRIMARY KEY);
    CREATE TABLE post_discussion (post_id INTEGER PRIMARY KEY);
    CREATE TABLE post_categories (post_id INTEGER, category_id INTEGER);
    CREATE TABLE post_tags (post_id INTEGER, tag_id INTEGER);
    INSERT INTO post_categories VALUES (4, 12), (4, 6);
    INSERT INTO post_tags VALUES (4, 7);
    INSERT INTO pages VALUES (5, 'About', 'about', 'About excerpt', 'page source', '<p>about</p>',
      'published', 1, 2, 'About', 8, 'About SEO', 'About description',
      '2026-01-01 00:00:00', '2026-02-01 00:00:00');
    INSERT INTO categories VALUES (6, 'News', 'news', 'News description');
    INSERT INTO tags VALUES (7, 'Featured', 'featured');
    INSERT INTO site_settings VALUES ('site_title', 'Test site');
    INSERT INTO site_settings VALUES ('site_logo_media_id', '8');
  `);
  const app = { get(path, handler) { routes.set(path, handler); } };
  routes = new Map();
  registerAdminReadHandlers(app, {
    readAll: async (sql, params = []) => { reads++; return database.prepare(sql).all(...params); },
    readOne: async (sql, params = []) => { reads++; return database.prepare(sql).get(...params); },
    requireAuthenticatedUser(request, response) {
      if (request.get("authorization") === "Bearer valid") return { id: 1, role: "admin" };
      response.status(401).json({ error: "unauthorized", message: "Authentication required." });
      return null;
    },
  });
  assert.equal(routes.size, 9, "all nine registered VJ admin-read routes must have Node handlers");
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

async function call(path, { id, authenticated = true } = {}) {
  const result = response();
  const handler = routes.get(path);
  assert.ok(handler, `missing handler for ${path}`);
  await handler({ params: { id }, get: name => name.toLowerCase() === "authorization" && authenticated ? "Bearer valid" : "" }, result);
  return result;
}

test("admin list and detail routes match VJ row shapes and string identifiers", async () => {
  const posts = await call("/api/v1/admin/posts");
  assert.deepEqual(posts.body, {
    items: [{ id: "4", title: "Post", slug: "post", status: "draft", updated_at: "2026-02-02 00:00:00", accepting_comments: "0" }],
    page: "1", page_size: "20", total_items: "1", total_pages: "1",
  });
  assert.deepEqual((await call("/api/v1/admin/posts/:id", { id: "4" })).body.post, {
    id: "4", title: "Post", slug: "post", excerpt: "Excerpt", status: "draft",
    published_at: "", created_at: "2026-02-01 00:00:00", updated_at: "2026-02-02 00:00:00",
    body_source: "source", body_html: "<p>body</p>", cover_media_id: "8",
    cover_storage_path: "media/logo.png", cover_alt_text: "site logo", cover_original_name: "logo.png",
    seo_title: "SEO title", seo_description: "SEO description", author_username: "writer",
    author_display_name: "Writer",
    category_ids: ["6", "12"], tag_ids: ["7"],
  });

  const pages = await call("/api/v1/admin/pages");
  assert.deepEqual(pages.body.items[0], {
    id: "5", title: "About", slug: "about", excerpt: "About excerpt", body_source: "page source",
    body_html: "<p>about</p>", status: "published", show_in_nav: "1", nav_order: "2",
    nav_label: "About", cover_media_id: "8", cover_storage_path: "media/logo.png",
    cover_alt_text: "site logo", cover_original_name: "logo.png", cover_mime_type: "image/png",
    seo_title: "About SEO", seo_description: "About description", created_at: "2026-01-01 00:00:00",
    updated_at: "2026-02-01 00:00:00",
  });
  assert.deepEqual((await call("/api/v1/admin/pages/:id", { id: "5" })).body.page, pages.body.items[0]);
  assert.deepEqual((await call("/api/v1/admin/categories")).body.items, [
    { id: "6", name: "News", slug: "news", description: "News description" },
  ]);
  assert.deepEqual((await call("/api/v1/admin/tags")).body.items, [
    { id: "7", name: "Featured", slug: "featured", description: "" },
  ]);
  assert.deepEqual((await call("/api/v1/admin/media")).body.items, [
    { id: "8", storage_path: "media/logo.png", original_name: "logo.png", mime_type: "image/png",
      size_bytes: "23", alt_text: "site logo", created_at: "2026-01-01 00:00:00" },
  ]);
  assert.deepEqual((await call("/api/v1/admin/media/:id/preview", { id: "8" })).body, {
    media: { id: "8", storage_path: "media/logo.png", original_name: "logo.png", mime_type: "image/png",
      size_bytes: "23", alt_text: "site logo", created_at: "2026-01-01 00:00:00" },
    preview_url: "media/logo.png", preview_kind: "image/png",
  });
});

test("admin settings apply VJ defaults, database overrides, and media paths", async () => {
  const result = await call("/api/v1/admin/settings");
  assert.deepEqual(result.body.settings, {
    site_title: "Test site", site_tagline: "A real blog and CMS built on the VJ Language.",
    site_description: "VJ Blog is the reference blog and CMS product for the VJ Language.",
    site_footer_text: "Built with the VJ Language for a real publishing workflow.",
    site_about_url: "/about", site_github_url: "", site_x_url: "", site_logo_media_id: "8",
    site_favicon_media_id: "0", site_logo_storage_path: "media/logo.png",
    site_favicon_storage_path: "", public_theme: "default", public_article_page_size: "10", home_page_id: "0",
    author_display_name: "", author_bio: "", author_website_url: "", author_github_url: "", author_x_url: "", author_avatar_media_id: "0",
  });
});

test("admin routes enforce authentication and return matching missing-resource errors", async () => {
  const before = reads;
  const denied = await call("/api/v1/admin/posts", { authenticated: false });
  assert.equal(denied.statusCode, 401);
  assert.equal(reads, before);
  const missingPost = await call("/api/v1/admin/posts/:id", { id: "999" });
  assert.equal(missingPost.statusCode, 404);
  assert.deepEqual(missingPost.body, { error: "not_found", message: "Post not found." });
  const missingPage = await call("/api/v1/admin/pages/:id", { id: "bad" });
  assert.equal(missingPage.statusCode, 404);
  assert.deepEqual(missingPage.body, { error: "not_found", message: "Page not found." });
  const missingMedia = await call("/api/v1/admin/media/:id/preview", { id: "999" });
  assert.equal(missingMedia.statusCode, 404);
  assert.deepEqual(missingMedia.body, { error: "not_found", message: "Media not found." });
});

test("admin list and settings retain VJ repository fallbacks after database read failures", async () => {
  const localRoutes = new Map();
  registerAdminReadHandlers({ get(path, handler) { localRoutes.set(path, handler); } }, {
    readAll: async () => { throw new Error("database unavailable"); },
    readOne: async () => { throw new Error("database unavailable"); },
    requireAuthenticatedUser() { return { id: 1 }; },
  });
  const list = response();
  await localRoutes.get("/api/v1/admin/pages")({ params: {}, get: () => "" }, list);
  assert.deepEqual(list.body, { items: [] });
  const settings = response();
  await localRoutes.get("/api/v1/admin/settings")({ params: {}, get: () => "" }, settings);
  assert.deepEqual(settings.body.settings, {
    site_title: "VJ Blog", site_tagline: "A real blog and CMS built on the VJ Language.",
    site_description: "VJ Blog is the reference blog and CMS product for the VJ Language.",
    site_footer_text: "Built with the VJ Language for a real publishing workflow.",
    site_about_url: "/about", site_github_url: "", site_x_url: "", site_logo_media_id: "0",
    site_favicon_media_id: "0", site_logo_storage_path: "", site_favicon_storage_path: "",
    public_theme: "default", public_article_page_size: "10", home_page_id: "0",
    author_display_name: "", author_bio: "", author_website_url: "", author_github_url: "", author_x_url: "", author_avatar_media_id: "0",
  });
});
