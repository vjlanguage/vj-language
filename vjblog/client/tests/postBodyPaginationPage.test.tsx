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

test("loads the requested article body page and preserves other query parameters in pagination", async () => {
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
        cover_storage_path: "", cover_alt_text: "", cover_mime_type: "", body_html: "<p>Body page two.</p>",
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
