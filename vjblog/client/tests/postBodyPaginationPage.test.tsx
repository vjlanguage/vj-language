// @vitest-environment jsdom
import { cleanup, render, screen, within } from "@testing-library/react";
import { afterEach, expect, test, vi } from "vitest";

class PublicApiWorker extends EventTarget {
  postMessage() {}
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
});

async function renderBody(body_html: string) {
  const requests: string[] = [];
  vi.stubGlobal("Worker", PublicApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const path = String(input);
    requests.push(path);
    let payload: unknown = {};
    if (path === "/api/metadata") {
      payload = { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" };
    } else if (path === "/api/navigation") {
      payload = { items: [], links: [] };
    } else if (path === "/api/posts/multipart-story?body_page=2") {
      payload = { post: {
        id: "17", slug: "multipart-story", title: "Multipart story", excerpt: "A paginated article.",
        published_at: "2026-11-22", author_display_name: "Author", cover_media_id: "0",
        cover_storage_path: "", cover_alt_text: "", cover_mime_type: "", body_html,
        categories: [{ id: "4", name: "Field notes", slug: "field-notes" }],
        tags: [{ id: "9", name: "C++ & VJ", slug: "cpp-vj" }], body_page: "2", body_total_pages: "3",
      } };
    } else if (path === "/api/posts/multipart-story/comments?page=1") {
      payload = { items: [], page: "1", page_size: "20", total_items: "0", total_pages: "1", accepting_comments: "1" };
    }
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({
    matches: false,
    addEventListener: vi.fn(),
    removeEventListener: vi.fn(),
  })));

  window.history.replaceState({}, "", "/posts/multipart-story?body_page=2&ref=mail");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);
  return requests;
}

test("loads the requested article body page and preserves other query parameters in pagination", async () => {
  const requests = await renderBody("<p>Body page two.</p>");

  expect(await screen.findByText("Body page two.")).toBeTruthy();
  expect(requests).toContain("/api/posts/multipart-story?body_page=2");
  const taxonomy = screen.getByRole("navigation", { name: "Article categories and tags" });
  expect(within(taxonomy).getByRole("link", { name: "Field notes" }).getAttribute("href")).toBe("/categories/field-notes");
  expect(within(taxonomy).getByRole("link", { name: "#C++ & VJ" }).getAttribute("href")).toBe("/tags/cpp-vj");
  const nextPage = screen.getByRole("link", { name: "Next" });
  const nextUrl = new URL(nextPage.getAttribute("href")!, "http://vjblog.test");
  expect(nextUrl.pathname).toBe("/posts/multipart-story");
  expect(nextUrl.searchParams.get("body_page")).toBe("3");
  expect(nextUrl.searchParams.get("ref")).toBe("mail");
});

test("outlines stored headings without stealing existing anchors or the reader's discussion links", async () => {
  await renderBody(`
    <h2 id="section">开头</h2><h3 id="section"><em>详情</em></h3>
    <h2 id="section-2">Existing permalink</h2><h4 id="section-3">Note</h4>
    <h2 id="section">摘要</h2><h2 id="comments">Comments</h2>
    <h3 id="comment-42">Reader</h3><h2 id="content-body">Content</h2>
    <h2 id="section">摘要</h2><h2 id="测试 &amp; 文档">Reference</h2>
    <iframe><h2 id="unsafe">Hidden</h2></iframe>
  `);
  const outline = await screen.findByRole("navigation", { name: "Article outline" });
  const links = within(outline).getAllByRole("link");
  const headings = [...document.querySelectorAll("#content-body h2, #content-body h3")];
  expect(links).toHaveLength(9);
  expect(headings.map(node => node.id)).toEqual([
    "section", "section-4", "section-2", "section-5", "article-comments",
    "article-comment-42", "article-content-body", "section-6", "测试 & 文档",
  ]);
  for (const [index, link] of links.entries()) {
    const href = new URL((link as HTMLAnchorElement).href);
    expect(href.search).toBe("?body_page=2&ref=mail");
    expect(document.getElementById(decodeURIComponent(href.hash.slice(1)))).toBe(headings[index]);
    expect(link.textContent).toBe(headings[index].textContent);
  }
  expect(document.getElementById("comments")?.tagName).toBe("SECTION");
  expect(document.querySelector("iframe")).toBeNull();
});
