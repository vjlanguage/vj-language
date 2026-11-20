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

const POST_COLUMNS = `CAST(posts.id AS TEXT) AS id, posts.title, posts.slug, posts.excerpt,
  posts.status, COALESCE(posts.published_at, '') AS published_at,
  posts.created_at, posts.updated_at,
  posts.body_source, posts.body_html,
  CAST(COALESCE(posts.cover_media_id, 0) AS TEXT) AS cover_media_id,
  COALESCE(media.storage_path, '') AS cover_storage_path,
  COALESCE(media.alt_text, '') AS cover_alt_text,
  COALESCE(media.original_name, '') AS cover_original_name,
  posts.seo_title, posts.seo_description,
  COALESCE(users.username, '') AS author_username,
  COALESCE(users.display_name, '') AS author_display_name`;

const POST_FROM = `FROM posts
  LEFT JOIN media ON media.id = posts.cover_media_id
  LEFT JOIN users ON users.id = posts.author_id`;

function adminPost(row) {
  return {
    id: String(row.id), title: row.title, slug: row.slug, excerpt: row.excerpt,
    status: row.status, published_at: row.published_at ?? "",
    created_at: row.created_at, updated_at: row.updated_at,
    body_source: row.body_source, body_html: row.body_html,
    cover_media_id: String(row.cover_media_id ?? 0),
    cover_storage_path: row.cover_storage_path ?? "",
    cover_alt_text: row.cover_alt_text ?? "",
    cover_original_name: row.cover_original_name ?? "",
    seo_title: row.seo_title, seo_description: row.seo_description,
    author_username: row.author_username ?? "",
    author_display_name: row.author_display_name ?? "",
  };
}

const PAGE_COLUMNS = `CAST(pages.id AS TEXT) AS id, pages.title, pages.slug, pages.excerpt,
  pages.body_source, pages.body_html, pages.status,
  CAST(pages.show_in_nav AS TEXT) AS show_in_nav,
  CAST(pages.nav_order AS TEXT) AS nav_order, pages.nav_label,
  CAST(COALESCE(pages.cover_media_id, 0) AS TEXT) AS cover_media_id,
  COALESCE(media.storage_path, '') AS cover_storage_path,
  COALESCE(media.alt_text, '') AS cover_alt_text,
  COALESCE(media.original_name, '') AS cover_original_name,
  COALESCE(media.mime_type, '') AS cover_mime_type,
  pages.seo_title, pages.seo_description, pages.created_at, pages.updated_at`;

const PAGE_FROM = `FROM pages LEFT JOIN media ON media.id = pages.cover_media_id`;

function adminPage(row) {
  return {
    id: String(row.id), title: row.title, slug: row.slug, excerpt: row.excerpt,
    body_source: row.body_source, body_html: row.body_html, status: row.status,
    show_in_nav: String(row.show_in_nav), nav_order: String(row.nav_order),
    nav_label: row.nav_label, cover_media_id: String(row.cover_media_id ?? 0),
    cover_storage_path: row.cover_storage_path ?? "", cover_alt_text: row.cover_alt_text ?? "",
    cover_original_name: row.cover_original_name ?? "", cover_mime_type: row.cover_mime_type ?? "",
    seo_title: row.seo_title, seo_description: row.seo_description,
    created_at: row.created_at, updated_at: row.updated_at,
  };
}

function adminMedia(row) {
  return {
    id: String(row.id), storage_path: row.storage_path, original_name: row.original_name,
    mime_type: row.mime_type, size_bytes: String(row.size_bytes),
    alt_text: row.alt_text, created_at: row.created_at,
  };
}

export async function baselineSettings(readAll, readOne, userId) {
  const result = {
    site_title: "VJ Blog",
    site_tagline: "A real blog and CMS built on the VJ Language.",
    site_description: "VJ Blog is the reference blog and CMS product for the VJ Language.",
    site_footer_text: "Built with the VJ Language for a real publishing workflow.",
    site_about_url: "/about", site_github_url: "", site_x_url: "",
    site_logo_media_id: "0", site_favicon_media_id: "0",
    site_logo_storage_path: "", site_favicon_storage_path: "", public_theme: "default", public_article_page_size: "10", home_page_id: "0",
  };
  const rows = await readAll(`SELECT key, value FROM site_settings
    WHERE key IN ('site_title','site_tagline','site_description','site_footer_text',
      'site_about_url','site_github_url','site_x_url','site_logo_media_id',
      'site_favicon_media_id','public_theme','public_article_page_size','home_page_id') ORDER BY key`);
  for (const row of rows) result[row.key] = row.value;
  for (const [idKey, pathKey] of [
    ["site_logo_media_id", "site_logo_storage_path"],
    ["site_favicon_media_id", "site_favicon_storage_path"],
  ]) {
    const id = String(result[idKey] ?? "").trim();
    if (!id || id === "0") continue;
    const media = await readOne("SELECT storage_path FROM media WHERE id = ? LIMIT 1", [id]);
    result[pathKey] = media?.storage_path ?? "";
  }
  if (result.home_page_id !== "0" && !await readOne("SELECT id FROM pages WHERE id = ? AND status = 'published'", [result.home_page_id])) {
    result.home_page_id = "0";
  }
  const author = await readOne("SELECT display_name, bio, website_url, github_url, x_url, avatar_media_id FROM users WHERE id = ?", [userId]);
  for (const key of ["display_name", "bio", "website_url", "github_url", "x_url", "avatar_media_id"]) {
    result[`author_${key}`] = String(author?.[key] ?? (key === "avatar_media_id" ? "0" : ""));
  }
  return result;
}

