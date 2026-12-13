// @vitest-environment jsdom
import { pickDate } from "./pickDate";
import { cleanup, fireEvent, render, screen, waitFor } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };
const createRequests: WorkerMessage[] = [];
const pageUpdateRequests: WorkerMessage[] = [];
const postCreateRequests: WorkerMessage[] = [];
const workingCopyDeletes: WorkerMessage[] = [];
const workingCopyUpdates: WorkerMessage[] = [];
let pageCreated = false;
let pageUpdateFailure = false;
let autosaveFailure = false;
let autosaveSuccess = false;
let workingCopyDeleteFailure = false;
let originalWorkingCopyConflict = false;
let pageCreateFailure: { status: number; code: string; message: string } | null = null;
let workingCopy: { content: Record<string, unknown>; version: string; updated_at: string } | null = null;

class PageEditorApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    let error: { status: number; code: string; message: string } | null = null;
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/working-copies/pages/new" && message.method === "PATCH") {
      if (autosaveSuccess) {
        workingCopyUpdates.push(message);
        workingCopy = { content: (message.body as { content: Record<string, unknown> }).content, version: "1", updated_at: "2026-11-22T03:00:00Z" };
        value = { draft: workingCopy };
      } else value = { draft: null };
    } else if (message.path?.startsWith("/api/v1/admin/working-copies/pages/") && message.method === "DELETE") {
      workingCopyDeletes.push(message);
      if (originalWorkingCopyConflict) error = { status: 409, code: "working_copy_conflict", message: "Working copy changed." };
      else if (workingCopyDeleteFailure) error = { status: 503, code: "storage_unavailable", message: "Working copy could not be discarded." };
      else {
        workingCopy = null;
        value = { ok: true };
      }
    } else if (message.path === "/api/v1/admin/working-copies/pages/new" ||
      message.path === "/api/v1/admin/working-copies/posts/new") {
      value = { draft: originalWorkingCopyConflict && message.path === "/api/v1/admin/working-copies/pages/new"
        ? { content: { title: "Changed old draft" }, version: "2", updated_at: "2026-11-22T04:00:00Z" }
        : workingCopy };
    } else if (message.path === "/api/v1/admin/pages" && message.method === "POST") {
      createRequests.push(message);
      if (pageCreateFailure) error = pageCreateFailure;
      else {
        pageCreated = true;
        value = { page: { id: "page-99", updated_at: "v1" } };
      }
    } else if (message.path === "/api/v1/admin/pages/page-42" && message.method === "PATCH") {
      pageUpdateRequests.push(message);
      if (pageUpdateFailure) error = { status: 409, code: "content_conflict", message: "This page changed. Reload it before saving." };
      else value = { page: { id: "page-42", updated_at: "v2" } };
    } else if (message.path === "/api/v1/admin/pages/page-42") {
      value = { page: {
        id: "page-42", title: "Existing help", slug: "help", excerpt: "Current excerpt", body_source: "Current body",
        status: "draft", is_private: "0", show_in_nav: "1", nav_order: "3", nav_label: "Help",
        cover_media_id: "0", seo_title: "", seo_description: "", updated_at: "v1",
      } };
    } else if (message.path === "/api/v1/admin/pages/page-99") {
      value = { page: {
        id: "page-99", title: "Migrated page", slug: "migrated-page", excerpt: "", body_source: "Current body",
        status: "draft", is_private: "0", show_in_nav: "0", nav_order: "0", nav_label: "",
        cover_media_id: "0", seo_title: "", seo_description: "", updated_at: "v1",
      } };
    } else if (message.path === "/api/v1/admin/working-copies/pages/page-42") {
      value = { draft: workingCopy };
    } else if (message.path === "/api/v1/admin/working-copies/pages/page-99") {
      value = { draft: null };
    } else if (message.path?.startsWith("/api/v1/admin/media?")) {
      value = {
        items: [{ id: "cover-17", original_name: "hero.png", storage_path: "/media/uploads/hero.png",
          mime_type: "image/png", size_bytes: "128", alt_text: "Hero", caption: "", created_at: "2026-11-22",
          storage_provider: "local", reference_status: "unused" }],
        page: "1", page_size: "20", total_items: "1", total_pages: "1",
      };
    } else if (message.path === "/api/v1/admin/media/cover-17/preview") {
      value = { media: { id: "cover-17", original_name: "hero.png", storage_path: "/media/uploads/hero.png",
        mime_type: "image/png", size_bytes: "128", alt_text: "Hero", caption: "", created_at: "2026-11-22",
        storage_provider: "local", reference_status: "unused" } };
    } else if (message.path?.startsWith("/api/v1/admin/categories?")) {
      value = { items: [{ id: "10", name: "News", slug: "news", description: "" }],
        page: "1", page_size: "20", total_items: "1", total_pages: "1" };
    } else if (message.path?.startsWith("/api/v1/admin/tags?")) {
      value = { items: [{ id: "20", name: "Release", slug: "release", description: "" }],
        page: "1", page_size: "20", total_items: "1", total_pages: "1" };
    } else if (message.path === "/api/v1/admin/posts" && message.method === "POST") {
      postCreateRequests.push(message);
      value = { post: { id: "post-99", updated_at: "v1" } };
    } else if (message.path === "/api/v1/admin/preferences/pages") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/preferences/pages/columns") {
      value = { hidden_columns: "" };
    } else if (message.path?.startsWith("/api/v1/admin/pages?")) {
      value = {
        items: pageCreated ? [{ id: "page-99", title: "Help center", slug: "help-center", status: "draft",
          updated_at: "v1", show_in_nav: "1", nav_order: "4", nav_label: "Help", nav_parent_slug: "", is_private: "0" }] : [],
        page: "1", page_size: "20", total_items: pageCreated ? "1" : "0", total_pages: "1",
        status_counts: { draft: pageCreated ? "1" : "0", scheduled: "0", published: "0", trash: "0" },
      };
    }
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
      data: error
        ? { id: message.id, ok: false, error }
        : autosaveFailure && message.path === "/api/v1/admin/working-copies/pages/new" && message.method === "PATCH"
          ? { id: message.id, ok: false, error: { status: 500, code: "storage_unavailable", message: "Unable to autosave. Your changes are still in the editor." } }
          : { id: message.id, ok: true, value },
    })));
  }
}

