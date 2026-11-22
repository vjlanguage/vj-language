// @vitest-environment jsdom
import { cleanup, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };
const navigationUpdates: WorkerMessage[] = [];
const statusUpdates: WorkerMessage[] = [];
const trashUpdates: WorkerMessage[] = [];
const permanentDeletes: WorkerMessage[] = [];
const quickEditUpdates: WorkerMessage[] = [];
let navigationConflict = false;
let navigationFailure = false;
let batchTrashFailure = false;
let pageStatus = "published";
let permanentlyDeleted = false;
let pageTitle = "About";

class PagesApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    let error: { status: number; code: string; message: string } | null = null;
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/preferences/pages") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/preferences/pages/columns") {
      value = { hidden_columns: "" };
    } else if (message.path === "/api/v1/admin/pages/batch-status" && message.method === "PATCH") {
      statusUpdates.push(message);
      pageStatus = (message.body as { status: string }).status;
      value = { results: [{ id: "page-4", outcome: "" }] };
    } else if (message.path === "/api/v1/admin/pages/batch-trash" && message.method === "POST") {
      trashUpdates.push(message);
      if (batchTrashFailure) error = { status: 503, code: "service_unavailable", message: "Page trash service is unavailable." };
      else {
        pageStatus = (message.body as { operation: string }).operation === "recover" ? "draft" : "trash";
        value = { results: [{ id: "page-4", outcome: "" }] };
      }
    } else if (message.path === "/api/v1/admin/pages/page-4" && message.method === "DELETE") {
      permanentDeletes.push(message);
      permanentlyDeleted = true;
      value = { ok: true };
    } else if (message.path === "/api/v1/admin/pages/page-4/quick-edit" && message.method === "PATCH") {
      quickEditUpdates.push(message);
      const body = message.body as { title: string; status: string };
      pageTitle = body.title;
      pageStatus = body.status;
      value = { id: "page-4" };
    } else if (message.path?.startsWith("/api/v1/admin/pages?")) {
      const query = new URLSearchParams(message.path.split("?")[1]);
      value = query.get("navigation") === "top-level"
        ? { items: [{ id: "page-5", title: "Resources", slug: "resources", status: "published", updated_at: "v2",
          show_in_nav: "1", nav_order: "1", nav_label: "Resources", nav_parent_slug: "", is_private: "0" }],
          page: query.get("page") ?? "1", page_size: "20", total_items: "1", total_pages: "1" }
        : permanentlyDeleted ? {
          items: [], page: "1", page_size: "20", total_items: "0", total_pages: "1",
          status_counts: { draft: "0", scheduled: "0", published: "0", trash: "0" },
        } : {
          items: [{ id: "page-4", title: pageTitle, slug: "about", status: pageStatus, updated_at: "v4",
            show_in_nav: "1", nav_order: "2", nav_label: "About us", nav_parent_slug: "", is_private: "0" }],
          page: "1", page_size: "20", total_items: "1", total_pages: "1",
          status_counts: { draft: pageStatus === "draft" ? "1" : "0", scheduled: "0", published: pageStatus === "published" ? "1" : "0", trash: pageStatus === "trash" ? "1" : "0" },
        };
    } else if (message.path === "/api/v1/admin/pages/page-4/navigation" && message.method === "PATCH") {
      navigationUpdates.push(message);
      value = { id: "page-4" };
    }
    const conflict = navigationConflict && message.path === "/api/v1/admin/pages/page-4/navigation";
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
      data: error
        ? { id: message.id, ok: false, error }
        : conflict
          ? { id: message.id, ok: false, error: { status: 409, code: "content_conflict", message: "This page changed. Reload the latest list." } }
          : navigationFailure && message.path === "/api/v1/admin/pages/page-4/navigation"
            ? { id: message.id, ok: false, error: { status: 503, code: "service_unavailable", message: "Navigation could not be saved." } }
            : { id: message.id, ok: true, value },
    })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  navigationUpdates.length = 0;
  statusUpdates.length = 0;
  trashUpdates.length = 0;
  permanentDeletes.length = 0;
  quickEditUpdates.length = 0;
  navigationConflict = false;
  navigationFailure = false;
  batchTrashFailure = false;
  pageStatus = "published";
  permanentlyDeleted = false;
  pageTitle = "About";
});

