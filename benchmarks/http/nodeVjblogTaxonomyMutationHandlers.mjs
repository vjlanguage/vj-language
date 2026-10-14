function error(response, status, code, message) {
  return response.status(status).json({ error: code, message });
}

function idFromRoute(raw) {
  const value = String(raw ?? "").trim();
  if (!/^\d+$/.test(value)) return 0;
  try {
    const id = BigInt(value);
    return id > 0n && id <= 9_223_372_036_854_775_807n ? id : 0n;
  } catch {
    return 0;
  }
}

function slugify(value) {
  return value.trim().toLowerCase().replaceAll(" ", "-").replaceAll("_", "-")
    .replaceAll("/", "-").replaceAll(".", "-").replaceAll(",", "")
    .replaceAll(";", "").replaceAll(":", "").replaceAll("!", "")
    .replaceAll("?", "").replaceAll("--", "-");
}

function bodyString(body, key) {
  return typeof body[key] === "string" ? body[key] : "";
}

export function registerTaxonomyMutationHandlers(app, { readOne, write, requireAuthenticatedUser }) {
  const authenticated = async (request, response) => {
    const user = await requireAuthenticatedUser(request, response);
    return Boolean(user);
  };
  const tableFor = kind => kind === "categories" ? "categories" : "tags";
  const joinFor = kind => kind === "categories"
    ? ["post_categories", "category_id"] : ["post_tags", "tag_id"];

  for (const kind of ["categories", "tags"]) {
    app.post(`/api/v1/admin/${kind}`, async (request, response) => {
      if (!await authenticated(request, response)) return;
      const body = request.body;
      if (!body || typeof body !== "object" || Array.isArray(body)) {
        return error(response, 400, "invalid_request", "A JSON object is required.");
      }
      const name = bodyString(body, "name").trim();
      let slug = bodyString(body, "slug").trim();
      const description = bodyString(body, "description");
      if (!name) return error(response, 400, "validation_error", "Name is required.");
      if (!slug) slug = slugify(name);
      const table = tableFor(kind);
      try {
        if (await readOne(`SELECT 1 AS found FROM ${table} WHERE slug = ? LIMIT 1`, [slug])) {
          return error(response, 409, "conflict", "Slug already in use.");
        }
        const columns = kind === "categories" ? "name, slug, description" : "name, slug";
        const values = kind === "categories" ? [name, slug, description] : [name, slug];
        const inserted = await write(`INSERT INTO ${table} (${columns}) VALUES (${values.map(() => "?").join(", ")})`, values);
        if (!inserted?.lastInsertRowid || BigInt(inserted.lastInsertRowid) <= 0n) {
          return error(response, 500, "internal_error", "The taxonomy item could not be created.");
        }
        return response.status(201).json({ item: {
          id: String(inserted.lastInsertRowid), name, slug, description: kind === "categories" ? description : "",
        } });
      } catch {
        return error(response, 500, "internal_error", "The taxonomy item could not be created.");
      }
    });

    app.patch(`/api/v1/admin/${kind}/:id`, async (request, response) => {
      if (!await authenticated(request, response)) return;
      const id = idFromRoute(request.params.id);
      const table = tableFor(kind);
      try {
        if (!id || !await readOne(`SELECT id FROM ${table} WHERE id = ? LIMIT 1`, [id])) {
          return error(response, 404, "not_found", "Taxonomy not found.");
        }
        const body = request.body;
        if (!body || typeof body !== "object" || Array.isArray(body)) {
          return error(response, 400, "invalid_request", "A JSON object is required.");
        }
        const name = bodyString(body, "name").trim();
        let slug = bodyString(body, "slug").trim();
        const description = bodyString(body, "description");
        if (!name) return error(response, 400, "validation_error", "Name is required.");
        if (!slug) slug = slugify(name);
        if (await readOne(`SELECT 1 AS found FROM ${table} WHERE slug = ? AND id != ? LIMIT 1`, [slug, id])) {
          return error(response, 409, "conflict", "Slug already in use.");
        }
        const fields = kind === "categories" ? "name = ?, slug = ?, description = ?" : "name = ?, slug = ?";
        const values = kind === "categories" ? [name, slug, description, id] : [name, slug, id];
        await write(`UPDATE ${table} SET ${fields} WHERE id = ?`, values);
        return response.json({ item: {
          id: String(id), name, slug, description: kind === "categories" ? description : "",
        } });
      } catch {
        return error(response, 500, "internal_error", "The taxonomy item could not be updated.");
      }
    });

    app.delete(`/api/v1/admin/${kind}/:id`, async (request, response) => {
      if (!await authenticated(request, response)) return;
      const id = idFromRoute(request.params.id);
      const table = tableFor(kind);
      try {
        if (!id || !await readOne(`SELECT id FROM ${table} WHERE id = ? LIMIT 1`, [id])) {
          return error(response, 404, "not_found", "Taxonomy not found.");
        }
        const [joinTable, joinColumn] = joinFor(kind);
        await write(`DELETE FROM ${joinTable} WHERE ${joinColumn} = ?`, [id]);
        await write(`DELETE FROM ${table} WHERE id = ?`, [id]);
        return response.json({ ok: true, id: String(id) });
      } catch {
        return error(response, 500, "internal_error", "The taxonomy item could not be deleted.");
      }
    });
  }
}
