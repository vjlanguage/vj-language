import { createReadStream } from "node:fs";
import { mkdir, readFile, readdir, rename, rm, stat, writeFile } from "node:fs/promises";
import { extname, join, resolve } from "node:path";
import { createServer } from "node:http";
import { DatabaseSync } from "node:sqlite";
import { pipeline } from "node:stream/promises";
import { loadPackageEnv } from "./env-file.mjs";

const packageRoot = resolve(import.meta.dirname, "..");
const taskIdPattern = /^[a-f0-9]{8}(?:-[a-f0-9]{4}){3}-[a-f0-9]{12}$/;
const objectKeyPattern = /^(?:[a-zA-Z0-9_-]{1,64}\/)?[a-zA-Z0-9_-][a-zA-Z0-9_.-]*\.[a-zA-Z0-9]+$/;
const uploadLimit = 10 * 1024 * 1024;
const requestDeadline = 30_000;
// The SDK uses this bound independently for connect and response.
const sdkTimeout = 2_500;
const uploadTimeout = [1_500, 12_000];
const staleAge = 300_000;

const assetTypes = {
  ".png": "image/png", ".jpg": "image/jpeg", ".jpeg": "image/jpeg",
  ".gif": "image/gif", ".webp": "image/webp", ".pdf": "application/pdf",
  ".zip": "application/zip", ".txt": "text/plain", ".json": "application/json",
  ".csv": "text/csv", ".mp3": "audio/mpeg", ".wav": "audio/wav", ".ogg": "audio/ogg",
  ".mp4": "video/mp4", ".webm": "video/webm", ".mov": "video/quicktime",
};

export function ossConfiguration(environment) {
  const read = (key) => environment[`VJBLOG_OSS_${key}`]?.trim();
  const bucket = read("BUCKET");
  if (!bucket) return null;

  const region = read("REGION");
  const accessKeyId = read("ACCESS_KEY_ID");
  const accessKeySecret = read("ACCESS_KEY_SECRET");
  const stsToken = read("STS_TOKEN");
  const roleArn = read("ROLE_ARN");
  const stsEndpoint = read("STS_ENDPOINT");
  const endpoint = read("ENDPOINT");
  const publicOrigin = read("PUBLIC_ORIGIN");
  const prefix = (read("PREFIX") ?? "").replace(/\/+$/, "");
  const port = Number(read("PORT") || 3102);

  if (!/^[a-z0-9][a-z0-9-]{1,61}[a-z0-9]$/.test(bucket) || !/^oss-[a-z0-9-]+$/.test(region ?? "") ||
      !accessKeyId || !accessKeySecret || !endpoint || !/^[a-zA-Z0-9_-]+(?:\/[a-zA-Z0-9_-]+)*$/.test(prefix) ||
      !Number.isInteger(port) || port < 1 || port > 65535) {
    throw new Error("Invalid OSS configuration. Check bucket, region, endpoint, scoped credentials, prefix and port.");
  }
  let address;
  try {
    address = new URL(endpoint);
  } catch {
    throw new Error("The OSS endpoint must be an HTTPS origin.");
  }
  const loopbackHttp = address.protocol === "http:" && address.hostname === "127.0.0.1";
  if ((address.protocol !== "https:" && !loopbackHttp) || address.username || address.password ||
      address.pathname !== "/" || address.search || address.hash) {
    throw new Error("The OSS endpoint must be an HTTPS origin.");
  }
  if (publicOrigin && new URL(publicOrigin).origin !== publicOrigin) {
    throw new Error("The OSS public origin must be an HTTPS origin without a path.");
  }
  if (publicOrigin && !publicOrigin.startsWith("https://")) {
    throw new Error("The OSS public origin must use HTTPS.");
  }
  return {
    prefix, port, roleArn, stsEndpoint, publicOrigin,
    clientOptions: {
      bucket, region, accessKeyId, accessKeySecret, stsToken, endpoint: address.origin,
      authorizationV4: true, secure: !loopbackHttp, timeout: sdkTimeout, retryMax: 0,
    },
  };
}

function mediaType(key) {
  return Object.hasOwn(assetTypes, extname(key).toLowerCase()) ? assetTypes[extname(key).toLowerCase()] : undefined;
}

async function removeObject(client, key) {
  try {
    await client.delete(key);
  } catch (error) {
    if (error.code !== "NoSuchKey") throw error;
  }
}

// The media write transaction consumes a reservation before it can publish
// an owner. Claiming an expired reservation closes that fence before deletion.
function openUploadReservations(root) {
  const db = new DatabaseSync(join(root, "data", "vjblog.db"), { timeout: 100 });
  try {
    const get = db.prepare("SELECT expires_at FROM media_upload_reservations WHERE object_key = ?");
    const claim = db.prepare(`
      UPDATE media_upload_reservations SET expires_at = 0
      WHERE object_key IN (
        SELECT reservation.object_key FROM media_upload_reservations AS reservation
        WHERE reservation.object_key > ? AND reservation.expires_at <= ?
          AND NOT EXISTS (
            SELECT 1 FROM media_storage
            WHERE provider = 'oss' AND object_key = reservation.object_key
          )
        ORDER BY reservation.object_key LIMIT 4
      )
      RETURNING object_key
    `);
    const retire = db.prepare("DELETE FROM media_upload_reservations WHERE object_key = ? AND expires_at = 0");
    return { get, claim, retire, close: () => db.close() };
  } catch (error) {
    db.close();
    throw error;
  }
}

