import { createServer } from "node:http";
import { DatabaseSync } from "node:sqlite";
import { statSync } from "node:fs";
import { join } from "node:path";

const root = process.env.VJBLOG_ROOT;
const port = Number(process.env.VJBLOG_PORT ?? 3341);
if (!root) throw new Error("VJBLOG_ROOT is required");

const db = new DatabaseSync(join(root, "data", "vjblog.db"), { readOnly: true });
const posts = db.prepare(`
  SELECT posts.id, posts.title, posts.slug, posts.excerpt,
    COALESCE(posts.published_at, posts.created_at) AS published_at,
    COALESCE(posts.cover_media_id, 0) AS cover_media_id,
    COALESCE(media.storage_path, '') AS cover_storage_path,
    COALESCE(media.alt_text, '') AS cover_alt_text,
    COALESCE(media.mime_type, '') AS cover_mime_type,
    COALESCE(users.username, '') AS author_username,
    COALESCE(users.display_name, '') AS author_display_name,
    posts.updated_at,
    COUNT(*) OVER() AS total
  FROM posts
    LEFT JOIN media ON media.id = posts.cover_media_id
    LEFT JOIN users ON users.id = posts.author_id
  WHERE posts.status = 'published'
    OR (posts.status = 'scheduled' AND posts.published_at IS NOT NULL
        AND posts.published_at <= CURRENT_TIMESTAMP)
  ORDER BY COALESCE(posts.published_at, posts.created_at) DESC, posts.id ASC
  LIMIT ? OFFSET ?
`);
const settings = db.prepare(`
  SELECT key, value FROM site_settings
  WHERE key IN ('site_title','site_tagline','site_description',
    'site_about_url','site_github_url','site_x_url')
  ORDER BY key
`);
const publicPostCount = db.prepare(`
  SELECT COUNT(*) AS total FROM posts
  WHERE status = 'published'
    OR (status = 'scheduled' AND published_at IS NOT NULL
        AND published_at <= CURRENT_TIMESTAMP)
`);
const postBySlug = db.prepare(`
  SELECT posts.id, posts.title, posts.slug, posts.excerpt, posts.body_html,
    COALESCE(posts.published_at, posts.created_at) AS published_at,
    COALESCE(posts.cover_media_id, 0) AS cover_media_id,
    COALESCE(media.storage_path, '') AS cover_storage_path,
    COALESCE(media.alt_text, '') AS cover_alt_text,
    COALESCE(media.original_name, '') AS cover_original_name,
    COALESCE(media.mime_type, '') AS cover_mime_type,
    COALESCE(media.size_bytes, 0) AS cover_size_bytes,
    COALESCE(users.username, '') AS author_username,
    COALESCE(users.display_name, '') AS author_display_name,
    posts.created_at, posts.updated_at
  FROM posts
    LEFT JOIN media ON media.id = posts.cover_media_id
    LEFT JOIN users ON users.id = posts.author_id
  WHERE posts.slug = ?
    AND (posts.status = 'published'
      OR (posts.status = 'scheduled' AND posts.published_at IS NOT NULL
          AND posts.published_at <= CURRENT_TIMESTAMP))
  LIMIT 1
`);
const categoriesByPost = db.prepare(`
  SELECT categories.id, categories.name, categories.slug, categories.description
  FROM categories
    JOIN post_categories ON post_categories.category_id = categories.id
  WHERE post_categories.post_id = ?
  ORDER BY categories.name COLLATE NOCASE
`);
const tagsByPost = db.prepare(`
  SELECT tags.id, tags.name, tags.slug, '' AS description
  FROM tags
    JOIN post_tags ON post_tags.tag_id = tags.id
  WHERE post_tags.post_id = ?
  ORDER BY tags.name COLLATE NOCASE
`);

function json(response, status, body) {
  const text = JSON.stringify(body);
  response.writeHead(status, {
    "content-type": "application/json; charset=utf-8",
    "content-length": Buffer.byteLength(text),
    "cache-control": "no-store, max-age=0, must-revalidate",
  });
  response.end(text);
}

