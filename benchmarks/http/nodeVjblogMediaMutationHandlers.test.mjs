import assert from "node:assert/strict";
import { existsSync, mkdtempSync, mkdirSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { Readable } from "node:stream";
import { DatabaseSync } from "node:sqlite";
import { after, before, test } from "node:test";
import { registerMediaMutationHandlers } from "./nodeVjblogMediaMutationHandlers.mjs";

let tempDirectory;
let database;
let routes;

before(() => {
  tempDirectory = mkdtempSync(join(tmpdir(), "vjblog-node-media-mutations-"));
  mkdirSync(join(tempDirectory, "media", "uploads"), { recursive: true });
  database = new DatabaseSync(join(tempDirectory, "media.db"));
  database.exec(`
    CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL, original_name TEXT NOT NULL,
      mime_type TEXT NOT NULL, size_bytes INTEGER NOT NULL, alt_text TEXT NOT NULL DEFAULT '',
      created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP);
    CREATE TABLE posts (id INTEGER PRIMARY KEY, cover_media_id INTEGER NOT NULL DEFAULT 0, updated_at TEXT);
    CREATE TABLE pages (id INTEGER PRIMARY KEY, cover_media_id INTEGER NOT NULL DEFAULT 0, updated_at TEXT);
    CREATE TABLE users (id INTEGER PRIMARY KEY, avatar_media_id INTEGER NOT NULL DEFAULT 0);
    CREATE TABLE post_revisions (id INTEGER PRIMARY KEY, cover_media_id INTEGER NOT NULL DEFAULT 0);
    CREATE TABLE page_revisions (id INTEGER PRIMARY KEY, cover_media_id INTEGER NOT NULL DEFAULT 0);
    CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL, updated_at TEXT);
  `);
  routes = new Map();
  const app = Object.fromEntries(["post", "patch", "delete"].map(method => [method,
    (path, handler) => routes.set(`${method} ${path}`, handler)]));
  registerMediaMutationHandlers(app, {
    root: tempDirectory,
    readOne: async (sql, params = []) => database.prepare(sql).get(...params),
    write: async (sql, params = []) => database.prepare(sql).run(...params),
    requireAuthenticatedUser(request, response) {
      if (request.authenticated) return { id: 2, role: "editor" };
      response.status(401).json({ error: "unauthorized", message: "Authentication required." });
      return null;
    },
  });
  assert.equal(routes.size, 4);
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

function multipart(fields, files, boundary = "VJTESTBOUNDARY") {
  const chunks = [];
  for (const [name, value] of Object.entries(fields)) {
    chunks.push(Buffer.from(`--${boundary}\r\nContent-Disposition: form-data; name="${name}"\r\n\r\n${value}\r\n`));
  }
  for (const file of files) {
    chunks.push(Buffer.from(`--${boundary}\r\nContent-Disposition: form-data; name="${file.field}"; filename="${file.filename}"\r\nContent-Type: ${file.mime}\r\n\r\n`));
    chunks.push(Buffer.from(file.contents));
    chunks.push(Buffer.from("\r\n"));
  }
  chunks.push(Buffer.from(`--${boundary}--\r\n`));
  return { boundary, bytes: Buffer.concat(chunks) };
}

async function call(method, path, { id, body, multipartData, authenticated = true } = {}) {
  const result = response();
  const handler = routes.get(`${method} ${path}`);
  assert.ok(handler);
  const contentType = multipartData ? `multipart/form-data; boundary=${multipartData.boundary}` : "application/json";
  const request = {
    params: { id }, body, authenticated,
    headers: { "content-type": contentType },
    get(name) { return name.toLowerCase() === "content-type" ? contentType : ""; },
    pipe(destination) { return Readable.from([multipartData.bytes]).pipe(destination); },
  };
  await handler(request, result);
  return result;
}

test("media upload streams multipart fields and validated file bytes to storage and metadata", async () => {
  const form = multipart({ alt_text: "  Cover image  " }, [
    { field: "file", filename: "cover.png", mime: "image/png", contents: "PNGDATA-vj-test" },
  ]);
  const uploaded = await call("post", "/api/v1/admin/media", { multipartData: form });
  assert.equal(uploaded.statusCode, 201);
  assert.equal(uploaded.body.media.length, 1);
  const row = database.prepare("SELECT * FROM media WHERE id = ?").get(Number(uploaded.body.media[0].id));
  assert.equal(row.original_name, "cover.png");
  assert.equal(row.mime_type, "image/png");
  assert.equal(row.alt_text, "Cover image");
  assert.equal(Number(row.size_bytes), Buffer.byteLength("PNGDATA-vj-test"));
  assert.equal(readFileSync(join(tempDirectory, row.storage_path.slice(1))).toString(), "PNGDATA-vj-test");

  const badType = multipart({}, [{ field: "file", filename: "bad.png", mime: "image/png", contents: "not-an-image" }]);
  assert.equal((await call("post", "/api/v1/admin/media", { multipartData: badType })).statusCode, 415);
  assert.equal((await call("post", "/api/v1/admin/media", { body: {} })).statusCode, 400);
});

test("media metadata updates, file replacement, bulk operations, and deletion match VJ contracts", async () => {
  const initial = multipart({}, [{ field: "file", filename: "asset.png", mime: "image/png", contents: "PNGDATA-old" }]);
  const upload = await call("post", "/api/v1/admin/media", { multipartData: initial });
  const id = upload.body.media[0].id;
  const path = join(tempDirectory, database.prepare("SELECT storage_path FROM media WHERE id = ?").get(Number(id)).storage_path.slice(1));

  assert.deepEqual((await call("patch", "/api/v1/admin/media/:id", { id, body: { alt_text: " " } })).body,
    { error: "validation_error", message: "Alt text is required." });
  const replaced = multipart({ alt_text: "  New alt  " }, [
    { field: "replacement_file", filename: "asset.png", mime: "image/png", contents: "PNGDATA-new-content" },
  ]);
  const updated = await call("patch", "/api/v1/admin/media/:id", { id, multipartData: replaced });
  assert.equal(updated.statusCode, 200);
  assert.equal(updated.body.media.alt_text, "New alt");
  assert.equal(Number(updated.body.media.size_bytes), Buffer.byteLength("PNGDATA-new-content"));
  assert.equal(readFileSync(path).toString(), "PNGDATA-new-content");

  const mismatch = multipart({ alt_text: "Wrong type" }, [
    { field: "replacement_file", filename: "asset.gif", mime: "image/gif", contents: "GIF89a-payload" },
  ]);
  assert.deepEqual((await call("patch", "/api/v1/admin/media/:id", { id, multipartData: mismatch })).body,
    { error: "validation_error", message: "Replacement file must keep the same MIME type as the current asset." });
  assert.equal(readFileSync(path).toString(), "PNGDATA-new-content");

  const bulkUpdate = await call("post", "/api/v1/admin/media/bulk", { body: { operation: "update_alt_text", alt_text: "Bulk alt", ids: [id, "999"] } });
  assert.deepEqual(bulkUpdate.body, { ok: true, operation: "update_alt_text", updated: "1" });
  assert.equal(database.prepare("SELECT alt_text FROM media WHERE id = ?").get(Number(id)).alt_text, "Bulk alt");
  database.exec(`INSERT INTO posts (id, cover_media_id) VALUES (1, ${Number(id)});
    INSERT INTO site_settings (key, value) VALUES ('site_logo_media_id', '${id}');`);
  const deleted = await call("delete", "/api/v1/admin/media/:id", { id });
  assert.deepEqual(deleted.body, { ok: true, id });
  assert.equal(existsSync(path), false);
  assert.equal(database.prepare("SELECT cover_media_id FROM posts WHERE id = 1").get().cover_media_id, 0);
  assert.equal(database.prepare("SELECT value FROM site_settings WHERE key = 'site_logo_media_id'").get().value, "0");
});
