import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { loadPackageEnv } from "./env-file.mjs";
import { createOSSClient } from "./oss-credentials.mjs";
import { ossConfiguration } from "./oss-media-worker.mjs";

const format = "vjblog-content";
const version = 2;
const stringFields = {
  authors: ["username", "display_name"],
  categories: ["name", "slug", "description"],
  tags: ["name", "slug"],
  templates: ["name", "body_source"],
  posts: ["title", "slug", "excerpt", "body_source", "status", "seo_title", "seo_description", "created_at", "updated_at"],
  pages: ["title", "slug", "excerpt", "body_source", "status", "nav_label", "seo_title", "seo_description", "created_at", "updated_at"],
  media: ["storage_path", "original_name", "mime_type", "size_bytes", "alt_text", "provider", "object_key", "created_at"],
};

const queries = {
  authors: "SELECT CAST(id AS TEXT) AS id, username, display_name FROM users ORDER BY users.id",
  categories: "SELECT CAST(id AS TEXT) AS id, name, slug, description FROM categories ORDER BY categories.id",
  tags: "SELECT CAST(id AS TEXT) AS id, name, slug FROM tags ORDER BY tags.id",
  templates: "SELECT CAST(id AS TEXT) AS id, name, body_source FROM markdown_templates ORDER BY id",
  posts: `SELECT CAST(posts.id AS TEXT) AS id, title, slug, excerpt, body_source, status, published_at,
    CAST(author_id AS TEXT) AS author_id, CAST(NULLIF(cover_media_id, 0) AS TEXT) AS cover_media_id,
    seo_title, seo_description, created_at, updated_at, is_private,
    CAST(EXISTS (SELECT 1 FROM post_discussion WHERE post_id = posts.id) AS TEXT) AS accepting_comments FROM posts
    WHERE NOT EXISTS (SELECT 1 FROM post_trash WHERE post_id = posts.id) ORDER BY posts.id`,
  pages: `SELECT CAST(id AS TEXT) AS id, title, slug, excerpt, body_source, status, show_in_nav, nav_order,
    nav_label, CAST(NULLIF(cover_media_id, 0) AS TEXT) AS cover_media_id, seo_title, seo_description, created_at, updated_at, is_private
    FROM pages WHERE NOT EXISTS (SELECT 1 FROM page_trash WHERE page_id = pages.id) ORDER BY pages.id`,
  post_categories: `SELECT CAST(post_id AS TEXT) AS post_id, CAST(category_id AS TEXT) AS category_id
    FROM post_categories JOIN posts ON posts.id = post_categories.post_id
    JOIN categories ON categories.id = post_categories.category_id
    WHERE NOT EXISTS (SELECT 1 FROM post_trash WHERE post_trash.post_id = posts.id)
    ORDER BY posts.id, categories.id`,
  post_tags: `SELECT CAST(post_id AS TEXT) AS post_id, CAST(tag_id AS TEXT) AS tag_id
    FROM post_tags JOIN posts ON posts.id = post_tags.post_id JOIN tags ON tags.id = post_tags.tag_id
    WHERE NOT EXISTS (SELECT 1 FROM post_trash WHERE post_trash.post_id = posts.id)
    ORDER BY posts.id, tags.id`,
  media: `SELECT CAST(media.id AS TEXT) AS id, storage_path, original_name, mime_type,
    CAST(size_bytes AS TEXT) AS size_bytes, alt_text, caption, COALESCE(media_storage.provider, 'local') AS provider,
    COALESCE(media_storage.object_key, '') AS object_key, created_at
    FROM media LEFT JOIN media_storage ON media_storage.media_id = media.id ORDER BY media.id`,
};

function exportContent(root) {
  const db = new DatabaseSync(resolve(root, "data/vjblog.db"), { readOnly: true });
  try {
    db.exec("BEGIN");
    const data = Object.fromEntries(Object.entries(queries).map(([name, sql]) => [name, db.prepare(sql).all()]));
    db.exec("COMMIT");
    const snapshot = { format, version, ...data };
    validate(snapshot);
    return snapshot;
  } finally {
    db.close();
  }
}

function requireValid(condition, message) {
  if (!condition) throw new Error(message);
}

function idSet(data, name) {
  const ids = new Set();
  for (const item of data[name]) {
    requireValid(typeof item?.id === "string" && /^[1-9]\d*$/.test(item.id), `Invalid ID in ${name}`);
    requireValid(!ids.has(item.id), `Duplicate ID in ${name}: ${item.id}`);
    ids.add(item.id);
  }
  return ids;
}