function health() {
  const ready = ["", "content", "media", "media/uploads", "media/derived"]
    .every(name => statSync(join(root, name), { throwIfNoEntry: false })?.isDirectory());
  const dbUrl = `sqlite:${join(root, "data", "vjblog.db")}`;
  let database = {
    engine: "sqlite",
    url: dbUrl,
    connected: false,
    schema_ready: false,
    status: "error",
    required_tables_present: false,
    schema_version: 0,
    admin_user_count: 0,
    published_post_count: 0,
    site_title_present: false,
    schema_version_field_present: false,
  };
  try {
    const tables = db.prepare(`
      SELECT
        SUM(CASE WHEN name = 'users' THEN 1 ELSE 0 END) AS users,
        SUM(CASE WHEN name = 'posts' THEN 1 ELSE 0 END) AS posts,
        SUM(CASE WHEN name = 'pages' THEN 1 ELSE 0 END) AS pages,
        SUM(CASE WHEN name = 'site_settings' THEN 1 ELSE 0 END) AS settings,
        SUM(CASE WHEN name = 'vjblog_schema_migrations' THEN 1 ELSE 0 END) AS migrations
      FROM sqlite_master WHERE type = 'table'
    `).get();
    const requiredTablesPresent = Number(tables.users) > 0
      && Number(tables.posts) > 0
      && Number(tables.pages) > 0
      && Number(tables.settings) > 0;
    let counts = {
      admin_user_count: 0,
      published_post_count: 0,
      site_title_count: 0,
      schema_version_count: 0,
    };
    if (requiredTablesPresent && Number(tables.migrations) > 0) {
      counts = db.prepare(`
        SELECT
          (SELECT COUNT(*) FROM users WHERE username = 'admin' AND role = 'admin') AS admin_user_count,
          (SELECT COUNT(*) FROM posts WHERE status = 'published'
            OR (status = 'scheduled' AND published_at IS NOT NULL AND published_at <= CURRENT_TIMESTAMP)) AS published_post_count,
          (SELECT COUNT(*) FROM site_settings WHERE key = 'site_title' AND value <> '') AS site_title_count,
          (SELECT COUNT(*) FROM vjblog_schema_migrations WHERE id = 1 AND version = 1) AS schema_version_count
      `).get();
    }
    const schemaReady = requiredTablesPresent && Number(tables.migrations) > 0
      && Number(counts.schema_version_count) > 0
      && Number(counts.admin_user_count) > 0
      && Number(counts.site_title_count) > 0;
    database = {
      engine: "sqlite",
      url: dbUrl,
      connected: true,
      schema_ready: schemaReady,
      status: schemaReady ? "ok" : "error",
      required_tables_present: requiredTablesPresent,
      schema_version: Number(counts.schema_version_count),
      admin_user_count: Number(counts.admin_user_count),
      published_post_count: Number(counts.published_post_count),
      site_title_present: Number(counts.site_title_count) > 0,
      schema_version_field_present: true,
    };
  } catch {}
  return {
    status: ready && database.status === "ok" ? "ok" : "error",
    app: {
      name: "vjblog",
      env: process.env.VJ_ENV ?? "development",
      root_dir: root,
      content_dir_ready: statSync(join(root, "content"), { throwIfNoEntry: false })?.isDirectory() ?? false,
      media_dir_ready: statSync(join(root, "media"), { throwIfNoEntry: false })?.isDirectory() ?? false,
      uploads_dir_ready: statSync(join(root, "media", "uploads"), { throwIfNoEntry: false })?.isDirectory() ?? false,
      derived_dir_ready: statSync(join(root, "media", "derived"), { throwIfNoEntry: false })?.isDirectory() ?? false,
      status: ready ? "ok" : "error",
    },
    database,
  };
}

