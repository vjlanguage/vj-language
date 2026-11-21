import assert from "node:assert/strict";
import { execFileSync, spawn } from "node:child_process";
import { once } from "node:events";
import { mkdtemp, readFile, rm, truncate, writeFile } from "node:fs/promises";
import { createServer } from "node:http";
import { tmpdir } from "node:os";
import { join } from "node:path";
import test from "node:test";
import { fileURLToPath } from "node:url";

test("pausing the importer stops new transfers and records completed uploads", async (t) => {
  const root = await mkdtemp(join(tmpdir(), "vjblog-wxr-stop-"));
  t.after(() => rm(root, { recursive: true, force: true }));
  const lookups = [];
  const history = [];
  let uploads = 0;
  let historyAttempts = 0;
  const server = createServer(async (request, response) => {
    const url = new URL(request.url, "http://localhost");
    const send = (status, body) =>
      response.writeHead(status, { "Content-Type": "application/json" }).end(JSON.stringify(body));
    if (url.pathname.endsWith("/wordpress-importer")) return send(200, { enabled: true, max_upload_bytes: 32 * 1024 * 1024 });
    const chunks = [];
    for await (const chunk of request) chunks.push(chunk);
    if (url.pathname.endsWith("/wordpress-attachment-transfers")) {
      if (++historyAttempts === 1) return send(503, {});
      history.push(...JSON.parse(Buffer.concat(chunks)));
      return send(200, {});
    }
    if (request.method === "GET") {
      lookups.push(url.searchParams.get("q"));
      return send(200, { items: [], total_pages: "1" });
    }
    if (++uploads !== 2) {
      const id = lookups.at(-1).split("-").at(-1).slice(0, -1);
      return send(201, { media: [{ id, storage_path: `/media/oss/${id}.png`, storage_provider: "oss" }] });
    }
    return send(409, { error: "plugin_disabled", message: "Enable the WordPress importer before transferring attachments." });
  });
  server.listen(0, "127.0.0.1");
  await once(server, "listening");
  t.after(() => new Promise((resolve) => server.close(resolve)));

  const report = join(root, "report.json");
  const attachments = ["11", "12", "1", "2", "3"].map((source_id) => ({
    source_id, url: `https://old.example/${source_id}.png`, issues: [],
  }));
  await writeFile(report, JSON.stringify({ format: "vjblog-wxr-preflight", version: 1, attachments }));
  await Promise.all(["12", "1", "2", "3"].map((id) => writeFile(join(root, id + ".png"), "attachment")));
  await truncate(join(root, "12.png"), 33_554_433);
  const script = fileURLToPath(new URL("../../scripts/wxr-transfer-media.mjs", import.meta.url));
  async function runTransfer(...options) {
    const child = spawn(process.execPath, [script, report, root, "fixture", `http://127.0.0.1:${server.address().port}`, ...options], {
      env: { ...process.env, VJBLOG_ACCESS_TOKEN: "fixture-token" },
    });
    let output = "";
    let error = "";
    child.stdout.setEncoding("utf8").on("data", (chunk) => { output += chunk; });
    child.stderr.setEncoding("utf8").on("data", (chunk) => { error += chunk; });
    const [code] = await once(child, "close");
    return { code, result: output ? JSON.parse(output) : null, error };
  }
  const { code, result } = await runTransfer();
  assert.equal(code, 1);
  assert.equal(result.stopped, "plugin_disabled");
  assert.deepEqual(result.summary, { selected: 5, uploaded: 1, already_imported: 0, failed: 3, unprocessed: 1 });
  assert.deepEqual(result.unprocessed_attachment_ids, ["3"]);
  const [missing, oversized, uploaded, stopped] = result.attachments;
  assert.deepEqual(result.attachments.map(({ status }) => status), ["failed", "failed", "uploaded", "failed"]);
  assert.equal(missing.error_code, "attachment_file_missing");
  assert.equal(oversized.error_code, "attachment_file_too_large");
  assert.equal(oversized.size_bytes, 33_554_433);
  assert.equal(oversized.max_upload_bytes, 32 * 1024 * 1024);
  assert.equal(uploaded.storage_provider, "oss");
  assert.equal(stopped.retryable, true);
  assert.deepEqual(lookups, ["wxr-fixture-11.", "wxr-fixture-12.", "wxr-fixture-1.", "wxr-fixture-2."]);
  assert.equal(uploads, 2);
  assert.deepEqual(history, []);
  assert.equal(uploaded.history_pending, true);
  const previous = join(root, "transfer.json");
  await writeFile(previous, JSON.stringify(result));
  await writeFile(join(root, "11.png"), "recovered file");
  await writeFile(join(root, "12.png"), "smaller file");
  const continued = await runTransfer("--resume-from", previous);
  assert.equal(continued.code, 0);
  assert.deepEqual(continued.result.attachments.map(({ source_id }) => source_id), ["1", "11", "12", "2", "3"]);
  assert.deepEqual(continued.result.attachments[0], Object.fromEntries(
    Object.entries(uploaded).filter(([key]) => key !== "history_pending")));
  assert.deepEqual(history.map(({ source_id, status }) => [source_id, status]),
    ["1", "11", "12", "2", "3"].map((id) => [id, "uploaded"]));
  assert.deepEqual(continued.result.summary, { selected: 5, uploaded: 5, already_imported: 0, failed: 0, unprocessed: 0 });
  assert.equal(uploads, 6);
  assert.equal(lookups.filter((query) => query === "wxr-fixture-1.").length, 1);
  await writeFile(previous, JSON.stringify(continued.result));
  const markdownPath = join(root, "article.md");
  await writeFile(markdownPath, "![First](https://old.example/1.png)\n\n![Resumed](https://old.example/3.png)\n\n`https://old.example/3.png`\n");
  const rewrite = fileURLToPath(new URL("../../client/scripts/wxr-rewrite-markdown.mjs", import.meta.url));
  assert.equal(execFileSync(process.execPath, [rewrite, previous, markdownPath, "--preflight", report], { encoding: "utf8" }),
    "![First](/media/oss/1.png)\n\n![Resumed](/media/oss/3.png)\n\n`https://old.example/3.png`\n");
  assert.deepEqual((await runTransfer("--resume-from", previous)).result.attachments, continued.result.attachments);
  assert.equal(uploads, 6);
  const priorLookups = lookups.length;
  await writeFile(previous, JSON.stringify({ ...continued.result, destination_origin: "https://other.example" }));
  const wrongTarget = await runTransfer("--resume-from", previous);
  assert.equal(wrongTarget.code, 1);
  assert.match(wrongTarget.error, /different destination origin/);
  assert.equal(lookups.length, priorLookups);
  await writeFile(previous, JSON.stringify(continued.result));
  const changed = JSON.parse(await readFile(report, "utf8"));
  changed.attachments.find(({ source_id }) => source_id === "1").url = "https://old.example/replaced.png";
  await writeFile(report, JSON.stringify(changed));
  const rejected = await runTransfer("--resume-from", previous);
  assert.equal(rejected.code, 1);
  assert.match(rejected.error, /must match the current preflight report/);
  assert.equal(lookups.length, priorLookups);
  assert.equal(uploads, 6);
});
