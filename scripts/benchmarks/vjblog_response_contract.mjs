import assert from "node:assert/strict";

export function isReadyResponse(response) {
  if (response.statusCode !== 200) return false;
  try {
    return JSON.parse(response.body)?.status === "ok";
  } catch {
    return false;
  }
}

// Use the same qualification at the first readiness boundary and later route
// checks; a later valid response cannot qualify an earlier incomplete one.
export function qualifyHealthReadiness(response, populatedFixture) {
  if (!isReadyResponse(response)) return false;
  if (populatedFixture) {
    validateFixtureHeaders("/health", response.rawHeaders);
    validateFixtureResponse("/health", response.body, response.statusCode);
  }
  return true;
}

const metadata = {
  site_title: 'Fixture "title"', site_tagline: "line one\nline two",
  site_description: "Escapes: \\ / < > &", site_about_url: "/about",
  site_github_url: "", site_x_url: "",
};
export const siteMetadata = {
  ...metadata,
  site_footer_text: "Built with the VJ Language for a real publishing workflow.",
  site_logo_storage_path: "", site_logo_alt_text: "", site_favicon_storage_path: "",
  home_page_slug: "", public_theme: "default",
};

// Literal public-contract expectations, independent of either server's query
// and serialization implementation. Keep identifiers as public JSON strings.
export const posts = {
  items: [
    { id: "9001", title: 'Quoted "post"', slug: "fixture-one", excerpt: "line one\nline two",
      published_at: "2020-02-01 00:00:00", author_username: "fixture-author",
      author_display_name: "Fixture Author", cover_media_id: "9001",
      cover_storage_path: "media/fixture.png", cover_alt_text: 'An "image"',
      cover_mime_type: "image/png", updated_at: "2020-02-02 00:00:00" },
    { id: "9002", title: "Second post", slug: "fixture-two", excerpt: "Backslash: \\ end",
      published_at: "2020-01-01 00:00:00", author_username: "",
      author_display_name: "", cover_media_id: "0", cover_storage_path: "",
      cover_alt_text: "", cover_mime_type: "", updated_at: "2020-01-02 00:00:00" },
  ],
  page: "1", page_size: "10", total_items: "2", total_pages: "1",
};

function isMissingPostFixture(path) {
  return path === "/api/posts/fixture-absent" || path === "/api/posts/fixture-hidden";
}

function isMissingPageFixture(path) {
  return path === "/api/pages/fixture-absent";
}

export function validateFixtureStatus(path, status) {
  const missingArchive = path === "/api/archive/2099" || path === "/api/archive/2020/03";
  assert.equal(status, isMissingPostFixture(path) || isMissingPageFixture(path) || missingArchive ? 404 : 200,
    `Populated response status: ${path}`);
}

export function validateFixtureHeaders(path, rawHeaders) {
  assert.ok(Array.isArray(rawHeaders) && rawHeaders.length % 2 === 0,
    `Complete HTTP header pairs: ${path}`);
  const values = new Map();
  for (let index = 0; index < rawHeaders.length; index += 2) {
    const name = rawHeaders[index].toLowerCase();
    const entries = values.get(name) ?? [];
    entries.push(rawHeaders[index + 1]);
    values.set(name, entries);
  }
  const exactlyOne = (name, expected) => {
    const actual = values.get(name) ?? [];
    assert.deepStrictEqual(actual, [expected], `HTTP header ${name}: ${path}`);
  };
  exactlyOne("x-content-type-options", "nosniff");
  exactlyOne("x-frame-options", "SAMEORIGIN");
  exactlyOne("referrer-policy", "strict-origin-when-cross-origin");
  exactlyOne("permissions-policy", "camera=(), microphone=(), geolocation=()");
  exactlyOne("cache-control", "no-store, max-age=0, must-revalidate");
  const requestIds = values.get("x-request-id") ?? [];
  assert.equal(requestIds.length, 1, `One request ID header: ${path}`);
  assert.ok(requestIds[0].length > 0, `Nonempty request ID header: ${path}`);
  const contentTypes = values.get("content-type") ?? [];
  assert.equal(contentTypes.length, 1, `One content type header: ${path}`);
  assert.match(contentTypes[0], /^application\/json(?:\s*;|$)/i,
    `JSON content type header: ${path}`);
  assert.equal(values.has("access-control-allow-origin"), false,
    `Same-origin API has no CORS origin header: ${path}`);
  assert.equal(values.has("x-powered-by"), false,
    `API does not expose framework header: ${path}`);
}

