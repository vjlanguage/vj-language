const { parentPort, workerData } = require("node:worker_threads");
const { openConfiguredDatabase, closeConfiguredDatabase } = require("./nodeVjblogSqliteStorage.cjs");

const { prepareHealthQueries } = require("./nodeVjblogHealthQueries.cjs");

const { runTransactionBatch } = require("./nodeVjblogTransaction.cjs");

if (!parentPort) throw new Error("database worker must run inside worker_threads");

const { db, storage } = openConfiguredDatabase(workerData.databasePath, workerData.storageProfile);
const healthQueries = prepareHealthQueries(db);
const statements = {
  metadata: db.prepare("SELECT key, value FROM site_settings WHERE key IN ('site_title','site_tagline','site_description','site_about_url','site_github_url','site_x_url') ORDER BY key"),
  posts: db.prepare(`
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
    LIMIT ? OFFSET ?`),
  count: db.prepare(`SELECT COUNT(*) AS total FROM posts WHERE status = 'published' OR (status = 'scheduled' AND published_at IS NOT NULL AND published_at <= CURRENT_TIMESTAMP)`),
};

parentPort.on("message", message => {
  if (message.operation === "close") {
    try {
      const outcome = closeConfiguredDatabase(db, storage);
      parentPort.postMessage({ operation: "closed", outcome });
    } catch (error) {
      parentPort.postMessage({ operation: "close-failed", message: error.message,
        errors: (error.errors ?? [error]).map(item => ({ message: item.message, code: item.errcode ?? null })) });
      process.exitCode = 1;
    } finally { parentPort.close(); }
    return;
  }
  try {
    let value;
    switch (message.operation) {
      case "transactionBatch": value = runTransactionBatch(db, message.args.steps); break;
      case "healthSchema": value = healthQueries.schema.get(); break;
      case "healthCounts": value = healthQueries.counts.get(); break;
      case "metadata": value = statements.metadata.all(); break;
      case "posts": value = statements.posts.all(message.args.pageSize, message.args.offset); break;
      case "count": value = statements.count.get(); break;
      case "queryAll": value = db.prepare(message.args.sql).all(...message.args.params); break;
      case "queryOne": value = db.prepare(message.args.sql).get(...message.args.params); break;
      case "queryRun": value = db.prepare(message.args.sql).run(...message.args.params); break;
      default: throw new Error(`unknown database operation: ${message.operation}`);
    }
    parentPort.postMessage({ id: message.id, value });
  } catch (error) {
    parentPort.postMessage({ id: message.id, error: error instanceof Error ? error.message : String(error) });
  }
});
parentPort.postMessage({ operation: "ready", storage });
