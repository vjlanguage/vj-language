// @vitest-environment jsdom
import { cleanup, fireEvent, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };
const uploadRequests: WorkerMessage[] = [];
const transferRequests: WorkerMessage[] = [];
let importerEnabled = true;
let failTransferListOnce = false;

class WordPressAttachmentApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    let error: { status: number; code: string; message: string } | null = null;
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/preferences/wordpress-attachment-transfers") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/plugins/wordpress-importer") {
      value = { enabled: importerEnabled, max_upload_bytes: 1024 * 1024 };
    } else if (message.path?.startsWith("/api/v1/admin/wordpress-attachment-transfers?")) {
      if (failTransferListOnce) {
        failTransferListOnce = false;
        error = { status: 503, code: "service_unavailable", message: "Transfer history temporarily unavailable." };
      } else value = {
          items: [{ source: "legacy-blog", source_id: "88", status: "failed", failure_stage: "upload", updated_at: "2026-11-20 10:00:00" }],
          page: "1", page_size: "20", total_items: "1", total_pages: "1",
        };
    } else if (message.path?.startsWith("/api/v1/admin/media?")) {
      value = { items: [], page: "1", page_size: "100", total_items: "0", total_pages: "1" };
    } else if (message.path === "/api/v1/admin/media" && message.method === "POST") {
      uploadRequests.push(message);
      value = { media: { id: "101" }, reused: false };
    } else if (message.path === "/api/v1/admin/wordpress-attachment-transfers" && message.method === "POST") {
      transferRequests.push(message);
      value = {};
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
  uploadRequests.length = 0;
  transferRequests.length = 0;
  importerEnabled = true;
  failTransferListOnce = false;
});

test("requires a reviewed file before retrying a WordPress attachment", async () => {
  vi.stubGlobal("Worker", WordPressAttachmentApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/wordpress-imports/attachments");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  expect(await screen.findByRole("heading", { name: "Attachment transfers" })).toBeTruthy();
  const row = await screen.findByRole("row", { name: /legacy-blog.*88.*Upload/ });
  await user.click(within(row).getByRole("button", { name: "Retry with file" }));
  const form = screen.getByRole("form", { name: "Retry attachment 88" });
  const fileInput = within(form).getByLabelText(/Reviewed file/) as HTMLInputElement;
  console.log("FILE DEBUG", fileInput.files?.length, fileInput.files?.[0] instanceof File, fileInput.files?.[0]?.size, new FormData(form).get("file"));
  fireEvent.submit(form);
  await new Promise((resolve) => setTimeout(resolve, 20));
  console.log("AFTER", document.body.textContent);

  expect(await screen.findByText("Choose the reviewed source file.")).toBeTruthy();
  expect(uploadRequests).toHaveLength(0);
  expect(transferRequests).toHaveLength(0);
});

test("hides retry controls and explains the disabled importer", async () => {
  importerEnabled = false;
  vi.stubGlobal("Worker", WordPressAttachmentApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/wordpress-imports/attachments");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);

  const row = await screen.findByRole("row", { name: /legacy-blog.*88.*Upload/ });
  expect(await screen.findByText("WordPress importer is disabled.")).toBeTruthy();
  expect(within(row).queryByRole("button", { name: "Retry with file" })).toBeNull();
});

test("recovers the attachment transfer list after a temporary load error", async () => {
  failTransferListOnce = true;
  vi.stubGlobal("Worker", WordPressAttachmentApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/wordpress-imports/attachments");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  expect(await screen.findByText("Transfer history temporarily unavailable.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Try again" }));
  expect(await screen.findByRole("row", { name: /legacy-blog.*88.*Upload/ })).toBeTruthy();
});

