// @vitest-environment jsdom
import { cleanup, render, screen } from "@testing-library/react";
import { afterEach, expect, test, vi } from "vitest";

class PublicDirectoryWorker extends EventTarget {
  postMessage() {}
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
});

async function renderDirectoryResult(path: string, responsePath: string, response: unknown) {
  vi.stubGlobal("Worker", PublicDirectoryWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const url = String(input);
    const payload = url === "/api/metadata"
      ? { site_title: "VJ Journal", site_tagline: "", home_page_slug: "" }
      : url === "/api/navigation" ? { items: [], links: [] }
        : url === responsePath ? response : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", path);
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);
}

test("renders a taxonomy term and its public description", async () => {
  await renderDirectoryResult("/categories/engineering", "/api/categories/engineering?page=1", {
    term: { id: "4", name: "Engineering", slug: "engineering", description: "Building useful systems." },
    items: [], page: "1", page_size: "10", total_items: "0", total_pages: "1",
  });
  expect(await screen.findByRole("heading", { name: "Engineering" })).toBeTruthy();
  expect(screen.getByText("Building useful systems.")).toBeTruthy();
  expect(screen.getAllByRole("link", { name: "Categories" }).some((link) => link.getAttribute("href") === "/categories")).toBe(true);
});

test("renders a year archive result and returns to the archive index", async () => {
  await renderDirectoryResult("/archive/2025", "/api/archive/2025?page=1", {
    items: [], page: "1", page_size: "10", total_items: "0", total_pages: "1",
  });
  expect(await screen.findByRole("heading", { name: "2025" })).toBeTruthy();
  expect(screen.getByText("No posts in this period.")).toBeTruthy();
  expect(screen.getByRole("link", { name: "Full archive" }).getAttribute("href")).toBe("/archive");
});

test("loads a month archive page and retains its page number in pagination", async () => {
  await renderDirectoryResult("/archive/2025/11?page=2", "/api/archive/2025/11?page=2", {
    items: [{
      id: "post-17", slug: "november-story", title: "November story", excerpt: "A monthly archive result.",
      published_at: "2025-11-18", author_display_name: "Author", cover_storage_path: "", cover_alt_text: "",
      cover_mime_type: "", cover_intrinsic_width: "0",
    }],
    page: "2", page_size: "10", total_items: "18", total_pages: "2",
  });

  expect(await screen.findByRole("heading", { name: "November 2025" })).toBeTruthy();
  expect(await screen.findByRole("link", { name: "November story" })).toBeTruthy();
  const previousPage = screen.getByRole("link", { name: "Previous" });
  expect(previousPage.getAttribute("href")).toBe("/archive/2025/11");
  expect(screen.getByLabelText("Page 2 of 2").getAttribute("aria-current")).toBe("page");
  expect(screen.getByRole("link", { name: "Full archive" }).getAttribute("href")).toBe("/archive");
});
