import { baselineSettings } from "./nodeVjblogAdminReadHandlers.mjs";

function error(response, status, code, message) {
  return response.status(status).json({ error: code, message });
}

function bodyString(body, key) {
  return typeof body[key] === "string" ? body[key] : "";
}

function parseInteger(value) {
  const input = String(value ?? "").trim();
  if (!/^[0-9]+$/.test(input)) return -1;
  try {
    const parsed = BigInt(input);
    return parsed <= 9_223_372_036_854_775_807n ? Number(parsed) : -1;
  } catch {
    return -1;
  }
}

export function registerSettingsMutationHandler(app, { readAll, readOne, write, requireAuthenticatedUser }) {
  app.patch("/api/v1/admin/settings", async (request, response) => {
    const user = await requireAuthenticatedUser(request, response);
    if (!user) return;
    if (user.role !== "admin") return error(response, 403, "forbidden", "Only admin users can manage site settings.");

    const body = request.body;
    if (!body || typeof body !== "object" || Array.isArray(body)) {
      return error(response, 400, "invalid_request", "A JSON object is required.");
    }
    const values = {
      site_title: bodyString(body, "site_title").trim(),
      site_tagline: bodyString(body, "site_tagline"),
      site_description: bodyString(body, "site_description"),
      site_footer_text: bodyString(body, "site_footer_text"),
      site_about_url: bodyString(body, "site_about_url"),
      site_github_url: bodyString(body, "site_github_url"),
      site_x_url: bodyString(body, "site_x_url"),
      site_logo_media_id: bodyString(body, "site_logo_media_id").trim(),
      site_favicon_media_id: bodyString(body, "site_favicon_media_id").trim(),
      public_theme: bodyString(body, "public_theme").trim(),
    };
    if (!values.site_title) return error(response, 400, "validation_error", "Site title is required.");
    if (values.public_theme !== "default" && values.public_theme !== "classic") {
      return error(response, 400, "validation_error", "Public theme must be default or classic.");
    }
    for (const [key, min, max] of [["home_page_id", 0, Number.MAX_SAFE_INTEGER], ["public_article_page_size", 1, 50]]) {
      if (!Object.hasOwn(body, key)) continue;
      const value = parseInteger(bodyString(body, key));
      if (value < min || value > max) {
        return key === "home_page_id"
          ? error(response, 400, "validation_error", "Choose a published homepage or the article index.")
          : error(response, 400, "validation_error", "Articles per page must be between 1 and 50.");
      }
      if (key === "home_page_id" && value > 0 && !await readOne("SELECT id FROM pages WHERE id = ? AND status = 'published'", [value])) {
        return error(response, 400, "validation_error", "Homepage must be a published page.");
      }
      values[key] = String(value);
    }
    const avatarMediaId = bodyString(body, "author_avatar_media_id").trim();
    for (const mediaId of [values.site_logo_media_id, values.site_favicon_media_id, avatarMediaId]) {
      if (!mediaId || mediaId === "0") continue;
      const parsedId = parseInteger(mediaId);
      try {
        if (parsedId < 0 || !await readOne("SELECT id FROM media WHERE id = ? LIMIT 1", [parsedId])) {
          return error(response, 400, "validation_error", "Selected brand assets and author avatar must reference existing media records.");
        }
      } catch {
        return error(response, 400, "validation_error", "Selected brand assets and author avatar must reference existing media records.");
      }
    }

    const settings = Object.entries({ ...values, public_theme: values.public_theme === "classic" ? "classic" : "default" });
    try {
      for (const [key, value] of settings) {
        await write(`INSERT INTO site_settings (key, value, updated_at) VALUES (?, ?, CURRENT_TIMESTAMP)
          ON CONFLICT(key) DO UPDATE SET value = excluded.value, updated_at = CURRENT_TIMESTAMP`, [key, value]);
      }
    } catch {
      return error(response, 500, "internal_error", "Could not persist the site settings contract.");
    }

    try {
      const profileValue = (key) => Object.hasOwn(body, key) ? bodyString(body, key) : null;
      await write(`UPDATE users SET display_name = COALESCE(?, display_name), bio = COALESCE(?, bio),
        website_url = COALESCE(?, website_url), github_url = COALESCE(?, github_url),
        x_url = COALESCE(?, x_url), avatar_media_id = COALESCE(?, avatar_media_id) WHERE id = ?`, [
        profileValue("author_display_name"), profileValue("author_bio"), profileValue("author_website_url"),
        profileValue("author_github_url"), profileValue("author_x_url"),
        Object.hasOwn(body, "author_avatar_media_id") ? Math.max(0, parseInteger(avatarMediaId)) : null, user.id,
      ]);
    } catch {
      return error(response, 500, "internal_error", "Could not persist the author profile contract.");
    }

    return response.json({ settings: await baselineSettings(readAll, readOne, user.id) });
  });
}
