import { setTimeout as delay } from "node:timers/promises";
import { VjblogDatabase } from "./nodeVjblogDatabase.mjs";
import { healthSchemaSql } from "./nodeVjblogHealthProbe.mjs";

export const publishSql = "UPDATE posts SET status = 'published', updated_at = CURRENT_TIMESTAMP WHERE status = 'scheduled' AND published_at IS NOT NULL AND published_at <= CURRENT_TIMESTAMP";

async function withDatabase(filename, operation, { signal, storageProfile } = {}) {
  signal?.throwIfAborted();
  const database = new VjblogDatabase(filename, { readConnections: 1, storageProfile });
  let value, failure;
  try {
    await database.ready(); signal?.throwIfAborted();
    value = await operation(database);
  } catch (error) { failure = error; }
  try { await database.close(); }
  catch (error) {
    throw new AggregateError(failure ? [failure, error] : [error], "Publication owner close failed");
  }
  if (failure) throw failure;
  return value;
}

export function publicationSchemaReady(filename, options = {}) {
  return withDatabase(filename, async database => {
    const schema = await database.readOne(healthSchemaSql, [], { signal: options.signal });
    return ["users_table", "posts_table", "pages_table", "settings_table", "migrations_table"]
      .every(key => schema[key] > 0);
  }, options);
}

export function publicationCancelled(error, signal) {
  return signal?.aborted && !(error instanceof AggregateError) &&
    (error === signal.reason || error?.name === "AbortError" || error?.code === "SQLITE_INTERRUPT");
}

export function publishOnce(filename, options = {}) {
  return withDatabase(filename, async database => {
    try {
      const result = await database.write(publishSql, [], { signal: options.signal });
      return { status: "ok", published_count: result.changes, message: "" };
    } catch (error) {
      if (publicationCancelled(error, options.signal)) throw error;
      return { status: "error", published_count: 0, message: "Failed to publish due scheduled posts." };
    }
  }, options);
}

export function workerIntervalMs(raw = "") {
  const text = raw.trim();
  if (!/^[0-9]+$/.test(text)) return 0n;
  let value = 0n;
  for (const digit of text) value = BigInt.asIntN(64, value * 10n + BigInt(digit));
  return value;
}

export async function publicationLoop(filename, interval, emit, options = {}) {
  const milliseconds = interval < 1000n ? 60000n : interval;
  while (!options.signal?.aborted) {
    const result = await publishOnce(filename, options);
    emit(result);
    let remaining = milliseconds;
    while (remaining > 0n) {
      const chunk = remaining > 2147483647n ? 2147483647n : remaining;
      await delay(Number(chunk), undefined, { signal: options.signal });
      remaining -= chunk;
    }
  }
}

export function publicationJson(value) {
  return JSON.stringify(value, (_key, item) => typeof item === "bigint" ? JSON.rawJSON(item.toString()) : item);
}