vi.mock("../src/MarkdownEditor", () => ({
  default: ({ id, value, onChange }: { id: string; value: string; onChange: (value: string) => void }) =>
    <textarea id={id} aria-label="Body (Markdown)" value={value} onChange={(event) => onChange(event.currentTarget.value)} />,
}));

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  createRequests.length = 0;
  pageUpdateRequests.length = 0;
  postCreateRequests.length = 0;
  workingCopyDeletes.length = 0;
  workingCopyUpdates.length = 0;
  pageCreated = false;
  pageUpdateFailure = false;
  autosaveFailure = false;
  autosaveSuccess = false;
  workingCopyDeleteFailure = false;
  originalWorkingCopyConflict = false;
  pageCreateFailure = null;
  workingCopy = null;
});

test("creates a page with Markdown and navigation settings, then returns to the page list", async () => {
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class {
    observe() {}
    unobserve() {}
    disconnect() {}
  });
  window.history.replaceState({}, "", "/admin/pages/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);

  const title = await screen.findByLabelText("Title", { exact: true });
  fireEvent.change(title, { target: { value: "中文标题" } });
  fireEvent.change(screen.getByLabelText("Body (Markdown)"), { target: { value: "## Get help\n\nContact support." } });
  expect((screen.getByLabelText("Slug") as HTMLInputElement).value).toBe("zhong-wen-biao-ti");
  fireEvent.click(screen.getByRole("checkbox", { name: "Show in navigation" }));
  fireEvent.change(screen.getByLabelText("Navigation order"), { target: { value: "4" } });
  fireEvent.change(screen.getByLabelText("Navigation label"), { target: { value: "Help" } });
  fireEvent.click(screen.getByRole("button", { name: "Save and return to pages" }));

  await waitFor(() => expect(createRequests).toHaveLength(1));
  expect(createRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/pages", method: "POST",
    body: {
      title: "中文标题", slug: "zhong-wen-biao-ti", body_source: "## Get help\n\nContact support.",
      show_in_nav: "1", nav_order: "4", nav_label: "Help", is_private: "0", status: "draft",
    },
  });
  expect(await screen.findByRole("link", { name: "Help center" })).toBeTruthy();
});

