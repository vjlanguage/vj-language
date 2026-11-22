// @vitest-environment jsdom
import { cleanup, render, screen, waitFor } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };

const reviewRequests: WorkerMessage[] = [];
const publishRequests: WorkerMessage[] = [];
let reviewState = "submitted";
let reviewNote = "";

class ReviewsApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "reviewer", role: "admin", display_name: "Reviewer" } };
    } else if (message.path === "/api/v1/admin/preferences/reviews") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/posts/52/review") {
      reviewRequests.push(message);
      const body = message.body as { action: string; return_note?: string };
      reviewState = body.action === "return" ? "returned" : body.action;
      reviewNote = body.return_note ?? "";
      value = { ok: true };
    } else if (message.path === "/api/v1/admin/posts/52/review/publish") {
      publishRequests.push(message);
      reviewState = "published";
      value = { id: "52" };
    } else if (message.path?.startsWith("/api/v1/admin/reviews?")) {
      value = {
        items: ["returned", "published"].includes(reviewState) ? [] : [{
          id: "52", title: "Review fixture", slug: "review-fixture", updated_at: "2026-11-22T02:00:00Z",
          state: reviewState, actor: "Author", changed_at: "2026-11-22 02:00:00", return_note: reviewNote,
        }],
        page: "1", page_size: "20", total_items: ["returned", "published"].includes(reviewState) ? "0" : "1", total_pages: "1",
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
  reviewRequests.length = 0;
  publishRequests.length = 0;
  reviewState = "submitted";
  reviewNote = "";
});

async function renderReviewsPage() {
  vi.stubGlobal("Worker", ReviewsApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const url = String(input);
    const payload = url === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({
    matches: false,
    addEventListener: vi.fn(),
    removeEventListener: vi.fn(),
  })));

  window.history.replaceState({}, "", "/admin/reviews?status=submitted");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  return user;
}

test("returns a submitted draft with the trimmed reviewer note and refreshes the queue", async () => {
  const user = await renderReviewsPage();
  expect(await screen.findByRole("link", { name: "Review fixture" })).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Return for changes" }));
  await user.type(screen.getByLabelText("Review notes"), "  Add a source link.  ");
  await user.click(screen.getByRole("button", { name: "Confirm return" }));

  await waitFor(() => expect(reviewRequests).toHaveLength(1));
  expect(reviewRequests[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/posts/52/review",
    method: "PATCH",
    body: { action: "return", expected_updated_at: "2026-11-22T02:00:00Z", return_note: "Add a source link." },
  });
  expect(await screen.findByText("No matching reviews.")).toBeTruthy();
});

test("publishes an approved draft explicitly with the version shown in the queue", async () => {
  reviewState = "approved";
  const user = await renderReviewsPage();

  expect(await screen.findByRole("button", { name: "Publish approved draft" })).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Publish approved draft" }));

  await waitFor(() => expect(publishRequests).toHaveLength(1));
  expect(publishRequests[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/posts/52/review/publish",
    method: "POST",
    body: { expected_updated_at: "2026-11-22T02:00:00Z" },
  });
  expect(await screen.findByText("No matching reviews.")).toBeTruthy();
});
