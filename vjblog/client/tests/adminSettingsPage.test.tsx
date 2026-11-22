// @vitest-environment jsdom
import { cleanup, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };

const settingsRequests: WorkerMessage[] = [];
const homepagePageRequests: string[] = [];
const previewPageRequests: string[] = [];
const defaultSettings = {
  settings_revision: "revision-1",
  site_title: "VJ Blog",
  site_tagline: "",
  site_description: "",
  site_footer_text: "",
  site_about_url: "",
  site_github_url: "",
  site_x_url: "",
  public_theme: "default",
  public_article_page_size: "10",
  public_comment_page_size: "20",
  default_accepting_comments: "0",
  author_display_name: "",
  author_bio: "",
  author_website_url: "",
  author_github_url: "",
  author_x_url: "",
  site_logo_media_id: "0",
  site_favicon_media_id: "0",
  author_avatar_media_id: "0",
  home_page_id: "0",
  navigation_links: "[]",
};
let settings = { ...defaultSettings };
let conflictNextSave = false;
let showPreviewPages = false;
let missingDestination = false;

class SettingsApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    let error: { status: number; code: string; message: string } | undefined;
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path?.startsWith("/api/v1/admin/categories?")) {
      value = { items: [{ id: "9", name: "Design", slug: "design", description: "" }], page: "1", page_size: "20", total_items: "1", total_pages: "1" };
    } else if (message.path?.startsWith("/api/v1/admin/pages?")) {
      homepagePageRequests.push(message.path);
      const pageNumber = new URL(message.path, "http://localhost").searchParams.get("page");
      const page = pageNumber === "2"
        ? { id: "4", title: "About", slug: "about", status: "published", show_in_nav: "1", nav_order: "2", nav_label: "About", nav_parent_slug: "", is_private: "0" }
        : { id: "3", title: "Landing", slug: "landing", status: "published", show_in_nav: "0", nav_order: "1", nav_label: "", nav_parent_slug: "", is_private: "0" };
      value = { items: [page], page: pageNumber ?? "1", page_size: "20", total_items: "21", total_pages: "2" };
    } else if (message.path === "/api/v1/admin/pages/4") {
      value = { page: { id: "4", title: "About", slug: "about", status: "published", show_in_nav: "1", nav_order: "2", nav_label: "About", nav_parent_slug: "", is_private: "0", body_source: "About body", body_html: "<p>About body</p>", excerpt: "", cover_storage_path: "", cover_alt_text: "", cover_mime_type: "" } };
    } else if (message.path === "/api/v1/admin/settings" && message.method === "PATCH") {
      settingsRequests.push(message);
      if (conflictNextSave) {
        conflictNextSave = false;
        settings = { ...settings, site_tagline: "Changed by another editor", settings_revision: "revision-2" };
        error = { status: 409, code: "settings_conflict", message: "Settings changed since the draft was opened." };
      } else {
        const { expected_settings_revision: _revision, ...next } = message.body as Record<string, string>;
        settings = { ...settings, ...next, settings_revision: "revision-3" };
        value = { settings };
      }
    } else if (message.path === "/api/v1/admin/settings") {
      value = { settings };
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
  settingsRequests.length = 0;
  homepagePageRequests.length = 0;
  previewPageRequests.length = 0;
  sessionStorage.clear();
  settings = { ...defaultSettings };
  conflictNextSave = false;
  showPreviewPages = false;
  missingDestination = false;
});

async function renderSettingsPage() {
  vi.stubGlobal("Worker", SettingsApiWorker);
  vi.stubGlobal("ResizeObserver", class {
    observe() {}
    unobserve() {}
    disconnect() {}
  });
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const path = String(input);
    if (missingDestination && path === "/api/posts/missing") {
      return new Response(JSON.stringify({ error: "not_found" }), { status: 404, headers: { "Content-Type": "application/json" } });
    }
    if (path.startsWith("/api/posts?")) previewPageRequests.push(path);
    const payload = path === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : path === "/api/navigation" ? { items: [], links: [] }
        : path.startsWith("/api/posts?")
          ? (() => {
            const page = new URL(path, "http://localhost").searchParams.get("page") ?? "1";
            return showPreviewPages
              ? { items: [{ id: page, slug: `preview-${page}`, title: `Preview article ${page}`, excerpt: "", published_at: "", author_username: "", author_display_name: "", cover_media_id: "0", cover_storage_path: "", cover_alt_text: "", cover_mime_type: "", updated_at: "" }], page, page_size: "10", total_items: "21", total_pages: "3" }
              : { items: [], page: "1", page_size: "10", total_items: "0", total_pages: "1" };
          })()
          : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/settings");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  await screen.findByRole("heading", { name: "Settings" });
  return user;
}

