// @vitest-environment jsdom
import { cleanup, render, screen, vi } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

class PublicApiWorker extends EventTarget {
  postMessage() {}
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
});

test("renders public categories with descriptions, counts, and encoded term links", async () => {
  vi.stubGlobal("Worker", PublicApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const path = String(input);
    let payload: unknown = {};
    if (path === "/api/metadata") {
      payload = { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" };
    } else if (path === "/api/navigation") {
      payload = { items: [], links: [] };
    } else if (path === "/api/categories?page=1") {
      payload = {
        items: [{ id: "category-1", name: "Café", slug: "café", description: "Essays and notes", public_post_count: "3" }],
        page: "1", page_size: "20", total_items: "1", total_pages: "1",
      };
    }
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({
    matches: false,
    addEventListener: vi.fn(),
    removeEventListener: vi.fn(),
  })));

  window.history.replaceState({}, "", "/categories");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);

  expect(await screen.findByRole("heading", { name: "Categories" })).toBeTruthy();
  const term = await screen.findByRole("link", { name: "Café" });
  expect(term.getAttribute("href")).toBe("/categories/caf%C3%A9");
  expect(screen.getByText("Essays and notes")).toBeTruthy();
  expect(screen.getByText("Public posts: 3")).toBeTruthy();
});

test("shows a taxonomy load error and retries the directory request", async () => {
  let directoryRequests = 0;
  vi.stubGlobal("Worker", PublicApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const path = String(input);
    if (path === "/api/metadata") return Response.json({ site_title: "VJ Blog", site_tagline: "", home_page_slug: "" });
    if (path === "/api/navigation") return Response.json({ items: [], links: [] });
    if (path === "/api/categories?page=1" && directoryRequests++ === 0) {
      return Response.json({ error: "unavailable" }, { status: 503 });
    }
    if (path === "/api/categories?page=1") {
      return Response.json({ items: [], page: "1", page_size: "20", total_items: "0", total_pages: "1" });
    }
    return Response.json({});
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/categories");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  expect(await screen.findByText("Unable to load this page.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Try again" }));

  expect(await screen.findByText("No categories yet.")).toBeTruthy();
  expect(directoryRequests).toBe(2);
});
