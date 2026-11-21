import { randomUUID } from "node:crypto";

const [target, articlePath, ...extra] = process.argv.slice(2);
const url = URL.parse(target ?? "");
const canonicalOrigin = URL.parse(process.env.VJBLOG_PUBLIC_ORIGIN || target || "");
const paginated = extra.length === 1 && extra[0] === "--paginated";
const validOrigin = (value) => value && ["https:", "http:"].includes(value.protocol) && value.href === value.origin + "/";
if (!validOrigin(url) || !validOrigin(canonicalOrigin) ||
    (extra.length && !paginated) || (articlePath !== undefined && !/^\/(posts|pages)\/[\w%+.-]+$/.test(articlePath))) {
  console.error("Usage: node scripts/check-public-ingress.mjs <site-origin> [/<posts|pages>/<published-slug> [--paginated]]");
  process.exit(2);
}

const checks = [
  { path: "/health", status: 200, type: "application/json" },
  { path: "/api/navigation", status: 200, type: "application/json" },
  { path: "/rss.xml", status: 200, type: "application/rss+xml" },
  { path: "/sitemap.xml", status: 200, type: "application/xml" },
  { path: `/posts/ingress-check-${randomUUID()}`, status: 404, type: "text/html" },
];
if (articlePath) checks.push({ path: articlePath, status: 200, type: "text/html", metadata: true });
if (paginated) {
  checks.push(
    { path: `${articlePath}?body_page=2`, status: 200, type: "text/html", metadata: true },
    { path: `${articlePath}?body_page=0`, status: 404, type: "text/html" },
  );
}

for (const { path, status, type, metadata } of checks) {
  try {
    const response = await fetch(new URL(path, url), { redirect: "manual", signal: AbortSignal.timeout(10000) });
    const actualType = response.headers.get("content-type")?.split(";")[0].trim();
    if (response.status === status && actualType === type) {
      if (metadata) {
        const html = await response.text();
        const canonical = new URL(path, canonicalOrigin).href;
        if (!html.includes(`<link rel="canonical" href="${canonical}" />`) ||
            !/<meta property="og:title" content="[^"]+"\s*\/>/.test(html)) {
          throw new Error("Published article HTML is missing canonical or Open Graph title metadata.");
        }
      } else {
        await response.body?.cancel();
      }
      console.log(`PASS ${path} ${status} ${type}`);
    } else {
      await response.body?.cancel();
      console.error(`FAIL ${path}: expected ${status} ${type}, received ${response.status} ${actualType ?? "(no content type)"}`);
      process.exitCode = 1;
    }
  } catch (error) {
    console.error(`FAIL ${path}: ${error.message}`);
    process.exitCode = 1;
  }
}