test("persists a settings draft and publishes it with the revision it was based on", async () => {
  const user = await renderSettingsPage();
  const title = screen.getByRole("textbox", { name: "Site title" });
  await user.clear(title);
  await user.type(title, "VJ Blog Journal");

  expect(screen.getByRole("status").textContent).toBe("Unpublished changes");
  expect(sessionStorage.getItem("vjblog.settings-draft.1")).toContain("VJ Blog Journal");
  await user.click(screen.getByRole("button", { name: "Publish settings" }));

  await waitFor(() => expect(settingsRequests).toHaveLength(1));
  expect(settingsRequests[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/settings",
    method: "PATCH",
    body: { site_title: "VJ Blog Journal", expected_settings_revision: "revision-1" },
  });
  expect(await screen.findByText("Settings saved.")).toBeTruthy();
  expect(sessionStorage.getItem("vjblog.settings-draft.1")).toBeNull();
});

test("restores a saved settings draft when the editor is reopened", async () => {
  sessionStorage.setItem("vjblog.settings-draft.1", JSON.stringify({
    form: { ...defaultSettings, site_title: "Recovered title" },
    published: { ...defaultSettings },
  }));
  await renderSettingsPage();

  expect((screen.getByRole("textbox", { name: "Site title" }) as HTMLInputElement).value).toBe("Recovered title");
  expect(screen.getByRole("status").textContent).toBe("Unpublished changes");
  expect(sessionStorage.getItem("vjblog.settings-draft.1")).toContain("Recovered title");
});

test("chooses a category destination for a navigation link", async () => {
  const user = await renderSettingsPage();
  await user.click(screen.getByRole("button", { name: "Add navigation link" }));
  await user.click(screen.getByRole("button", { name: "Choose site content" }));
  expect(await screen.findByRole("button", { name: "Design" })).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Design" }));

  expect((screen.getByRole("textbox", { name: "Label" }) as HTMLInputElement).value).toBe("Design");
  expect((screen.getByRole("textbox", { name: "Destination" }) as HTMLInputElement).value).toBe("/categories/design");
  expect(screen.getByRole("button", { name: "Choose site content" }).getAttribute("aria-expanded")).toBe("false");
});

test("merges local settings edits after a revision conflict and saves against the latest revision", async () => {
  conflictNextSave = true;
  const user = await renderSettingsPage();
  const title = screen.getByRole("textbox", { name: "Site title" });
  await user.clear(title);
  await user.type(title, "Local title");
  await user.click(screen.getByRole("button", { name: "Publish settings" }));

  await waitFor(() => expect(settingsRequests).toHaveLength(1));
  expect(await screen.findByText("Settings were published elsewhere. Load the latest settings before publishing.")).toBeTruthy();
  expect((JSON.parse(sessionStorage.getItem("vjblog.settings-draft.1") ?? "{}")).form.site_title).toBe("Local title");

  await user.click(screen.getByRole("button", { name: "Load latest settings and keep my edits" }));
  await waitFor(() => expect((screen.getByRole("textbox", { name: "Site title" }) as HTMLInputElement).value).toBe("Local title"));
  expect((screen.getByRole("textbox", { name: "Tagline" }) as HTMLInputElement).value).toBe("Changed by another editor");
  await user.click(screen.getByRole("button", { name: "Publish settings" }));

  await waitFor(() => expect(settingsRequests).toHaveLength(2));
  expect(settingsRequests[1]).toMatchObject({
    type: "request", path: "/api/v1/admin/settings", method: "PATCH",
    body: { site_title: "Local title", site_tagline: "Changed by another editor", expected_settings_revision: "revision-2" },
  });
  expect(await screen.findByText("Settings saved.")).toBeTruthy();
});