function listPosts(url) {
  let page = Number.parseInt(url.searchParams.get("page") ?? "1", 10);
  if (!Number.isFinite(page) || page <= 0) page = 1;
  let pageSize = Number.parseInt(url.searchParams.get("limit") ?? "10", 10);
  if (!Number.isFinite(pageSize) || pageSize <= 0) pageSize = 10;
  pageSize = Math.min(pageSize, 50);
  let rows = posts.all(pageSize, (page - 1) * pageSize);
  // A window count has no result on an empty page. Match VJ's count-and-
  // requery branch so an out-of-range request returns the last public page.
  const total = rows.length === 0 && page > 1
    ? Number(publicPostCount.get().total) : Number(rows[0]?.total ?? 0);
  const totalPages = Math.max(1, Math.ceil(total / pageSize));
  if (page > totalPages) {
    page = totalPages;
    rows = posts.all(pageSize, (page - 1) * pageSize);
  }
  const items = rows.map(row => ({
    id: String(row.id), title: row.title, slug: row.slug, excerpt: row.excerpt,
    published_at: row.published_at ?? "", author_username: row.author_username ?? "",
    author_display_name: row.author_display_name ?? "", cover_media_id: String(row.cover_media_id ?? 0),
    cover_storage_path: row.cover_storage_path ?? "", cover_alt_text: row.cover_alt_text ?? "",
    cover_mime_type: row.cover_mime_type ?? "", updated_at: row.updated_at ?? "",
  }));
  return { items, page: String(page), page_size: String(pageSize),
    total_items: String(total), total_pages: String(totalPages) };
}

function metadata() {
  const values = {
    site_title: "VJ Blog", site_tagline: "A real blog and CMS built on the VJ Language.",
    site_description: "VJ Blog is the reference blog and CMS product for the VJ Language.",
    site_about_url: "/about", site_github_url: "", site_x_url: "",
  };
  for (const row of settings.all()) values[row.key] = row.value;
  return values;
}

function postDetail(slug) {
  const row = postBySlug.get(slug);
  if (!row) return null;
  const taxonomy = statement => statement.all(row.id).map(item => ({
    id: String(item.id), name: item.name, slug: item.slug,
    description: item.description ?? "",
  }));
  return { post: {
    id: String(row.id), title: row.title, slug: row.slug,
    excerpt: row.excerpt, published_at: row.published_at ?? "",
    author_username: row.author_username ?? "",
    author_display_name: row.author_display_name ?? "",
    cover_media_id: String(row.cover_media_id ?? 0),
    cover_storage_path: row.cover_storage_path ?? "",
    cover_alt_text: row.cover_alt_text ?? "",
    cover_mime_type: row.cover_mime_type ?? "",
    updated_at: row.updated_at ?? "", body_html: row.body_html ?? "",
    created_at: row.created_at ?? "",
    cover_original_name: row.cover_original_name ?? "",
    cover_size_bytes: String(row.cover_size_bytes ?? 0),
    categories: taxonomy(categoriesByPost), tags: taxonomy(tagsByPost),
  } };
}

const server = createServer((request, response) => {
  try {
    const url = new URL(request.url ?? "/", "http://127.0.0.1");
    if (request.method !== "GET") return json(response, 405, { error: "method_not_allowed", message: "Method not allowed." });
    if (url.pathname === "/health") {
      const body = health();
      return json(response, body.status === "ok" ? 200 : 500, body);
    }
    if (url.pathname === "/api/posts") return json(response, 200, listPosts(url));
    const postMatch = url.pathname.match(/^\/api\/posts\/([^/]+)$/);
    if (postMatch) {
      const detail = postDetail(decodeURIComponent(postMatch[1]));
      return detail
        ? json(response, 200, detail)
        : json(response, 404, { error: "not_found", message: "Post not found." });
    }
    if (url.pathname === "/api/metadata") return json(response, 200, metadata());
    return json(response, 404, { error: "not_found", message: "Not found." });
  } catch (error) {
    json(response, 500, { error: "internal_error", message: error instanceof Error ? error.message : "Internal error." });
  }
});

server.listen(port, "127.0.0.1", () => {
  console.log(`Node equivalent VJBlog API listening on http://127.0.0.1:${port}`);
});

function shutdown() {
  server.close(() => { db.close(); process.exit(0); });
}
process.on("SIGINT", shutdown);
process.on("SIGTERM", shutdown);