test("confirms a selected page status change and refreshes its saved state", async () => {
  vi.stubGlobal("Worker", PagesApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("checkbox", { name: "Select About" }));
  await user.selectOptions(screen.getByRole("combobox", { name: "Change status" }), "draft");
  await user.click(screen.getByRole("button", { name: "Apply status" }));
  const confirmation = screen.getByRole("alertdialog", { name: "Change publication status?" });
  await user.click(within(confirmation).getByRole("button", { name: "Change status" }));

  await waitFor(() => expect(statusUpdates).toHaveLength(1));
  expect(statusUpdates[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/pages/batch-status",
    method: "PATCH",
    body: { status: "draft", items: [{ id: "page-4", expected_updated_at: "v4" }] },
  });
  expect(await screen.findByText("1 of 1 pages updated.")).toBeTruthy();
  await waitFor(() => expect(screen.getByRole("row", { name: /About.*Draft/ })).toBeTruthy());
});

test("saves page navigation fields with the current content version", async () => {
  vi.stubGlobal("Worker", PagesApiWorker);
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
  window.history.replaceState({}, "", "/admin/pages");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("button", { name: "More actions for About" }));
  await user.click(await screen.findByRole("menuitem", { name: "Edit navigation" }));
  const form = await screen.findByRole("form", { name: "Navigation for About" });
  expect(form).toBeTruthy();
  await user.clear(screen.getByLabelText("Navigation label"));
  await user.type(screen.getByLabelText("Navigation label"), "Our story");
  await user.clear(screen.getByLabelText("Position"));
  await user.type(screen.getByLabelText("Position"), "5");
  await user.click(screen.getByLabelText("Show in navigation"));
  await user.click(screen.getByRole("button", { name: "Save navigation" }));

  await waitFor(() => expect(navigationUpdates).toHaveLength(1));
  expect(navigationUpdates[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/pages/page-4/navigation",
    method: "PATCH",
    body: { show_in_nav: "0", nav_order: "5", nav_label: "Our story", nav_parent_slug: "", expected_updated_at: "v4" },
  });
  await waitFor(() => expect(screen.queryByRole("form", { name: "Navigation for About" })).toBeNull());
});

test("locks a conflicting navigation edit and reloads the page list", async () => {
  navigationConflict = true;
  vi.stubGlobal("Worker", PagesApiWorker);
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
  window.history.replaceState({}, "", "/admin/pages");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("button", { name: "More actions for About" }));
  await user.click(await screen.findByRole("menuitem", { name: "Edit navigation" }));
  await user.clear(await screen.findByLabelText("Navigation label"));
  await user.type(screen.getByLabelText("Navigation label"), "New label");
  await user.click(screen.getByRole("button", { name: "Save navigation" }));

  expect(await screen.findByText("This page changed. Reload the latest list.")).toBeTruthy();
  expect((screen.getByRole("button", { name: "Save navigation" }) as HTMLButtonElement).disabled).toBe(true);
  await user.click(screen.getByRole("button", { name: "Reload pages" }));
  await waitFor(() => expect(screen.queryByRole("form", { name: "Navigation for About" })).toBeNull());
  expect(navigationUpdates).toHaveLength(1);
});

test("keeps navigation edits after a temporary save error and allows a retry", async () => {
  navigationFailure = true;
  vi.stubGlobal("Worker", PagesApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("button", { name: "More actions for About" }));
  await user.click(await screen.findByRole("menuitem", { name: "Edit navigation" }));
  const label = await screen.findByLabelText("Navigation label");
  await user.clear(label);
  await user.type(label, "Our story");
  await user.click(screen.getByRole("button", { name: "Save navigation" }));

  expect(await screen.findByText("Navigation could not be saved.")).toBeTruthy();
  expect((screen.getByLabelText("Navigation label") as HTMLInputElement).value).toBe("Our story");
  navigationFailure = false;
  await user.click(screen.getByRole("button", { name: "Save navigation" }));

  await waitFor(() => expect(navigationUpdates).toHaveLength(2));
  expect(screen.queryByRole("form", { name: "Navigation for About" })).toBeNull();
});

