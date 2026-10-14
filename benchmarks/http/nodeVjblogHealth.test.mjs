import assert from "node:assert/strict";
import { mkdirSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { test } from "node:test";
import { healthFromProbe } from "./nodeVjblogHealth.mjs";

test("VJBlog health projection reports directory and schema readiness with Node field types", () => {
  const root = mkdtempSync(join(tmpdir(), "vjblog-health-"));
  mkdirSync(join(root, "content"));
  mkdirSync(join(root, "media", "uploads"), { recursive: true });
  mkdirSync(join(root, "media", "derived"), { recursive: true });
  try {
    const probe = {
      users_table: 1, posts_table: 1, pages_table: 1, settings_table: 1,
      migrations_table: 1, schema_version: 1, admin_user_count: 1,
      published_post_count: 4, site_title_present: 1,
    };
    assert.deepEqual(healthFromProbe(probe, { root, environment: "test" }), {
      status: "ok",
      app: {
        name: "vjblog", env: "test", root_dir: root,
        content_dir_ready: true, media_dir_ready: true, uploads_dir_ready: true,
        derived_dir_ready: true, status: "ok",
      },
      database: {
        engine: "sqlite", url: `sqlite:${join(root, "data", "vjblog.db")}`, connected: true,
        schema_ready: true, status: "ok", required_tables_present: true,
        schema_version: 1, admin_user_count: 1, published_post_count: 4,
        site_title_present: true,
      },
    });
    rmSync(join(root, "content"), { recursive: true });
    const unhealthy = healthFromProbe({ ...probe, site_title_present: 0 }, { root, environment: "" });
    assert.equal(unhealthy.status, "error");
    assert.equal(unhealthy.app.env, "");
    assert.equal(unhealthy.app.content_dir_ready, false);
    assert.equal(unhealthy.database.schema_ready, false);
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});
