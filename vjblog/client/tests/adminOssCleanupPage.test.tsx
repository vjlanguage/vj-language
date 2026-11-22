// @vitest-environment jsdom
import { cleanup, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };
type CleanupItem = { object_key: string; state: "queued" | "expired"; expired_at: string; failed_at: string };
const cleanupRequests: WorkerMessage[] = [];
let queue: CleanupItem[] = [];
let retryNotFound = false;

class OssCleanupApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    let error: unknown;
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/preferences/oss-cleanup") {
      value = { page_size: "20" };
    } else if (message.path?.startsWith("/api/v1/admin/oss-cleanup?")) {
      value = { items: queue, page: "1", page_size: "20", total_items: String(queue.length), total_pages: "1" };
    } else if (message.path === "/api/v1/admin/oss-cleanup" && message.method === "POST") {
      cleanupRequests.push(message);
      queue = [];
      value = { ok: true, queue_remaining: "0", queue_failed: "0" };
    } else if (message.path === "/api/v1/admin/oss-cleanup/retry" && message.method === "POST") {
      cleanupRequests.push(message);
      if (retryNotFound) {
        error = { status: 404, code: "not_found", message: "The cleanup item no longer exists." };
      } else {
        const objectKey = (message.body as { object_key: string }).object_key;
        queue = queue.filter((item) => item.object_key !== objectKey);
        value = { ok: true };
      }
    }
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
      data: error ? { id: message.id, ok: false, error } : { id: message.id, ok: true, value },
    })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  cleanupRequests.length = 0;
  retryNotFound = false;
  queue = [];
});

async function renderCleanupPage() {
  vi.stubGlobal("Worker", OssCleanupApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/plugins/oss-cleanup");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  await screen.findByRole("heading", { name: "OSS cleanup" });
  return user;
}

test("runs one cleanup batch and refreshes the queue", async () => {
  queue = [{ object_key: "queued/image.png", state: "queued", expired_at: "", failed_at: "" }];
  const user = await renderCleanupPage();
  await screen.findByRole("row", { name: /queued\/image\.png.*Queued for deletion/ });
  await user.click(screen.getByRole("button", { name: "Run cleanup now" }));

  await waitFor(() => expect(cleanupRequests).toHaveLength(1));

  expect(await screen.findByText(
    "Cleanup pass finished. Remaining in the full queue: 0. With a recorded failure: 0.",
    {},
    { timeout: 5_000 },
  )).toBeTruthy();
  expect(cleanupRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/oss-cleanup", method: "POST", body: {},
  });
  expect(await screen.findByText("No objects awaiting cleanup.")).toBeTruthy();
});

test("retries a failed object and removes it after a successful result", async () => {
  queue = [{ object_key: "failed/image.png", state: "queued", expired_at: "", failed_at: "2026-11-21 12:00:00" }];
  const user = await renderCleanupPage();
  const row = await screen.findByRole("row", { name: /failed\/image\.png.*Queued for deletion/ });
  await user.click(within(row).getByRole("button", { name: "Retry cleanup for failed/image.png" }));

  await waitFor(() => expect(cleanupRequests).toHaveLength(1));
  expect(cleanupRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/oss-cleanup/retry", method: "POST",
    body: { object_key: "failed/image.png" },
  });
  expect(await screen.findByText("Cleanup finished for failed/image.png.")).toBeTruthy();
  expect(await screen.findByText("No objects awaiting cleanup.")).toBeTruthy();
});

test("tells the administrator when a failed queue item was already removed", async () => {
  queue = [{ object_key: "missing/image.png", state: "queued", expired_at: "", failed_at: "2026-11-21 12:00:00" }];
  retryNotFound = true;
  const user = await renderCleanupPage();
  const row = await screen.findByRole("row", { name: /missing\/image\.png.*Queued for deletion/ });
  await user.click(within(row).getByRole("button", { name: "Retry cleanup for missing/image.png" }));

  expect(await screen.findByText("This object is no longer awaiting cleanup.")).toBeTruthy();
  expect(cleanupRequests).toHaveLength(1);
});
