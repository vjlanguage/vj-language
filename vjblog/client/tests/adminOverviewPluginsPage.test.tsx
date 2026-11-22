// @vitest-environment jsdom
import { cleanup, render, screen, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type Message = { id: number; type: string; path?: string; method?: string; body?: unknown };
const requests: Message[] = [];
const overview = {
  draft_posts: "3", scheduled_posts: "2", pending_comments: "4", failed_uploads: "1",
  uploads_needing_review: "5", failed_publication_runs: "6", failed_attachment_transfers: "7",
  submitted_reviews: "8", approved_reviews: "9",
};
const plugins = {
  contract_version: "1", default_media_storage: "local",
  items: [{ id: "local", name: "Local filesystem", capability: "media-storage", enabled: true,
    ready: true, connection_test: false, toggle_enabled: false }],
};

class AdminDashboardWorker extends EventTarget {
  postMessage(message: Message) {
    requests.push(message);
    let value: unknown = {};
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/overview") value = overview;
    else if (message.path === "/api/v1/admin/plugins") value = plugins;
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", { data: { id: message.id, ok: true, value } })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  requests.length = 0;
});

async function renderAdminRoute(path: string, narrowHeader = false) {
  vi.stubGlobal("Worker", AdminDashboardWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: narrowHeader, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", path);
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  return user;
}

test("shows actionable overview counts and routes each count to its work queue", async () => {
  await renderAdminRoute("/admin");
  expect(await screen.findByRole("heading", { name: "Overview" })).toBeTruthy();
  await screen.findByRole("link", { name: /4 Comments pending moderation/ });
  expect(screen.getByRole("link", { name: /4 Comments pending moderation/ }).getAttribute("href")).toBe("/admin/comments?status=pending");
  expect(screen.getByRole("link", { name: /3 Draft articles/ }).getAttribute("href")).toBe("/admin/posts?status=draft");
  expect(screen.getByRole("link", { name: /7 Failed WordPress attachment transfers/ }).getAttribute("href")).toBe("/admin/wordpress-imports/attachments?status=failed");
  expect(screen.getByRole("link", { name: "Media library" }).getAttribute("href")).toBe("/admin/media");
});

test("loads plugin status and refreshes it from the page action", async () => {
  const user = await renderAdminRoute("/admin/plugins");
  expect(await screen.findByRole("heading", { name: "Plugins" })).toBeTruthy();
  expect(await screen.findByText("Local filesystem")).toBeTruthy();
  expect(requests.filter((request) => request.path === "/api/v1/admin/plugins")).toHaveLength(1);
  await user.click(screen.getByRole("button", { name: "Refresh status" }));
  await vi.waitFor(() => expect(requests.filter((request) => request.path === "/api/v1/admin/plugins")).toHaveLength(2));
});

test("keeps the mobile admin menu open for modified navigation and closes it after a normal selection", async () => {
  const user = await renderAdminRoute("/admin", true);
  const trigger = await screen.findByRole("button", { name: "Admin sections" });
  await user.click(trigger);
  expect(trigger.getAttribute("aria-expanded")).toBe("true");

  const navigation = screen.getByRole("navigation", { name: "Admin sections" });
  const overviewLink = within(navigation).getByRole("link", { name: "Overview" });
  await user.keyboard("{Control>}");
  await user.click(overviewLink);
  await user.keyboard("{/Control}");
  expect(trigger.getAttribute("aria-expanded")).toBe("true");

  await user.click(overviewLink);
  await vi.waitFor(() => expect(trigger.getAttribute("aria-expanded")).toBe("false"));
});