test("updates an existing page with the version that was loaded by the editor", async () => {
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/page-42");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  const title = await screen.findByLabelText("Title", { exact: true });
  expect((title as HTMLInputElement).value).toBe("Existing help");
  await user.clear(title);
  await user.type(title, "Updated help");
  const excerpt = screen.getByLabelText("Excerpt", { exact: true });
  await user.clear(excerpt);
  await user.type(excerpt, "Updated page summary");
  await user.click(screen.getByRole("button", { name: "Save draft" }));

  await waitFor(() => expect(pageUpdateRequests).toHaveLength(1));
  expect(pageUpdateRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/pages/page-42", method: "PATCH",
    body: { title: "Updated help", slug: "help", excerpt: "Updated page summary", expected_updated_at: "v1" },
  });
  expect(window.location.pathname).toBe("/admin/pages/page-42");
});

test("keeps an existing page editor open when its saved working copy cannot be removed", async () => {
  workingCopyDeleteFailure = true;
  workingCopy = {
    version: "9", updated_at: "2026-11-22T03:00:00Z",
    content: { title: "Recovered help", slug: "help", excerpt: "Recovered summary", body_source: "Recovered body", status: "draft", category_ids: [], tag_ids: [] },
  };
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/page-42");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  expect(await screen.findByText("A working copy is available.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Restore working copy" }));
  await user.click(screen.getByRole("button", { name: "Save draft" }));

  expect(await screen.findByText("Changes saved. The working copy still needs attention.")).toBeTruthy();
  expect(window.location.pathname).toBe("/admin/pages/page-42");
  expect(pageUpdateRequests).toHaveLength(1);
  expect(pageUpdateRequests[0]).toMatchObject({
    path: "/api/v1/admin/pages/page-42", method: "PATCH",
    body: { title: "Recovered help", expected_updated_at: "v1" },
  });
  expect(workingCopyDeletes).toHaveLength(1);
  expect(workingCopyDeletes[0]).toMatchObject({
    path: "/api/v1/admin/working-copies/pages/page-42", method: "DELETE", body: { version: "9" },
  });
});

test("preserves editor changes when another user updates the page first", async () => {
  pageUpdateFailure = true;
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/page-42");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  const title = await screen.findByLabelText("Title", { exact: true });
  await user.clear(title);
  await user.type(title, "My conflicting edit");
  await user.click(screen.getByRole("button", { name: "Save draft" }));

  expect((await screen.findByRole("alert")).textContent).toContain("This page changed. Reload it before saving.");
  expect((screen.getByLabelText("Title", { exact: true }) as HTMLInputElement).value).toBe("My conflicting edit");
  expect(window.location.pathname).toBe("/admin/pages/page-42");
  expect(pageUpdateRequests).toHaveLength(1);
});

test("selects a cover image from the media library and saves its media ID", async () => {
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.type(await screen.findByLabelText("Title", { exact: true }), "Page with cover");
  await user.clear(screen.getByLabelText("Slug"));
  await user.type(screen.getByLabelText("Slug"), "page-with-cover");
  await user.type(screen.getByLabelText("Search title"), "Searchable page title");
  await user.type(screen.getByLabelText("Search description"), "Searchable page summary");
  await user.click(screen.getByRole("button", { name: "Choose cover image" }));
  await user.click(await screen.findByRole("button", { name: "hero.png" }));
  await user.click(await screen.findByRole("button", { name: "Remove cover image" }));
  expect(screen.queryByRole("button", { name: "Remove cover image" })).toBeNull();
  await user.click(screen.getByRole("button", { name: "Choose cover image" }));
  await user.click(await screen.findByRole("button", { name: "hero.png" }));
  await user.click(screen.getByRole("button", { name: "Save draft" }));

  await waitFor(() => expect(createRequests).toHaveLength(1));
  expect(createRequests[0]).toMatchObject({
    path: "/api/v1/admin/pages", method: "POST",
    body: {
      title: "Page with cover", cover_media_id: "cover-17",
      seo_title: "Searchable page title", seo_description: "Searchable page summary",
    },
  });
  expect(screen.queryByRole("region", { name: "Choose cover image from media library" })).toBeNull();
});