export function registerAdminReadHandlers(app, { readAll, readOne, requireAuthenticatedUser }) {
  const all = async (sql, params = []) => {
    try { return await readAll(sql, params); } catch { return []; }
  };
  const one = async (sql, params = []) => {
    try { return await readOne(sql, params); } catch { return null; }
  };
  const authenticated = async (request, response) => {
    const user = await requireAuthenticatedUser(request, response);
    return Boolean(user);
  };

  app.get("/api/v1/admin/posts", async (request, response) => {
    if (!await authenticated(request, response)) return;
    const rows = await all(`SELECT CAST(id AS TEXT) AS id, title, slug, status, updated_at,
      CAST(EXISTS (SELECT 1 FROM post_discussion WHERE post_id = posts.id) AS TEXT) AS accepting_comments, COUNT(*) OVER() AS total
      FROM posts WHERE NOT EXISTS (SELECT 1 FROM post_trash WHERE post_id = posts.id)
      ORDER BY updated_at DESC, posts.id DESC LIMIT 20`);
    const total = rows[0]?.total ?? 0;
    return response.json({
      items: rows.map(({ total: _total, ...item }) => item),
      page: "1", page_size: "20", total_items: String(total), total_pages: String(Math.max(1, Math.ceil(Number(total) / 20))),
    });
  });

  app.get("/api/v1/admin/posts/:id", async (request, response) => {
    if (!await authenticated(request, response)) return;
    const id = idFromRoute(request.params.id);
    const row = id ? await one(`SELECT ${POST_COLUMNS} ${POST_FROM} WHERE posts.id = ? LIMIT 1`, [id]) : null;
    if (!row) return error(response, 404, "not_found", "Post not found.");
    try {
      if (await readOne("SELECT 1 FROM post_trash WHERE post_id = ?", [id])) {
        return error(response, 409, "post_trashed", "Recover this post from Trash before editing.");
      }
    } catch {
      return error(response, 500, "internal_error", "Post status could not be loaded.");
    }
    try {
      const associations = await readAll(`SELECT kind, CAST(term_id AS TEXT) AS term_id FROM (
        SELECT 'category_ids' AS kind, category_id AS term_id FROM post_categories WHERE post_id = ?
        UNION ALL SELECT 'tag_ids', tag_id FROM post_tags WHERE post_id = ?) AS associations ORDER BY kind, associations.term_id`, [id, id]);
      const post = { ...adminPost(row), category_ids: [], tag_ids: [] };
      for (const { kind, term_id } of associations) post[kind].push(term_id);
      return response.json({ post });
    } catch {
      return error(response, 500, "internal_error", "Post associations could not be loaded.");
    }
  });

  app.get("/api/v1/admin/pages", async (request, response) => {
    if (!await authenticated(request, response)) return;
    const rows = await all(`SELECT ${PAGE_COLUMNS} ${PAGE_FROM}
      ORDER BY pages.nav_order ASC, pages.updated_at DESC, pages.id DESC`);
    return response.json({ items: rows.map(adminPage) });
  });

  app.get("/api/v1/admin/pages/:id", async (request, response) => {
    if (!await authenticated(request, response)) return;
    const id = idFromRoute(request.params.id);
    const row = id ? await one(`SELECT ${PAGE_COLUMNS} ${PAGE_FROM} WHERE pages.id = ? LIMIT 1`, [id]) : null;
    if (!row) return error(response, 404, "not_found", "Page not found.");
    return response.json({ page: adminPage(row) });
  });

  for (const kind of ["categories", "tags"]) {
    app.get(`/api/v1/admin/${kind}`, async (request, response) => {
      if (!await authenticated(request, response)) return;
      const description = kind === "categories" ? "description" : "''";
      const rows = await all(`SELECT CAST(id AS TEXT) AS id, name, slug, ${description} AS description
        FROM ${kind} ORDER BY name COLLATE NOCASE LIMIT 1000000 OFFSET 0`);
      return response.json({ items: rows.map(row => ({
        id: String(row.id), name: row.name, slug: row.slug, description: row.description ?? "",
      })) });
    });
  }

  app.get("/api/v1/admin/media", async (request, response) => {
    if (!await authenticated(request, response)) return;
    const rows = await all(`SELECT CAST(id AS TEXT) AS id, storage_path, original_name,
      mime_type, CAST(size_bytes AS TEXT) AS size_bytes, alt_text, created_at FROM media
      ORDER BY datetime(created_at) DESC, id DESC LIMIT 1000000 OFFSET 0`);
    return response.json({ items: rows.map(adminMedia) });
  });

  app.get("/api/v1/admin/settings", async (request, response) => {
    const user = await requireAuthenticatedUser(request, response);
    if (!user) return;
    return response.json({ settings: await baselineSettings(all, one, user.id) });
  });

  app.get("/api/v1/admin/media/:id/preview", async (request, response) => {
    if (!await authenticated(request, response)) return;
    const id = idFromRoute(request.params.id);
    const row = id ? await one(`SELECT CAST(id AS TEXT) AS id, storage_path, original_name,
      mime_type, CAST(size_bytes AS TEXT) AS size_bytes, alt_text, created_at
      FROM media WHERE id = ? LIMIT 1`, [id]) : null;
    if (!row) return error(response, 404, "not_found", "Media not found.");
    const media = adminMedia(row);
    return response.json({ media, preview_url: media.storage_path, preview_kind: media.mime_type });
  });
}
