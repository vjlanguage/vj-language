// @vitest-environment jsdom
import { cleanup, render, screen } from "@testing-library/react";
import { afterEach, expect, test, vi } from "vitest";

class PublicApiWorker extends EventTarget {
  postMessage() {}
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
});

test("renders paginated articles and preserves unrelated query parameters in page links", async () => {
  vi.stubGlobal("Worker", PublicApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const path = String(input);
    let payload: unknown = {};
    if (path === "/api/metadata") {
      payload = { site_title: "VJ Blog", site_tagline: "A publishing fixture", home_page_slug: "" };
    } else if (path === "/api/navigation") {
      payload = { items: [], links: [] };
    } else if (path === "/api/posts?page=2") {
      payload = {
        items: [{
          id: "post-12", slug: "paged-story", title: "Paged story", excerpt: "A story on the second page.",
          published_at: "2026-11-22", author_username: "author", author_display_name: "Author",
          cover_media_id: "0", cover_storage_path: "", cover_alt_text: "", cover_mime_type: "", updated_at: "2026-11-22",
          views: "128", likes: "9",
        }],
        page: "2", page_size: "10", total_items: "25", total_pages: "3",
      };
    }
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({
    matches: false,
    addEventListener: vi.fn(),
    removeEventListener: vi.fn(),
  })));

  window.history.replaceState({}, "", "/posts?page=2&sort=recent");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);

  expect(await screen.findByRole("heading", { name: "Articles" })).toBeTruthy();
  expect(await screen.findByRole("link", { name: "Paged story" })).toBeTruthy();
  expect(screen.getByText("A story on the second page.")).toBeTruthy();
  expect(screen.getByText("128 views")).toBeTruthy();
  expect(screen.getByText("9 likes")).toBeTruthy();
  const nextPage = screen.getByRole("link", { name: "Next" });
  const nextUrl = new URL(nextPage.getAttribute("href")!, "http://vjblog.test");
  expect(nextUrl.pathname).toBe("/posts");
  expect(nextUrl.searchParams.get("page")).toBe("3");
  expect(nextUrl.searchParams.get("sort")).toBe("recent");
});

test("uses the article index as the homepage when no static home page is configured", async () => {
  vi.stubGlobal("Worker", PublicApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const path = String(input);
    let payload: unknown = {};
    if (path === "/api/metadata") {
      payload = { site_title: "Journal home", site_tagline: "Stories and notes", home_page_slug: "" };
    } else if (path === "/api/navigation") {
      payload = { items: [], links: [] };
    } else if (path === "/api/posts?page=1") {
      payload = { items: [], page: "1", page_size: "10", total_items: "0", total_pages: "1" };
    }
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));

  window.history.replaceState({}, "", "/");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);

  expect(await screen.findByRole("heading", { name: "Journal home" })).toBeTruthy();
  expect(screen.getByText("Stories and notes")).toBeTruthy();
  expect(screen.getByRole("link", { name: "Read the latest" }).getAttribute("href")).toBe("#latest-articles");
  expect(screen.getAllByRole("link", { name: "Archive" }).some((link) => link.getAttribute("href") === "/archive")).toBe(true);
  expect(await screen.findByText("No articles published yet.")).toBeTruthy();
});
