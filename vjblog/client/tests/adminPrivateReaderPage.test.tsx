// @vitest-environment jsdom
import { cleanup, render, screen } from "@testing-library/react";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string };
let isPrivate = true;

class PrivateReaderWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    if (message.type === "session") value = {
      authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" },
    };
    else if (message.path === "/api/v1/admin/posts/42") value = { post: {
      id: "42", title: "Private planning notes", slug: "private-planning-notes", excerpt: "Internal notes.",
      status: "published", is_private: isPrivate ? "1" : "0", body_html: "<p>Only for signed-in editors.</p>",
      cover_storage_path: "", cover_alt_text: "", cover_mime_type: "", categories: [], tags: [],
    } };
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", { data: { id: message.id, ok: true, value } })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  isPrivate = true;
});

async function renderPrivateReader() {
  vi.stubGlobal("Worker", PrivateReaderWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/posts/42/read");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);
}

test("shows published private content through the authenticated reader", async () => {
  await renderPrivateReader();
  expect(await screen.findByRole("heading", { name: "Private planning notes" })).toBeTruthy();
  expect(screen.getByText("Only for signed-in editors.")).toBeTruthy();
  expect(screen.getByText("Private")).toBeTruthy();
  expect(screen.getByRole("link", { name: "Back to editor" }).getAttribute("href")).toBe("/admin/posts/42");
});

test("does not render a public post through the private reader route", async () => {
  isPrivate = false;
  await renderPrivateReader();
  expect(await screen.findByRole("heading", { name: "That page does not exist." })).toBeTruthy();
  expect(screen.queryByText("Only for signed-in editors.")).toBeNull();
});
