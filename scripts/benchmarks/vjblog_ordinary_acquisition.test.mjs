import assert from "node:assert/strict";
import { test } from "node:test";
import { mkdtemp, writeFile, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import http from "node:http";
import { gzipSync } from "node:zlib";
import { createHash } from "node:crypto";
import { configuration, commandLine, descriptor, validateResponse, request, packageIdentity, requireCleanShutdown, replayResponses, validateFixtureManifest, bindFixtureAuthentication, parseLinuxMemory } from "./run_vjblog_api_baseline.mjs";
import { posts, siteMetadata } from "./vjblog_response_contract.mjs";
import { configuration as currentConfiguration, descriptor as currentDescriptor,
  validateFixtureManifest as validateCurrentFixtureManifest } from "./run_vjblog_api_promotion_lanes_vj_only_current.mjs";
import { createRequire } from "node:module";
import { DatabaseSync } from "node:sqlite";

const base = { VJ_BINARY: "/fixture/vj", BENCHMARK_OUTPUT: "/fixture/output.json", BENCHMARK_RUN_ROOT_PARENT: "/fixture/products", BENCHMARK_FIXTURE_MANIFEST: "/fixture/input.json" };
const rawHeaders = ["X-Content-Type-Options", "nosniff", "X-Frame-Options", "SAMEORIGIN", "Referrer-Policy", "strict-origin-when-cross-origin",
  "Permissions-Policy", "camera=(), microphone=(), geolocation=()", "Cache-Control", "no-store, max-age=0, must-revalidate", "X-Request-Id", "fixture", "Content-Type", "application/json"];

test("invalid replay and unknown CLI arguments never fall through to acquisition", () => {
  assert.deepEqual(commandLine([]), { operation: "acquire" });
  assert.equal(commandLine(["--replay", "/fixture/report.json"]).operation, "replay");
  for (const arguments_ of [["--replay"], ["--replay", "report.json", "extra"], ["--unknown"], ["report.json"]]) assert.throws(() => commandLine(arguments_), /Usage/);
});

test("fixed fixture rejects changed bytes and reuses the qualified public credential hash", async () => {
  const bcrypt = createRequire(new URL("../../benchmarks/http/package.json", import.meta.url))("bcryptjs");
  const bytes = Buffer.from("immutable seed");
  const value = { schema: "vj.fixed-blog-fixture/v1", profile: "category-edit", seed: { bytes: bytes.length, sha256: createHash("sha256").update(bytes).digest("hex") }, authentication: { username: "admin", passwordHash: bcrypt.hashSync("vjblog-fixture-bulk-edit", 10) } };
  validateFixtureManifest(value, "category-edit", bytes);
  assert.throws(() => validateFixtureManifest(value, "post-edit", bytes));
  assert.throws(() => validateFixtureManifest(value, "category-edit", Buffer.from("changed seed")));
  assert.throws(() => validateFixtureManifest({ ...value, authentication: { username: "admin", passwordHash: bcrypt.hashSync("wrong", 10) } }, "category-edit", bytes));
  const directory = await mkdtemp(join(tmpdir(), "vj-fixed-credential-"));
  try {
    const path = join(directory, "test.db"); const db = new DatabaseSync(path);
    db.exec("CREATE TABLE users(username TEXT,role TEXT,password_hash TEXT);INSERT INTO users VALUES('admin','admin','old')"); db.close();
    bindFixtureAuthentication(path, value.authentication);
    const check = new DatabaseSync(path); assert.equal(check.prepare("SELECT password_hash FROM users").get().password_hash, value.authentication.passwordHash); check.close();
  } finally { await rm(directory, { recursive: true, force: true }); }
});

test("Linux RSS and HWM retain their units and missing observations remain unknown", () => {
  assert.deepEqual(parseLinuxMemory("VmRSS:\t123 kB\nVmHWM:\t456 kB\n"), { rssBytes: 125952, peakRssBytes: 466944 });
  assert.deepEqual(parseLinuxMemory("VmRSS: 1 MB\nVmHWM: not-available"), { rssBytes: null, peakRssBytes: null });
});

test("ordinary configuration has a correctness-only default and rejects retired runtime/acquisition selectors", () => {
  const config = configuration(base); assert.equal(config.mode, "correctness"); assert.equal(config.rounds, 1); assert.equal(config.requests, 32);
  assert.equal(config.sqliteDiagnostics, "required");
  assert.equal(configuration({ ...base, BENCHMARK_SQLITE_DIAGNOSTICS: "optional" }).sqliteDiagnostics, "optional");
  assert.throws(() => configuration({ ...base, BENCHMARK_SQLITE_DIAGNOSTICS: "skip" }), /SQLite diagnostic policy/);
  const currentDefaults = currentConfiguration(base);
  assert.deepEqual(currentDefaults.lanes, ["source", "program", "aot", "node-equivalent"]);
  assert.equal(currentDefaults.sqliteDiagnostics, "required");
  assert.equal(currentConfiguration({ ...base, BENCHMARK_SQLITE_DIAGNOSTICS: "optional" }).sqliteDiagnostics, "optional");
  assert.throws(() => currentConfiguration({ ...base, BENCHMARK_SQLITE_DIAGNOSTICS: "skip" }), /SQLite diagnostic policy/);
  const programLane = currentConfiguration({ ...base, BENCHMARK_LANES: "program" });
  assert.deepEqual(programLane.lanes, ["program"]);
  assert.throws(() => currentConfiguration({ ...base, BENCHMARK_LANES: "program,program" }), /lane selection/);
  assert.throws(() => currentConfiguration({ ...base, BENCHMARK_LANES: "node" }), /lane selection/);
  const splitRoots = currentConfiguration({ ...base, BENCHMARK_ARTIFACT_ROOT: "/fixture/target-artifacts" });
  assert.equal(splitRoots.parent, "/fixture/products");
  assert.equal(splitRoots.artifactRoot, "/fixture/target-artifacts");
  assert.equal(currentConfiguration(base).artifactRoot, base.BENCHMARK_RUN_ROOT_PARENT);
  for (const key of ["BENCHMARK_NODE_DB_MODE", "BENCHMARK_NODE_DB_AB", "BENCHMARK_BASELINE_TIER", "BENCHMARK_VJBLOG_LANE", "BENCHMARK_SOURCE_CACHE", "VJ_VM_BASELINE_TIER", "VJ_NATIVE_INTEGRATED", "VJ_COMPONENT_COST_PROFILE_FILE", "VJ_RUN_USE_ADJACENT_ARTIFACT"]) {
    assert.throws(() => configuration({ ...base, [key]: "1" }), /setting/);
  }
  assert.equal(configuration({ ...base, VJ_STARTUP_TRACE_FILE: "/tmp/vj-trace.ndjson" }).mode, "correctness");
  for (const value of ["0", "-1", "NaN", "0.5"]) assert.throws(() => configuration({ ...base, BENCHMARK_REQUESTS: value }));
  assert.throws(() => configuration({ ...base, BENCHMARK_CONCURRENCIES: "1,1" }));
  assert.throws(() => configuration({ ...base, BENCHMARK_REQUESTS: "1" }));
  assert.throws(() => configuration({ ...base, BENCHMARK_WORKLOAD_PROFILE: "reduced-read" }));
});

test("an explicit SQLite pool size is retained for effective connection verification", () => {
  assert.equal(currentConfiguration(base).expectedSqliteConnections, null);
  assert.equal(currentConfiguration({ ...base, VJBLOG_DB_CONNECTIONS: "8" }).expectedSqliteConnections, 8);
  for (const invalid of ["", "0", "1.5", "NaN"]) {
    assert.throws(() => currentConfiguration({ ...base, VJBLOG_DB_CONNECTIONS: invalid }), /Invalid VJBLOG_DB_CONNECTIONS/);
  }
});

test("the workload descriptor preserves real methods,bodies and deterministic per-client writes", () => {
  assert.deepEqual(descriptor("public-read", 1, 0, 1), { path: "/api/posts", method: "GET", body: "" });
  assert.equal(descriptor("admin-read", 4, 0, 1).path, "/api/v1/admin/settings");
  const category = descriptor("category-edit", 123, 2, 3);
  assert.equal(category.method, "PATCH"); assert.equal(category.path, "/api/v1/admin/categories/10002");
  assert.match(JSON.parse(category.body).description, /🚀/);
  const post = descriptor("post-edit", 123, 2, 3);
  assert.equal(post.method, "PATCH"); assert.equal(post.path, "/api/v1/admin/posts/30002");
  assert.match(JSON.parse(post.body).body_source, /^# Post writer/);
});

test("the current public-search profile is an unauthenticated fixed-route workload", () => {
  const config = currentConfiguration({ ...base, BENCHMARK_WORKLOAD_PROFILE: "public-search" });
  assert.equal(config.profile, "public-search");
  const seed = Buffer.from("fixed public search seed");
  validateCurrentFixtureManifest({ schema: "vj.fixed-blog-fixture/v1", profile: "public-search",
    authentication: null, seed: { bytes: seed.length, sha256: createHash("sha256").update(seed).digest("hex") } },
  config.profile, seed);
  assert.deepEqual(currentDescriptor("public-search", 17, 4, 2), {
    path: "/api/search?q=Quoted", method: "GET", body: "",
  });
});

test("Darwin performance acquisitions require a pinned process resource observer", () => {
  if (process.platform !== "darwin") return;
  assert.throws(() => currentConfiguration({ ...base, BENCHMARK_MODE: "performance" }),
    /requires a pinned process resource observer/);
  const config = currentConfiguration({ ...base, BENCHMARK_MODE: "performance",
    BENCHMARK_PROCESS_METRICS_OBSERVER: process.execPath });
  assert.equal(config.processResourceObserver, process.execPath);
  assert.match(config.processResourceObserverSha256, /^[a-f0-9]{64}$/);
});

test("every category response requires its full business body,status and required headers", () => {
  const spec = descriptor("category-edit", 0, 0, 1);
  const response = { body: JSON.stringify(spec.expected), statusCode: 200, rawHeaders };
  validateResponse("category-edit", spec, response);
  for (const mutation of [{ body: "{}" }, { statusCode: 500 }, { rawHeaders: [] }, { rawHeaders: [...rawHeaders, "X-Frame-Options", "SAMEORIGIN"] }]) {
    assert.throws(() => validateResponse("category-edit", spec, { ...response, ...mutation }));
  }
});

test("post responses cannot replace the documented post identity", () => {
  const spec = descriptor("post-edit", 0, 0, 1);
  validateResponse("post-edit", spec, { body: JSON.stringify({ post: spec.expected.post }), statusCode: 200, rawHeaders });
  assert.throws(() => validateResponse("post-edit", spec, { body: JSON.stringify({ post: { ...spec.expected.post, id: "9" } }), statusCode: 200, rawHeaders }));
});

test("public response validation honors the frozen metadata and CMS contract versions", async () => {
  const postsBody = JSON.stringify({
    ...posts,
    items: posts.items.map(item => ({ ...item, cover_intrinsic_width: "" })),
  });
  const postsResponse = { body: postsBody, statusCode: 200, rawHeaders };
  const currentContract = { metadataContract: "site-v2", publicResponseContract: "cms-v2" };
  validateResponse("public-read", { path: "/api/posts" }, postsResponse, currentContract);
  assert.throws(() => validateResponse("public-read", { path: "/api/posts" }, postsResponse));

  const metadataResponse = { body: JSON.stringify(siteMetadata), statusCode: 200, rawHeaders };
  validateResponse("public-read", { path: "/api/metadata" }, metadataResponse, currentContract);
  assert.throws(() => validateResponse("public-read", { path: "/api/metadata" }, metadataResponse));

  const root = await mkdtemp(join(tmpdir(), "vj-blog-public-replay-"));
  const responsePath = join(root, "responses.json.gz");
  const healthBody = JSON.stringify({ status: "ok", app: {
    name: "vjblog", env: "development", root_dir: "/fixture", content_dir_ready: true,
    media_dir_ready: true, uploads_dir_ready: true, derived_dir_ready: true, status: "ok",
  }, database: {
    engine: "sqlite", url: "sqlite:/fixture/data/vjblog.db", connected: true, schema_ready: true,
    status: "ok", required_tables_present: true, schema_version: 1, admin_user_count: 1,
    published_post_count: 2, site_title_present: true,
  } });
  const payload = {
    schema: "vj-blog-response-evidence/v1",
    mode: "correctness",
    profile: "public-read",
    lane: "source",
    round: 1,
    concurrency: 1,
    requests: 2,
    contract: currentContract,
    samples: [
      { index: 0, client: 0, version: 1, path: "/health", method: "GET",
        requestBody: "", statusCode: 200, body: healthBody, rawHeaders },
      { index: 1, client: 0, version: 1, path: "/api/posts", method: "GET",
        requestBody: "", statusCode: 200, body: postsBody, rawHeaders },
    ],
  };
  try {
    const bytes = gzipSync(JSON.stringify(payload));
    await writeFile(responsePath, bytes);
    const row = { mode: "correctness", profile: "public-read", lane: "source", round: 1,
      concurrency: 1, requests: 2, responseEvidence: { path: responsePath,
        sha256: createHash("sha256").update(bytes).digest("hex") },
      fixture: { afterShutdown: { expected: null } } };
    assert.equal((await replayResponses({ results: [row] })).validatedResponses, 2);
  } finally {
    await rm(root, { recursive: true, force: true });
  }
});

test("checked package identity rejects wrong producer format and mismatched AOT flag", async () => {
  const root = await mkdtemp(join(tmpdir(), "vj-blog-package-test-"));
  try {
    const path = join(root, "package.vjp"); const bytes = Buffer.alloc(12); bytes.write("VJCP"); bytes.writeUInt32LE(23, 4);
    await writeFile(path, bytes); assert.equal(packageIdentity(path, "program").sizeBytes, 12);
    assert.throws(() => packageIdentity(path, "aot"));
    bytes.writeUInt32LE(1, 8); await writeFile(path, bytes); packageIdentity(path, "aot");
    bytes.writeUInt32LE(22, 4); await writeFile(path, bytes); assert.throws(() => packageIdentity(path, "aot"));
  } finally { await rm(root, { recursive: true, force: true }); }
});

test("forced or signaled application retirement cannot become a successful row", () => {
  requireCleanShutdown({ forced: false, exitCode: 0, signal: null });
  for (const value of [{ forced: true, exitCode: 0, signal: null }, { forced: false, exitCode: 1, signal: null }, { forced: false, exitCode: null, signal: "SIGTERM" }]) assert.throws(() => requireCleanShutdown(value));
});

test("raw replay rejects body substitution even when the file hash is updated", async () => {
  const root = await mkdtemp(join(tmpdir(), "vj-blog-replay-test-"));
  const row = { mode: "correctness", profile: "category-edit", lane: "source", round: 1, concurrency: 2, requests: 4 };
  const samples = Array.from({ length: 4 }, (_, index) => {
    const client = index % 2; const version = Math.floor(index / 2) + 1;
    const spec = descriptor(row.profile, index, client, version);
    return { index, client, version, path: spec.path, method: spec.method, requestBody: spec.body, statusCode: 200, body: JSON.stringify(spec.expected), rawHeaders };
  });
  row.fixture = { afterShutdown: { expected: { schema: "committed-category-state/v1", items: [0, 1].map(client => descriptor(row.profile, client + 2, client, 2).expected.item) } } };
  const path = join(root, "responses.json.gz");
  async function update() {
    const data = gzipSync(JSON.stringify({ schema: "vj-blog-response-evidence/v1", ...row, samples }));
    await writeFile(path, data); row.responseEvidence = { path, sha256: createHash("sha256").update(data).digest("hex") };
  }
  try {
    await update(); assert.equal((await replayResponses({ results: [row] })).validatedResponses, 4);
    row.fixture.afterShutdown.expected.items[0].name = "forged committed state";
    await assert.rejects(replayResponses({ results: [row] }), /Committed database expectation/);
    row.fixture.afterShutdown.expected.items[0] = descriptor(row.profile, 2, 0, 2).expected.item;
    samples[0].body = "{}"; await update(); await assert.rejects(replayResponses({ results: [row] }));
    samples[0].body = JSON.stringify(descriptor(row.profile, 0, 0, 1).expected); samples[0].requestBody = "{}";
    await update(); await assert.rejects(replayResponses({ results: [row] }));
  } finally { await rm(root, { recursive: true, force: true }); }
});

test("HTTP records preserve complete UTF-8 bodies and duplicate raw headers and reject aborted streams", async () => {
  const server = http.createServer((incoming, outgoing) => {
    if (incoming.url === "/abort") { outgoing.writeHead(200, { "content-length": "999" }); outgoing.write("short"); setImmediate(() => outgoing.destroy()); return; }
    outgoing.writeHead(200, ["content-type", "application/json", "x-test", "one", "x-test", "two"]);
    outgoing.end('{"text":"é 🚀"}');
  });
  await new Promise(done => server.listen(0, "127.0.0.1", done));
  const agent = new http.Agent({ keepAlive: true });
  try {
    const response = await request(server.address().port, { path: "/ok" }, agent);
    assert.equal(response.body, '{"text":"é 🚀"}'); assert.equal(response.statusCode, 200);
    assert.ok(response.rawHeaders.includes("one") && response.rawHeaders.includes("two"));
    await assert.rejects(request(server.address().port, { path: "/abort" }, agent));
  } finally { agent.destroy(); await new Promise(done => server.close(done)); }
});