export function validateFixtureResponse(path, body, status = 200, metadataContract, publicResponseContract) {
  validateFixtureStatus(path, status);
  const secondPage = path === "/api/posts?limit=1&page=2" || path === "/api/posts?limit=1&page=99";
  const missingPost = isMissingPostFixture(path);
  const missingPage = isMissingPageFixture(path);
  const publishedPost = path === "/api/posts/fixture-one";
  const publishedPage = path === "/api/pages/fixture-page";
  const publicReadPaths = ["/api/posts", "/api/metadata", "/health", "/api/archive",
    "/api/archive/2020", "/api/archive/2020/02", "/api/archive/2020/03",
    "/api/archive/2099", "/api/feed", "/api/search?q=Quoted",
    "/api/categories", "/api/tags", "/api/pages/fixture-page", "/api/pages/fixture-absent"];
  assert.ok(publishedPost || publishedPage || missingPost || missingPage || secondPage || publicReadPaths.includes(path),
    `No populated-fixture oracle for ${path}`);
  let actual = JSON.parse(body);
  if (path === "/health") {
    assert.deepStrictEqual(actual, {
      status: "ok",
      app: {
        name: "vjblog", env: "development", root_dir: actual.app?.root_dir,
        content_dir_ready: true, media_dir_ready: true, uploads_dir_ready: true,
        derived_dir_ready: true, status: "ok",
      },
      database: {
        engine: "sqlite", url: actual.database?.url, connected: true,
        schema_ready: true, status: "ok", required_tables_present: true,
        schema_version: 1, admin_user_count: 1, published_post_count: 2,
        site_title_present: true,
      },
    }, "Health readiness and database predicates");
    assert.equal(typeof actual.app.root_dir, "string");
    assert.ok(actual.app.root_dir.length > 0);
    assert.equal(actual.database.url, `sqlite:${actual.app.root_dir}/data/vjblog.db`);
    return;
  }
  // These two fixed requests must return the same last page. Do not derive
  // expectations with the production paging/query implementation.
  const expected = publishedPost ? { post: {
    ...posts.items[0], body_html: "", created_at: "2020-01-01 00:00:00",
    cover_original_name: "fixture.png", cover_size_bytes: "0",
    categories: [{ id: "9101", name: "Engineering", slug: "engineering", description: "Runtime performance" }],
    tags: [{ id: "9101", name: "Native", slug: "native", description: "" }],
  } } : publishedPage ? { page: {
    id: "9201", title: "Fixture Page", slug: "fixture-page", excerpt: "Page fixture excerpt",
    body_html: "<p>Fixture page body</p>", show_in_nav: "1", nav_order: "3", nav_label: "Fixture",
    cover_media_id: "0", cover_storage_path: "", cover_alt_text: "", cover_mime_type: "",
    seo_title: "Fixture SEO title", seo_description: "Fixture SEO description",
    created_at: "2020-01-03 00:00:00", updated_at: "2020-01-04 00:00:00",
  } } : missingPost ? { error: "not_found", message: "Post not found." }
    : missingPage ? { error: "not_found", message: "Page not found." } : secondPage ? {
    items: [posts.items[1]], page: "2", page_size: "1", total_items: "2", total_pages: "2",
  } : path === "/api/posts" ? posts : path === "/api/metadata" ? (metadataContract === "site-v2" ? siteMetadata : metadata) :
  path === "/api/archive" ? { items: [
    { year: "2020", month: "02", post_count: "1", label: "2020-02" },
    { year: "2020", month: "01", post_count: "1", label: "2020-01" },
  ] } : path === "/api/archive/2020" ? {
    items: [
      { id: "9001", title: 'Quoted "post"', slug: "fixture-one", excerpt: "line one\nline two",
        published_at: "2020-02-01 00:00:00", author_username: "fixture-author", author_display_name: "Fixture Author" },
      { id: "9002", title: "Second post", slug: "fixture-two", excerpt: "Backslash: \\ end",
        published_at: "2020-01-01 00:00:00", author_username: "", author_display_name: "" },
    ], page: "1", page_size: "10", total_items: "2", total_pages: "1", year: "2020", month: "",
  } : path === "/api/archive/2020/02" ? {
    items: [{ id: "9001", title: 'Quoted "post"', slug: "fixture-one", excerpt: "line one\nline two",
      published_at: "2020-02-01 00:00:00", author_username: "fixture-author", author_display_name: "Fixture Author" }],
    page: "1", page_size: "10", total_items: "1", total_pages: "1", year: "2020", month: "02",
  } : path === "/api/archive/2020/03" || path === "/api/archive/2099" ? {
    error: "not_found", message: path.endsWith("/03") ? "Archive month not found." : "Archive year not found.",
  } : path === "/api/feed" ? {
    site_title: metadata.site_title, site_description: metadata.site_description, limit: "20",
    items: posts.items,
  } : path === "/api/search?q=Quoted" ? {
    query: "Quoted", items: [posts.items[0]], page: "1", page_size: "10", total_items: "1", total_pages: "1",
  } : path === "/api/categories" ? { items: [
    { id: "9101", name: "Engineering", slug: "engineering", description: "Runtime performance", public_post_count: "1" },
  ] } : path === "/api/tags" ? { items: [
    { id: "9101", name: "Native", slug: "native", description: "", public_post_count: "1" },
  ] } : {
    status: "ok", app: { name: "vjblog", env: "development", status: "ok" },
    database: { status: "ok", connected: true, schema_ready: true },
  };
  const currentExpected = publicResponseContract === "cms-v2" && path === "/api/posts"
    ? { ...expected, items: expected.items.map(item => ({ ...item, cover_intrinsic_width: "" })) }
    : expected;
  assert.deepStrictEqual(actual, currentExpected, `Populated response contract: ${path}`);
}

