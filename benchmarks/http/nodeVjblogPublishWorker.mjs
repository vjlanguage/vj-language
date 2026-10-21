import { mkdirSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { publicationSchemaReady, publishOnce, publicationLoop, publicationJson, workerIntervalMs, publicationCancelled } from "./nodeVjblogPublishService.mjs";

const controller = new AbortController();
const stop = () => controller.abort();
process.on("SIGINT", stop); process.on("SIGTERM", stop);

async function main() {
  const root = resolve(process.env.VJBLOG_ROOT?.trim() || join(dirname(fileURLToPath(import.meta.url)), "../../vjblog"));
  mkdirSync(join(root, "data"), { recursive: true });
  const filename = join(root, "data", "vjblog.db");
  const options = { signal: controller.signal, storageProfile: process.env.VJBLOG_SQLITE_PROFILE };
  console.log("=== VJ Blog Publish Worker ==="); console.log("Root: " + root);
  try {
    if (!await publicationSchemaReady(filename, options)) {
      console.log("VJBlog schema is not ready; run vjblog/migrate.vj before starting the publish worker");
      return 1;
    }
    const interval = workerIntervalMs(process.env.VJBLOG_WORKER_INTERVAL_MS);
    if (interval > 0n) {
      console.log("Starting background publish loop (interval_ms=" + interval + ")");
      await publicationLoop(filename, interval, result => console.log(publicationJson(result)), options);
    } else {
      console.log("[publish-worker] " + publicationJson(await publishOnce(filename, options)));
    }
    return 0;
  } catch (error) {
    if (publicationCancelled(error, controller.signal)) return 0;
    console.error(error); return 1;
  }
}

try { process.exitCode = await main(); }
finally { process.off("SIGINT", stop); process.off("SIGTERM", stop); }