test("lets an administrator discard a stale settings draft and load the published values", async () => {
  settings = { ...defaultSettings, site_tagline: "Updated elsewhere", settings_revision: "revision-2" };
  sessionStorage.setItem("vjblog.settings-draft.1", JSON.stringify({
    form: { ...defaultSettings, site_title: "Offline title" },
    published: { ...defaultSettings },
  }));
  const user = await renderSettingsPage();

  expect(await screen.findByText("Settings were published elsewhere. Load the latest settings before publishing.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Discard edits and load published settings" }));

  expect((screen.getByRole("textbox", { name: "Site title" }) as HTMLInputElement).value).toBe("VJ Blog");
  expect((screen.getByRole("textbox", { name: "Tagline" }) as HTMLInputElement).value).toBe("Updated elsewhere");
  expect(screen.queryByText("Settings were published elsewhere. Load the latest settings before publishing.")).toBeNull();
});

test("adds a published category as a navigation destination and keeps it in the settings draft", async () => {
  const user = await renderSettingsPage();
  await user.click(screen.getByRole("button", { name: "Add navigation link" }));
  await user.click(screen.getByRole("button", { name: "Choose site content" }));
  await user.click(await screen.findByRole("button", { name: "Design" }));

  const fields = JSON.parse(sessionStorage.getItem("vjblog.settings-draft.1") ?? "{}") as {
    form?: { navigation_links?: string };
  };
  expect(JSON.parse(fields.form?.navigation_links ?? "[]")).toEqual([
    { label: "Design", href: "/categories/design" },
  ]);
  expect((screen.getByRole("textbox", { name: "Destination" }) as HTMLInputElement).value).toBe("/categories/design");

  await user.click(screen.getByRole("button", { name: "Add navigation link" }));
  const newLink = within(screen.getByRole("group", { name: "New navigation link" }));
  await user.type(newLink.getByRole("textbox", { name: "Label" }), "About this blog");
  await user.type(newLink.getByRole("textbox", { name: "Destination" }), "/pages/about");
  await user.click(newLink.getByRole("button", { name: "Move up" }));
  await waitFor(() => {
    const draft = JSON.parse(sessionStorage.getItem("vjblog.settings-draft.1") ?? "{}");
    expect(JSON.parse(draft.form.navigation_links)).toEqual([
      { label: "About this blog", href: "/pages/about" },
      { label: "Design", href: "/categories/design" },
    ]);
  });
});

test("adds a published page from a later navigation destination result page", async () => {
  const user = await renderSettingsPage();
  await user.click(screen.getByRole("button", { name: "Add navigation link" }));
  await user.click(screen.getByRole("button", { name: "Choose site content" }));
  await user.selectOptions(screen.getByRole("combobox", { name: "Destination type" }), "pages");

  expect(await screen.findByRole("button", { name: "Landing" })).toBeTruthy();
  const firstPageRequest = homepagePageRequests.at(-1) ?? "";
  expect(firstPageRequest).toContain("visibility=public");
  await user.click(screen.getByRole("button", { name: "Next" }));
  await user.click(await screen.findByRole("button", { name: "About" }));

  await waitFor(() => {
    const draft = JSON.parse(sessionStorage.getItem("vjblog.settings-draft.1") ?? "{}");
    expect(JSON.parse(draft.form.navigation_links)).toEqual([{ label: "About", href: "/pages/about" }]);
  });
  expect(homepagePageRequests.at(-1)).toContain("page=2");
});

