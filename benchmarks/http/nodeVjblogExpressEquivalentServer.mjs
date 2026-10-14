import { createRequire } from "node:module";
import { join } from "node:path";
import storageOwner from "./nodeVjblogSqliteStorage.cjs";
import transactionOwner from "./nodeVjblogTransaction.cjs";
import { VjblogDbWorkerPool } from "./nodeVjblogDbWorkerPool.mjs";
import { registerPublicReadHandlers } from "./nodeVjblogPublicReadHandlers.mjs";
import { healthFromProbe } from "./nodeVjblogHealth.mjs";
import { readHealthProbe, healthSchemaSql, prepareHealthQueries } from "./nodeVjblogHealthProbe.mjs";
import { registerAuthHandlers } from "./nodeVjblogAuthHandlers.mjs";
import { registerAdminReadHandlers } from "./nodeVjblogAdminReadHandlers.mjs";
import { registerTaxonomyMutationHandlers } from "./nodeVjblogTaxonomyMutationHandlers.mjs";
import { registerSettingsMutationHandler } from "./nodeVjblogSettingsMutationHandlers.mjs";
import { registerPageMutationHandlers } from "./nodeVjblogPageMutationHandlers.mjs";
import { registerPostMutationHandlers } from "./nodeVjblogPostMutationHandlers.mjs";
import { registerMediaMutationHandlers } from "./nodeVjblogMediaMutationHandlers.mjs";

const require = createRequire(new URL("../../website/package.json", import.meta.url));
const express = require("express");
const root = process.env.VJBLOG_ROOT;
const port = Number(process.env.VJBLOG_PORT ?? 3341);
if (!root) throw new Error("VJBLOG_ROOT is required");

const databasePath = join(root, "data", "vjblog.db");
const asyncDbWorkers = process.env.VJBLOG_NODE_DB_MODE === "workers";
const storageProfile = storageOwner.resolveStorageProfile(process.env.VJBLOG_SQLITE_PROFILE);
let dbPool = null, db = null, authDb = null, mainStorage = null;
let healthQueries, posts, settings, publicPostCount;
let closeDatabasePromise = null;
let server = null, shutdownStarted = false, shutdownPromise = null;
process.on("SIGINT", () => { void shutdown(); });
process.on("SIGTERM", () => { void shutdown(); });
try {
  const connection = storageOwner.openConfiguredDatabase(databasePath, storageProfile);
  mainStorage = connection.storage;
  authDb = connection.db;
  db = asyncDbWorkers ? null : authDb;
  if (asyncDbWorkers) dbPool = new VjblogDbWorkerPool(databasePath, {
    size: Number(process.env.VJBLOG_DB_WORKERS ?? 8),
    queueCapacity: Number(process.env.VJBLOG_DB_QUEUE_CAPACITY ?? 4096),
    storageProfile,
  });
  healthQueries = db ? prepareHealthQueries(db) : null;
  posts = db?.prepare(`
    SELECT posts.id, posts.title, posts.slug, posts.excerpt,
      COALESCE(posts.published_at, posts.created_at) AS published_at,
      COALESCE(posts.cover_media_id, 0) AS cover_media_id,
      COALESCE(media.storage_path, '') AS cover_storage_path,
      COALESCE(media.alt_text, '') AS cover_alt_text,
      COALESCE(media.mime_type, '') AS cover_mime_type,
      COALESCE(users.username, '') AS author_username,
      COALESCE(users.display_name, '') AS author_display_name,
      posts.updated_at, COUNT(*) OVER() AS total
    FROM posts LEFT JOIN media ON media.id = posts.cover_media_id
      LEFT JOIN users ON users.id = posts.author_id
    WHERE posts.status = 'published'
      OR (posts.status = 'scheduled' AND posts.published_at IS NOT NULL
          AND posts.published_at <= CURRENT_TIMESTAMP)
    ORDER BY COALESCE(posts.published_at, posts.created_at) DESC, posts.id ASC
    LIMIT ? OFFSET ?`);
  settings = db?.prepare("SELECT key, value FROM site_settings WHERE key IN ('site_title','site_tagline','site_description','site_about_url','site_github_url','site_x_url') ORDER BY key");
  publicPostCount = db?.prepare(`SELECT COUNT(*) AS total FROM posts WHERE status = 'published' OR (status = 'scheduled' AND published_at IS NOT NULL AND published_at <= CURRENT_TIMESTAMP)`);

  if (dbPool) await dbPool.ready();
  if (shutdownStarted) await shutdownPromise;
} catch (error) {
  try { await closeDatabase(); }
  catch (closeError) { throw new AggregateError([error, closeError], "Database startup and cleanup failed"); }
  throw error;
}

function positiveQueryInt(raw, fallback) {
  const value = String(raw ?? "").trim();
  if (!/^\d+$/.test(value)) return fallback;
  const parsed = Number(value);
  return Number.isSafeInteger(parsed) && parsed > 0 ? parsed : fallback;
}
function metadata() {
  const result = { site_title: "", site_tagline: "", site_description: "", site_about_url: "", site_github_url: "", site_x_url: "" };
  for (const row of settings.all()) result[row.key] = row.value;
  return result;
}