async function executeJob(client, prefix, stem, id, reservations, roleAuth) {
  const info = await stat(`${stem}.ready`);
  const request = JSON.parse(await readFile(`${stem}.json`, "utf8"));
  const requestTimeout = sdkTimeout * 2;
  const uploadDuration = uploadTimeout[0] + uploadTimeout[1];
  const expectedWork = {
    probe: 3 * requestTimeout,
    create: uploadDuration + requestTimeout,
    put: uploadDuration,
    delete: requestTimeout,
  };
  const runway = (expectedWork[request.operation] ?? 0) + (roleAuth ? 5_000 : 0) + 500;
  if (Date.now() - info.mtimeMs > requestDeadline - runway) throw new Error("Storage request expired.");
  if (request.operation === "probe") {
    const probe = `${prefix}/.probe/${id}.txt`;
    try {
      await client.put(probe, Buffer.from("VJ Blog OSS probe"), { mime: "text/plain" });
      await client.head(probe);
    } finally {
      await client.delete(probe);
    }
    return;
  }
  if (!objectKeyPattern.test(request.key ?? "")) throw new Error("Invalid object key.");
  const key = `${prefix}/${request.key}`;
  if (request.operation === "delete") {
    await removeObject(client, key);
    return;
  }
  const mime = mediaType(request.key);
  const create = request.operation === "create";
  if ((!create && request.operation !== "put") || mime === undefined || request.mime_type !== mime) {
    throw new Error("Invalid storage request.");
  }
  const completesBefore = Math.ceil((Date.now() + runway) / 1000);
  if (create && (reservations.get.get(request.key)?.expires_at ?? 0) <= completesBefore) {
    throw new Error("New OSS objects require an active media reservation.");
  }
  const file = `${stem}.bin`;
  const { size } = await stat(file);
  if (size < 1 || size > uploadLimit) throw new Error("Invalid upload length.");
  const stream = createReadStream(file);
  try {
    await client.putStream(key, stream, { contentLength: size, mime, timeout: uploadTimeout });
  } catch (error) {
    if (create) {
      // A new key has no prior content. Clean it up even if the response
      // failed after OSS committed the bytes.
      await removeObject(client, key).catch(() => console.warn("Could not confirm cleanup of an OSS upload."));
    }
    throw error;
  } finally {
    stream.destroy();
  }
}

export async function startStorageQueue(root, client, prefix, { roleAuth = false } = {}) {
  const spool = join(root, ".oss-media-requests");
  await stat(join(root, "data", "vjblog.db"));
  await mkdir(spool, { recursive: true, mode: 0o700 });
  const reservations = openUploadReservations(root);

  const active = new Map();
  let scan;
  let cleanup;
  let cleanupCursor = "";
  let lastSweep = 0;
  let stopped = false;
  async function processJob(id) {
    const stem = join(spool, id);
    let result = "ok";
    try {
      await executeJob(client, prefix, stem, id, reservations, roleAuth);
    } catch {
      result = "error";
    }
    await Promise.all(["bin", "json", "ready"].map((extension) => rm(`${stem}.${extension}`, { force: true })));
    await writeFile(`${stem}.result`, "", { mode: 0o600 });
    await rename(`${stem}.result`, `${stem}.${result}`);
  }

  async function tick() {
    const names = await readdir(spool);
    if (Date.now() - lastSweep >= 60_000) {
      lastSweep = Date.now();
      for (const name of names) {
        const id = name.slice(0, name.indexOf("."));
        if (!taskIdPattern.test(id) || active.has(id)) continue;
        const path = join(spool, name);
        const info = await stat(path).catch(() => null);
        if (info && Date.now() - info.mtimeMs > staleAge) await rm(path, { force: true });
      }
    }

    for (const name of names) {
      if (stopped || active.size === 4) break;
      if (!name.endsWith(".ready")) continue;
      const id = name.slice(0, -6);
      if (!taskIdPattern.test(id) || active.has(id)) continue;
      const job = processJob(id)
        .catch(() => console.error("Could not publish the OSS storage result."))
        .finally(() => active.delete(id));
      active.set(id, job);
    }
  }

  const timer = setInterval(() => {
    if (scan) return;
    scan = tick()
      .catch(() => console.error("Could not read the OSS storage queue."))
      .finally(() => { scan = undefined; });
  }, 100);

  async function reapExpiredUploads() {
    const claimed = reservations.claim.all(cleanupCursor, Math.floor(Date.now() / 1000));
    cleanupCursor = claimed.map(({ object_key }) => object_key).sort().at(-1) ?? "";
    await Promise.all(claimed.map(async ({ object_key: key }) => {
      if (!objectKeyPattern.test(key)) return;
      try {
        await removeObject(client, `${prefix}/${key}`);
        reservations.retire.run(key);
      } catch {
        console.warn("Could not finish cleanup of an expired OSS upload.");
      }
    }));
  }

  function startCleanup() {
    if (cleanup) return;
    cleanup = reapExpiredUploads()
      .catch(() => console.error("Could not read expired OSS upload reservations."))
      .finally(() => { cleanup = undefined; });
  }
  startCleanup();
  const cleanupTimer = setInterval(startCleanup, 15_000);

  return async () => {
    if (stopped) return;
    stopped = true;
    clearInterval(timer);
    clearInterval(cleanupTimer);
    await scan;
    await Promise.all(active.values());
    await cleanup;
    reservations.close();
  };
}

