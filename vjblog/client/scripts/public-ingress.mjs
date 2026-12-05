import imageStyles from "../../config/oss-image-styles.json" with { type: "json" };

export const discoveryPaths = /^\/(?:rss\.xml|feed\.xml|sitemap\.xml|robots\.txt)(?:\?|$)/;
export const articleRoute = /^\/(posts|pages)\/([^/]+)\/?$/;
const taxonomyRoute = /^\/(categories|tags)\/([^/]+)\/?$/;
const archivePeriodRoute = /^\/archive\/[^/]+(?:\/[^/]+)?\/?$/;
const directoryTitles = new Map([["/archive", "Archive"], ["/categories", "Categories"], ["/tags", "Tags"]]);

export function hasPublicMetadata(pathname) {
  return pathname === "/" || pathname === "/posts" || pathname === "/posts/" ||
    articleRoute.test(pathname) || taxonomyRoute.test(pathname) || archivePeriodRoute.test(pathname) ||
    directoryTitles.has(pathname.replace(/\/$/, ""));
}

export async function legacyRedirectTarget(pathname, apiOrigin, missingArticle = false) {
  if (!/^\/[A-Za-z0-9%._~/-]+$/.test(pathname) || pathname.startsWith("//")) return null;
  const path = pathname.replace(/\/+$/, "");
  if (!path || (!missingArticle && /^\/(?:api|admin|media|assets|posts|pages|archive|search|categories|tags)(?:\/|$)/.test(path))) return null;
  const url = new URL("/api/legacy-redirect", apiOrigin);
  try {
    url.searchParams.set("path", missingArticle ? decodeURIComponent(path) : path);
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

export async function getArticle(pathname, apiOrigin, bodyPages = []) {
  const match = articleRoute.exec(pathname);
  if (!match) return null;
  const [, collection, slug] = match;
  const kind = collection === "posts" ? "post" : "page";
  try {
    const endpoint = new URL(`/api/${collection}/${slug}`, apiOrigin);
    for (const page of bodyPages) endpoint.searchParams.append("body_page", page);
    const upstream = await fetch(endpoint, {
      signal: AbortSignal.timeout(1500),
    });
    if (upstream.status === 404) {
      if (bodyPages.length && (await upstream.json().catch(() => null))?.error === "body_page_not_found") {
        return { status: 404, missingBodyPage: true };
      }
      const redirect = await legacyRedirectTarget(pathname, apiOrigin, true);
      return redirect ? { status: 301, redirect } : { status: 404 };
    }
    if (!upstream.ok) return { status: 502 };
    const article = (await upstream.json())[kind];
    if (typeof article?.title !== "string" || typeof article.slug !== "string") return { status: 502 };
    const bodyPage = Number(article.body_page ?? 1);
    const bodyPageSuffix = Number.isSafeInteger(bodyPage) && bodyPage > 1 ? `?body_page=${bodyPage}` : "";
    return { status: 200, article, pathname: `/${collection}/${encodePathSegment(article.slug)}${bodyPageSuffix}`, bodyPageSuffix };
  } catch {
    return { status: 502 };
  }
}

function requestedPage(url) {
  const values = url.searchParams.getAll("page");
  return values.length === 1 && /^\d{1,9}$/.test(values[0]) ? Math.max(1, Number(values[0])) : 1;
}

async function getTaxonomyMetadata(url, apiOrigin, [, collection, slug]) {
  try {
    const upstream = await fetch(new URL(`/api/${collection}/${slug}?page=${requestedPage(url)}`, apiOrigin), {
      signal: AbortSignal.timeout(1500),
    });
    if (upstream.status === 404) return { status: 404 };
    if (!upstream.ok) return { status: 502 };
    const { term, page: actualPage } = await upstream.json();
    const page = Number(actualPage);
    if (typeof term?.name !== "string" || typeof term.slug !== "string" || !Number.isSafeInteger(page) || page < 1) {
      return { status: 502 };
    }
    const pathname = `/${collection}/${encodePathSegment(term.slug)}`;
    return { status: 200, article: { title: term.name, excerpt: term.description },
      pathname: page > 1 ? `${pathname}?page=${page}` : pathname, type: "website" };
  } catch {
    return { status: 502 };
  }
}

async function getArchiveMetadata(url, apiOrigin) {
  try {
    const path = url.pathname.replace(/\/$/, "");
    const upstream = await fetch(new URL(`/api${path}?page=${requestedPage(url)}`, apiOrigin), {
      signal: AbortSignal.timeout(1500),
    });
    if (upstream.status === 400 || upstream.status === 404) return { status: upstream.status };
    if (!upstream.ok) return { status: 502 };
    const { year, month, page: actualPage } = await upstream.json();
    const page = Number(actualPage);
    if (!/^\d{4}$/.test(year) || (month && !/^\d{2}$/.test(month)) || !Number.isSafeInteger(page) || page < 1) {
      return { status: 502 };
    }
    const period = month ? `${year}-${month}` : year;
    const pathname = month ? `/archive/${year}/${month}` : `/archive/${year}`;
    return { status: 200, article: { title: `${period} archive` },
      pathname: page > 1 ? `${pathname}?page=${page}` : pathname, type: "website" };
  } catch {
    return { status: 502 };
  }
}

export async function getPublicMetadata(url, apiOrigin) {
  const directoryPath = url.pathname.replace(/\/$/, "");
  const directoryTitle = directoryTitles.get(directoryPath);
  if (directoryTitle) {
    try {
      const upstream = await fetch(new URL(`/api${directoryPath}?page=${requestedPage(url)}`, apiOrigin), {
        signal: AbortSignal.timeout(1500),
      });
      if (!upstream.ok) return { status: 502 };
      const page = Number((await upstream.json()).page);
      if (!Number.isSafeInteger(page) || page < 1) return { status: 502 };
      return { status: 200, article: { title: directoryTitle },
        pathname: page > 1 ? `${directoryPath}?page=${page}` : directoryPath, type: "website" };
    } catch {
      return { status: 502 };
    }
  }
  const taxonomy = taxonomyRoute.exec(url.pathname);
  if (taxonomy) return getTaxonomyMetadata(url, apiOrigin, taxonomy);
  if (archivePeriodRoute.test(url.pathname)) return getArchiveMetadata(url, apiOrigin);
  const bodyPages = url.searchParams.getAll("body_page");
  if (url.pathname !== "/" && url.pathname !== "/posts" && url.pathname !== "/posts/") return getArticle(url.pathname, apiOrigin, bodyPages);
  try {
    const upstream = await fetch(new URL("/api/metadata", apiOrigin), {
      signal: AbortSignal.timeout(1500),
    });
    if (!upstream.ok) return { status: 502 };
    const site = await upstream.json();
    const hasStaticHome = typeof site.home_page_slug === "string" && !!site.home_page_slug;
    if (url.pathname === "/" && hasStaticHome) {
      const page = await getArticle(`/pages/${encodePathSegment(site.home_page_slug)}`, apiOrigin, bodyPages);
      if (page.status === 200) return { ...page, pathname: `/${page.bodyPageSuffix}`, type: "website" };
      if (page.status !== 404 || page.missingBodyPage) return page;
    }
    let page = requestedPage(url);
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
    const canonical = escapeHtml(`${origin}${pathname}`);
    tags.push(`<link rel="canonical" href="${canonical}" />`, `<meta property="og:url" content="${canonical}" />`);
    if (/^\/media\/(?:uploads|oss)\/[^/].*$/.test(article.cover_storage_path ?? "") &&
        article.cover_mime_type?.startsWith("image/")) {
      const image = new URL(article.cover_storage_path, origin);
      if (/^\/media\/oss\/(?:[\w-]+\/)?[\w.-]+\.(?:jpe?g|png|webp)$/i.test(image.pathname)) {
        image.searchParams.set("style", imageStyles.cover);
      }
      const cover = escapeHtml(image.href);
      tags.push(
        `<meta property="og:image" content="${cover}" />`,
        `<meta name="twitter:card" content="summary_large_image" />`,
      );
      if (article.cover_alt_text) {
        tags.push(`<meta property="og:image:alt" content="${escapeHtml(article.cover_alt_text)}" />`);
      }
    }
  }
  return html
    .replace(/<title>[^<]*<\/title>/, () => `<title>${title}</title>`)
    .replace(/<meta name="description" content="[^"]*"\s*\/?\s*>/, () => `<meta name="description" content="${description}" />`)
    .replace("</head>", () => `${tags.join("\n    ")}\n  </head>`);
}
