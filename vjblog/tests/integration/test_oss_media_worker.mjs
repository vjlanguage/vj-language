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
  const fixture = ossFixture({ failPut: (path) => path.endsWith("/response-lost.png") });
  t.after(async () => {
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
    CREATE TABLE media_storage (provider TEXT NOT NULL, object_key TEXT NOT NULL);
    INSERT INTO media_upload_reservations VALUES ('orphan.png', 1), ('owned.png', 1);
    INSERT INTO media_storage VALUES ('oss', 'owned.png');
  `);
  await client.put(`${prefix}/orphan.png`, Buffer.from("orphan"));
  await client.put(`${prefix}/owned.png`, Buffer.from("owned"));
  const reserve = database.prepare("INSERT INTO media_upload_reservations VALUES (?, ?)");
  const expiresAt = Math.floor(Date.now() / 1000) + 120;
  server = createMediaServer(client, prefix);
  const origin = await listen(server);
  stopQueue = await startStorageQueue(root, client, prefix);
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
  assert.equal(database.prepare("SELECT 1 FROM media_upload_reservations WHERE object_key = 'orphan.png'").get(), undefined);
  const key = "article-assets/cover..photo.png";
  const path = `${origin}/media/oss/${key}`;
  const put = { operation: "put", key, mime_type: "image/png" };
  const image = Buffer.from([137, 80, 78, 71, 0, 255]);
  assert.equal(await request({ ...put, operation: "create" }, image), false);
  reserve.run(key, expiresAt);
  assert.equal(await request({ ...put, operation: "create" }, image), true);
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
  assert.equal(await request({ ...put, key: "../foreign.png" }, image), false);
  const ambiguousKey = "article-assets/response-lost.png";
  const ambiguousPath = `${origin}/media/oss/${ambiguousKey}`;
  reserve.run(ambiguousKey, expiresAt);
  assert.equal(await request({ ...put, key: ambiguousKey, operation: "create" }, image), false);
  assert.equal((await fetch(ambiguousPath)).status, 404);
  assert.equal(await request({ ...put, key: ambiguousKey }, image), false);
  assert.equal((await fetch(ambiguousPath)).status, 200);
  assert.equal(await request({ operation: "delete", key }), true);
  assert.equal(await request({ operation: "delete", key }), true);
  assert.equal((await fetch(path)).status, 404);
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