test("recovers a selected page from the trash view", async () => {
  pageStatus = "trash";
  vi.stubGlobal("Worker", PagesApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages?status=trash");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("checkbox", { name: "Select About" }));
  await user.click(screen.getByRole("button", { name: "Recover selected" }));

  await waitFor(() => expect(trashUpdates).toHaveLength(1));
  expect(trashUpdates[0]).toMatchObject({
    path: "/api/v1/admin/pages/batch-trash",
    method: "POST",
    body: { operation: "recover", items: [{ id: "page-4", expected_updated_at: "v4" }] },
  });
  expect(await screen.findByRole("row", { name: /About.*Draft/ })).toBeTruthy();
});

test("requires confirmation before permanently deleting a page from Trash", async () => {
  pageStatus = "trash";
  vi.stubGlobal("Worker", PagesApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages?status=trash");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("button", { name: "More actions for About" }));
  await user.click(await screen.findByRole("menuitem", { name: "Delete permanently" }));
  const confirmation = screen.getByRole("alertdialog", { name: "Delete page permanently?" });
  expect(within(confirmation).getByText("“About” will be permanently deleted.")).toBeTruthy();
  expect(permanentDeletes).toHaveLength(0);
  await user.click(within(confirmation).getByRole("button", { name: "Delete permanently" }));

  await waitFor(() => expect(permanentDeletes).toHaveLength(1));
  expect(permanentDeletes[0]).toMatchObject({
    path: "/api/v1/admin/pages/page-4", method: "DELETE", body: { expected_updated_at: "v4" },
  });
  expect(await screen.findByText("No pages found.")).toBeTruthy();
});

test("quick edits a page and sends its current version", async () => {
  vi.stubGlobal("Worker", PagesApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("button", { name: "Quick Edit" }));
  const form = await screen.findByRole("form", { name: "Quick edit About" });
  await user.clear(within(form).getByLabelText("Title"));
  await user.type(within(form).getByLabelText("Title"), "Company");
  await user.clear(within(form).getByLabelText("Slug"));
  await user.type(within(form).getByLabelText("Slug"), "company");
  await user.selectOptions(within(form).getByRole("combobox", { name: "Status" }), "draft");
  await user.click(within(form).getByRole("button", { name: "Save changes" }));

  await waitFor(() => expect(quickEditUpdates).toHaveLength(1));
  expect(quickEditUpdates[0]).toMatchObject({
    path: "/api/v1/admin/pages/page-4/quick-edit", method: "PATCH",
    body: { title: "Company", slug: "company", status: "draft", expected_updated_at: "v4" },
  });
  expect(await screen.findByRole("row", { name: /Company.*Draft/ })).toBeTruthy();
  expect(screen.queryByRole("form", { name: "Quick edit About" })).toBeNull();
});

test("keeps a page selected when moving it to Trash fails", async () => {
  batchTrashFailure = true;
  vi.stubGlobal("Worker", PagesApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("checkbox", { name: "Select About" }));
  await user.click(screen.getByRole("button", { name: "Move selected to Trash" }));
  await user.click(within(screen.getByRole("alertdialog")).getByRole("button", { name: "Move to Trash" }));

  expect(await screen.findByText("Page trash service is unavailable.")).toBeTruthy();
  expect(trashUpdates).toHaveLength(1);
  expect(screen.getByRole("status").textContent).toContain("1 pages selected");
  expect(await screen.findByRole("row", { name: /About.*Published/ })).toBeTruthy();
});

test("assigns a published top-level page as the current page's parent menu", async () => {
  vi.stubGlobal("Worker", PagesApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  vi.stubGlobal("ResizeObserver", class { observe() {} unobserve() {} disconnect() {} });
  window.history.replaceState({}, "", "/admin/pages");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await user.click(await screen.findByRole("button", { name: "More actions for About" }));
  await user.click(await screen.findByRole("menuitem", { name: "Edit navigation" }));
  await user.click(await screen.findByRole("button", { name: "Parent menu · Top level" }));
  await user.selectOptions(await screen.findByRole("combobox", { name: "Parent menu" }), "resources");
  await user.click(screen.getByRole("button", { name: "Save navigation" }));

  await waitFor(() => expect(navigationUpdates).toHaveLength(1));
  expect(navigationUpdates[0]).toMatchObject({
    path: "/api/v1/admin/pages/page-4/navigation",
    method: "PATCH",
    body: { nav_parent_slug: "resources", expected_updated_at: "v4" },
  });
});
