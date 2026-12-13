// @vitest-environment jsdom
import { cleanup, fireEvent, render, screen, waitFor } from "@testing-library/react";
import { afterEach, expect, test, vi } from "vitest";

class PublicApiWorker extends EventTarget {
  postMessage() {}
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  delete (window as Window & { localStorage?: Storage }).localStorage;
});

test("records a view, toggles likes, and shares the article", async () => {
  let views = 4;
  let likes = 2;
  let liked = false;
  const fetchMock = vi.fn(async (input: RequestInfo | URL, init?: RequestInit) => {
    const url = new URL(String(input), window.location.origin);
    let payload: unknown = {};
    if (url.pathname === "/api/metadata") {
      payload = { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" };
    } else if (url.pathname === "/api/navigation") {
      payload = { items: [], links: [] };
    } else if (url.pathname === "/api/engagement/session") {
      payload = { visitor_token: "a-visitor-token-long-enough-for-this-test" };
    } else if (url.pathname === "/api/posts/social-fixture") {
      payload = { post: {
        id: "8", slug: "social-fixture", title: "Social fixture", excerpt: "A reader-facing article.",
        published_at: "2026-11-22", author_display_name: "Author", cover_media_id: "0",
        cover_storage_path: "", cover_alt_text: "", cover_mime_type: "", body_html: "<p>Article body.</p>",
        categories: [], tags: [], body_page: "1", body_total_pages: "1", views: String(views), likes: String(likes),
      } };
    } else if (url.pathname === "/api/posts/social-fixture/comments") {
      payload = { items: [], page: "1", page_size: "20", total_items: "0", total_pages: "1", accepting_comments: "1" };
    } else if (url.pathname === "/api/posts/social-fixture/engagement") {
      if (init?.method === "POST") {
        const action = (JSON.parse(String(init.body)) as { action: string }).action;
        if (action === "view") views += 1;
        if (action === "like" && !liked) { likes += 1; liked = true; }
        if (action === "unlike" && liked) { likes -= 1; liked = false; }
      }
      payload = { views: String(views), likes: String(likes), liked_by_visitor: liked };
    }
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  });
  const share = vi.fn(async () => undefined);
  const storage = new Map<string, string>();
  Object.defineProperty(window, "localStorage", {
    configurable: true,
    value: {
      getItem: (key: string) => storage.get(key) ?? null,
      setItem: (key: string, value: string) => storage.set(key, value),
      removeItem: (key: string) => storage.delete(key),
      clear: () => storage.clear(),
    },
  });
  vi.stubGlobal("Worker", PublicApiWorker);
  vi.stubGlobal("fetch", fetchMock);
  vi.stubGlobal("navigator", { share, clipboard: { writeText: vi.fn(async () => undefined) } });
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));

  window.history.replaceState({}, "", "/posts/social-fixture");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);

  await screen.findByText("Article body.");
  await waitFor(() => expect(screen.getByText("5 views")).toBeTruthy());
  const likeButton = screen.getByRole("button", { name: "2 likes" });
  fireEvent.click(likeButton);
  await screen.findByRole("button", { name: "3 likes" });
  expect(screen.getByRole("button", { name: "3 likes" }).getAttribute("aria-pressed")).toBe("true");

  fireEvent.click(screen.getByRole("button", { name: "Share" }));
  await waitFor(() => expect(share).toHaveBeenCalledWith({ title: "Social fixture", url: window.location.href }));
});
