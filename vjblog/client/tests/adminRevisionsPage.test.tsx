// @vitest-environment jsdom
import { cleanup, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };

const restoreRequests: WorkerMessage[] = [];
let currentPostRequests = 0;
let restoreConflict = false;
let restoreFailure = false;
let currentTitle = "Current title";
let currentBody = "## Current revision";

const revision = {
  id: "7", title: "Original title", slug: "revision-fixture", excerpt: "Original excerpt",
  status: "draft", created_at: "2026-11-20 12:00:00", editor_display_name: "Admin",
  body_source: "## Original revision",
};

class RevisionsApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path?.startsWith("/api/v1/admin/posts/52/revisions?")) {
      const page = new URLSearchParams(message.path.split("?")[1]).get("page") ?? "1";
      const item = page === "2" ? { ...revision, id: "8", title: "Second revision", body_source: undefined } : { ...revision, body_source: undefined };
      value = { items: [item], page, page_size: "20", total_items: "21", total_pages: "2" };
    } else if (message.path === "/api/v1/admin/posts/52/revisions/7") {
      value = { item: revision };
    } else if (message.path === "/api/v1/admin/posts/52") {
      currentPostRequests += 1;
      value = { post: {
        id: "52", title: currentTitle, slug: "revision-fixture", excerpt: "Current excerpt",
        status: "published", body_source: currentBody, updated_at: "2026-11-22T02:00:00Z",
      } };
    } else if (message.path === "/api/v1/admin/posts/52/revisions/7/restore") {
      restoreRequests.push(message);
      if (!restoreConflict && !restoreFailure) {
        currentTitle = revision.title;
        currentBody = revision.body_source;
        value = { ok: true };
      }
    }
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
      data: restoreConflict && message.path === "/api/v1/admin/posts/52/revisions/7/restore"
        ? { id: message.id, ok: false, error: { status: 409, code: "content_conflict", message: "This post changed." } }
        : restoreFailure && message.path === "/api/v1/admin/posts/52/revisions/7/restore"
          ? { id: message.id, ok: false, error: { status: 503, code: "service_unavailable", message: "Revision restore is unavailable." } }
        : { id: message.id, ok: true, value },
    })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  restoreRequests.length = 0;
  currentPostRequests = 0;
  restoreConflict = false;
  restoreFailure = false;
  currentTitle = "Current title";
  currentBody = "## Current revision";
});

async function renderRevisionsPage(path = "/admin/posts/52/revisions?revision=7") {
  vi.stubGlobal("Worker", RevisionsApiWorker);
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

  window.history.replaceState({}, "", path);
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  await screen.findByText("## Original revision");
  await screen.findByText("## Current revision");
  return user;
}

test("compares a revision and restores it with the current content version", async () => {
  const user = await renderRevisionsPage();
  const comparison = screen.getByRole("table", { name: "Changed metadata" });
  expect(within(comparison).getByRole("cell", { name: "Current title" })).toBeTruthy();
  expect(within(comparison).getByRole("cell", { name: "Original title" })).toBeTruthy();

  await user.click(screen.getByRole("button", { name: "Restore revision", exact: true }));
  const confirmation = screen.getByRole("alertdialog", { name: "Restore this revision?" });
  await user.click(within(confirmation).getByRole("button", { name: "Restore revision", exact: true }));

  expect(await screen.findByText("Revision restored.", { exact: true })).toBeTruthy();
  expect(restoreRequests).toHaveLength(1);
  expect(restoreRequests[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/posts/52/revisions/7/restore",
    method: "POST",
    body: { expected_updated_at: "2026-11-22T02:00:00Z" },
  });
  expect(currentPostRequests).toBeGreaterThan(1);
});

test("keeps a conflicting revision visible and lets the editor reload current content", async () => {
  restoreConflict = true;
  const user = await renderRevisionsPage();
  await user.click(screen.getByRole("button", { name: "Restore revision", exact: true }));
  const confirmation = screen.getByRole("alertdialog", { name: "Restore this revision?" });
  await user.click(within(confirmation).getByRole("button", { name: "Restore revision", exact: true }));

  expect(await screen.findByText("The current content changed. Reload it before restoring.")).toBeTruthy();
  expect(screen.getByRole("button", { name: "Load current content" })).toBeTruthy();
  expect(restoreRequests).toHaveLength(1);
  expect(screen.getByText("## Current revision")).toBeTruthy();
});

test("reports a temporary restore failure without hiding the selected revision", async () => {
  restoreFailure = true;
  const user = await renderRevisionsPage();
  await user.click(screen.getByRole("button", { name: "Restore revision", exact: true }));
  const confirmation = screen.getByRole("alertdialog", { name: "Restore this revision?" });
  await user.click(within(confirmation).getByRole("button", { name: "Restore revision", exact: true }));

  expect(await screen.findByText("Unable to restore the revision.", { exact: true })).toBeTruthy();
  expect(screen.getByText("## Original revision")).toBeTruthy();
  expect(screen.getByText("## Current revision")).toBeTruthy();
  expect(screen.getByRole("button", { name: "Restore revision", exact: true })).toBeTruthy();
});

test("keeps a selected revision in the URL while paging and offers a revision from another page", async () => {
  const user = await renderRevisionsPage("/admin/posts/52/revisions?revision=7&page=1");
  const pager = screen.getByRole("navigation", { name: "List pagination" });
  await user.click(within(pager).getByRole("link", { name: "Next", exact: true }));

  await waitFor(() => expect(new URLSearchParams(window.location.search).get("page")).toBe("2"));
  expect(new URLSearchParams(window.location.search).get("revision")).toBe("7");
  const selector = screen.getByRole("combobox", { name: "Revision" });
  expect(within(selector).getByRole("option", { name: /Original title \(another page\)/ })).toBeTruthy();
  await user.selectOptions(selector, "");
  await waitFor(() => expect(new URLSearchParams(window.location.search).has("revision")).toBe(false));
  expect(new URLSearchParams(window.location.search).get("page")).toBe("2");
});

test("jumps to a valid revision-list page while preserving the selected revision", async () => {
  const user = await renderRevisionsPage("/admin/posts/52/revisions?revision=7&page=1");
  const pager = screen.getByRole("navigation", { name: "List pagination" });
  const pageNumber = within(pager).getByRole("spinbutton", { name: "Page" });

  await user.clear(pageNumber);
  await user.type(pageNumber, "2");
  await user.click(within(pager).getByRole("button", { name: "Go", exact: true }));

  await waitFor(() => expect(new URLSearchParams(window.location.search).get("page")).toBe("2"));
  expect(new URLSearchParams(window.location.search).get("revision")).toBe("7");
  expect(await screen.findByRole("option", { name: /Second revision/ })).toBeTruthy();
});
