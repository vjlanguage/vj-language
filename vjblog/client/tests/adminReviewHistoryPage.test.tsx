// @vitest-environment jsdom
import { cleanup, render, screen } from "@testing-library/react";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string };

const reviewHistoryRequests: WorkerMessage[] = [];

class ReviewHistoryApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/posts/52/review/history?page=1") {
      reviewHistoryRequests.push(message);
      value = {
        items: [{
          id: "review-4", post_version: "2026-11-21T12:00:00Z", state: "returned",
          actor: "Reviewer", changed_at: "2026-11-22 02:00:00", return_note: "Add a source link.",
        }],
        page: "1", page_size: "20", total_items: "1", total_pages: "1",
      };
    }
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
      data: { id: message.id, ok: true, value },
    })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  reviewHistoryRequests.length = 0;
});

test("shows review history and preserves the review queue return query", async () => {
  vi.stubGlobal("Worker", ReviewHistoryApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({
    matches: false,
    addEventListener: vi.fn(),
    removeEventListener: vi.fn(),
  })));

  window.history.replaceState({
    usr: { reviewQueueSearch: "?status=returned&q=Review+fixture" }, key: "test", idx: 0,
  }, "", "/admin/posts/52/review-history");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);

  expect(await screen.findByRole("heading", { name: "Review history" })).toBeTruthy();
  expect(await screen.findByText("Add a source link.")).toBeTruthy();
  expect(screen.getByText("returned")).toBeTruthy();
  expect(screen.getByRole("listitem").textContent).toContain("Reviewer");
  expect(screen.getByRole("link", { name: "Back to review queue" }).getAttribute("href"))
    .toBe("/admin/reviews?status=returned&q=Review+fixture");
  expect(screen.getByRole("link", { name: "Back to post" }).getAttribute("href"))
    .toBe("/admin/posts/52");
  expect(reviewHistoryRequests).toHaveLength(1);
});
