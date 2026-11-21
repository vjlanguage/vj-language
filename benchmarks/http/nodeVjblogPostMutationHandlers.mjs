import { renderVjblogMarkdown } from "./nodeVjblogMarkdown.mjs";

function error(response, status, code, message) {
  return response.status(status).json({ error: code, message });
}

const stringField = (body, key) => typeof body[key] === "string" ? body[key] : "";
const parseIntField = value => {
  const input = String(value ?? "").trim();
  return /^[0-9]+$/.test(input) && Number.isSafeInteger(Number(input)) ? Number(input) : -1;
};
const formObject = request => request.body && typeof request.body === "object" && !Array.isArray(request.body);

function slugify(value) {
  return value.trim().toLowerCase().replaceAll(" ", "-").replaceAll("_", "-")
    .replaceAll("/", "-").replaceAll("\\", "-").replaceAll("?", "")
    .replaceAll("!", "").replaceAll("&", "and").replaceAll("@", "at")
    .replaceAll("#", "").replaceAll(".", "").replaceAll(":", "")
    .replaceAll(";", "").replaceAll("--", "-");
}

function excerptFromBody(source) {
  const normalized = source.replace(/\r\n?/g, "\n");
  const marker = normalized.search(/<!--more-->|<!-- more -->/);
  if (marker < 0) return "";
  const text = normalized.slice(0, marker).trim();
  if (!text) return "";
  const plainInline = value => {
    let output = "";
    for (let i = 0; i < value.length;) {
      let match = value.slice(i).match(/^!\[([^\]]*)\]\(([^)]+)\)/)
        ?? value.slice(i).match(/^\[([^\]]*)\]\(([^)]+)\)/);
      if (match) { output += match[1]; i += match[0].length; continue; }
      match = value.slice(i).match(/^`([^`]+)`/);
      if (match) { output += match[1]; i += match[0].length; continue; }
      match = value.slice(i).match(/^~~([\s\S]+?)~~/)
        ?? value.slice(i).match(/^\*\*([\s\S]+?)\*\*/)
        ?? value.slice(i).match(/^\*([^*]+)\*/);
      if (match) { output += match[1]; i += match[0].length; continue; }
      output += value[i] === "\n" ? " " : value[i];
      i++;
    }
    return output.replace(/[\s\t\r\n]+/g, " ").trim();
  };
  return text.split("\n\n").map(block => {
    let normalizedBlock = block.trim();
    normalizedBlock = normalizedBlock.replace(/^#{1,6}\s+/, "").trim();
    return plainInline(normalizedBlock);
  }).filter(Boolean).join(" ");
}

function normalizePost(body) {
  const title = stringField(body, "title").trim();
  const rawSlug = stringField(body, "slug").trim();
  const slug = slugify(rawSlug || title);
  let status = stringField(body, "status");
  if (!["draft", "scheduled", "published", "archived"].includes(status)) status = "draft";
  let publishedAt = stringField(body, "published_at").trim();
  if (status === "draft" || status === "archived") publishedAt = "";
  const stateError = status === "scheduled" && !publishedAt
    ? "Scheduled posts require a publish timestamp." : "";
  let excerpt = stringField(body, "excerpt");
  if (!excerpt.trim()) excerpt = excerptFromBody(stringField(body, "body_source"));
  const rawCoverId = stringField(body, "cover_media_id").trim();
  const coverId = rawCoverId ? parseIntField(rawCoverId) : 0;
  return {
    title, slug, excerpt, body_source: stringField(body, "body_source"), status,
    published_at: publishedAt, stateError, cover_media_id: coverId,
    seo_title: stringField(body, "seo_title"), seo_description: stringField(body, "seo_description"),
  };
}

function csvIds(body, key) {
  const ids = Array.isArray(body[key]) ? body[key] : [];
  return ids.map(value => String(value).trim()).filter(Boolean).join(",");
}

function taxonomySteps(table, column, postId, csv) {
  return [{ kind: "run", sql: `DELETE FROM ${table} WHERE post_id = ?`, params: [postId] },
    ...csv.split(",").filter(Boolean).map(id => ({ kind: "run",
      sql: `INSERT OR IGNORE INTO ${table} (post_id, ${column}) VALUES (?, ?)`, params: [postId, id] }))];
}

async function writeRevision({ write, readOne, postId, form, categories, tags, userId }) {
  try {
    const user = await readOne("SELECT username, display_name FROM users WHERE id = ?", [userId]) ?? {};
    await write(`INSERT INTO post_revisions
      (post_id, title, slug, excerpt, body_source, body_html, status, cover_media_id,
       seo_title, seo_description, published_at, category_ids_csv, tag_ids_csv,
       editor_user_id, editor_username, editor_display_name)
      VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`,
    [postId, form.title, form.slug, form.excerpt, form.body_source, renderVjblogMarkdown(form.body_source),
      form.status, Math.max(0, form.cover_media_id), form.seo_title, form.seo_description,
      form.published_at, categories, tags, userId, user.username ?? "", user.display_name ?? ""]);
  } catch {
    // VJ treats revision persistence as best effort after the post mutation.
  }
}

async function validatePost({ readOne, form, excludeId }) {
  if (!form.title || !form.slug) return { status: 400, message: "Title and slug are required." };
  if (form.cover_media_id < 0) return { status: 400, message: "Cover media id must be a positive integer." };
  if (form.cover_media_id > 0 && !await readOne("SELECT id FROM media WHERE id = ?", [form.cover_media_id])) {
    return { status: 404, message: "Cover media id does not exist in the media library." };
  }
  if (form.stateError) return { status: 400, message: form.stateError };
  const duplicate = await readOne("SELECT id FROM posts WHERE slug = ? AND id != ? LIMIT 1", [form.slug, excludeId]);
  if (duplicate) return { status: 409, message: "Slug is already in use. Choose another." };
  return null;
}

function routeId(request) {
  return parseIntField(request.params.id);
}

export function registerPostMutationHandlers(app, { readOne, write, transaction, withTransaction, requireAuthenticatedUser }) {
  app.post("/api/v1/admin/posts", async (request, response) => {
    const user = await requireAuthenticatedUser(request, response);
    if (!user) return;
    if (!formObject(request)) return error(response, 400, "invalid_request", "A JSON object is required.");
    const form = normalizePost(request.body);
    const invalid = await validatePost({ readOne, form, excludeId: 0 });
    if (invalid) return error(response, invalid.status, "validation_error", invalid.message);
    const categories = csvIds(request.body, "category_ids");
    const tags = csvIds(request.body, "tag_ids");
    let id;
    try {
      const admin = await readOne("SELECT id FROM users WHERE username = 'admin' LIMIT 1");
      const steps = [{ kind: "queryOne", sql: `INSERT INTO posts
        (title, slug, excerpt, body_source, body_html, status, cover_media_id, seo_title,
         seo_description, published_at, author_id, updated_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, CURRENT_TIMESTAMP) RETURNING id`,
        params: [form.title, form.slug, form.excerpt, form.body_source, renderVjblogMarkdown(form.body_source),
          form.status, Math.max(0, form.cover_media_id), form.seo_title, form.seo_description,
          form.published_at || null, admin?.id ?? null] },
        ...taxonomySteps("post_categories", "category_id", { step: 0, column: "id" }, categories),
        ...taxonomySteps("post_tags", "tag_id", { step: 0, column: "id" }, tags)];
      const results = await transaction(steps);
      id = Number(results[0].id);
    } catch {
      return error(response, 500, "internal_error", "The post could not be created.");
    }
    await writeRevision({ write, readOne, postId: id, form, categories, tags, userId: user.id });
    const post = await readOne("SELECT id, slug, status FROM posts WHERE id = ?", [id]);
    if (!post) return error(response, 500, "internal_error", "The created post could not be loaded.");
    return response.status(201).json({ post: { id: String(post.id), slug: post.slug, status: post.status } });
  });

  app.patch("/api/v1/admin/posts/:id", async (request, response) => {
    const user = await requireAuthenticatedUser(request, response);
    if (!user) return;
    const id = routeId(request);
    const current = id > 0 && await readOne(
      "SELECT EXISTS (SELECT 1 FROM post_trash WHERE post_id = posts.id) AS trashed FROM posts WHERE id = ?", [id]);
    if (!current) return error(response, 404, "not_found", "Post not found.");
    if (current.trashed) return error(response, 409, "post_trashed", "Recover this post before editing it.");
    if (!formObject(request)) return error(response, 400, "invalid_request", "A JSON object is required.");
    const form = normalizePost(request.body);
    const invalid = await validatePost({ readOne, form, excludeId: id });
    if (invalid) return error(response, invalid.status, "validation_error", invalid.message);
    const categories = csvIds(request.body, "category_ids");
    const tags = csvIds(request.body, "tag_ids");
    const expectedVersion = stringField(request.body, "expected_updated_at");
    const versionCondition = expectedVersion ? " AND updated_at = ?" : "";
    const params = [form.title, form.slug, form.excerpt, form.body_source, renderVjblogMarkdown(form.body_source),
      form.status, Math.max(0, form.cover_media_id), form.seo_title, form.seo_description, form.published_at || null, id];
    if (expectedVersion) params.push(expectedVersion);
    let post;
    try {
      post = await withTransaction(async lease => {
        const prior = await lease.get("SELECT status FROM posts WHERE id = ?", [id]);
        if (!prior) return null;
        const updated = await lease.get(`UPDATE posts SET title = ?, slug = ?, excerpt = ?, body_source = ?, body_html = ?,
          status = ?, cover_media_id = ?, seo_title = ?, seo_description = ?, published_at = ?,
          updated_at = MAX(strftime('%Y-%m-%d %H:%M:%f', 'now'), strftime('%Y-%m-%d %H:%M:%f', updated_at, '+0.001 seconds'))
          WHERE id = ? AND NOT EXISTS (SELECT 1 FROM post_trash WHERE post_id = posts.id)${versionCondition}
          RETURNING id, slug, status, updated_at`, params);
        if (!updated) return null;
        for (const step of [...taxonomySteps("post_categories", "category_id", id, categories),
          ...taxonomySteps("post_tags", "tag_id", id, tags)]) {
          await lease.run(step.sql, step.params);
        }
        const revision = await lease.run(`INSERT INTO post_revisions
          (post_id, title, slug, excerpt, body_source, body_html, status, cover_media_id,
           seo_title, seo_description, published_at, category_ids_csv, tag_ids_csv,
           editor_user_id, editor_username, editor_display_name, previous_status)
          SELECT p.id, p.title, p.slug, p.excerpt, p.body_source, p.body_html, p.status, COALESCE(p.cover_media_id, 0),
           p.seo_title, p.seo_description, COALESCE(p.published_at, ''),
           COALESCE((SELECT group_concat(category_id) FROM post_categories WHERE post_id = p.id), ''),
           COALESCE((SELECT group_concat(tag_id) FROM post_tags WHERE post_id = p.id), ''),
           u.id, u.username, u.display_name, ? FROM posts p JOIN users u ON u.id = ? WHERE p.id = ?`, [prior.status, user.id, id]);
        if (revision.changes !== 1) throw new Error("The post revision could not be saved.");
        return updated;
      });
    } catch {
      return error(response, 500, "internal_error", "The post could not be updated.");
    }
    if (!post) return error(response, 409, "content_conflict", "The saved post changed in another session. Reopen the post before saving.");
    return response.json({ post: { id: String(post.id), slug: post.slug, status: post.status, updated_at: post.updated_at } });
  });

  app.delete("/api/v1/admin/posts/:id", async (request, response) => {
    const user = await requireAuthenticatedUser(request, response);
    if (!user) return;
    const id = routeId(request);
    if (id <= 0 || !await readOne("SELECT id FROM posts WHERE id = ?", [id])) {
      return error(response, 404, "not_found", "Post not found.");
    }
    try {
      await transaction([
        { kind: "run", sql: "DELETE FROM post_categories WHERE post_id = ?", params: [id] },
        { kind: "run", sql: "DELETE FROM post_tags WHERE post_id = ?", params: [id] },
        { kind: "run", sql: "DELETE FROM posts WHERE id = ?", params: [id] },
      ]);
    } catch {
      return error(response, 500, "internal_error", "The post could not be deleted.");
    }
    return response.json({ ok: true, id: String(id) });
  });
}
