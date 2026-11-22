// @vitest-environment jsdom
import { act, cleanup, render, screen } from "@testing-library/react";
import { afterEach, expect, test, vi } from "vitest";

class PublicApiWorker extends EventTarget {
  postMessage() {}
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
});

test("renders archive periods and keeps pagination in the archive directory", async () => {
  vi.stubGlobal("Worker", PublicApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const path = String(input);
    let payload: unknown = {};
    if (path === "/api/metadata") {
      payload = { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" };
    } else if (path === "/api/navigation") {
      payload = { items: [], links: [] };
    } else if (path === "/api/archive?page=2") {
      payload = {
        items: [{ year: "2025", month: "11", label: "November 2025", post_count: "4" }],
        page: "2", page_size: "12", total_items: "15", total_pages: "2",
      };
    }
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({
    matches: false,
    addEventListener: vi.fn(),
    removeEventListener: vi.fn(),
  })));

  window.history.replaceState({}, "", "/archive?page=2");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);

  expect(await screen.findByRole("heading", { name: "Browse by date" })).toBeTruthy();
  const period = await screen.findByRole("link", { name: /November 2025/ });
  expect(period.getAttribute("href")).toBe("/archive/2025/11");
  expect(period.textContent).toContain("4");
  const previousPage = screen.getByRole("link", { name: "Previous" });
  expect(previousPage.getAttribute("href")).toBe("/archive");

  await act(async () => { await i18n.changeLanguage("es"); });
  const localizedPeriod = screen.getByRole("link", { name: /noviembre de 2025/ });
  expect(localizedPeriod.getAttribute("href")).toBe("/archive/2025/11");
  expect(window.location.search).toBe("?page=2");
});
