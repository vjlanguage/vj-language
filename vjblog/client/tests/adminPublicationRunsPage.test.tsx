// @vitest-environment jsdom
import { cleanup, render, screen, waitFor } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };

const retryRequests: WorkerMessage[] = [];
let listRequests = 0;
let runStatus: "ok" | "error" = "ok";
let retryFailure = false;

class PublicationRunsApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/publication-runs/retry") {
      retryRequests.push(message);
      value = { status: runStatus, published_count: runStatus === "ok" ? 2 : 0, message: "Scheduler unavailable." };
    } else if (message.path?.startsWith("/api/v1/admin/publication-runs?")) {
      listRequests += 1;
      value = {
        items: [{ id: "7", status: "ok", published_count: "2", message: "Published 2 scheduled posts.", created_at: "2026-11-22 03:00:00" }],
        page: "1", page_size: "20", total_items: "1", total_pages: "1",
      };
    }
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
      data: retryFailure && message.path === "/api/v1/admin/publication-runs/retry"
        ? { id: message.id, ok: false, error: { status: 503, code: "backend_error", message: "Queue service unavailable." } }
        : { id: message.id, ok: true, value },
    })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  retryRequests.length = 0;
  listRequests = 0;
  runStatus = "ok";
  retryFailure = false;
});

async function renderPublicationRunsPage() {
  vi.stubGlobal("Worker", PublicationRunsApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/publication-runs");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  await screen.findByRole("heading", { name: "Publication runs" });
  await screen.findByText("Published 2 scheduled posts.");
  return user;
}

test("runs due publication, reports the result, and refreshes the run history", async () => {
  const user = await renderPublicationRunsPage();
  const initialListRequests = listRequests;
  await user.click(screen.getByRole("button", { name: "Run due publication" }));

  await waitFor(() => expect(retryRequests).toHaveLength(1));
  expect(retryRequests[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/publication-runs/retry",
    method: "POST",
  });
  expect((await screen.findAllByText("Published 2 scheduled posts.")).length).toBe(2);
  await waitFor(() => expect(listRequests).toBeGreaterThan(initialListRequests));
});

test("shows a scheduler error returned by the publication worker", async () => {
  runStatus = "error";
  const user = await renderPublicationRunsPage();
  await user.click(screen.getByRole("button", { name: "Run due publication" }));

  expect(await screen.findByText("Scheduler unavailable.")).toBeTruthy();
  expect(retryRequests).toHaveLength(1);
});

test("shows a request failure when the publication service cannot run", async () => {
  retryFailure = true;
  const user = await renderPublicationRunsPage();
  await user.click(screen.getByRole("button", { name: "Run due publication" }));

  expect(await screen.findByText("Queue service unavailable.")).toBeTruthy();
  expect(retryRequests).toHaveLength(1);
});
