const SEARCH_PAGE_SQL = `WITH params AS (SELECT CAST(? AS INTEGER) AS requested, CAST(? AS INTEGER) AS size), matched AS MATERIALIZED ( SELECT posts.id, COALESCE(posts.published_at, posts.created_at) AS sort_key FROM posts WHERE (posts.status = 'published' OR (posts.status = 'scheduled' AND posts.published_at IS NOT NULL AND posts.published_at <= CURRENT_TIMESTAMP)) AND (posts.title LIKE ? OR posts.excerpt LIKE ? OR posts.body_source LIKE ? OR posts.body_html LIKE ?) ), totals AS (SELECT COUNT(*) AS total FROM matched), stats AS (SELECT total, MAX(1, CASE WHEN total > 0 THEN 1 + (total - 1) / size ELSE 1 END) AS pages, MIN(requested, MAX(1, CASE WHEN total > 0 THEN 1 + (total - 1) / size ELSE 1 END)) AS page FROM totals CROSS JOIN params), selected AS MATERIALIZED (SELECT id, sort_key FROM matched ORDER BY sort_key DESC, id ASC LIMIT (SELECT size FROM params) OFFSET (SELECT (page - 1) * size FROM stats CROSS JOIN params)) SELECT posts.id, posts.title, posts.slug, posts.excerpt, COALESCE(posts.published_at, posts.created_at) AS published_at, COALESCE(users.username, '') AS author_username, COALESCE(users.display_name, '') AS author_display_name, COALESCE(posts.cover_media_id, 0) AS cover_media_id, COALESCE(media.storage_path, '') AS cover_storage_path, COALESCE(media.alt_text, '') AS cover_alt_text, COALESCE(media.mime_type, '') AS cover_mime_type, COALESCE(posts.updated_at, '') AS updated_at, stats.total, stats.page, stats.pages FROM stats LEFT JOIN selected ON 1 LEFT JOIN posts ON posts.id = selected.id LEFT JOIN media ON media.id = posts.cover_media_id LEFT JOIN users ON users.id = posts.author_id ORDER BY selected.sort_key DESC, selected.id ASC`;

const PUBLIC_POST = `(posts.status = 'published' OR
  (posts.status = 'scheduled' AND posts.published_at IS NOT NULL
   AND posts.published_at <= CURRENT_TIMESTAMP))`;

const SUMMARY_COLUMNS = `posts.id, posts.title, posts.slug, posts.excerpt,
  COALESCE(posts.published_at, posts.created_at) AS published_at,
  COALESCE(users.username, '') AS author_username,
  COALESCE(users.display_name, '') AS author_display_name,
  COALESCE(posts.cover_media_id, 0) AS cover_media_id,
  COALESCE(media.storage_path, '') AS cover_storage_path,
  COALESCE(media.alt_text, '') AS cover_alt_text,
  COALESCE(media.mime_type, '') AS cover_mime_type,
  posts.updated_at`;

const SUMMARY_FROM = `FROM posts
  LEFT JOIN media ON media.id = posts.cover_media_id
  LEFT JOIN users ON users.id = posts.author_id`;

function summary(row) {
  return {
    id: String(row.id), title: row.title, slug: row.slug, excerpt: row.excerpt,
    published_at: row.published_at ?? "", author_username: row.author_username ?? "",
    author_display_name: row.author_display_name ?? "",
    cover_media_id: String(row.cover_media_id ?? 0),
    cover_storage_path: row.cover_storage_path ?? "", cover_alt_text: row.cover_alt_text ?? "",
    cover_mime_type: row.cover_mime_type ?? "", updated_at: row.updated_at ?? "",
  };
}

function archivePost(row) {
  return {
    id: String(row.id), title: row.title, slug: row.slug, excerpt: row.excerpt,
    published_at: row.published_at, author_username: row.author_username,
    author_display_name: row.author_display_name,
  };
}

function pageNumber(request) {
  return positiveQueryInt(request.query.page, 1);
}

function pageSize(request) {
  return positiveQueryInt(request.query.limit, 10);
}

function positiveQueryInt(raw, fallback) {
  const value = String(raw ?? "").trim();
  if (!/^\d+$/.test(value)) return fallback;
  const parsed = Number(value);
  return Number.isSafeInteger(parsed) && parsed > 0 ? parsed : fallback;
}

function error(response, status, code, message) {
  return response.status(status).json({ error: code, message });
}

function responseItems(rows) {
  return rows.map(summary);
}

