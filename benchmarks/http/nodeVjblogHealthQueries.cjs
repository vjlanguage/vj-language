const healthSchemaSql = `SELECT
  (SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = 'users') AS users_table,
  (SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = 'posts') AS posts_table,
  (SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = 'pages') AS pages_table,
  (SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = 'site_settings') AS settings_table,
  (SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = 'vjblog_schema_migrations') AS migrations_table`;

const healthCountsSql = `SELECT
  (SELECT COUNT(*) FROM users WHERE username = 'admin' AND role = 'admin') AS admin_user_count,
  (SELECT COUNT(*) FROM posts WHERE status = 'published'
    OR (status = 'scheduled' AND published_at IS NOT NULL
        AND published_at <= CURRENT_TIMESTAMP)) AS published_post_count,
  (SELECT COUNT(*) FROM site_settings WHERE key = 'site_title' AND value <> '') AS site_title_present,
  (SELECT COUNT(*) FROM vjblog_schema_migrations WHERE id = 1 AND version = 1) AS schema_version`;

function prepareHealthQueries(db) {
  return { schema: db.prepare(healthSchemaSql), counts: db.prepare(healthCountsSql) };
}

module.exports = { healthSchemaSql, healthCountsSql, prepareHealthQueries };