export async function seedResponseFixture(databasePath) {
  const { DatabaseSync } = await import("node:sqlite");
  const db = new DatabaseSync(databasePath);
  try {
    const existingSlugs = db.prepare("SELECT slug FROM posts ORDER BY slug")
      .all().map(row => row.slug);
    const seededSlugs = [
      "fixture-hidden", "fixture-one", "fixture-two",
      "hello-vjblog", "scheduled-example",
    ];
    if (JSON.stringify(existingSlugs) === JSON.stringify(seededSlugs)) {
      const rows = query => db.prepare(query).all().map(row => ({ ...row }));
      assert.deepStrictEqual(rows(`SELECT id, title, slug, excerpt, status,
        author_id, cover_media_id, published_at, created_at, updated_at
        FROM posts WHERE id >= 9001 ORDER BY id`), [
        { id: 9001, title: 'Quoted "post"', slug: "fixture-one",
          excerpt: "line one\nline two", status: "published", author_id: 9001,
          cover_media_id: 9001, published_at: "2020-02-01 00:00:00",
          created_at: "2020-01-01 00:00:00", updated_at: "2020-02-02 00:00:00" },
        { id: 9002, title: "Second post", slug: "fixture-two",
          excerpt: "Backslash: \\ end", status: "published", author_id: null,
          cover_media_id: null, published_at: null,
          created_at: "2020-01-01 00:00:00", updated_at: "2020-01-02 00:00:00" },
        { id: 9003, title: "Hidden draft", slug: "fixture-hidden",
          excerpt: "must not be public", status: "draft", author_id: null,
          cover_media_id: null, published_at: null,
          created_at: "2020-03-01 00:00:00", updated_at: "2020-03-01 00:00:00" },
      ], "Existing populated posts must match the fixed response contract");
      assert.deepStrictEqual(rows(`SELECT id, username, role, display_name
        FROM users WHERE id=9001`), [
        { id: 9001, username: "fixture-author", role: "editor",
          display_name: "Fixture Author" },
      ], "Existing fixture author must match the response contract");
      assert.deepStrictEqual(rows(`SELECT id, storage_path, original_name,
        mime_type, alt_text FROM media WHERE id=9001`), [
        { id: 9001, storage_path: "media/fixture.png", original_name: "fixture.png",
          mime_type: "image/png", alt_text: 'An "image"' },
      ], "Existing fixture media must match the response contract");
      assert.deepStrictEqual(rows(`SELECT id, name, slug, description
        FROM categories WHERE id=9101`), [
        { id: 9101, name: "Engineering", slug: "engineering",
          description: "Runtime performance" },
      ], "Existing fixture category must match the response contract");
      assert.deepStrictEqual(rows(`SELECT id, name, slug FROM tags WHERE id=9101`), [
        { id: 9101, name: "Native", slug: "native" },
      ], "Existing fixture tag must match the response contract");
      assert.deepStrictEqual(rows(`SELECT post_id, category_id
        FROM post_categories WHERE post_id=9001`), [
        { post_id: 9001, category_id: 9101 },
      ], "Existing fixture category relation must match the response contract");
      assert.deepStrictEqual(rows(`SELECT post_id, tag_id
        FROM post_tags WHERE post_id=9001`), [
        { post_id: 9001, tag_id: 9101 },
      ], "Existing fixture tag relation must match the response contract");
      const settings = rows(`SELECT key, value FROM site_settings
        WHERE key IN ('site_title', 'site_tagline', 'site_description',
          'site_about_url', 'site_github_url', 'site_x_url') ORDER BY key`);
      assert.deepStrictEqual(settings, Object.entries(metadata)
        .map(([key, value]) => ({ key, value })).sort((a, b) => a.key.localeCompare(b.key)),
      "Existing fixture metadata must match the response contract");
      assert.deepStrictEqual(rows(`SELECT slug, status FROM posts
        WHERE slug IN ('hello-vjblog', 'scheduled-example') ORDER BY slug`), [
        { slug: "hello-vjblog", status: "archived" },
        { slug: "scheduled-example", status: "archived" },
      ], "Bootstrap publication state must remain deterministic");
      assert.deepStrictEqual(rows(`SELECT id, title, slug, excerpt, body_html, status,
        show_in_nav, nav_order, nav_label, cover_media_id, seo_title, seo_description,
        created_at, updated_at FROM pages WHERE id = 9201`), [{
        id: 9201, title: "Fixture Page", slug: "fixture-page", excerpt: "Page fixture excerpt",
        body_html: "<p>Fixture page body</p>", status: "published", show_in_nav: 1,
        nav_order: 3, nav_label: "Fixture", cover_media_id: 0,
        seo_title: "Fixture SEO title", seo_description: "Fixture SEO description",
        created_at: "2020-01-03 00:00:00", updated_at: "2020-01-04 00:00:00",
      }], "Existing fixture page must match the response contract");
      return;
    }
    // Require exactly the bootstrap corpus before modifying this isolated DB.
    // Preserve its rows while removing clock-dependent publication from the
    // fixed-response workload. Never delete content to make a fixture fit.
    assert.deepStrictEqual(existingSlugs,
      ["hello-vjblog", "scheduled-example"], "Populated fixture requires the bootstrap-only corpus");
    db.exec("BEGIN");
    db.exec("UPDATE posts SET status='archived' WHERE slug IN ('hello-vjblog','scheduled-example')");
    db.prepare("INSERT INTO users (id, username, password_hash, role, display_name) VALUES (?, ?, ?, ?, ?)")
      .run(9001, "fixture-author", "not-an-authentication-credential", "editor", "Fixture Author");
    db.prepare("INSERT INTO media (id, storage_path, original_name, mime_type, alt_text) VALUES (?, ?, ?, ?, ?)")
      .run(9001, "media/fixture.png", "fixture.png", "image/png", 'An "image"');
    const insert = db.prepare(`INSERT INTO posts
      (id, title, slug, excerpt, status, author_id, cover_media_id, published_at, created_at, updated_at)
      VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`);
    insert.run(9001, 'Quoted "post"', "fixture-one", "line one\nline two", "published",
      9001, 9001, "2020-02-01 00:00:00", "2020-01-01 00:00:00", "2020-02-02 00:00:00");
    insert.run(9002, "Second post", "fixture-two", "Backslash: \\ end", "published",
      null, null, null, "2020-01-01 00:00:00", "2020-01-02 00:00:00");
    insert.run(9003, "Hidden draft", "fixture-hidden", "must not be public", "draft",
      null, null, null, "2020-03-01 00:00:00", "2020-03-01 00:00:00");
    db.prepare(`INSERT INTO pages
      (id, title, slug, excerpt, body_html, status, show_in_nav, nav_order, nav_label,
       cover_media_id, seo_title, seo_description, created_at, updated_at)
      VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`)
      .run(9201, "Fixture Page", "fixture-page", "Page fixture excerpt",
        "<p>Fixture page body</p>", "published", 1, 3, "Fixture", 0,
        "Fixture SEO title", "Fixture SEO description",
        "2020-01-03 00:00:00", "2020-01-04 00:00:00");
    db.prepare("INSERT INTO categories (id, name, slug, description) VALUES (?, ?, ?, ?)")
      .run(9101, "Engineering", "engineering", "Runtime performance");
    db.prepare("INSERT INTO tags (id, name, slug) VALUES (?, ?, ?)")
      .run(9101, "Native", "native");
    db.prepare("INSERT INTO post_categories (post_id, category_id) VALUES (?, ?)")
      .run(9001, 9101);
    db.prepare("INSERT INTO post_tags (post_id, tag_id) VALUES (?, ?)")
      .run(9001, 9101);
    const set = db.prepare("INSERT INTO site_settings (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value=excluded.value");
    for (const [key, value] of Object.entries(metadata)) set.run(key, value);
    db.exec("COMMIT");
  } finally {
    db.close();
  }
}
