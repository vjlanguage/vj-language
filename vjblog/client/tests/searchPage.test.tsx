// @vitest-environment jsdom
import { cleanup, render, screen, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

const searches: string[] = [];

class PublicApiWorker extends EventTarget {
  postMessage() {}
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  searches.length = 0;
});

test("filters search results by content type and links to the matching public route", async () => {
  vi.stubGlobal("Worker", PublicApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const path = String(input);
    let payload: unknown = {};
    if (path === "/api/metadata") {
      payload = { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" };
    } else if (path === "/api/navigation") {
      payload = { items: [], links: [] };
    } else if (path.startsWith("/api/search?")) {
      searches.push(path);
      const kind = new URL(path, "http://vjblog.test").searchParams.get("kind");
      const isPage = kind === "page";
      payload = {
        query: "accessibility", page: "1", page_size: "10", total_items: "1", total_pages: "1",
        items: [{
          id: isPage ? "page-9" : "post-9", kind: isPage ? "page" : "post",
          slug: isPage ? "accessibility-guide" : "accessibility-article",
          title: isPage ? "Accessibility guide" : "Accessibility article",
          excerpt: "Accessible reading controls.", published_at: "2026-11-22",
          author_username: "author", author_display_name: "Author", cover_media_id: "0",
          cover_storage_path: "", cover_alt_text: "", cover_mime_type: "", updated_at: "2026-11-22",
        }],
      };
    }
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({
    matches: false,
    addEventListener: vi.fn(),
    removeEventListener: vi.fn(),
  })));

  window.history.replaceState({}, "", "/search?q=%20accessibility%20&page=2&kind=page");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  const pageResult = await screen.findByRole("link", { name: "Accessibility guide" });
  expect(pageResult.getAttribute("href")).toBe("/pages/accessibility-guide");
  expect(searches[0]).toBe("/api/search?q=accessibility&page=2&kind=page");

  const contentType = screen.getByLabelText("Content type");
  const form = contentType.closest("form");
  if (!form) throw new Error("The content type selector must belong to the search form.");
  await user.selectOptions(contentType, "post");
  await user.click(within(form).getByRole("button", { name: "Search", exact: true }));

  expect(await screen.findByRole("link", { name: "Accessibility article" })).toBeTruthy();
  expect(searches).toContain("/api/search?q=accessibility&page=1&kind=post");
});

test("shows a search failure, retries, and then renders the empty-result state", async () => {
  vi.stubGlobal("Worker", PublicApiWorker);
  const fetchMock = vi.fn(async (input: RequestInfo | URL) => {
    const path = String(input);
    if (path === "/api/metadata") return Response.json({ site_title: "VJ Blog", site_tagline: "", home_page_slug: "" });
    if (path === "/api/navigation") return Response.json({ items: [], links: [] });
    if (path.startsWith("/api/search?")) {
      searches.push(path);
      if (searches.length === 1) return Response.json({ error: "temporary", message: "Search backend unavailable." }, { status: 503 });
      return Response.json({ query: "missing", page: "1", page_size: "10", total_items: "0", total_pages: "0", items: [] });
    }
    return Response.json({});
  });
  vi.stubGlobal("fetch", fetchMock);
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/search?q=missing");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  expect(await screen.findByText("Unable to search the site.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Try again" }));

  expect(await screen.findByText("No matching content.")).toBeTruthy();
  expect(searches).toHaveLength(2);
});
