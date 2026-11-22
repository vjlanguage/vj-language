// @vitest-environment jsdom
import { cleanup, render, screen } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

class PublicPageWorker extends EventTarget {
  postMessage() {}
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
});

async function renderPage(path: string, homePageSlug = "", missingPageSlug = "", navigation = { items: [], links: [] }) {
  vi.stubGlobal("Worker", PublicPageWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const url = String(input);
    if (missingPageSlug && url === `/api/pages/${missingPageSlug}`) {
      return new Response(JSON.stringify({ error: "not_found", message: "Page not found." }), {
        status: 404,
        headers: { "Content-Type": "application/json" },
      });
    }
    let payload: unknown = {};
    if (url === "/api/metadata") payload = { site_title: "VJ Journal", site_tagline: "", home_page_slug: homePageSlug };
    else if (url === "/api/navigation") payload = navigation;
    else if (url === "/api/pages/about") payload = { page: {
      id: "12", slug: "about", title: "About this journal", excerpt: "A short introduction.",
      body_html: "<h2>Purpose</h2><p>Notes for curious readers.</p>", body_image_widths: [], body_page: "1",
      total_body_pages: "1", cover_storage_path: "", cover_alt_text: "", cover_mime_type: "",
    } };
    else if (url === "/api/posts?page=1") payload = { items: [], page: "1", page_size: "10", total_items: "0", total_pages: "1" };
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

test("renders a public page and links back to the article index", async () => {
  await renderPage("/pages/about");
  expect(await screen.findByRole("heading", { name: "About this journal" })).toBeTruthy();
  expect(screen.getByText("A short introduction.")).toBeTruthy();
  expect(screen.getByText("Notes for curious readers.")).toBeTruthy();
  expect(screen.getByRole("link", { name: "All posts" }).getAttribute("href")).toBe("/posts");
});

test("renders the configured static page as the site homepage", async () => {
  await renderPage("/", "about");
  expect(await screen.findByRole("heading", { name: "About this journal" })).toBeTruthy();
  expect(screen.getByRole("link", { name: "All posts" }).getAttribute("href")).toBe("/posts");
});

test("closes a nested navigation menu on Escape and returns focus to its trigger", async () => {
  await renderPage("/pages/about", "", "", {
    items: [
      { slug: "resources", label: "Resources", order: "1" },
      { slug: "guide", label: "Guide", order: "2", parent_slug: "resources" },
    ],
    links: [],
  });
  const user = userEvent.setup();
  const trigger = await screen.findByRole("button", { name: "Resources" });

  await user.click(trigger);
  const childLink = screen.getByRole("link", { name: "Guide" });
  expect(childLink).toBeTruthy();
  await user.keyboard("{Escape}");

  expect(trigger.getAttribute("aria-expanded")).toBe("false");
  expect(document.activeElement).toBe(trigger);
});

test("renders the not found page for an unknown public route", async () => {
  await renderPage("/missing-public-route");

  expect(await screen.findByRole("heading", { name: "That page does not exist." })).toBeTruthy();
  const back = screen.getByRole("link", { name: "Back to posts" });
  expect(back.getAttribute("href")).toBe("/posts");
  expect(back.getAttribute("data-slot")).toBe("button");
});

test("renders the not found page when the public page API returns 404", async () => {
  await renderPage("/pages/missing-page", "", "missing-page");

  expect(await screen.findByRole("heading", { name: "That page does not exist." })).toBeTruthy();
  expect(screen.getByRole("link", { name: "Back to posts" }).getAttribute("href")).toBe("/posts");
});
