import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { after, before, test } from "node:test";
import { registerSettingsMutationHandler } from "./nodeVjblogSettingsMutationHandlers.mjs";

let tempDirectory;
let database;
let handler;
let userRole = "admin";

before(() => {
  tempDirectory = mkdtempSync(join(tmpdir(), "vjblog-node-settings-mutation-"));
  database = new DatabaseSync(join(tempDirectory, "settings.db"));
  database.exec(`
    CREATE TABLE media (id INTEGER PRIMARY KEY, storage_path TEXT NOT NULL);
    CREATE TABLE site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL, updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP);
    CREATE TABLE users (
      id INTEGER PRIMARY KEY, role TEXT NOT NULL, display_name TEXT NOT NULL DEFAULT '', bio TEXT NOT NULL DEFAULT '',
      website_url TEXT NOT NULL DEFAULT '', github_url TEXT NOT NULL DEFAULT '', x_url TEXT NOT NULL DEFAULT '', avatar_media_id INTEGER NOT NULL DEFAULT 0
    );
    INSERT INTO media VALUES (3, 'media/logo.svg');
    INSERT INTO users (id, role) VALUES (7, 'admin');
  `);
  const app = { patch(path, callback) { assert.equal(path, "/api/v1/admin/settings"); handler = callback; } };
  registerSettingsMutationHandler(app, {
    readAll: async (sql, params = []) => database.prepare(sql).all(...params),
    readOne: async (sql, params = []) => database.prepare(sql).get(...params),
    write: async (sql, params = []) => database.prepare(sql).run(...params),
    requireAuthenticatedUser(request, response) {
      if (request.authenticated) return { id: 7, role: userRole };
      response.status(401).json({ error: "unauthorized", message: "Authentication required." });
      return null;
    },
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

async function call(body, { authenticated = true } = {}) {
  const result = response();
  await handler({ authenticated, body }, result);
  return result;
}

test("settings mutation enforces authentication, admin role, and required contract fields", async () => {
  const unauthenticated = await call({}, { authenticated: false });
  assert.equal(unauthenticated.statusCode, 401);
  userRole = "editor";
  const editor = await call({ site_title: "Site", public_theme: "default" });
  assert.equal(editor.statusCode, 403);
  userRole = "admin";
  assert.deepEqual((await call([])).body, { error: "invalid_request", message: "A JSON object is required." });
  assert.deepEqual((await call({ site_title: " ", public_theme: "default" })).body,
    { error: "validation_error", message: "Site title is required." });
  assert.deepEqual((await call({ site_title: "Site", public_theme: "unknown" })).body,
    { error: "validation_error", message: "Public theme must be default or classic." });
});

test("settings mutation validates media IDs, persists the baseline and author profile, and returns loaded settings", async () => {
  const invalidMedia = await call({ site_title: "Site", public_theme: "default", site_logo_media_id: "999" });
  assert.equal(invalidMedia.statusCode, 400);
  assert.deepEqual(invalidMedia.body, {
    error: "validation_error",
    message: "Selected brand assets and author avatar must reference existing media records.",
  });

  const saved = await call({
    site_title: "  VJ Press  ", site_tagline: "Tagline", site_description: "Description",
    site_footer_text: "Footer", site_about_url: "/about", site_github_url: "https://github.com/vj",
    site_x_url: "", site_logo_media_id: "3", site_favicon_media_id: "0", public_theme: " classic ",
    author_display_name: "Editor", author_bio: "Bio", author_website_url: "https://example.test",
    author_github_url: "https://github.com/editor", author_x_url: "@editor", author_avatar_media_id: "3",
  });
  assert.equal(saved.statusCode, 200);
  assert.deepEqual(saved.body.settings, {
    site_title: "VJ Press", site_tagline: "Tagline", site_description: "Description", site_footer_text: "Footer",
    site_about_url: "/about", site_github_url: "https://github.com/vj", site_x_url: "",
    site_logo_media_id: "3", site_favicon_media_id: "0", site_logo_storage_path: "media/logo.svg",
    site_favicon_storage_path: "", public_theme: "classic", public_article_page_size: "10", home_page_id: "0",
    author_display_name: "Editor", author_bio: "Bio", author_website_url: "https://example.test",
    author_github_url: "https://github.com/editor", author_x_url: "@editor", author_avatar_media_id: "3",
  });
  assert.deepEqual({ ...database.prepare("SELECT display_name, bio, website_url, github_url, x_url, avatar_media_id FROM users WHERE id = 7").get() }, {
    display_name: "Editor", bio: "Bio", website_url: "https://example.test", github_url: "https://github.com/editor",
    x_url: "@editor", avatar_media_id: 3,
  });
  const siteOnly = await call({ site_title: "Renamed", public_theme: "default", home_page_id: "0", public_article_page_size: "25" });
  assert.equal(siteOnly.statusCode, 200);
  assert.equal(siteOnly.body.settings.author_bio, "Bio");
  assert.equal(siteOnly.body.settings.public_article_page_size, "25");

});
