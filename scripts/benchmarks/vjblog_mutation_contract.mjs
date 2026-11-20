import assert from "node:assert/strict";
import { DatabaseSync } from "node:sqlite";
import { createRequire } from "node:module";
import { validateFixtureHeaders } from "./vjblog_response_contract.mjs";

export const mutationDataset = "authenticated-category-edit-v1";
// A public fixture credential, used only in the harness-owned temporary DB.
export const mutationCredentials = { username: "admin", password: "vjblog-fixture-bulk-edit" };
const firstId = 10000;
const requireBenchmarkDependency = createRequire(new URL("../../benchmarks/http/package.json", import.meta.url));
let fixturePasswordHash;

export function mutationRequest(client, version) {
  assert.ok(Number.isSafeInteger(client) && client >= 0);
  assert.ok(Number.isSafeInteger(version) && version >= 0);
  const clientText = String(client).padStart(6, "0");
  const versionText = String(version).padStart(6, "0");
  const name = `Writer ${clientText} v${versionText}`;
  const derivedSlug = `writer-${clientText}-v${versionText}`;
  const explicitSlug = `bulk-${clientText}-${versionText}`;
  // Unicode, quotes, newlines and backslashes exercise real UTF-8/JSON handling.
  const description = `Revision ${versionText}\n"quoted" \\ end <>& é 🚀`;
  const slug = version % 2 ? derivedSlug : explicitSlug;
  const id = String(firstId + client);
  return {
    path: `/api/v1/admin/categories/${id}`,
    method: "PATCH",
    body: JSON.stringify({ name: `  ${name}  `, slug: version % 2 ? "" : ` ${slug} `, description }),
    expected: { item: { id, name, slug, description } },
  };
}

export function resetMutationFixture(databasePath, clients) {
  assert.ok(Number.isSafeInteger(clients) && clients > 0 && clients <= 65536);
  fixturePasswordHash ??= requireBenchmarkDependency("bcryptjs").hashSync(mutationCredentials.password, 10);
  const db = new DatabaseSync(databasePath);
  try {
    const admin = db.prepare("SELECT id, role FROM users WHERE username = 'admin'").get();
    assert.ok(admin && admin.role === "admin", "Migrated fixture administrator exists");
    assert.ok(db.prepare("SELECT id FROM posts WHERE id=9002 AND status='published'").get(),
      "The fixed published article exists before linking edited categories");
    db.exec("BEGIN");
    db.prepare("UPDATE users SET password_hash = ?, is_active = 1, auth_version = 0 WHERE id = ?")
      .run(fixturePasswordHash, admin.id);
    db.prepare("DELETE FROM refresh_tokens WHERE user_id = ?").run(admin.id);
    const upsert = db.prepare(`INSERT INTO categories (id, name, slug, description) VALUES (?, ?, ?, ?)
      ON CONFLICT(id) DO UPDATE SET name=excluded.name, slug=excluded.slug, description=excluded.description`);
    for (let client = 0; client < clients; client++) {
      const item = mutationRequest(client, 0).expected.item;
      const prior = db.prepare("SELECT slug FROM categories WHERE id = ?").get(Number(item.id));
      assert.ok(!prior || /^(bulk-|writer-)/.test(prior.slug), "Reserved fixture row cannot replace application data");
      upsert.run(Number(item.id), item.name, item.slug, item.description);
      db.prepare("INSERT OR IGNORE INTO post_categories (post_id, category_id) VALUES (9002, ?)")
        .run(Number(item.id));
    }
    db.exec("COMMIT");
  } catch (error) {
    if (db.isTransaction) db.exec("ROLLBACK");
    throw error;
  } finally { db.close(); }
}

export function validateMutationResponse(spec, response, includeBody = true) {
  assert.equal(response.statusCode, 200, `Write status: ${spec.path}`);
  validateFixtureHeaders(spec.path, response.rawHeaders);
  if (includeBody) validateMutationBody(spec, response.body, response.statusCode);
}

export function validateMutationBody(spec, body, status) {
  assert.equal(status, 200, `Write status: ${spec.path}`);
  assert.deepStrictEqual(JSON.parse(body), spec.expected, `Write body: ${spec.path}`);
}

export function validateMutationPersistence(databasePath, expectedItems) {
  const db = new DatabaseSync(databasePath, { readOnly: true });
  try {
    const read = db.prepare("SELECT CAST(id AS TEXT) AS id, name, slug, description FROM categories WHERE id = ?");
    const observed = [];
    for (const expected of expectedItems) {
      const actual = read.get(Number(expected.id));
      assert.deepStrictEqual(actual && { ...actual }, expected, `Committed category ${expected.id}`);
      observed.push({ ...actual });
    }
    return { schema: "committed-category-state/v1", items: observed };
  } finally { db.close(); }
}