async function listPosts(readAll, readOne, request) {
  let page = pageNumber(request);
  const size = Math.min(pageSize(request), 50);
  const query = `SELECT ${SUMMARY_COLUMNS}, COUNT(*) OVER() AS total ${SUMMARY_FROM}
    WHERE ${PUBLIC_POST}
    ORDER BY COALESCE(posts.published_at, posts.created_at) DESC, posts.id ASC LIMIT ? OFFSET ?`;
  let rows = await readAll(query, [size, (page - 1) * size]);
  const total = rows.length === 0 && page > 1
    ? Number((await readOne(`SELECT COUNT(*) AS total FROM posts WHERE ${PUBLIC_POST}`)).total)
    : Number(rows[0]?.total ?? 0);
  const pages = Math.max(1, Math.ceil(total / size));
  if (page > pages) {
    page = pages;
    rows = await readAll(query, [size, (page - 1) * size]);
  }
  return { items: responseItems(rows), page: String(page), page_size: String(size),
    total_items: String(total), total_pages: String(pages) };
}

async function metadata(readAll, readOne) {
  const values = {
    site_title: "", site_tagline: "", site_description: "", site_about_url: "", site_github_url: "", site_x_url: "",
    site_footer_text: "", site_logo_storage_path: "", site_logo_alt_text: "", site_favicon_storage_path: "",
    home_page_slug: "", public_theme: "default",
  };
  const rows = await readAll(`SELECT key, value FROM site_settings WHERE key IN ('site_title','site_tagline','site_description',
    'site_about_url','site_github_url','site_x_url','site_footer_text','site_logo_media_id','site_favicon_media_id','home_page_id','public_theme')`);
  const settings = Object.fromEntries(rows.map(({ key, value }) => [key, value]));
  for (const key of Object.keys(values)) if (key in settings) values[key] = settings[key];
  if (Number(settings.site_logo_media_id) > 0) {
    const image = await readOne("SELECT storage_path, alt_text FROM media WHERE id = ?", [settings.site_logo_media_id]);
    values.site_logo_storage_path = image?.storage_path ?? "";
    values.site_logo_alt_text = image?.alt_text ?? "";
  }
  if (Number(settings.site_favicon_media_id) > 0) {
    const image = await readOne("SELECT storage_path FROM media WHERE id = ?", [settings.site_favicon_media_id]);
    values.site_favicon_storage_path = image?.storage_path ?? "";
  }
  if (Number(settings.home_page_id) > 0) {
    const page = await readOne("SELECT slug FROM pages WHERE id = ? AND status = 'published'", [settings.home_page_id]);
    values.home_page_slug = page?.slug ?? "";
  }
  return values;
}

async function taxonomyItems(readAll, kind) {
  const tags = kind === "tags";
  const table = tags ? "tags" : "categories";
  const joinTable = tags ? "post_tags" : "post_categories";
  const joinColumn = tags ? "tag_id" : "category_id";
  const description = tags ? "''" : "t.description";
  const rows = await readAll(`SELECT t.id, t.name, t.slug, ${description} AS description,
      COUNT(DISTINCT posts.id) AS public_post_count
    FROM ${table} t
    JOIN ${joinTable} links ON links.${joinColumn} = t.id
    JOIN posts ON posts.id = links.post_id
    WHERE ${PUBLIC_POST}
    GROUP BY t.id, t.name, t.slug${tags ? "" : ", t.description"}
    ORDER BY t.name COLLATE NOCASE`);
  return rows.map(row => ({
    id: String(row.id), name: row.name, slug: row.slug,
    description: row.description ?? "", public_post_count: String(row.public_post_count),
  }));
}

async function postDetail(readOne, readAll, slug) {
  const row = await readOne(`SELECT ${SUMMARY_COLUMNS}, posts.body_html,
      COALESCE(media.original_name, '') AS cover_original_name,
      COALESCE(media.size_bytes, 0) AS cover_size_bytes,
      COALESCE(media.caption, '') AS cover_caption,
      posts.created_at
    ${SUMMARY_FROM}
    WHERE posts.slug = ? AND ${PUBLIC_POST}
    LIMIT 1`, [slug]);
  if (!row) return null;
  const categories = await readAll(`SELECT t.id, t.name, t.slug, t.description
    FROM categories t JOIN post_categories links ON links.category_id = t.id
    WHERE links.post_id = ? ORDER BY t.name COLLATE NOCASE`, [row.id]);
  const tags = await readAll(`SELECT t.id, t.name, t.slug, '' AS description
    FROM tags t JOIN post_tags links ON links.tag_id = t.id
    WHERE links.post_id = ? ORDER BY t.name COLLATE NOCASE`, [row.id]);
  const taxonomy = rows => rows.map(item => ({
    id: String(item.id), name: item.name, slug: item.slug, description: item.description ?? "",
  }));
  return { post: {
    ...summary(row), body_html: row.body_html ?? "", created_at: row.created_at ?? "",
    cover_original_name: row.cover_original_name ?? "",
    cover_size_bytes: String(row.cover_size_bytes ?? 0),
    cover_caption: row.cover_caption ?? "",
    categories: taxonomy(categories), tags: taxonomy(tags),
  } };
}