test("preserves a new page when the save request fails", async () => {
  pageCreateFailure = { status: 503, code: "storage_unavailable", message: "Page storage is unavailable." };
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  const title = await screen.findByLabelText("Title", { exact: true });
  await user.type(title, "Keep this page draft");
  await user.clear(screen.getByLabelText("Slug"));
  await user.type(screen.getByLabelText("Slug"), "keep-this-page-draft");
  await user.click(screen.getByRole("button", { name: "Save draft" }));

  expect((await screen.findByRole("alert")).textContent).toContain("Page storage is unavailable.");
  expect((screen.getByLabelText("Title", { exact: true }) as HTMLInputElement).value).toBe("Keep this page draft");
  expect(window.location.pathname).toBe("/admin/pages/new");
  expect(createRequests).toHaveLength(1);
});

test("creates a private post with selected taxonomy and closed comments", async () => {
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/posts/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  const title = await screen.findByLabelText("Title", { exact: true });
  const slug = screen.getByLabelText<HTMLInputElement>("Slug");
  for (const [input, expected] of [
    ["Été à Paris", "ete-a-paris"],
    ["नमस्ते दुनिया", "nmste-duniyaa"],
    ["বাংলা ব্লগ", "baanlaa-blg"],
    ["مرحبا بالعالم", "mrhb-blaalm"],
  ]) {
    fireEvent.change(title, { target: { value: input } });
    expect(slug.value).toBe(expected);
  }
  await user.clear(slug);
  await user.type(slug, "closed-discussion");
  fireEvent.change(title, { target: { value: "مرحبا بالعالم 2026" } });
  expect(slug.value).toBe("closed-discussion");
  await user.selectOptions(screen.getByLabelText("Comments"), "0");
  await user.selectOptions(screen.getByLabelText("Visibility"), "1");
  expect(screen.getByText(/Only authorized staff can read this content/)).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Find categories" }));
  await user.click(await screen.findByRole("checkbox", { name: "News" }));
  await user.click(screen.getByRole("button", { name: "Find tags" }));
  await user.click(await screen.findByRole("checkbox", { name: "Release" }));
  await user.click(screen.getByRole("button", { name: "Save draft" }));

  await waitFor(() => expect(postCreateRequests).toHaveLength(1));
  expect(postCreateRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/posts", method: "POST",
    body: {
      title: "مرحبا بالعالم 2026", slug: "closed-discussion",
      status: "draft", is_private: "1", accepting_comments: "0", category_ids: ["10"], tag_ids: ["20"],
    },
  });
  await waitFor(() => expect(window.location.pathname).toBe("/admin/posts/post-99"));
});

test("publishes a new post with the current publication time", async () => {
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/posts/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.type(await screen.findByLabelText("Title", { exact: true }), "Published from editor");
  await user.type(screen.getByLabelText("Body (Markdown)"), "A finished article.");
  await user.selectOptions(screen.getByTestId("post-status"), "published");
  await user.click(screen.getByRole("button", { name: "Publish" }));

  await waitFor(() => expect(postCreateRequests).toHaveLength(1));
  expect(postCreateRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts",
    method: "POST",
    body: {
      title: "Published from editor",
      body_source: "A finished article.",
      status: "published",
      published_at: expect.stringMatching(/^\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}$/),
    },
  });
});

test("restores a recovered page draft into the editable fields", async () => {
  workingCopy = {
    version: "3", updated_at: "2026-11-22T03:00:00Z",
    content: {
      title: "Recovered help", slug: "recovered-help", excerpt: "Restored excerpt",
      body_source: "## Recovered body", status: "draft", is_private: "0", published_at: "",
      cover_media_id: "", seo_title: "", seo_description: "", show_in_nav: "1",
      nav_order: "6", nav_label: "Support", category_ids: [], tag_ids: [], accepting_comments: "",
      base_updated_at: "",
    },
  };
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  expect(await screen.findByText("A working copy is available.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Restore working copy" }));
  await waitFor(() => expect((screen.getByLabelText("Title", { exact: true }) as HTMLInputElement).value).toBe("Recovered help"));
  expect((screen.getByLabelText("Slug") as HTMLInputElement).value).toBe("recovered-help");
  expect((screen.getByLabelText("Body (Markdown)") as HTMLTextAreaElement).value).toBe("## Recovered body");
  expect((screen.getByLabelText("Navigation order") as HTMLInputElement).value).toBe("6");
});

