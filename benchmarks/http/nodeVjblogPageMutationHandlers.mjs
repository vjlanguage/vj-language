import { renderVjblogMarkdown } from "./nodeVjblogMarkdown.mjs";

function error(response, status, code, message) {
  return response.status(status).json({ error: code, message });
}

function stringField(body, key) {
  return typeof body[key] === "string" ? body[key] : "";
}

function pageForm(body) {
  const rawNavOrder = stringField(body, "nav_order").trim();
  const navOrder = /^[0-9]+$/.test(rawNavOrder) ? Number(rawNavOrder) : 0;
  const coverId = stringField(body, "cover_media_id").trim();
  const parsedCoverId = /^[0-9]+$/.test(coverId) ? Number(coverId) : coverId ? -1 : 0;
  return {
    title: stringField(body, "title").trim(),
    slug: stringField(body, "slug").trim(),
    excerpt: stringField(body, "excerpt"),
    body_source: stringField(body, "body_source"),
    status: ["draft", "published"].includes(stringField(body, "status").trim()) ? stringField(body, "status").trim() : "draft",
    show_in_nav: stringField(body, "show_in_nav") === "1" ? 1 : 0,
    nav_order: Number.isSafeInteger(navOrder) ? navOrder : 0,
    nav_label: stringField(body, "nav_label").trim(),
    cover_media_id: Number.isSafeInteger(parsedCoverId) ? parsedCoverId : -1,
    seo_title: stringField(body, "seo_title"),
    seo_description: stringField(body, "seo_description"),
  };
}

function parseId(raw) {
  const value = String(raw ?? "").trim();
  if (!/^[0-9]+$/.test(value)) return 0;
  const id = Number(value);
  return Number.isSafeInteger(id) ? id : 0;
}

async function authorize(request, response, requireAuthenticatedUser) {
  const user = await requireAuthenticatedUser(request, response);
  return Boolean(user);
}

function bodyObject(request) {
  return request.body && typeof request.body === "object" && !Array.isArray(request.body);
}

function pagePayload(row) {
  return { id: String(row.id), slug: row.slug, status: row.status };
}

export function registerPageMutationHandlers(app, { readOne, write, requireAuthenticatedUser }) {
  app.post("/api/v1/admin/pages", async (request, response) => {
    if (!await authorize(request, response, requireAuthenticatedUser)) return;
    if (!bodyObject(request)) return error(response, 400, "invalid_request", "A JSON object is required.");
    const form = pageForm(request.body);
    if (!form.title) return error(response, 400, "validation_error", "Title is required.");
    if (!form.slug) return error(response, 400, "validation_error", "Slug is required.");
    if (await readOne("SELECT id FROM pages WHERE slug = ? LIMIT 1", [form.slug])) {
      return error(response, 400, "validation_error", "Slug already in use.");
    }
    let result;
    try {
      result = await write(`INSERT INTO pages
        (title, slug, excerpt, body_source, body_html, status, show_in_nav, nav_order, nav_label,
         cover_media_id, seo_title, seo_description, updated_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, CURRENT_TIMESTAMP)`,
      [form.title, form.slug, form.excerpt, form.body_source, renderVjblogMarkdown(form.body_source),
        form.status, form.show_in_nav, form.nav_order, form.nav_label, form.cover_media_id,
        form.seo_title, form.seo_description]);
    } catch {
      return error(response, 500, "internal_error", "The page could not be created.");
    }
    const page = await readOne("SELECT id, slug, status FROM pages WHERE id = ?", [Number(result.lastInsertRowid)]);
    if (!page) return error(response, 500, "internal_error", "The created page could not be loaded.");
    return response.status(201).json({ page: pagePayload(page) });
  });

  app.patch("/api/v1/admin/pages/:id", async (request, response) => {
    if (!await authorize(request, response, requireAuthenticatedUser)) return;
    const id = parseId(request.params.id);
    if (!id || !await readOne("SELECT id FROM pages WHERE id = ?", [id])) {
      return error(response, 404, "not_found", "Page not found.");
    }
    if (!bodyObject(request)) return error(response, 400, "invalid_request", "A JSON object is required.");
    const form = pageForm(request.body);
    if (!form.title) return error(response, 400, "validation_error", "Title is required.");
    if (!form.slug) return error(response, 400, "validation_error", "Slug is required.");
    if (await readOne("SELECT id FROM pages WHERE slug = ? AND id != ? LIMIT 1", [form.slug, id])) {
      return error(response, 400, "validation_error", "Slug already in use.");
    }
    try {
      await write(`UPDATE pages SET title = ?, slug = ?, excerpt = ?, body_source = ?, body_html = ?,
        status = ?, show_in_nav = ?, nav_order = ?, nav_label = ?, cover_media_id = ?, seo_title = ?,
        seo_description = ?, updated_at = CURRENT_TIMESTAMP WHERE id = ?`,
      [form.title, form.slug, form.excerpt, form.body_source, renderVjblogMarkdown(form.body_source),
        form.status, form.show_in_nav, form.nav_order, form.nav_label, form.cover_media_id,
        form.seo_title, form.seo_description, id]);
    } catch {
      return error(response, 500, "internal_error", "The page could not be updated.");
    }
    const page = await readOne("SELECT id, slug, status FROM pages WHERE id = ?", [id]);
    if (!page) return error(response, 500, "internal_error", "The updated page could not be loaded.");
    return response.json({ page: pagePayload(page) });
  });

  app.delete("/api/v1/admin/pages/:id", async (request, response) => {
    if (!await authorize(request, response, requireAuthenticatedUser)) return;
    const id = parseId(request.params.id);
    if (!id || !await readOne("SELECT id FROM pages WHERE id = ?", [id])) {
      return error(response, 404, "not_found", "Page not found.");
    }
    try {
      await write("DELETE FROM pages WHERE id = ?", [id]);
    } catch {
      return error(response, 500, "internal_error", "The page could not be deleted.");
    }
    return response.json({ ok: true, id: String(id) });
  });
}
