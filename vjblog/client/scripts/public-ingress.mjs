export const discoveryPaths = /^\/(?:rss\.xml|feed\.xml|sitemap\.xml|robots\.txt)(?:\?|$)/;
export const articleRoute = /^\/(posts|pages)\/([^/]+)\/?$/;

export function hasPublicMetadata(pathname) {
  return pathname === "/" || pathname === "/posts" || pathname === "/posts/" || articleRoute.test(pathname);
}

export async function legacyRedirectTarget(pathname, apiOrigin) {
  if (!/^\/[A-Za-z0-9%._~/-]+$/.test(pathname) || pathname.startsWith("//")) return null;
  const path = pathname.replace(/\/+$/, "");
  if (!path || /^\/(?:api|admin|media|assets|posts|pages|archive|search|categories|tags)(?:\/|$)/.test(path)) return null;
  const url = new URL("/api/legacy-redirect", apiOrigin);
  url.searchParams.set("path", path);
  try {
    const response = await fetch(url, { signal: AbortSignal.timeout(1500) });
    if (!response.ok) return null;
    const { kind, slug } = await response.json();
    if ((kind !== "post" && kind !== "page") || typeof slug !== "string" || !slug || slug === "." || slug === "..") return null;
    return `/${kind}s/${encodePathSegment(slug)}`;
  } catch {
    return null;
  }
}

export function publicOrigin(environment) {
  const configured = environment.VJBLOG_PUBLIC_ORIGIN?.trim();
  if (!configured) {
    const mode = environment.VJ_ENV?.trim().toLowerCase();
    return mode === "production" || mode === "prod" ? undefined : "http://127.0.0.1:5173";
  }
  const authority = /^(https?):\/\/([a-z0-9.-]+)(?::([0-9]+))?\/?$/i.exec(configured);
  if (!authority) return undefined;
  const [, scheme, host, portText] = authority;
  if (host.split(".").some((label) => !label || label.startsWith("-") || label.endsWith("-"))) return undefined;
  const protocol = scheme.toLowerCase();
  const origin = `${protocol}://${host.toLowerCase()}`;
  if (portText === undefined) return origin;
  const port = Number(portText);
  if (port < 1 || port > 65535) return undefined;
  return port === (protocol === "https" ? 443 : 80) ? origin : `${origin}:${port}`;
}

function encodePathSegment(value) {
  return encodeURIComponent(value).replace(/[!'()*]/g, (character) =>
    `%${character.charCodeAt(0).toString(16).toUpperCase()}`);
}

function escapeHtml(value) {
  return value.replaceAll("&", "&amp;").replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;").replaceAll('"', "&quot;");
}

export async function getArticle(pathname, apiOrigin) {
  const match = articleRoute.exec(pathname);
  if (!match) return null;
  const [, collection, slug] = match;
  const kind = collection === "posts" ? "post" : "page";
  try {
    const upstream = await fetch(new URL(`/api/${collection}/${slug}`, apiOrigin), {
      signal: AbortSignal.timeout(1500),
    });
    if (upstream.status === 404) return { status: 404 };
    if (!upstream.ok) return { status: 502 };
    const article = (await upstream.json())[kind];
    if (typeof article?.title !== "string" || typeof article.slug !== "string") return { status: 502 };
    return { status: 200, article, pathname: `/${collection}/${encodePathSegment(article.slug)}` };
  } catch {
    return { status: 502 };
  }
}

export async function getPublicMetadata(url, apiOrigin) {
  if (url.pathname !== "/" && url.pathname !== "/posts" && url.pathname !== "/posts/") return getArticle(url.pathname, apiOrigin);
  try {
    const upstream = await fetch(new URL("/api/metadata", apiOrigin), {
      signal: AbortSignal.timeout(1500),
    });
    if (!upstream.ok) return { status: 502 };
    const site = await upstream.json();
    const hasStaticHome = typeof site.home_page_slug === "string" && !!site.home_page_slug;
    if (url.pathname === "/" && hasStaticHome) {
      const page = await getArticle(`/pages/${encodePathSegment(site.home_page_slug)}`, apiOrigin);
      if (page.status === 200) return { ...page, pathname: "/", type: "website" };
      if (page.status !== 404) return page;
    }
    const values = url.searchParams.getAll("page");
    let page = values.length === 1 && /^\d{1,9}$/.test(values[0]) ? Number(values[0]) : 1;
    if (page > 1) {
      const list = await fetch(new URL(`/api/posts?page=${page}`, apiOrigin), { signal: AbortSignal.timeout(1500) });
      if (!list.ok) return { status: 502 };
      page = Number((await list.json()).page);
      if (!Number.isSafeInteger(page) || page < 1) return { status: 502 };
    }
    const title = typeof site.site_title === "string" && site.site_title.trim() ? site.site_title : "VJ Blog";
    const description = [site.site_description, site.site_tagline].find((value) => typeof value === "string" && value.trim()) ?? "";
    const indexPath = hasStaticHome && url.pathname !== "/" ? "/posts" : "/";
    return { status: 200, article: { title, excerpt: description }, pathname: page > 1 ? `${indexPath}?page=${page}` : indexPath, type: "website" };
  } catch {
    return { status: 502 };
  }
}

export function withArticleMetadata(html, result, origin) {
  if (result.status !== 200) return html;
  const { article, pathname, type = "article" } = result;
  const title = escapeHtml(article.seo_title || article.title);
  const description = escapeHtml(article.seo_description || article.excerpt || "");
  const tags = [
    `<meta property="og:type" content="${type}" />`,
    `<meta property="og:title" content="${title}" />`,
    `<meta property="og:description" content="${description}" />`,
  ];
  if (origin) {
    const canonical = escapeHtml(origin + pathname);
    tags.push(`<link rel="canonical" href="${canonical}" />`, `<meta property="og:url" content="${canonical}" />`);
    if (/^\/media\/(?:uploads|oss)\/[^/].*$/.test(article.cover_storage_path ?? "") &&
        article.cover_mime_type?.startsWith("image/")) {
      const cover = escapeHtml(new URL(article.cover_storage_path, origin).href);
      tags.push(`<meta property="og:image" content="${cover}" />`);
    }
  }
  return html
    .replace(/<title>[^<]*<\/title>/, () => `<title>${title}</title>`)
    .replace(/<meta name="description" content="[^"]*"\s*\/?\s*>/, () => `<meta name="description" content="${description}" />`)
    .replace("</head>", () => `${tags.join("\n    ")}\n  </head>`);
}