async function healthAsync() {
  const probe = await readHealthProbe(sql => {
    const schema = sql === healthSchemaSql;
    return dbPool ? dbPool.execute(schema ? "healthSchema" : "healthCounts")
      : (schema ? healthQueries.schema : healthQueries.counts).get();
  });
  return healthFromProbe(probe, { root, environment: process.env.VJ_ENV });
}

function listPosts(request) {
  let page = positiveQueryInt(request.query.page, 1);
  let pageSize = positiveQueryInt(request.query.limit, 10);
  pageSize = Math.min(pageSize, 50);
  let rows = posts.all(pageSize, (page - 1) * pageSize);
  const total = rows.length === 0 && page > 1 ? Number(publicPostCount.get().total) : Number(rows[0]?.total ?? 0);
  const totalPages = Math.max(1, Math.ceil(total / pageSize));
  if (page > totalPages) { page = totalPages; rows = posts.all(pageSize, (page - 1) * pageSize); }
  return { items: rows.map(row => ({
    id: String(row.id), title: row.title, slug: row.slug, excerpt: row.excerpt,
    published_at: row.published_at ?? "", author_username: row.author_username ?? "",
    author_display_name: row.author_display_name ?? "", cover_media_id: String(row.cover_media_id ?? 0),
    cover_storage_path: row.cover_storage_path ?? "", cover_alt_text: row.cover_alt_text ?? "",
    cover_mime_type: row.cover_mime_type ?? "", updated_at: row.updated_at ?? "",
  })), page: String(page), page_size: String(pageSize), total_items: String(total), total_pages: String(totalPages) };
}

async function listPostsAsync(request) {
  if (!dbPool) return listPosts(request);
  let page = positiveQueryInt(request.query.page, 1);
  let pageSize = positiveQueryInt(request.query.limit, 10);
  pageSize = Math.min(pageSize, 50);
  const rows = await dbPool.execute("posts", { pageSize, offset: (page - 1) * pageSize });
  const total = rows.length === 0 && page > 1
    ? Number((await dbPool.execute("count")).total)
    : Number(rows[0]?.total ?? 0);
  const totalPages = Math.max(1, Math.ceil(total / pageSize));
  if (page > totalPages) {
    page = totalPages;
    rows.splice(0, rows.length,
      ...await dbPool.execute("posts", { pageSize, offset: (page - 1) * pageSize }));
  }
  return { items: rows.map(row => ({
    id: String(row.id), title: row.title, slug: row.slug, excerpt: row.excerpt,
    published_at: row.published_at ?? "", author_username: row.author_username ?? "",
    author_display_name: row.author_display_name ?? "", cover_media_id: String(row.cover_media_id ?? 0),
    cover_storage_path: row.cover_storage_path ?? "", cover_alt_text: row.cover_alt_text ?? "",
    cover_mime_type: row.cover_mime_type ?? "", updated_at: row.updated_at ?? "",
  })), page: String(page), page_size: String(pageSize), total_items: String(total), total_pages: String(totalPages) };
}

async function metadataAsync() {
  const rows = dbPool ? await dbPool.execute("metadata") : settings.all();
  const result = { site_title: "", site_tagline: "", site_description: "", site_about_url: "", site_github_url: "", site_x_url: "" };
  for (const row of rows) result[row.key] = row.value;
  return result;
}

function readAll(sql, params = []) {
  return dbPool
    ? dbPool.execute("queryAll", { sql, params })
    : Promise.resolve(db.prepare(sql).all(...params));
}

function readOne(sql, params = []) {
  return dbPool
    ? dbPool.execute("queryOne", { sql, params })
    : Promise.resolve(db.prepare(sql).get(...params));
}

function write(sql, params = []) {
  return dbPool
    ? dbPool.execute("queryRun", { sql, params })
    : Promise.resolve(db.prepare(sql).run(...params));
}

function transaction(steps) {
  return dbPool ? dbPool.execute("transactionBatch", { steps })
    : Promise.resolve(transactionOwner.runTransactionBatch(db, steps));
}

function closeDatabase() {
  if (closeDatabasePromise) return closeDatabasePromise;
  closeDatabasePromise = (async () => {
    const errors = [];
    if (dbPool) { try { await dbPool.close(); } catch (error) { errors.push(error); } }
    if (authDb) { try { storageOwner.closeConfiguredDatabase(authDb, mainStorage); } catch (error) { errors.push(error); } }
    if (errors.length) throw new AggregateError(errors, "Database owners failed to close");
  })();
  return closeDatabasePromise;
}

