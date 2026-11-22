// @vitest-environment jsdom
import { cleanup, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };
const importRequests: WorkerMessage[] = [];
let sessionRole: "admin" | "editor" = "admin";
let importerEnabled = true;

class WordPressImportsApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: sessionRole, display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/preferences/wordpress-imports") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/plugins/wordpress-importer") {
      value = { enabled: importerEnabled, max_upload_bytes: 1024 * 1024 };
    } else if (message.path?.startsWith("/api/v1/admin/wordpress-imports?")) {
      importRequests.push(message);
      value = {
        items: [
          { source: "legacy", source_id: "41", kind: "post", content_id: "301", source_status: "publish", source_published_at: "2025-04-12 09:00:00", title: "Imported article", current_status: "published" },
          { source: "legacy", source_id: "42", kind: "page", content_id: "302", source_status: "draft", source_published_at: "", title: "Private landing", current_status: "draft" },
          { source: "legacy", source_id: "43", kind: "post", content_id: "0", source_status: "private", source_published_at: "", title: "Removed entry", current_status: "removed" },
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
  importRequests.length = 0;
  sessionRole = "admin";
  importerEnabled = true;
});

async function renderImportsPage(role: "admin" | "editor" = "admin", enabled = true) {
  sessionRole = role;
  importerEnabled = enabled;
  vi.stubGlobal("Worker", WordPressImportsApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/wordpress-imports");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  await screen.findByRole("heading", { name: "WordPress imports" });
  await screen.findByText("Imported article");
  return user;
}

test("links imported posts and pages to their current records and marks removed content", async () => {
  await renderImportsPage();

  const importedPost = screen.getByRole("row", { name: /legacy.*41.*Imported article/ });
  expect(within(importedPost).getByRole("link", { name: "Imported article" }).getAttribute("href")).toBe("/admin/posts/301");
  expect(within(importedPost).getAllByText("Published", { exact: true })).toHaveLength(2);

  const importedPage = screen.getByRole("row", { name: /legacy.*42.*Private landing/ });
  expect(within(importedPage).getByRole("link", { name: "Private landing" }).getAttribute("href")).toBe("/admin/pages/302");

  const removed = screen.getByRole("row", { name: /legacy.*43.*Removed entry/ });
  expect(within(removed).queryByRole("link")).toBeNull();
  expect(within(removed).getAllByText("Removed content").length).toBeGreaterThan(0);
});

test("filters imported content by type and WordPress source status", async () => {
  const user = await renderImportsPage();
  await user.selectOptions(screen.getByLabelText("Content type"), "page");
  await user.selectOptions(screen.getByLabelText("Source status"), "draft");
  await user.click(screen.getByRole("button", { name: "Filter" }));

  await waitFor(() => expect(importRequests.length).toBeGreaterThan(1));
  const requestUrl = new URL(importRequests.at(-1)?.path ?? "", "http://localhost");
  expect(requestUrl.searchParams.get("kind")).toBe("page");
  expect(requestUrl.searchParams.get("status")).toBe("draft");
  expect(requestUrl.searchParams.get("page")).toBe("1");
});

test("shows the importer management link to admins when the plugin is disabled", async () => {
  await renderImportsPage("admin", false);

  expect(await screen.findByText("WordPress importer is disabled.")).toBeTruthy();
  expect(screen.getByRole("link", { name: "Manage WordPress importer in Plugins" }).getAttribute("href"))
    .toBe("/admin/plugins");
});

test("asks non-admin editors to contact an administrator when imports are disabled", async () => {
  await renderImportsPage("editor", false);

  expect(await screen.findByText("WordPress importer is disabled.")).toBeTruthy();
  expect(screen.getByText("Ask an administrator to enable the importer.")).toBeTruthy();
  expect(screen.queryByRole("link", { name: "Manage WordPress importer in Plugins" })).toBeNull();
});
