import { statSync } from "node:fs";
import { join } from "node:path";

function directoryReady(path) {
  try { return statSync(path).isDirectory(); } catch { return false; }
}

export function healthFromProbe(probe, { root, environment, databaseUrl = `sqlite:${join(root, "data", "vjblog.db")}` }) {
  const requiredTablesPresent = Number(probe.users_table) > 0 && Number(probe.posts_table) > 0 &&
    Number(probe.pages_table) > 0 && Number(probe.settings_table) > 0;
  const schemaVersionFieldPresent = Number(probe.migrations_table) > 0;
  const schemaVersion = schemaVersionFieldPresent ? Number(probe.schema_version) : 0;
  const adminUserCount = Number(probe.admin_user_count);
  const publishedPostCount = Number(probe.published_post_count);
  const siteTitlePresent = Number(probe.site_title_present) > 0;
  const schemaReady = requiredTablesPresent && schemaVersionFieldPresent && schemaVersion > 0 &&
    adminUserCount > 0 && siteTitlePresent;
  const app = {
    name: "vjblog", env: environment ?? "development", root_dir: root,
    content_dir_ready: directoryReady(join(root, "content")),
    media_dir_ready: directoryReady(join(root, "media")),
    uploads_dir_ready: directoryReady(join(root, "media", "uploads")),
    derived_dir_ready: directoryReady(join(root, "media", "derived")),
    status: "error",
  };
  app.status = app.content_dir_ready && app.media_dir_ready && app.uploads_dir_ready && app.derived_dir_ready
    ? "ok" : "error";
  const database = {
    engine: "sqlite", url: databaseUrl, connected: true,
    schema_ready: schemaReady, status: schemaReady ? "ok" : "error",
    required_tables_present: requiredTablesPresent, schema_version: schemaVersion,
    admin_user_count: adminUserCount, published_post_count: publishedPostCount,
    site_title_present: siteTitlePresent,
  };
  return { status: app.status === "ok" && database.status === "ok" ? "ok" : "error", app, database };
}