// VJBlog validates its data-plane schema before constructing and listening on
// the API app. Do the same work before Node reports readiness.
try {
  if ((await healthAsync()).status !== "ok") {
    throw new Error("VJBlog schema is not ready; run vjblog/migrate.vj before starting the API");
  }
} catch (error) {
  try { await closeDatabase(); }
  catch (closeError) { throw new AggregateError([error, closeError], "Schema validation and cleanup failed"); }
  throw error;
}
if (shutdownStarted) await shutdownPromise;

const app = express();
// Keep the registration graph aligned with vjblog/src/api/routes.vj. Route
// coverage is complete, but complete cross-runtime response equivalence has
// not been measured yet.
app.disable("x-powered-by");
app.use((_request, response, next) => {
  response.set("X-Content-Type-Options", "nosniff");
  response.set("X-Frame-Options", "SAMEORIGIN");
  response.set("Referrer-Policy", "strict-origin-when-cross-origin");
  response.set("Permissions-Policy", "camera=(), microphone=(), geolocation=()");
  next();
});
app.use(express.json({ limit: "1mb" }));
// Match the application transport middleware's request-id, development
// origin policy, and request accounting before route dispatch.
const allowedOrigin = process.env.VJBLOG_CORS_ORIGIN ?? "";
const rateLimit = new Map();
const rateLimitMax = Number(process.env.VJBLOG_RATE_LIMIT_MAX_REQUESTS ?? 100);
let requestCounter = 0;
app.use((request, response, next) => {
  const requestId = request.get("x-request-id") || `req-${++requestCounter}-1`;
  request.requestId = requestId;
  response.set("X-Request-ID", requestId);
  response.set("Cache-Control", "no-store, max-age=0, must-revalidate");
  const origin = request.get("origin")?.trim() ?? "";
  if (origin && allowedOrigin && origin !== allowedOrigin) {
    return response.status(403).json({ error: "origin_not_allowed", message: "The request origin is not allowed." });
  }
  if (origin && !allowedOrigin && (process.env.VJ_ENV ?? "development") !== "production" &&
      !/^https?:\/\/(localhost|127\.0\.0\.1)(:\d+)?$/i.test(origin)) {
    return response.status(403).json({ error: "origin_not_allowed", message: "The request origin is not allowed." });
  }
  const now = Date.now();
  const key = request.ip;
  let bucket = rateLimit.get(key);
  if (!bucket || now - bucket.startedAt >= 60_000) {
    bucket = { startedAt: now, count: 0 };
    rateLimit.set(key, bucket);
  }
  if (bucket.count >= rateLimitMax) {
    response.set("Retry-After", "60");
    return response.status(429).json({ error: "rate_limited", message: "Too many requests." });
  }
  bucket.count++;
  return next();
});

const publicReadRoutes = [
  ["/health", async (_request, response) => {
    const body = await healthAsync();
    return response.status(body.status === "ok" ? 200 : 500).json(body);
  }],
  ["/api/metadata", async (_request, response) => response.json(await metadataAsync())],
  ["/api/posts", async (request, response) => response.json(await listPostsAsync(request))],
];

registerPublicReadHandlers(app, { readAll, readOne });
for (const [path, handler] of publicReadRoutes) app.get(path, handler);

const auth = registerAuthHandlers(app, { db: authDb, env: process.env });
registerAdminReadHandlers(app, {
  readAll,
  readOne,
  requireAuthenticatedUser: auth.requireAuthenticatedUser,
});
registerTaxonomyMutationHandlers(app, { readOne, write, requireAuthenticatedUser: auth.requireAuthenticatedUser });
registerSettingsMutationHandler(app, { readAll, readOne, write, requireAuthenticatedUser: auth.requireAuthenticatedUser });
registerPageMutationHandlers(app, { readOne, write, requireAuthenticatedUser: auth.requireAuthenticatedUser });
registerPostMutationHandlers(app, { readOne, write, transaction, requireAuthenticatedUser: auth.requireAuthenticatedUser });
registerMediaMutationHandlers(app, { root, readOne, write, requireAuthenticatedUser: auth.requireAuthenticatedUser });
app.use((_request, response) => response.status(404).json({ error: "not_found", message: "Not found." }));
app.use((error, _request, response, _next) => {
  response.status(error.status ?? 500).json({ error: "internal_error", message: "The API could not complete the request." });
});
try { server = app.listen(port, "127.0.0.1"); }
catch (error) {
  try { await closeDatabase(); }
  catch (closeError) { throw new AggregateError([error, closeError], "Listener startup and cleanup failed"); }
  throw error;
}
server.on("error", error => { void shutdown(error); });

function shutdown(cause = null) {
  if (shutdownPromise) return shutdownPromise;
  shutdownStarted = true;
  shutdownPromise = (async () => {
    const errors = cause ? [cause] : [];
    if (server?.listening) {
      try { await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve())); }
      catch (error) { errors.push(error); }
    }
    try { await closeDatabase(); } catch (error) { errors.push(error); }
    if (errors.length) console.error(new AggregateError(errors, "Application shutdown failed"));
    process.exit(errors.length ? 1 : 0);
  })();
  return shutdownPromise;
}