export function validateMutationPublicRead(response, expectedItems) {
  assert.equal(response.statusCode, 200);
  validateFixtureHeaders("/api/categories", response.rawHeaders);
  const items = JSON.parse(response.body).items;
  assert.ok(Array.isArray(items), "Public categories contain items");
  assert.deepStrictEqual(items, [
    { id: "9101", name: "Engineering", slug: "engineering", description: "Runtime performance", public_post_count: "1" },
    ...expectedItems.map(expected => ({ ...expected, public_post_count: "1" })),
  ], "Public read preserves sorted, persisted edits and the existing fixture category");
}

const firstPostEditId = 30000;
const postAssociationCount = Number(process.env.BENCHMARK_POST_ASSOCIATION_COUNT ?? 0);
const postTagAssociationCount = Number(process.env.BENCHMARK_POST_TAG_ASSOCIATION_COUNT ?? postAssociationCount);
const postAssociationValueMode = process.env.BENCHMARK_POST_ASSOCIATION_VALUES ?? "string";
if (![postAssociationCount, postTagAssociationCount].every(value => Number.isSafeInteger(value) && value >= 0 && value <= 40000)) {
  throw new Error("post association counts must be integers from 0 through 40000");
}
if (!["string", "number"].includes(postAssociationValueMode)) {
  throw new Error("BENCHMARK_POST_ASSOCIATION_VALUES must be string or number");
}
const associationIds = count => Array.from({ length: count }, (_, index) =>
  postAssociationValueMode === "number" ? 70000 + index : String(70000 + index));

export function postMutationRequest(client, version) {
  assert.ok(Number.isSafeInteger(client) && client >= 0);
  assert.ok(Number.isSafeInteger(version) && version >= 0);
  const id = String(firstPostEditId + client);
  const title = `Post writer ${String(client).padStart(6, "0")} v${String(version).padStart(6, "0")}`;
  const slug = `post-edit-${String(client).padStart(6, "0")}-${String(version).padStart(6, "0")}`;
  const bodySource = process.env.BENCHMARK_POST_BODY_MODE === "empty"
    ? "" : `# ${title}\n\nEdited body \"quoted\" \\ end <>& é 🚀`;
  return {
    path: `/api/v1/admin/posts/${id}`,
    method: "PATCH",
    body: JSON.stringify({ title, slug, excerpt: `Excerpt ${version}`, body_source: bodySource,
      status: "published", published_at: "2020-02-03 00:00:00", cover_media_id: 9001,
      seo_title: `SEO ${version}`, seo_description: `Description ${version}`,
      category_ids: associationIds(postAssociationCount), tag_ids: associationIds(postTagAssociationCount) }),
    expected: { post: { id, slug, status: "published" }, persistence: {
      id, title, slug, excerpt: `Excerpt ${version}`, body_source: bodySource,
      status: "published", published_at: "2020-02-03 00:00:00", cover_media_id: "0",
      seo_title: `SEO ${version}`, seo_description: `Description ${version}`,
      ...((postAssociationCount > 0 || postTagAssociationCount > 0) ? {
        categoryAssociationCount: postAssociationCount, tagAssociationCount: postTagAssociationCount,
      } : {}),
    } },
  };
}

