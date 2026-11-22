// @vitest-environment jsdom
import { cleanup, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };
const historyRequests: WorkerMessage[] = [];

class MediaHistoryApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/preferences/media-upload-history") {
      value = { page_size: "20" };
    } else if (message.path?.startsWith("/api/v1/admin/media-upload-history?")) {
      historyRequests.push(message);
      value = {
        items: [
          { id: "11", original_name: "upload-timeout.png", provider: "oss", outcome: "storage_failed", media_id: "0", created_at: "2026-11-21 10:00:00" },
          { id: "12", original_name: "missing diagram.svg", provider: "local", outcome: "confirmation_failed", media_id: "0", created_at: "2026-11-21 11:00:00" },
          { id: "13", original_name: "published-cover.webp", provider: "oss", outcome: "uploaded", media_id: "77", created_at: "2026-11-21 12:00:00" },
        ],
        page: "1", page_size: "20", total_items: "3", total_pages: "1",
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
  historyRequests.length = 0;
});

async function renderUploadHistory() {
  vi.stubGlobal("Worker", MediaHistoryApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({ usr: { mediaListSearch: "?page=2" }, key: "initial", idx: 0 }, "", "/admin/media/upload-history?status=needs_review");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  await screen.findByRole("heading", { name: "Media upload history" });
  await screen.findByText("missing diagram.svg");
  return user;
}

test("shows recovery guidance and links failed uploads to their next action", async () => {
  await renderUploadHistory();

  expect(screen.getByText("Check whether each file already exists in the media library before uploading it again.")).toBeTruthy();
  const storageFailure = screen.getByRole("row", { name: /upload-timeout\.png/ });
  expect(within(storageFailure).getByRole("link", { name: "Storage settings" }).getAttribute("href")).toBe("/admin/plugins");

  const missingMetadata = screen.getByRole("row", { name: /missing diagram\.svg/ });
  const findFile = within(missingMetadata).getByRole("link", { name: "Find file in media library" });
  expect(new URL(findFile.href).pathname).toBe("/admin/media");
  expect(new URL(findFile.href).searchParams.get("q")).toBe("missing diagram.svg");

  const uploaded = screen.getByRole("row", { name: /published-cover\.webp/ });
  expect(within(uploaded).getByRole("link", { name: "77" }).getAttribute("href")).toBe("/admin/media?page=2#media-77");
  expect(screen.getByRole("link", { name: /Media library/ }).getAttribute("href")).toBe("/admin/media?page=2");
});

test("applies upload outcome and provider filters to the history request", async () => {
  const user = await renderUploadHistory();
  await user.selectOptions(screen.getByLabelText("Outcome"), "storage_failed");
  await user.selectOptions(screen.getByLabelText("Storage"), "oss");
  await user.click(screen.getByRole("button", { name: "Filter" }));

  await waitFor(() => expect(historyRequests.length).toBeGreaterThan(1));
  const requestUrl = new URL(historyRequests.at(-1)?.path ?? "", "http://localhost");
  expect(requestUrl.searchParams.get("status")).toBe("storage_failed");
  expect(requestUrl.searchParams.get("provider")).toBe("oss");
  expect(requestUrl.searchParams.get("page")).toBe("1");
});