test("imports only eligible links from the selected WordPress menu into the settings draft", async () => {
  const user = await renderSettingsPage();
  await user.click(screen.getByRole("button", { name: "Import links from a WordPress migration report" }));
  const report = {
    menu_review: [
      { menus: ["Primary", "Footer"], source_id: "1", parent_menu_item_id: "", label: "Articles", target_state: "published", target_kind: "post", target_href: "/posts/hello" },
      { menus: ["Primary"], source_id: "2", parent_menu_item_id: "", label: "External", target_state: "external_link", target_kind: "custom", target_href: "https://example.com" },
      { menus: ["Primary"], source_id: "3", parent_menu_item_id: "", label: "Draft page", target_state: "draft", target_kind: "page", target_href: "/pages/draft" },
      { menus: ["Footer"], source_id: "4", parent_menu_item_id: "", label: "Other menu", target_state: "published", target_kind: "post", target_href: "/posts/footer" },
      { menus: ["Primary"], source_id: "5", parent_menu_item_id: "", label: "Unsafe link", target_state: "external_link", target_kind: "custom", target_href: "javascript:alert(1)" },
    ],
  };
  const file = new File([JSON.stringify(report)], "wordpress-migration.json", { type: "application/json" });
  Object.defineProperty(file, "text", { value: async () => JSON.stringify(report) });
  await user.upload(screen.getByLabelText("Migration report"), file);

  expect(await screen.findByText("Review the links before adding them. Nested links require a top-level page in the public navigation.")).toBeTruthy();
  const menuPicker = screen.getByLabelText("WordPress menu");
  await user.selectOptions(menuPicker, "Primary");
  expect(screen.getByText("Draft page · Destination is a draft")).toBeTruthy();
  expect(screen.getByText("Unsafe link · Destination or label needs review")).toBeTruthy();
  expect(screen.getByText("2 links selected. 20 spaces available.")).toBeTruthy();
  const uncheckedLinks = screen.getAllByRole("checkbox");
  expect(uncheckedLinks).toHaveLength(2);
  await user.click(screen.getByRole("checkbox", { name: /External · https:\/\/example\.com/ }));
  expect(screen.getByText("1 links selected. 20 spaces available.")).toBeTruthy();

  await user.click(screen.getByRole("button", { name: "Add links to draft" }));
  await waitFor(() => {
    const draft = JSON.parse(sessionStorage.getItem("vjblog.settings-draft.1") ?? "{}");
    expect(JSON.parse(draft.form.navigation_links)).toEqual([
      { label: "Articles", href: "/posts/hello" },
    ]);
  });
});

test("selects a published homepage from a later result page and can restore the latest-articles default", async () => {
  const user = await renderSettingsPage();
  await user.click(screen.getByRole("button", { name: "Choose published page" }));
  expect(await screen.findByRole("button", { name: "Landing" })).toBeTruthy();
  expect(homepagePageRequests.at(-1)).toContain("status=published");
  expect(homepagePageRequests.at(-1)).toContain("visibility=public");
  expect(homepagePageRequests.at(-1)).toContain("page=1");

  await user.click(screen.getByRole("button", { name: "Next pages" }));
  await user.click(await screen.findByRole("button", { name: "About" }));
  await waitFor(() => expect(JSON.parse(sessionStorage.getItem("vjblog.settings-draft.1") ?? "{}").form.home_page_id).toBe("4"));
  expect(homepagePageRequests.at(-1)).toContain("page=2");
  expect(await screen.findByText("About", { exact: true })).toBeTruthy();
  expect((screen.getByRole("link", { name: "Preview selected page" }) as HTMLAnchorElement).getAttribute("href")).toBe("/pages/about");

  await user.click(screen.getByRole("button", { name: "Use latest articles" }));
  await waitFor(() => expect(sessionStorage.getItem("vjblog.settings-draft.1")).toBeNull());
  expect(screen.getByText("Latest articles")).toBeTruthy();
});

test("paginates article cards in the homepage settings preview", async () => {
  showPreviewPages = true;
  const user = await renderSettingsPage();
  await user.click(screen.getByRole("button", { name: "Preview homepage" }));

  expect(await screen.findByRole("link", { name: "Preview article 1" })).toBeTruthy();
  expect(screen.getByRole("navigation", { name: "Homepage preview pagination" }).textContent).toContain("Page 1 of 3");
  await user.click(screen.getByRole("button", { name: "Next" }));

  expect(await screen.findByRole("link", { name: "Preview article 2" })).toBeTruthy();
  expect(screen.getByRole("navigation", { name: "Homepage preview pagination" }).textContent).toContain("Page 2 of 3");
  expect(previewPageRequests.some((path) => new URL(path, "http://localhost").searchParams.get("page") === "2")).toBe(true);
});

test("hides unavailable destinations from the homepage preview and explains the broken link", async () => {
  missingDestination = true;
  settings = {
    ...settings,
    home_page_id: "4",
    navigation_links: JSON.stringify([{ label: "Missing article", href: "/posts/missing" }]),
  };
  const user = await renderSettingsPage();
  await user.click(screen.getByRole("button", { name: "Preview homepage" }));

  expect(await screen.findByText("These links have a destination or parent unavailable to public readers.")).toBeTruthy();
  expect(screen.getByText(/Destination is unavailable/)).toBeTruthy();
  expect(within(screen.getByRole("navigation", { name: "Navigation preview" })).queryByRole("link", { name: "Missing article" })).toBeNull();
});