export function resetPostMutationFixture(databasePath, clients) {
  assert.ok(Number.isSafeInteger(clients) && clients > 0 && clients <= 65536);
  fixturePasswordHash ??= requireBenchmarkDependency("bcryptjs").hashSync(mutationCredentials.password, 10);
  const db = new DatabaseSync(databasePath);
  try {
    const admin = db.prepare("SELECT id, role FROM users WHERE username = 'admin'").get();
    assert.ok(admin && admin.role === "admin", "Migrated fixture administrator exists");
    db.exec("BEGIN");
    db.prepare("UPDATE users SET password_hash = ?, is_active = 1, auth_version = 0 WHERE id = ?")
      .run(fixturePasswordHash, admin.id);
    db.prepare("DELETE FROM refresh_tokens WHERE user_id = ?").run(admin.id);
    db.prepare("DELETE FROM posts WHERE id >= ? AND id < ?").run(firstPostEditId, firstPostEditId + 65536);
    db.prepare("DELETE FROM post_categories WHERE post_id >= ? AND post_id < ?").run(firstPostEditId, firstPostEditId + 65536);
    db.prepare("DELETE FROM post_tags WHERE post_id >= ? AND post_id < ?").run(firstPostEditId, firstPostEditId + 65536);
    if (postAssociationCount > 0 || postTagAssociationCount > 0) {
      const category = db.prepare("INSERT OR IGNORE INTO categories (id, name, slug, description) VALUES (?, ?, ?, '')");
      const tag = db.prepare("INSERT OR IGNORE INTO tags (id, name, slug) VALUES (?, ?, ?)");
      for (const rawId of associationIds(Math.max(postAssociationCount, postTagAssociationCount))) {
        const id = Number(rawId);
        if (id < 70000 + postAssociationCount) category.run(id, `batch-category-${id}`, `batch-category-${id}`);
        if (id < 70000 + postTagAssociationCount) tag.run(id, `batch-tag-${id}`, `batch-tag-${id}`);
      }
    }
    const insert = db.prepare(`INSERT INTO posts
      (id, title, slug, excerpt, body_source, body_html, status, cover_media_id, seo_title, seo_description, published_at, author_id, created_at, updated_at)
      VALUES (?, ?, ?, '', '', '', 'draft', 9001, '', '', NULL, ?, '2020-01-01 00:00:00', '2020-01-01 00:00:00')`);
    for (let client = 0; client < clients; client++) {
      const id = firstPostEditId + client;
      const slug = `post-edit-seed-${String(client).padStart(6, "0")}`;
      insert.run(id, `Post seed ${client}`, slug, admin.id);
    }
    db.exec("COMMIT");
  } catch (error) {
    if (db.isTransaction) db.exec("ROLLBACK");
    throw error;
  } finally { db.close(); }
}

export function validatePostMutationBody(spec, body, status, { requireEditVersion = false } = {}) {
  assert.equal(status, 200, `Post write status: ${spec.path}`);
  const actual = JSON.parse(body);
  let expected = { post: spec.expected.post };
  if (requireEditVersion) {
    const version = actual.post?.updated_at;
    assert.equal(typeof version, "string", `Post write version: ${spec.path}`);
    assert.match(version, /^\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}$/, `Post write version: ${spec.path}`);
    expected = { post: { ...spec.expected.post, updated_at: version } };
  }
  assert.deepStrictEqual(actual, expected, `Post write body: ${spec.path}`);
}

export function validatePostMutationPersistence(databasePath, expectedItems) {
  const db = new DatabaseSync(databasePath, { readOnly: true });
  try {
    const read = db.prepare(`SELECT CAST(id AS TEXT) AS id, title, slug, excerpt, body_source, status,
      COALESCE(published_at, '') AS published_at, CAST(COALESCE(cover_media_id, 0) AS TEXT) AS cover_media_id,
      seo_title, seo_description FROM posts WHERE id = ?`);
    const observed = [];
    for (const expected of expectedItems) {
      const actual = read.get(Number(expected.id));
      const { categoryAssociationCount, tagAssociationCount, ...expectedPost } = expected;
      assert.deepStrictEqual(actual && { ...actual }, expectedPost, `Committed post ${expected.id}`);
      if (expected.categoryAssociationCount || expected.tagAssociationCount) {
        const categoryCount = db.prepare("SELECT COUNT(*) AS count FROM post_categories WHERE post_id = ?").get(Number(expected.id));
        const tagCount = db.prepare("SELECT COUNT(*) AS count FROM post_tags WHERE post_id = ?").get(Number(expected.id));
        assert.equal(Number(categoryCount?.count), expected.categoryAssociationCount, `Committed categories ${expected.id}`);
        assert.equal(Number(tagCount?.count), expected.tagAssociationCount, `Committed tags ${expected.id}`);
      }
      const revision = db.prepare(`SELECT COALESCE(category_ids_csv, '') AS category_ids_csv,
        COALESCE(tag_ids_csv, '') AS tag_ids_csv FROM post_revisions
        WHERE post_id = ? ORDER BY created_at DESC, id DESC LIMIT 1`).get(Number(expected.id));
      assert.ok(revision, `Committed revision ${expected.id}`);
      assert.equal(revision.category_ids_csv,
        associationIds(postAssociationCount).join(","), `Revision categories ${expected.id}`);
      assert.equal(revision.tag_ids_csv,
        associationIds(postTagAssociationCount).join(","), `Revision tags ${expected.id}`);
      observed.push({ ...actual, ...(expected.categoryAssociationCount || expected.tagAssociationCount ? {
        categoryAssociationCount: expected.categoryAssociationCount, tagAssociationCount: expected.tagAssociationCount,
      } : {}) });
    }
    return { schema: "committed-post-state/v1", items: observed };
  } finally { db.close(); }
}
