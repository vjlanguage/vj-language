import assert from "node:assert/strict";
import { randomUUID } from "node:crypto";
import { once } from "node:events";
import { mkdir, mkdtemp, readdir, rm, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { setTimeout as delay } from "node:timers/promises";
import test from "node:test";
import OSS from "ali-oss";
import { createMediaServer, ossConfiguration, startStorageQueue } from "../../scripts/oss-media-worker.mjs";
import { ossFixture } from "./oss-fixture.mjs";

async function listen(server) {
  server.listen(0, "127.0.0.1");
  await once(server, "listening");
  return `http://127.0.0.1:${server.address().port}`;
}

test("VJ queue writes, reads, replaces and removes a stable OSS media URL", async (t) => {
  const root = await mkdtemp(join(tmpdir(), "vjblog-oss-"));
  let server;
  let stopQueue;
  let database;
  const uploads = new Map();
  const reads = [];
  let cleanupUnavailable = true;
  let failedBatchDeletes = 0;
  const key = "article-assets/cover..photo.png";
  const replacementStarted = Promise.withResolvers();
  const releaseReplacement = Promise.withResolvers();
  let holdReplacement = false;
  const fixture = ossFixture({
    onRead: (method, url) => reads.push({ method, path: url.pathname, process: url.searchParams.get("x-oss-process") }),
    failPut: (path) => path.endsWith("/response-lost.png"),
    failDelete(path) {
      if (/\/z-retry-[1-4]\.png$/.test(path)) {
        failedBatchDeletes += 1;
        return true;
      }
      return cleanupUnavailable && path.endsWith("/failed-cleanup.png");
    },
    async onPut(path, headers) {
      uploads.set(path, headers);
      if (holdReplacement && path === `/${prefix}/${key}`) {
        replacementStarted.resolve();
        await releaseReplacement.promise;
      }
    },
  });
  t.after(async () => {
    releaseReplacement.resolve();
    await stopQueue?.();
    await Promise.all([server, fixture]
      .filter((item) => item?.listening)
      .map((item) => new Promise((resolve) => item.close(resolve))));
    database?.close();
    await rm(root, { recursive: true, force: true });
  });
  const endpoint = await listen(fixture);
  const { prefix, clientOptions } = ossConfiguration({
    VJBLOG_OSS_ENDPOINT: endpoint,
    VJBLOG_OSS_REGION: "oss-cn-hangzhou",
    VJBLOG_OSS_BUCKET: "fixture-vjblog",
    VJBLOG_OSS_PREFIX: "vjblog",
    VJBLOG_OSS_ACCESS_KEY_ID: "fixture-key",
    VJBLOG_OSS_ACCESS_KEY_SECRET: "fixture-secret",
  });
  const client = new OSS(clientOptions);
  await mkdir(join(root, "data"));
  database = new DatabaseSync(join(root, "data", "vjblog.db"));
  database.exec(`
    CREATE TABLE media_upload_reservations (object_key TEXT PRIMARY KEY, expires_at INTEGER NOT NULL);
    CREATE TABLE media_cleanup_failures (object_key TEXT PRIMARY KEY, failed_at INTEGER NOT NULL);
    CREATE TRIGGER clear_media_cleanup_failure AFTER DELETE ON media_upload_reservations
      BEGIN DELETE FROM media_cleanup_failures WHERE object_key = OLD.object_key; END;
    CREATE TABLE media_storage (provider TEXT NOT NULL, object_key TEXT NOT NULL);
    CREATE TABLE private_attachments (object_key TEXT NOT NULL UNIQUE);
    INSERT INTO media_upload_reservations VALUES ('orphan.png', 1), ('owned.png', 1), ('failed-cleanup.png', 0);
    INSERT INTO media_storage VALUES ('oss', 'owned.png');
  `);
  await client.put(`${prefix}/orphan.png`, Buffer.from("orphan"));
  await client.put(`${prefix}/owned.png`, Buffer.from("owned"));
  await client.put(`${prefix}/failed-cleanup.png`, Buffer.from("retry me"));
  const retiredPrivateKey = `.private/${randomUUID()}.png`;
  await client.put(`${prefix}/${retiredPrivateKey}`, Buffer.from("retired"), { headers: { "x-oss-object-acl": "private" } });
  database.prepare("INSERT INTO media_upload_reservations VALUES (?, 0)").run(retiredPrivateKey);
  const reserve = database.prepare("INSERT INTO media_upload_reservations VALUES (?, ?)");
  const expiresAt = Math.floor(Date.now() / 1000) + 120;
  server = createMediaServer(client, prefix);
  const origin = await listen(server);
  const storageQueue = await startStorageQueue(root, client, prefix);
  stopQueue = storageQueue.stop;
  const signer = new OSS({
    bucket: "fixture-vjblog", region: "oss-cn-shanghai",
    accessKeyId: "fixture-key", accessKeySecret: "fixture-secret",
  });
  const protectedServer = createMediaServer(signer, prefix, "https://media.example", undefined, storageQueue.ownsPublicObject);
  const protectedOrigin = await listen(protectedServer);
  t.after(() => new Promise((resolve) => protectedServer.close(resolve)));
  const queue = join(root, ".oss-media-requests");

  async function request(job, payload) {
    const id = randomUUID();
    const stem = join(queue, id);
    if (payload) await writeFile(`${stem}.bin`, payload);
    await writeFile(`${stem}.json`, JSON.stringify(job));
    await writeFile(`${stem}.ready`, "");
    for (let attempt = 0; attempt < 60; attempt += 1) {
      const names = await readdir(queue);
      const result = names.find((name) => name === `${id}.ok` || name === `${id}.error`);
      if (result) {
        assert.deepEqual(names.filter((name) => name.startsWith(id)), [result]);
        await rm(join(queue, result));
        return result.endsWith(".ok");
      }
      await delay(50);
    }
    assert.fail("The OSS worker did not publish a result.");
  }

  assert.equal(await request({ operation: "probe", key: "" }), true);
  assert.equal((await fetch(`${origin}/media/oss/orphan.png`)).status, 404);
  assert.equal(await (await fetch(`${origin}/media/oss/owned.png`)).text(), "owned");
  assert.equal((await fetch(`${protectedOrigin}/media/oss/owned.png`, { redirect: "manual" })).status, 307);
  assert.equal(database.prepare("SELECT 1 FROM media_upload_reservations WHERE object_key = 'orphan.png'").get(), undefined);
  assert.ok(database.prepare("SELECT failed_at FROM media_cleanup_failures WHERE object_key = 'failed-cleanup.png'").get()?.failed_at > 0);
  assert.equal((await client.get(`${prefix}/failed-cleanup.png`)).content.toString(), "retry me");
  assert.equal(await request({ operation: "cleanup", key: "failed-cleanup.png" }), false);
  database.prepare("INSERT INTO media_upload_reservations VALUES ('untargeted.png', 0)").run();
  await client.put(`${prefix}/untargeted.png`, Buffer.from("keep for scheduled batch"));
  cleanupUnavailable = false;
  assert.equal(await request({ operation: "cleanup", key: "failed-cleanup.png" }), true);
  assert.equal((await client.get(`${prefix}/untargeted.png`)).content.toString(), "keep for scheduled batch");
  await assert.rejects(client.head(`${prefix}/failed-cleanup.png`), { status: 404 });
  assert.equal(database.prepare("SELECT 1 FROM media_upload_reservations WHERE object_key = 'failed-cleanup.png'").get(), undefined);
  assert.equal(database.prepare("SELECT 1 FROM media_cleanup_failures WHERE object_key = 'failed-cleanup.png'").get(), undefined);
  assert.equal((await client.get(`${prefix}/owned.png`)).content.toString(), "owned");
  await assert.rejects(client.head(`${prefix}/${retiredPrivateKey}`), { status: 404 });
  assert.equal(await request({ operation: "cleanup", key: "" }), true);
  for (let index = 1; index <= 5; index += 1) {
    const pendingKey = `z-retry-${index}.png`;
    reserve.run(pendingKey, 0);
    await client.put(`${prefix}/${pendingKey}`, Buffer.from("queued object"));
  }
  assert.equal(await request({ operation: "cleanup", key: "" }), true);
  assert.equal(failedBatchDeletes, 4);
  assert.ok(database.prepare("SELECT 1 FROM media_upload_reservations WHERE object_key = 'z-retry-5.png'").get());
  assert.equal(await request({ operation: "cleanup", key: "" }), true);
  await assert.rejects(client.head(`${prefix}/z-retry-5.png`), { status: 404 });
  assert.equal(failedBatchDeletes, 4);
  assert.equal(await request({ operation: "cleanup", key: "" }), true);
  assert.equal(failedBatchDeletes, 8);
  const path = `${origin}/media/oss/${key}`;
  const put = { operation: "put", key, mime_type: "image/png" };
  const image = Buffer.from([137, 80, 78, 71, 0, 255]);
  assert.equal(await request({ ...put, operation: "create" }, image), false);
  reserve.run(key, expiresAt);
  assert.equal(await request({ ...put, operation: "create" }, image), true);
  assert.equal(uploads.get(`/${prefix}/${key}`)["cache-control"], "private, max-age=60");
  database.prepare("INSERT INTO media_storage VALUES ('oss', ?)").run(key);
  database.prepare("DELETE FROM media_upload_reservations WHERE object_key = ?").run(key);
  let response = await fetch(path);
  assert.equal(response.status, 200);
  assert.equal(response.headers.get("content-type"), "image/png");
  assert.deepEqual(Buffer.from(await response.arrayBuffer()), image);

  const replacement = Buffer.from([137, 80, 78, 71, 17, 0, 255]);
  assert.equal(await request(put, replacement), true);
  response = await fetch(path, { method: "HEAD" });
  assert.equal(response.status, 200);
  assert.equal(Number(response.headers.get("content-length")), replacement.length);
  assert.equal(await response.text(), "");
  response = await fetch(path);
  assert.deepEqual(Buffer.from(await response.arrayBuffer()), replacement);
  for (const [method, style] of [["GET", "vjblog-card-640"], ["HEAD", "vjblog-article-1600"]]) {
    const styled = await fetch(`${path}?style=${style}`, { method });
    assert.equal(styled.status, 200);
    assert.deepEqual(reads.at(-1), { method, path: `/${prefix}/${key}`, process: `style/${style}` });
    if (method === "GET") assert.deepEqual(Buffer.from(await styled.arrayBuffer()), replacement);
  }
  assert.equal(await request({ ...put, key: "../foreign.png" }, image), false);
  const ambiguousKey = "article-assets/response-lost.png";
  const ambiguousPath = `${origin}/media/oss/${ambiguousKey}`;
  reserve.run(ambiguousKey, expiresAt);
  assert.equal(await request({ ...put, key: ambiguousKey, operation: "create" }, image), false);
  assert.equal((await fetch(ambiguousPath)).status, 404);
  assert.equal(await request({ ...put, key: ambiguousKey }, image), false);
  assert.equal((await fetch(ambiguousPath)).status, 404);

  holdReplacement = true;
  const inFlight = request(put, image);
  await Promise.race([
    replacementStarted.promise,
    inFlight.then(() => assert.fail("The replacement never reached OSS.")),
  ]);
  try {
    database.exec("BEGIN");
    database.prepare("DELETE FROM media_storage WHERE object_key = ?").run(key);
    reserve.run(key, 0);
    database.exec("COMMIT");
    assert.equal(await request({ operation: "cleanup", key }), false);
    const retired = await fetch(`${protectedOrigin}/media/oss/${key}?style=vjblog-thumb-320`, { redirect: "manual" });
    assert.equal(retired.status, 404);
    assert.equal(retired.headers.get("location"), null);
    assert.equal(await request(put, replacement), false);
  } finally {
    releaseReplacement.resolve();
    await inFlight;
  }
  assert.equal(await inFlight, true);
  assert.equal(await request({ operation: "cleanup", key }), true);
  assert.equal(await request(put, replacement), false);
  assert.equal(database.prepare("SELECT 1 FROM media_upload_reservations WHERE object_key = ?").get(key), undefined);
  assert.equal((await fetch(path)).status, 404);
  const privateKey = `.private/${randomUUID()}.png`;
  const privateJob = { ...put, key: privateKey, operation: "create" };
  assert.equal(await request(privateJob, image), false);
  reserve.run(privateKey, expiresAt);
  assert.equal(await request(privateJob, image), true);
  assert.equal(uploads.get(`/${prefix}/${privateKey}`)["x-oss-object-acl"], "private");
  assert.equal(uploads.get(`/${prefix}/${privateKey}`)["cache-control"], undefined);
  const stored = await client.get(`${prefix}/${privateKey}`);
  assert.deepEqual(stored.content, image);
  assert.equal((await fetch(`${origin}/media/oss/${privateKey}`)).status, 404);
  assert.equal(await request({ operation: "delete", key: privateKey }), true);
  await assert.rejects(client.head(`${prefix}/${privateKey}`), { status: 404 });
});

test("only supported image styles are included in signed media redirects", async (t) => {
  const requests = [];
  const server = createMediaServer({
    async asyncSignatureUrl(key, options) {
      requests.push({ key, ...options });
      const url = new URL(`https://fixture.oss.example/${key}`);
      url.searchParams.set("x-oss-signature", "fixture-signature");
      if (options.process) url.searchParams.set("x-oss-process", options.process);
      return url.toString();
    },
  }, "vjblog", "https://media.example");
  const origin = await listen(server);
  t.after(() => new Promise((resolve) => server.close(resolve)));
  const cases = [
    ["folder/photo.png?style=vjblog-thumb-320", "style/vjblog-thumb-320"],
    ["folder/photo.png?style=vjblog-card-640", "style/vjblog-card-640"],
    ["folder/photo.png?style=vjblog-cover-1280", "style/vjblog-cover-1280"],
    ["folder/photo.png?style=vjblog-article-1600", "style/vjblog-article-1600"],
    ["photo.png?style=unknown", undefined],
    ["animation.gif?style=vjblog-thumb-320", undefined],
    ["photo.png", undefined],
  ];
  for (const method of ["GET", "HEAD"]) {
    for (const [path, process] of cases) {
      const response = await fetch(`${origin}/media/oss/${path}`, { method, redirect: "manual" });
      assert.equal(response.status, 307);
      assert.equal(response.headers.get("cache-control"), "private, no-store");
      const target = new URL(response.headers.get("location"));
      assert.equal(target.origin, "https://media.example");
      assert.equal(target.pathname, `/vjblog/${path.split("?")[0]}`);
      assert.equal(target.searchParams.get("x-oss-process"), process ?? null);
      assert.equal(target.searchParams.get("x-oss-signature"), "fixture-signature");
      assert.equal(requests.at(-1).method, method);
      assert.equal(requests.at(-1).process, process);
    }
  }
});

test("repeated image requests share a signed URL within three minutes", async (t) => {
  t.mock.timers.enable({ apis: ["Date"], now: 1800000000000 });
  const client = new OSS({
    bucket: "fixture-bucket",
    region: "oss-cn-shanghai",
    accessKeyId: "fixture-key",
    accessKeySecret: "fixture-secret",
  });
  const server = createMediaServer(client, "vjblog", "https://media.example");
  const origin = await listen(server);
  t.after(() => new Promise((resolve) => server.close(resolve)));
  const redirect = async (style, method = "GET", key = "photo.png") => {
    const query = style ? `?style=${style}` : "";
    const response = await fetch(`${origin}/media/oss/${key}${query}`, { method, redirect: "manual" });
    assert.equal(response.status, 307);
    return new URL(response.headers.get("location"));
  };
  const first = await redirect("vjblog-card-640");
  const original = await redirect();
  const gif = await redirect(undefined, "GET", "animation.gif");
  const document = await redirect(undefined, "GET", "document.pdf");
  t.mock.timers.tick(61000);
  assert.equal((await redirect("vjblog-card-640")).href, first.href);
  assert.equal((await redirect()).href, original.href);
  assert.equal((await redirect(undefined, "GET", "animation.gif")).href, gif.href);
  assert.notEqual((await redirect(undefined, "GET", "document.pdf")).href, document.href);
  assert.notEqual(original.href, first.href);
  t.mock.timers.tick(118000);
  const repeated = await redirect("vjblog-card-640");
  assert.equal(repeated.href, first.href);
  const remaining = Number(repeated.searchParams.get("Expires")) - Date.now() / 1000;
  assert.equal(remaining, 120);
  assert.notEqual((await redirect("vjblog-cover-1280")).searchParams.get("Signature"), repeated.searchParams.get("Signature"));
  assert.notEqual((await redirect("vjblog-card-640", "HEAD")).searchParams.get("Signature"), repeated.searchParams.get("Signature"));
  t.mock.timers.tick(1000);
  const next = await redirect("vjblog-card-640");
  assert.notEqual(next.href, first.href);
  assert.equal(Number(next.searchParams.get("Expires")) - Date.now() / 1000, 299);
});

test("direct OSS media revalidates a styled image against its current ETag", async (t) => {
  const fixture = ossFixture();
  const endpoint = await listen(fixture);
  t.after(() => new Promise((resolve) => fixture.close(resolve)));
  const client = new OSS({
    bucket: "fixture-bucket", region: "oss-cn-shanghai", endpoint,
    accessKeyId: "fixture-key", accessKeySecret: "fixture-secret", authorizationV4: true,
  });
  const server = createMediaServer(client, "vjblog");
  const origin = await listen(server);
  t.after(() => new Promise((resolve) => server.close(resolve)));
  await client.put("vjblog/photo.png", Buffer.from("first"), { mime: "image/png" });
  const url = `${origin}/media/oss/photo.png?style=vjblog-card-640`;
  const first = await fetch(url);
  const etag = first.headers.get("etag");
  assert.ok(etag);
  assert.equal(await first.text(), "first");
  for (const method of ["GET", "HEAD"]) {
    const repeated = await fetch(url, { method, headers: { "If-None-Match": etag } });
    assert.equal(repeated.status, 304);
    assert.equal(await repeated.text(), "");
  }
  await client.put("vjblog/photo.png", Buffer.from("replacement"), { mime: "image/png" });
  const replaced = await fetch(url, { headers: { "If-None-Match": etag } });
  assert.equal(replaced.status, 200);
  assert.notEqual(replaced.headers.get("etag"), etag);
  assert.equal(await replaced.text(), "replacement");
});

test("public media delivery never signs or reads private attachment keys", async (t) => {
  for (const publicOrigin of ["https://media.example", undefined]) {
    const calls = [];
    const server = createMediaServer({
      async asyncSignatureUrl(key) { calls.push(key); },
      async head(key) { calls.push(key); },
      async getStream(key) { calls.push(key); },
    }, "vjlang/vjblog", publicOrigin);
    const origin = await listen(server);
    t.after(() => new Promise((resolve) => server.close(resolve)));
    for (const method of ["GET", "HEAD"]) {
      for (const path of [".private/cover.png", "%2Eprivate/cover.png", ".private%2Fcover.png", ".private/post-1/cover.png"]) {
        const response = await fetch(`${origin}/media/oss/${path}?style=vjblog-card-640`, { method, redirect: "manual" });
        assert.equal(response.status, 404);
      }
    }
    assert.deepEqual(calls, []);
  }
});

test("private delivery reads only the object approved by authorization", async (t) => {
  const key = `.private/${randomUUID()}.png`;
  const image = Buffer.from([137, 80, 78, 71, 0, 255]);
  const reads = [];
  const heads = [];
  const server = createMediaServer({
    async head(object) {
      heads.push(object);
      return { res: { headers: { "content-length": String(image.length) } } };
    },
    async get(object) {
      reads.push(object);
      return { content: image };
    },
  }, "vjblog", "https://media.example", async (id, token) => {
    if (token !== "Bearer fixture") return null;
    return id === "1" ? key : "public.png";
  });
  const origin = await listen(server);
  t.after(() => new Promise((resolve) => server.close(resolve)));
  assert.equal((await fetch(`${origin}/media/private/1`)).status, 404);
  const headers = { Authorization: "Bearer fixture" };
  const deniedHead = await fetch(`${origin}/media/private/1`, { method: "HEAD" });
  assert.equal(deniedHead.status, 404);
  assert.equal(deniedHead.headers.get("content-length"), null);
  assert.deepEqual(heads, []);
  const head = await fetch(`${origin}/media/private/1`, { method: "HEAD", headers });
  assert.equal(head.status, 200);
  assert.equal(head.headers.get("cache-control"), "private, no-store");
  assert.equal(head.headers.get("content-type"), "image/png");
  assert.equal(head.headers.get("content-length"), String(image.length));
  assert.equal(head.headers.get("location"), null);
  assert.equal(await head.text(), "");
  assert.deepEqual(heads, [`vjblog/${key}`]);

  assert.equal((await fetch(`${origin}/media/private/2`, { headers })).status, 404);
  assert.deepEqual(reads, []);
  const response = await fetch(`${origin}/media/private/1`, { headers });
  assert.equal(response.status, 200);
  assert.equal(response.headers.get("cache-control"), "private, no-store");
  assert.equal(response.headers.get("location"), null);
  assert.deepEqual(Buffer.from(await response.arrayBuffer()), image);
  assert.deepEqual(reads, [`vjblog/${key}`]);
});