test("discards a recovered page working copy using its current version", async () => {
  workingCopy = {
    version: "7", updated_at: "2026-11-22T03:00:00Z",
    content: { title: "Recovered help", slug: "recovered-help", body_source: "## Recovered body", status: "draft", category_ids: [], tag_ids: [] },
  };
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  expect(await screen.findByText("A working copy is available.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Discard working copy" }));
  await waitFor(() => expect(workingCopyDeletes).toHaveLength(1));
  expect(workingCopyDeletes[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/working-copies/pages/new", method: "DELETE", body: { version: "7" },
  });
  await waitFor(() => expect(screen.queryByText("A working copy is available.")).toBeNull());
  expect((screen.getByLabelText("Title", { exact: true }) as HTMLInputElement).value).toBe("");
});

test("keeps a recovered working copy available when discard temporarily fails", async () => {
  workingCopyDeleteFailure = true;
  workingCopy = {
    version: "8", updated_at: "2026-11-22T03:00:00Z",
    content: { title: "Recovered help", slug: "recovered-help", body_source: "## Recovered body", status: "draft", category_ids: [], tag_ids: [] },
  };
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  expect(await screen.findByText("A working copy is available.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Discard working copy" }));
  expect(await screen.findByText("Working copy could not be discarded.")).toBeTruthy();
  expect(screen.getByText("A working copy is available.")).toBeTruthy();
  expect((screen.getByRole("button", { name: "Save draft" }) as HTMLButtonElement).disabled).toBe(true);

  workingCopyDeleteFailure = false;
  await user.click(screen.getByRole("button", { name: "Discard working copy" }));
  await waitFor(() => expect(workingCopyDeletes).toHaveLength(2));
  expect(screen.queryByText("A working copy is available.")).toBeNull();
});

test("rejects a scheduled post with a past publication time before calling the API", async () => {
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/posts/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);

  fireEvent.change(await screen.findByLabelText("Title", { exact: true }), { target: { value: "Past scheduled post" } });
  fireEvent.change(screen.getByLabelText("Slug"), { target: { value: "past-scheduled-post" } });
  fireEvent.change(screen.getByTestId("post-status"), { target: { value: "scheduled" } });
  await pickDate("Date", "2000-01-01");
  fireEvent.click(screen.getByRole("button", { name: "Schedule publication" }));

  expect(await screen.findByText("Choose a future publish time.", { exact: true })).toBeTruthy();
  expect(createRequests).toHaveLength(0);
});

test("schedules a post with a future publication time converted to UTC", async () => {
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/posts/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.type(await screen.findByLabelText("Title", { exact: true }), "Scheduled post");
  await user.clear(screen.getByLabelText("Slug"));
  await user.type(screen.getByLabelText("Slug"), "scheduled-post");
  await user.selectOptions(screen.getByTestId("post-status"), "scheduled");
  const future = `${new Date().getFullYear() + 1}-06-15`;
  await pickDate("Date", future);
  await user.selectOptions(screen.getByLabelText("Hour"), "09");
  await user.selectOptions(screen.getByLabelText("Minute"), "30");
  await user.click(screen.getByRole("button", { name: "Schedule publication" }));

  await waitFor(() => expect(postCreateRequests).toHaveLength(1));
  expect(postCreateRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts",
    method: "POST",
    body: {
      title: "Scheduled post",
      slug: "scheduled-post",
      status: "scheduled",
      published_at: new Date(`${future}T09:30`).toISOString().slice(0, 19).replace("T", " "),
    },
  });
});

test("keeps editor input and clears the autosave error after reloading the working copy", async () => {
  autosaveFailure = true;
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  const title = await screen.findByLabelText("Title", { exact: true });
  await user.type(title, "Unsaved but retained");
  expect(await screen.findByRole("alert")).toBeTruthy();
  expect((title as HTMLInputElement).value).toBe("Unsaved but retained");
  await user.click(screen.getByRole("button", { name: "Reload working copy" }));

  await waitFor(() => expect(screen.queryByRole("alert")).toBeNull());
  expect((screen.getByLabelText("Title", { exact: true }) as HTMLInputElement).value).toBe("Unsaved but retained");
});

