// @vitest-environment jsdom
import { cleanup, fireEvent, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };
const uploadRequests: (WorkerMessage & { multipart?: [string, FormDataEntryValue][] })[] = [];
const transferRequests: WorkerMessage[] = [];
let importerEnabled = true;
let failTransferListOnce = false;
let uploadError: { status: number; code: string; message: string } | null = null;
let importerRequests = 0;

class WordPressAttachmentApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    let error: { status: number; code: string; message: string } | null = null;
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/preferences/wordpress-attachment-transfers") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/plugins/wordpress-importer") {
      importerRequests += 1;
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
      if (uploadError) {
        error = uploadError;
        if (uploadError.code === "plugin_disabled") importerEnabled = false;
      } else value = { media: { id: "101" }, reused: false };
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
  uploadError = null;
  importerRequests = 0;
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
  fireEvent.submit(form);

  expect(await screen.findByText("Choose the reviewed source file.")).toBeTruthy();
  expect(uploadRequests).toHaveLength(0);
  expect(transferRequests).toHaveLength(0);
});

test.each([
  ["attachment_upload_in_progress", "An attachment transfer is already in progress."],
  ["plugin_disabled", "WordPress importer is disabled."],
])("handles a %s response without recording a failed transfer", async (code, message) => {
  uploadError = { status: 409, code, message };
  vi.stubGlobal("File", window.File);
  vi.stubGlobal("FormData", class extends window.FormData {
    constructor(form?: HTMLFormElement) {
      super();
      const file = form?.querySelector<HTMLInputElement>('input[type="file"][name="file"]')?.files?.[0];
      if (file) this.set("file", file);
    }
  });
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

  const row = await screen.findByRole("row", { name: /legacy-blog.*88.*Upload/ });
  await user.click(within(row).getByRole("button", { name: "Retry with file" }));
  const form = screen.getByRole("form", { name: "Retry attachment 88" });
  const fileInput = within(form).getByLabelText(/Reviewed file/) as HTMLInputElement;
  await user.upload(fileInput, new window.File(["attachment"], "reviewed.jpg", { type: "image/jpeg" }));
  expect(fileInput.files).toHaveLength(1);
  fireEvent.submit(form);

  await waitFor(() => expect(uploadRequests).toHaveLength(1));
  expect(transferRequests).toHaveLength(0);
  if (code === "plugin_disabled") {
    await waitFor(() => expect(screen.getAllByText(message, { exact: true })).toHaveLength(2));
    expect(importerRequests).toBeGreaterThan(1);
  } else {
    expect(await screen.findByText(message, { exact: true })).toBeTruthy();
    expect(importerRequests).toBe(1);
  }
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

