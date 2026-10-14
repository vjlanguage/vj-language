import assert from "node:assert/strict";
import { createRequire } from "node:module";
import { DatabaseSync } from "node:sqlite";
import { validateFixtureHeaders } from "./vjblog_response_contract.mjs";

export const adminReadPaths = [
  "/api/v1/admin/posts/9001",
  "/api/v1/admin/pages/9201",
  "/api/v1/admin/categories",
  "/api/v1/admin/tags",
  "/api/v1/admin/settings",
];

const credentials = { username: "admin", password: "vjblog-fixture-admin-read" };
const requireBenchmarkDependency = createRequire(new URL("../../benchmarks/http/package.json", import.meta.url));
let fixturePasswordHash;

export function adminReadCredentials() {
  return credentials;
}

export function resetAdminReadFixture(databasePath) {
  fixturePasswordHash ??= requireBenchmarkDependency("bcryptjs").hashSync(credentials.password, 10);
  const db = new DatabaseSync(databasePath);
  try {
    const admin = db.prepare("SELECT id, role FROM users WHERE username = 'admin'").get();
    assert.ok(admin && admin.role === "admin", "Migrated fixture administrator exists");
    db.prepare("UPDATE users SET password_hash = ?, is_active = 1, auth_version = 0 WHERE id = ?")
      .run(fixturePasswordHash, admin.id);
    db.prepare("DELETE FROM refresh_tokens WHERE user_id = ?").run(admin.id);
  } finally { db.close(); }
}

export function validateAdminReadResponse(path, body, status = 200, rawHeaders = null) {
  assert.equal(status, 200, `Admin read status: ${path}`);
  if (rawHeaders) validateFixtureHeaders(path, rawHeaders);
  const actual = JSON.parse(body);
  const expected = path === "/api/v1/admin/posts/9001" ? { post: {
    id: "9001", title: 'Quoted "post"', slug: "fixture-one", excerpt: "line one\nline two",
    status: "published", published_at: "2020-02-01 00:00:00", created_at: "2020-01-01 00:00:00",
    updated_at: "2020-02-02 00:00:00", body_source: "", body_html: "", cover_media_id: "9001",
    cover_storage_path: "media/fixture.png", cover_alt_text: 'An "image"',
    cover_original_name: "fixture.png", seo_title: "", seo_description: "",
    author_username: "fixture-author", author_display_name: "Fixture Author",
  } } : path === "/api/v1/admin/pages/9201" ? { page: {
    id: "9201", title: "Fixture Page", slug: "fixture-page", excerpt: "Page fixture excerpt",
    body_source: "", body_html: "<p>Fixture page body</p>", status: "published", show_in_nav: "1",
    nav_order: "3", nav_label: "Fixture", cover_media_id: "0", cover_storage_path: "",
    cover_alt_text: "", cover_original_name: "", cover_mime_type: "", seo_title: "Fixture SEO title",
    seo_description: "Fixture SEO description", created_at: "2020-01-03 00:00:00",
    updated_at: "2020-01-04 00:00:00",
  } } : path === "/api/v1/admin/categories" ? { items: [
    { id: "9101", name: "Engineering", slug: "engineering", description: "Runtime performance" },
    { id: "1", name: "General", slug: "general", description: "Default category for seeded content" },
  ] } : path === "/api/v1/admin/tags" ? { items: [
    { id: "1", name: "foundation", slug: "foundation", description: "" },
    { id: "9101", name: "Native", slug: "native", description: "" },
  ] } : path === "/api/v1/admin/settings" ? { settings: {
    site_title: 'Fixture "title"', site_tagline: "line one\nline two",
    site_description: "Escapes: \\ / < > &", site_footer_text: "Built with the VJ Language for a real publishing workflow.",
    site_about_url: "/about", site_github_url: "", site_x_url: "", site_logo_media_id: "0",
    site_favicon_media_id: "0", site_logo_storage_path: "", site_favicon_storage_path: "", public_theme: "default",
  } } : null;
  assert.ok(expected, `No admin-read fixture oracle for ${path}`);
  assert.deepStrictEqual(actual, expected, `Admin read response contract: ${path}`);
}