export function registerPublicReadHandlers(app, { readAll, readOne }) {
  app.get("/api/posts", async (request, response) => response.json(await listPosts(readAll, readOne, request)));
  app.get("/api/metadata", async (_request, response) => response.json(await metadata(readAll, readOne)));
  app.get("/api/archive/:year/:month", async (request, response) => {
    const year = String(request.params.year ?? "").trim();
    const rawMonth = String(request.params.month ?? "").trim();
    const month = rawMonth.length === 1 && /^[1-9]$/.test(rawMonth) ? `0${rawMonth}` : rawMonth;
    if (!/^\d{4}$/.test(year) || !/^0[1-9]$|^1[0-2]$/.test(month)) {
      return error(response, 400, "invalid_archive", "Archive year or month is invalid.");
    }
    const count = Number((await readOne(`SELECT COUNT(*) AS total FROM posts
      WHERE ${PUBLIC_POST} AND strftime('%Y', COALESCE(posts.published_at, posts.created_at)) = ?
      AND strftime('%m', COALESCE(posts.published_at, posts.created_at)) = ?`, [year, month])).total);
    if (count <= 0) return error(response, 404, "not_found", "Archive month not found.");
    const size = 10;
    const pages = Math.ceil(count / size);
    const page = Math.min(pageNumber(request), pages);
    const rows = await readAll(`SELECT posts.id, posts.title, posts.slug, posts.excerpt,
        COALESCE(posts.published_at, posts.created_at) AS published_at,
        COALESCE(users.username, '') AS author_username,
        COALESCE(users.display_name, '') AS author_display_name
      FROM posts LEFT JOIN users ON users.id = posts.author_id
      WHERE ${PUBLIC_POST} AND strftime('%Y', COALESCE(posts.published_at, posts.created_at)) = ?
        AND strftime('%m', COALESCE(posts.published_at, posts.created_at)) = ?
      ORDER BY COALESCE(posts.published_at, posts.created_at) DESC, posts.id ASC LIMIT ? OFFSET ?`,
    [year, month, size, (page - 1) * size]);
    return response.json({ items: rows.map(archivePost), page: String(page), page_size: "10",
      total_items: String(count), total_pages: String(pages), year, month });
  });

  app.get("/api/archive/:year", async (request, response) => {
    const year = String(request.params.year ?? "").trim();
    if (!/^\d{4}$/.test(year)) {
      return error(response, 400, "invalid_archive", "Archive year must be a four-digit year.");
    }
    const count = Number((await readOne(`SELECT COUNT(*) AS total FROM posts
      WHERE ${PUBLIC_POST} AND strftime('%Y', COALESCE(posts.published_at, posts.created_at)) = ?`, [year])).total);
    if (count <= 0) return error(response, 404, "not_found", "Archive year not found.");
    const size = 10;
    const pages = Math.ceil(count / size);
    const page = Math.min(pageNumber(request), pages);
    const rows = await readAll(`SELECT posts.id, posts.title, posts.slug, posts.excerpt,
        COALESCE(posts.published_at, posts.created_at) AS published_at,
        COALESCE(users.username, '') AS author_username,
        COALESCE(users.display_name, '') AS author_display_name
      FROM posts LEFT JOIN users ON users.id = posts.author_id
      WHERE ${PUBLIC_POST} AND strftime('%Y', COALESCE(posts.published_at, posts.created_at)) = ?
      ORDER BY COALESCE(posts.published_at, posts.created_at) DESC, posts.id ASC LIMIT ? OFFSET ?`,
    [year, size, (page - 1) * size]);
    return response.json({ items: rows.map(archivePost), page: String(page), page_size: "10",
      total_items: String(count), total_pages: String(pages), year, month: "" });
  });

  app.get("/api/feed", async (_request, response) => {
    const settings = await readAll("SELECT key, value FROM site_settings WHERE key IN ('site_title','site_tagline','site_description')");
    const values = Object.fromEntries(settings.map(row => [row.key, row.value]));
    const rows = await readAll(`SELECT ${SUMMARY_COLUMNS} ${SUMMARY_FROM}
      WHERE ${PUBLIC_POST}
      ORDER BY COALESCE(posts.published_at, posts.created_at) DESC, posts.id ASC LIMIT 20`);
    return response.json({ site_title: values.site_title ?? "",
      site_description: values.site_description ?? values.site_tagline ?? "",
      limit: "20", items: responseItems(rows) });
  });

  app.get("/api/archive", async (_request, response) => {
    const rows = await readAll(`SELECT strftime('%Y', COALESCE(published_at, created_at)) AS year,
        strftime('%m', COALESCE(published_at, created_at)) AS month, COUNT(*) AS post_count
      FROM posts WHERE ${PUBLIC_POST}
      GROUP BY strftime('%Y', COALESCE(published_at, created_at)),
        strftime('%m', COALESCE(published_at, created_at))
      ORDER BY year DESC, month DESC`);
    return response.json({ items: rows.map(row => ({
      year: row.year, month: row.month, post_count: String(row.post_count),
      label: `${row.year}-${row.month}`,
    })) });
  });

  app.get("/api/pages/:slug", async (request, response) => {
    const slug = String(request.params.slug ?? "").trim();
    if (!slug) return error(response, 400, "invalid_slug", "Page slug is required.");
    const row = await readOne(`SELECT pages.id, pages.title, pages.slug, pages.excerpt,
        pages.body_html, pages.show_in_nav, pages.nav_order, pages.nav_label,
        COALESCE(pages.cover_media_id, 0) AS cover_media_id,
        COALESCE(media.storage_path, '') AS cover_storage_path,
        COALESCE(media.alt_text, '') AS cover_alt_text,
        COALESCE(media.mime_type, '') AS cover_mime_type,
        COALESCE(media.caption, '') AS cover_caption,
        pages.seo_title, pages.seo_description, pages.created_at, pages.updated_at
      FROM pages LEFT JOIN media ON media.id = pages.cover_media_id
      WHERE pages.slug = ? AND pages.status = 'published' LIMIT 1`, [slug]);
    if (!row) return error(response, 404, "not_found", "Page not found.");
    return response.json({ page: {
      id: String(row.id), title: row.title, slug: row.slug, excerpt: row.excerpt,
      body_html: row.body_html ?? "", show_in_nav: String(row.show_in_nav ?? 0),
      nav_order: String(row.nav_order ?? 0), nav_label: row.nav_label ?? "",
      cover_media_id: String(row.cover_media_id ?? 0),
      cover_storage_path: row.cover_storage_path ?? "", cover_alt_text: row.cover_alt_text ?? "",
      cover_mime_type: row.cover_mime_type ?? "", seo_title: row.seo_title ?? "",
      cover_caption: row.cover_caption ?? "",
      seo_description: row.seo_description ?? "", created_at: row.created_at ?? "",
      updated_at: row.updated_at ?? "",
    } });
  });

  app.get("/api/posts/:slug", async (request, response) => {
    const slug = String(request.params.slug ?? "").trim();
    if (!slug) return error(response, 400, "invalid_slug", "Post slug is required.");
    const payload = await postDetail(readOne, readAll, slug);
    if (!payload) return error(response, 404, "not_found", "Post not found.");
    return response.json(payload);
  });

  app.get("/api/search", async (request, response) => {
    const query = String(request.query.q ?? "").trim();
    if (!query) return error(response, 400, "invalid_query", "Search query is required.");
    const pattern = `%${query}%`;
    const size = Math.min(pageSize(request), 50);
    const rows = await readAll(SEARCH_PAGE_SQL,
      [pageNumber(request), size, pattern, pattern, pattern, pattern]);
    const stats = rows[0];
    return response.json({ query, items: responseItems(rows.filter(row => row.id != null)),
      page: String(stats.page), page_size: String(size),
      total_items: String(stats.total), total_pages: String(stats.pages) });
  });

  app.get("/api/categories", async (_request, response) =>
    response.json({ items: await taxonomyItems(readAll, "categories") }));
  app.get("/api/tags", async (_request, response) =>
    response.json({ items: await taxonomyItems(readAll, "tags") }));
}