const imageStyles = new Set([
  "vjblog-thumb-320", "vjblog-card-640", "vjblog-cover-1280", "vjblog-article-1600",
]);

export function createMediaServer(client, prefix, publicOrigin) {
  return createServer(async (request, response) => {
    const key = /^\/media\/oss\/([^?]+)(?:\?.*)?$/.exec(request.url ?? "")?.[1];
    if (!key || !objectKeyPattern.test(key) || !mediaType(key)) {
      response.writeHead(404).end();
      return;
    }
    if (request.method !== "GET" && request.method !== "HEAD") {
      response.writeHead(405, { Allow: "GET, HEAD" }).end();
      return;
    }

    const object = `${prefix}/${key}`;
    const style = new URLSearchParams(request.url?.split("?", 2)[1]).get("style");
    const process = /\.(?:jpe?g|png|webp)$/i.test(key) && imageStyles.has(style) ? `style/${style}` : undefined;
    try {
      if (publicOrigin) {
        const signed = new URL(await client.asyncSignatureUrl(object, { method: request.method, expires: 300, process }));
        response.writeHead(307, {
          Location: publicOrigin + signed.pathname + signed.search,
          "Cache-Control": "private, no-store",
          "Referrer-Policy": "no-referrer",
        }).end();
        return;
      }
      const head = request.method === "HEAD";
      const range = request.headers.range;
      const options = typeof range === "string" && /^bytes=(?:\d+-\d*|-\d+)$/.test(range)
        ? { headers: { Range: range } } : {};
      const result = head
        ? await client.head(object, process ? { subres: { "x-oss-process": process } } : undefined)
        : await client.getStream(object, { ...options, process });

      const headers = {
        "Content-Type": result.res.headers["content-type"] ?? mediaType(key),
        "Cache-Control": "no-cache",
        "X-Content-Type-Options": "nosniff",
      };
      for (const name of ["content-length", "content-range", "accept-ranges", "etag", "last-modified"]) {
        if (result.res.headers[name] !== undefined) headers[name] = result.res.headers[name];
      }
      response.writeHead(result.res.status, headers);
      if (head) response.end();
      else await pipeline(result.stream, response);
    } catch (error) {
      if (response.headersSent) {
        response.destroy();
        return;
      }
      const missing = error.code === "NoSuchKey" || (error.status === 404 && error.code === "NotFound");
      response.writeHead(missing ? 404 : error.status === 416 ? 416 : 503).end();
    }
  });
}

async function main() {
  loadPackageEnv(packageRoot);
  if (process.argv[2] === "--configured") {
    process.exitCode = process.env.VJBLOG_OSS_BUCKET?.trim() ? 0 : 1;
    return;
  }
  const configuration = ossConfiguration(process.env);
  if (!configuration) return;
  const { createOSSClient } = await import("./oss-credentials.mjs");
  const client = await createOSSClient(configuration);
  const root = resolve(process.env.VJBLOG_ROOT || packageRoot);
  const server = createMediaServer(client, configuration.prefix, configuration.publicOrigin);
  const stopQueue = await startStorageQueue(root, client, configuration.prefix, { roleAuth: !!configuration.roleArn });
  server.once("error", async () => {
    console.error("Could not bind the OSS media worker port.");
    await stopQueue();
    process.exitCode = 1;
  });
  server.listen(configuration.port, "127.0.0.1", () => console.log("VJ Blog OSS media worker is ready."));
  const shutdown = () => {
    server.close();
    void stopQueue();
  };
  process.once("SIGINT", shutdown);
  process.once("SIGTERM", shutdown);
}

if (import.meta.main) {
  try {
    await main();
  } catch (error) {
    if (error.code === "ERR_MODULE_NOT_FOUND") {
      console.error("The OSS SDK is missing. Install VJ Blog server dependencies with npm ci.");
    } else if (error.code === "ERR_SQLITE_ERROR") {
      console.error("The OSS media worker could not read the upload reservation schema. Run the VJ Blog migration.");
    } else {
      console.error("The OSS media worker could not start. Check the server-side OSS configuration.");
    }
    process.exitCode = process.argv[2] === "--configured" ? 2 : 1;
  }
}