test("autosaves edited content as a versioned working copy", async () => {
  autosaveSuccess = true;
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.type(await screen.findByLabelText("Title", { exact: true }), "Autosaved page");
  await waitFor(() => expect(workingCopyUpdates).toHaveLength(1), { timeout: 3_000 });

  expect(workingCopyUpdates[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/working-copies/pages/new", method: "PATCH",
    body: {
      version: "0",
      content: { title: "Autosaved page", status: "draft", base_updated_at: "" },
    },
  });
  expect(await screen.findByText("Working copy saved", { exact: true })).toBeTruthy();
});

test("clears the original working copy after a page was saved while cleanup was unavailable", async () => {
  autosaveSuccess = true;
  workingCopyDeleteFailure = true;
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.type(await screen.findByLabelText("Title", { exact: true }), "Migrated page");
  await user.clear(screen.getByLabelText("Slug"));
  await user.type(screen.getByLabelText("Slug"), "migrated-page");
  expect(await screen.findByText("Working copy saved", { exact: true })).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Save draft" }));

  expect(await screen.findByText("Content saved. The working copy from the new editor still exists.")).toBeTruthy();
  expect(window.location.pathname).toBe("/admin/pages/page-99");
  expect(workingCopyDeletes).toHaveLength(1);
  expect(workingCopyDeletes[0]).toMatchObject({ body: { version: "1" } });

  workingCopyDeleteFailure = false;
  await user.click(screen.getByRole("button", { name: "Clear original working copy" }));
  await waitFor(() => expect(screen.queryByText("Content saved. The working copy from the new editor still exists.")).toBeNull());
  expect(workingCopyDeletes).toHaveLength(2);
  expect(workingCopyDeletes[1]).toMatchObject({ body: { version: "1" } });
});

test("reports that an original working copy changed during cleanup", async () => {
  originalWorkingCopyConflict = true;
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({ usr: { oldDraftVersion: "1" }, key: "legacy-draft" }, "", "/admin/pages/page-99");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("button", { name: "Clear original working copy" }));

  expect((await screen.findByRole("alert")).textContent).toContain(
    "The original working copy has changed. It is available in the new editor.",
  );
  expect(window.location.pathname).toBe("/admin/pages/page-99");
  expect(workingCopyDeletes).toHaveLength(1);
  expect(workingCopyDeletes[0]).toMatchObject({ body: { version: "1" } });
});

test("keeps the original working copy notice when clearing it fails", async () => {
  workingCopyDeleteFailure = true;
  window.history.replaceState({ usr: { oldDraftVersion: "1" }, key: "legacy-draft" }, "", "/admin/pages/page-99");
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("button", { name: "Clear original working copy" }));

  expect((await screen.findByRole("alert")).textContent).toContain("Working copy could not be discarded.");
  expect(screen.getByText("Content saved. The working copy from the new editor still exists.")).toBeTruthy();
  expect(workingCopyDeletes).toHaveLength(1);
});

test("requires confirmation before leaving an editor with unsaved changes", async () => {
  vi.stubGlobal("Worker", PageEditorApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages/new");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  fireEvent.change(await screen.findByLabelText("Title", { exact: true }), { target: { value: "Unsaved support page" } });
  const backLink = screen.getByRole("link", { name: "← Pages" });
  fireEvent.click(backLink);
  expect(await screen.findByRole("alertdialog", { name: "Leave the editor?" })).toBeTruthy();

  await user.click(screen.getByRole("button", { name: "Stay in editor" }));
  expect(window.location.pathname).toBe("/admin/pages/new");
  expect((screen.getByLabelText("Title", { exact: true }) as HTMLInputElement).value).toBe("Unsaved support page");

  fireEvent.click(backLink);
  await user.click(await screen.findByRole("button", { name: "Leave editor" }));
  await waitFor(() => expect(window.location.pathname).toBe("/admin/pages"));
});
