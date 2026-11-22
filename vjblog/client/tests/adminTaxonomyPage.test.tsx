// @vitest-environment jsdom
import { cleanup, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };
type TaxonomyItem = { id: string; name: string; slug: string; description: string };
const taxonomyRequests: WorkerMessage[] = [];
let terms: TaxonomyItem[] = [];

class TaxonomyApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/preferences/categories" || message.path === "/api/v1/admin/preferences/tags") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/categories" && message.method === "POST") {
      taxonomyRequests.push(message);
      const body = message.body as Omit<TaxonomyItem, "id">;
      const item = { id: "2", ...body, slug: body.slug || body.name.toLowerCase().replaceAll(" ", "-") };
      terms = [...terms, item];
      value = { item };
    } else if (message.path === "/api/v1/admin/categories/2" && message.method === "PATCH") {
      taxonomyRequests.push(message);
      const body = message.body as Omit<TaxonomyItem, "id">;
      terms = terms.map((term) => term.id === "2" ? { id: "2", ...body } : term);
      value = { item: terms.find((term) => term.id === "2") };
    } else if (message.path === "/api/v1/admin/categories/2" && message.method === "DELETE") {
      taxonomyRequests.push(message);
      terms = terms.filter((term) => term.id !== "2");
      value = { ok: true };
    } else if (message.path === "/api/v1/admin/tags" && message.method === "POST") {
      taxonomyRequests.push(message);
      const body = message.body as Omit<TaxonomyItem, "id">;
      const item = { id: "7", ...body, slug: body.slug || body.name.toLowerCase().replaceAll(" ", "-") };
      terms = [...terms, item];
      value = { item };
    } else if (message.path?.startsWith("/api/v1/admin/categories?")) {
      value = { items: terms, page: "1", page_size: "20", total_items: String(terms.length), total_pages: "1" };
    } else if (message.path?.startsWith("/api/v1/admin/tags?")) {
      value = { items: terms, page: "1", page_size: "20", total_items: String(terms.length), total_pages: "1" };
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
  taxonomyRequests.length = 0;
  terms = [];
});

async function renderTaxonomy(kind: "categories" | "tags") {
  vi.stubGlobal("Worker", TaxonomyApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", `/admin/${kind}`);
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  await screen.findByRole("heading", { name: kind === "categories" ? "Categories" : "Tags" });
  return user;
}

test("creates, edits, and confirms deletion of a category through the API", async () => {
  const user = await renderTaxonomy("categories");
  await user.type(screen.getByLabelText("Name"), "VJ Tools");
  await user.type(screen.getByLabelText("Description"), "Compiler and editor articles");
  await user.click(screen.getByRole("button", { name: "Create category" }));

  await waitFor(() => expect(taxonomyRequests).toHaveLength(1));
  expect(taxonomyRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/categories", method: "POST",
    body: { name: "VJ Tools", slug: "", description: "Compiler and editor articles" },
  });
  expect(await screen.findByText("Created VJ Tools.")).toBeTruthy();
  expect(await screen.findByRole("heading", { name: "VJ Tools" })).toBeTruthy();
  expect(screen.getByText("vj-tools")).toBeTruthy();

  const card = screen.getByRole("heading", { name: "VJ Tools" }).closest(".taxonomy-card");
  expect(card).not.toBeNull();
  await user.click(within(card as HTMLElement).getByRole("button", { name: "Edit VJ Tools" }));
  expect(screen.getByRole("heading", { name: "Edit category" })).toBeTruthy();
  await user.clear(screen.getByLabelText("Name"));
  await user.type(screen.getByLabelText("Name"), "VJ Language");
  await user.clear(screen.getByLabelText("Slug"));
  await user.type(screen.getByLabelText("Slug"), "vj-language");
  await user.click(screen.getByRole("button", { name: "Update category" }));

  await waitFor(() => expect(taxonomyRequests).toHaveLength(2));
  expect(taxonomyRequests[1]).toMatchObject({
    type: "request", path: "/api/v1/admin/categories/2", method: "PATCH",
    body: { name: "VJ Language", slug: "vj-language", description: "Compiler and editor articles" },
  });
  expect(await screen.findByText("Updated VJ Language.")).toBeTruthy();
  const updatedCard = screen.getByRole("heading", { name: "VJ Language" }).closest(".taxonomy-card");
  await user.click(within(updatedCard as HTMLElement).getByRole("button", { name: "Delete VJ Language" }));
  expect(screen.getByRole("alertdialog").textContent).toContain("VJ Language will be removed");
  await user.click(screen.getByRole("button", { name: "Delete category" }));

  await waitFor(() => expect(taxonomyRequests).toHaveLength(3));
  expect(taxonomyRequests[2]).toMatchObject({
    type: "request", path: "/api/v1/admin/categories/2", method: "DELETE",
  });
  expect(await screen.findByText("Deleted VJ Language.")).toBeTruthy();
  expect(await screen.findByText("No categories found.")).toBeTruthy();
});

test("creates a tag without rendering category-only description fields", async () => {
  const user = await renderTaxonomy("tags");
  expect(screen.queryByLabelText("Description")).toBeNull();
  await user.type(screen.getByLabelText("Name"), "Release Notes");
  await user.click(screen.getByRole("button", { name: "Create tag" }));

  await waitFor(() => expect(taxonomyRequests).toHaveLength(1));
  expect(taxonomyRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/tags", method: "POST",
    body: { name: "Release Notes", slug: "", description: "" },
  });
  expect(await screen.findByText("Created Release Notes.")).toBeTruthy();
  expect(await screen.findByRole("heading", { name: "Release Notes" })).toBeTruthy();
});

test("cancels a taxonomy edit without sending an update", async () => {
  terms = [{ id: "2", name: "Tools", slug: "tools", description: "Existing category" }];
  const user = await renderTaxonomy("categories");
  const card = (await screen.findByRole("heading", { name: "Tools" })).closest(".taxonomy-card");
  await user.click(within(card as HTMLElement).getByRole("button", { name: "Edit Tools" }));
  await user.clear(screen.getByLabelText("Name"));
  await user.type(screen.getByLabelText("Name"), "Uncommitted name");
  await user.click(screen.getByRole("button", { name: "Cancel edit" }));

  expect(screen.getByRole("heading", { name: "New category" })).toBeTruthy();
  expect((screen.getByLabelText("Name") as HTMLInputElement).value).toBe("");
  expect(taxonomyRequests).toHaveLength(0);
});

test("does not submit a blank required category name", async () => {
  const user = await renderTaxonomy("categories");
  const form = screen.getByRole("form", { name: "New category" });
  expect((within(form).getByLabelText("Name") as HTMLInputElement).required).toBe(true);
  await user.click(screen.getByRole("button", { name: "Create category" }));

  expect(taxonomyRequests).toHaveLength(0);
});