function validate(data) {
  requireValid(data?.format === format && [1, version].includes(data.version), "Unsupported content export format or version");
  const collections = Object.keys(queries).filter((name) => name !== "templates" || Object.hasOwn(data, name));
  for (const name of collections) {
    requireValid(Array.isArray(data[name]), `Missing collection: ${name}`);
    for (const item of data[name]) {
      for (const key of stringFields[name] ?? []) {
        requireValid(typeof item?.[key] === "string", `Missing or invalid ${name}.${key}`);
      }
    }
  }
  const posts = idSet(data, "posts");
  const authors = idSet(data, "authors");
  const media = idSet(data, "media");
  if (collections.includes("templates")) {
    idSet(data, "templates");
    const names = new Set();
    for (const template of data.templates) {
      const name = template.name.replace(/[A-Z]/g, (letter) => letter.toLowerCase());
      requireValid(name.trim() && [...name].length <= 100 &&
        template.body_source.trim() && [...template.body_source].length <= 100000 && !names.has(name),
      `Invalid or duplicate template: ${template.id}`);
      names.add(name);
    }
  }
  idSet(data, "pages");
  const categoryIds = idSet(data, "categories");
  const tagIds = idSet(data, "tags");
  for (const name of ["posts", "pages", "categories", "tags"]) {
    const slugs = new Set();
    for (const entry of data[name]) {
      requireValid(typeof entry.slug === "string" && entry.slug && !slugs.has(entry.slug), `Invalid or duplicate slug in ${name}`);
      slugs.add(entry.slug);
    }
  }
  for (const entry of [...data.posts, ...data.pages]) {
    requireValid(typeof entry.title === "string" && typeof entry.body_source === "string", `Invalid content: ${entry.id}`);
    requireValid(entry.cover_media_id === null || media.has(entry.cover_media_id), `Unknown cover media for ${entry.slug}`);
    requireValid([0, 1].includes(entry.is_private) || (data.version === 1 && entry.is_private === undefined),
      `Invalid visibility for ${entry.slug}`);
  }
  for (const post of data.posts) {
    requireValid(post.accepting_comments === undefined || ["0", "1"].includes(post.accepting_comments), `Invalid discussion setting for ${post.slug}`);
    requireValid(["draft", "scheduled", "published", "archived"].includes(post.status), `Invalid status for ${post.slug}`);
    requireValid(post.published_at === null || typeof post.published_at === "string", `Invalid publication time for ${post.slug}`);
    requireValid(post.status !== "scheduled" || !!post.published_at, `Scheduled post requires a publication time: ${post.slug}`);
    requireValid(post.author_id === null || authors.has(post.author_id), `Unknown author for ${post.slug}`);
  }
  for (const page of data.pages) {
    requireValid(["draft", "published"].includes(page.status), `Invalid status for ${page.slug}`);
    requireValid([0, 1].includes(page.show_in_nav) && Number.isSafeInteger(page.nav_order), `Invalid navigation fields for ${page.slug}`);
  }
  for (const [links, terms, termKey] of [[data.post_categories, categoryIds, "category_id"], [data.post_tags, tagIds, "tag_id"]]) {
    const pairs = new Set();
    for (const link of links) {
      requireValid(posts.has(link?.post_id) && terms.has(link?.[termKey]), "Unknown content or taxonomy association");
      const pair = `${link.post_id}:${link[termKey]}`;
      requireValid(!pairs.has(pair), "Duplicate content or taxonomy association");
      pairs.add(pair);
    }
  }
  for (const item of data.media) {
    requireValid(item.caption === undefined || typeof item.caption === "string", `Invalid caption for media ${item.id}`);
    const isOss = item.provider === "oss";
    const validKey = typeof item.object_key === "string" && /^(?:[\w-]+\/)?[\w-][\w.-]*\.[a-z0-9]+$/i.test(item.object_key);
    requireValid(typeof item.size_bytes === "string" && /^\d+$/.test(item.size_bytes) && typeof item.mime_type === "string" && item.mime_type, `Invalid media metadata: ${item.id}`);
    requireValid(isOss
      ? validKey && item.storage_path === `/media/oss/${item.object_key}`
      : item.provider === "local" && typeof item.storage_path === "string" && item.storage_path.startsWith("/media/uploads/"),
    `Invalid storage reference for media ${item.id}`);
  }
  return Object.fromEntries(collections.map((name) => [name, data[name].length]));
}

async function verifyOss(snapshot) {
  validate(snapshot);
  const media = snapshot.media.filter((item) => item.provider === "oss");
  if (media.length === 0) return { checked: 0, verified: 0, failures: [] };
  loadPackageEnv(resolve(import.meta.dirname, ".."));
  const configuration = ossConfiguration(process.env);
  requireValid(configuration, "Configure the restored deployment's OSS bucket, prefix and credentials.");
  const client = await createOSSClient(configuration);
  const failures = [];
  for (const item of media) {
    const subject = { media_id: item.id, object_key: item.object_key };
    try {
      const result = await client.head(`${configuration.prefix}/${item.object_key}`);
      const size = String(result.res.headers["content-length"] ?? "");
      if (size !== item.size_bytes) {
        failures.push({ ...subject, reason: "size_mismatch", expected_bytes: item.size_bytes, actual_bytes: size });
      }
    } catch (error) {
      const missing = error.status === 404 || error.code === "NoSuchKey";
      failures.push({ ...subject, reason: missing ? "missing" : "request_failed" });
    }
  }
  return { checked: media.length, verified: media.length - failures.length, failures };
}

try {
  const [command, argument] = process.argv.slice(2);
  if (command === "export" && argument) console.log(JSON.stringify(exportContent(argument), null, 2));
  else if (command === "validate" && argument) {
    const snapshot = JSON.parse(readFileSync(argument, "utf8"));
    console.log(JSON.stringify({ format, version: snapshot.version, counts: validate(snapshot) }));
  } else if (command === "verify-oss" && argument) {
    const result = await verifyOss(JSON.parse(readFileSync(argument, "utf8")));
    console.log(JSON.stringify(result));
    if (result.failures.length > 0) process.exitCode = 1;
  } else {
    throw new Error("Usage: node content-export.mjs export <runtime-root> | validate <manifest.json> | verify-oss <manifest.json>");
  }
} catch (error) {
  console.error(error.message);
  process.exitCode = 1;
}
