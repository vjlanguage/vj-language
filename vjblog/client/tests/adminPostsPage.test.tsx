// @vitest-environment jsdom
import { cleanup, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };

const batchRequests: WorkerMessage[] = [];
const quickEditRequests: WorkerMessage[] = [];
const discussionRequests: WorkerMessage[] = [];
const deleteRequests: WorkerMessage[] = [];
const statusRequests: WorkerMessage[] = [];
const reviewRequests: WorkerMessage[] = [];
const authorRequests: WorkerMessage[] = [];
const taxonomyRequests: WorkerMessage[] = [];
const columnPreferenceRequests: WorkerMessage[] = [];
const authorTrashRequests: WorkerMessage[] = [];
let postStatus = "draft";
let initialPostStatus = "draft";
let postTitle = "Batch fixture";
let acceptingComments = "1";
let postExists = true;
let reviewState = "";
let quickEditFailure = false;
let batchTrashFailure = false;
let batchTrashResults: { id: string; outcome: string; retryable?: boolean }[] | null = null;
let sessionRole: "admin" | "author" = "admin";
let postAuthorId = "1";
let postAuthorName = "Admin";
let authorSearchEmpty = false;
let hiddenPostColumns = "";
let authorActionFailure: "review" | "trash" | "" = "";

class PostsApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: sessionRole, display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/posts/52/review") {
      reviewRequests.push(message);
      reviewState = (message.body as { action: string }).action;
      value = { ok: true };
    } else if (message.path === "/api/v1/admin/posts/52/trash" || message.path === "/api/v1/admin/posts/52/recover") {
      authorTrashRequests.push(message);
      postStatus = message.path.endsWith("/trash") ? "trash" : "draft";
      value = { ok: true };
    } else if (message.path === "/api/v1/admin/preferences/posts") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/preferences/posts/columns") {
      if (message.method === "PATCH") {
        columnPreferenceRequests.push(message);
        hiddenPostColumns = (message.body as { hidden_columns: string }).hidden_columns;
      }
      value = { hidden_columns: hiddenPostColumns };
    } else if (message.path === "/api/v1/admin/preferences/reviews") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/posts/52/discussion") {
      discussionRequests.push(message);
      acceptingComments = (message.body as { accepting_comments: string }).accepting_comments;
      value = { accepting_comments: acceptingComments };
    } else if (message.path?.startsWith("/api/v1/admin/authors?")) {
      const query = new URLSearchParams(message.path.split("?")[1]);
      const items = authorSearchEmpty && query.get("q") ? [] : [{ id: "2", username: "editor", display_name: "Editor" }];
      value = { items, page: "1", page_size: "20", total_items: String(items.length), total_pages: "1" };
    } else if (message.path?.startsWith("/api/v1/admin/categories?")) {
      value = { items: [{ id: "8", name: "Engineering", slug: "engineering", description: "" }], page: "1", page_size: "20", total_items: "1", total_pages: "1" };
    } else if (message.path?.startsWith("/api/v1/admin/tags?")) {
      value = { items: [{ id: "12", name: "Release", slug: "release", description: "" }], page: "1", page_size: "20", total_items: "1", total_pages: "1" };
    } else if (message.path === "/api/v1/admin/posts/52/author") {
      authorRequests.push(message);
      postAuthorId = String((message.body as { author_id: string }).author_id);
      postAuthorName = "Editor";
      value = { updated_at: "2026-11-22T03:00:00Z" };
    } else if (message.path === "/api/v1/admin/posts/batch-taxonomy") {
      taxonomyRequests.push(message);
      value = { results: [{ id: "52", outcome: "" }] };
    } else if (message.path === "/api/v1/admin/posts/52" && message.method === "DELETE") {
      deleteRequests.push(message);
      postExists = false;
      value = { ok: true };
    } else if (message.path === "/api/v1/admin/posts/batch-status") {
      statusRequests.push(message);
      postStatus = (message.body as { status: string }).status;
      value = { results: [{ id: "52", outcome: "" }] };
    } else if (message.path?.startsWith("/api/v1/admin/reviews?")) {
      value = {
        items: reviewState ? [{
          id: "52", title: postTitle, slug: "batch-fixture", updated_at: "2026-11-22T02:00:00Z",
          state: reviewState, actor: "Admin", changed_at: "2026-11-22 02:00:00", return_note: "",
        }] : [],
        page: "1", page_size: "20", total_items: reviewState ? "1" : "0", total_pages: "1",
      };
    } else if (message.path?.startsWith("/api/v1/admin/posts/batch-trash")) {
      batchRequests.push(message);
      if (!batchTrashResults) postStatus = (message.body as { operation: string }).operation === "trash" ? "trash" : "draft";
      value = { results: batchTrashResults ?? [{ id: "52", outcome: "" }] };
    } else if (message.path === "/api/v1/admin/posts/52/quick-edit") {
      quickEditRequests.push(message);
      if (!quickEditFailure) {
        const body = message.body as { title: string; status: string };
        postTitle = body.title;
        postStatus = body.status;
        value = { id: "52" };
      }
    } else if (message.path?.startsWith("/api/v1/admin/posts?")) {
      value = {
        items: postExists ? [{
          id: "52", title: postTitle, slug: "batch-fixture", status: postStatus,
          updated_at: "2026-11-22T02:00:00Z", accepting_comments: acceptingComments,
          review_state: sessionRole === "author" && reviewState === "submit" ? "submitted" : "",
          author_id: postAuthorId, author_name: postAuthorName, is_private: "0",
        }] : [],
        page: "1", page_size: "20", total_items: postExists ? "1" : "0", total_pages: "1",
        status_counts: { draft: postStatus === "draft" ? "1" : "0", trash: postStatus === "trash" ? "1" : "0" },
      };
    }
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
      data: authorActionFailure === "review" && message.path === "/api/v1/admin/posts/52/review"
        ? { id: message.id, ok: false, error: { status: 503, code: "service_unavailable", message: "Review service is unavailable." } }
        : authorActionFailure === "trash" && (message.path === "/api/v1/admin/posts/52/trash" || message.path === "/api/v1/admin/posts/52/recover")
          ? { id: message.id, ok: false, error: { status: 503, code: "service_unavailable", message: "Trash service is unavailable." } }
        : quickEditFailure && message.path === "/api/v1/admin/posts/52/quick-edit"
        ? { id: message.id, ok: false, error: { status: 409, code: "content_conflict", message: "This post changed. Reload the latest list." } }
        : batchTrashFailure && message.path?.startsWith("/api/v1/admin/posts/batch-trash")
          ? { id: message.id, ok: false, error: { status: 503, code: "service_unavailable", message: "Unable to update selected posts." } }
        : { id: message.id, ok: true, value },
    })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  batchRequests.length = 0;
  quickEditRequests.length = 0;
  discussionRequests.length = 0;
  deleteRequests.length = 0;
  statusRequests.length = 0;
  reviewRequests.length = 0;
  authorRequests.length = 0;
  taxonomyRequests.length = 0;
  columnPreferenceRequests.length = 0;
  authorTrashRequests.length = 0;
  postStatus = initialPostStatus;
  initialPostStatus = "draft";
  postTitle = "Batch fixture";
  acceptingComments = "1";
  postExists = true;
  reviewState = "";
  quickEditFailure = false;
  batchTrashFailure = false;
  batchTrashResults = null;
  sessionRole = "admin";
  postAuthorId = "1";
  postAuthorName = "Admin";
  authorSearchEmpty = false;
  hiddenPostColumns = "";
  authorActionFailure = "";
});

async function renderAdminPostsPage(role: "admin" | "author" = "admin", path = "/admin/posts") {
  sessionRole = role;
  postStatus = initialPostStatus;
  postExists = true;
  reviewState = "";
  vi.stubGlobal("Worker", PostsApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const url = String(input);
    const payload = url === "/api/metadata"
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
  await screen.findByText(postTitle);
  return user;
}

test("selects a post, confirms trash, and updates the list from the batch result", async () => {
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("checkbox", { name: "Select Batch fixture" }));
  await user.click(screen.getByRole("button", { name: "Move selected to Trash" }));
  expect(screen.getByRole("alertdialog").textContent).toContain("1");
  await user.click(screen.getByRole("button", { name: "Move to Trash" }));

  await waitFor(() => expect(batchRequests).toHaveLength(1));
  expect(batchRequests[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/posts/batch-trash",
    method: "POST",
    body: { operation: "trash", items: [{ id: "52", expected_updated_at: "2026-11-22T02:00:00Z" }] },
  });
  expect(await screen.findByText("1 of 1 posts updated.")).toBeTruthy();
  expect(screen.getByRole("row", { name: /Batch fixture.*Trash/ })).toBeTruthy();
});

test("saves a hidden posts table column and applies the preference", async () => {
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("button", { name: "Table columns" }));
  const group = screen.getByRole("group", { name: "Optional columns" });
  await user.click(within(group).getByRole("checkbox", { name: "Status" }));

  await waitFor(() => expect(columnPreferenceRequests).toHaveLength(1));
  expect(columnPreferenceRequests[0]).toMatchObject({
    path: "/api/v1/admin/preferences/posts/columns", method: "PATCH",
    body: { hidden_columns: "Status" },
  });
  await waitFor(() => expect(screen.queryByRole("columnheader", { name: "Status" })).toBeNull());
});

test("recovers selected posts directly from the trash view", async () => {
  initialPostStatus = "trash";
  const user = await renderAdminPostsPage("admin", "/admin/posts?status=trash");
  await user.click(screen.getByRole("checkbox", { name: "Select Batch fixture" }));
  await user.click(screen.getByRole("button", { name: "Recover selected" }));

  await waitFor(() => expect(batchRequests).toHaveLength(1));
  expect(batchRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts/batch-trash",
    method: "POST",
    body: { operation: "recover", items: [{ id: "52", expected_updated_at: "2026-11-22T02:00:00Z" }] },
  });
  expect(await screen.findByRole("row", { name: /Batch fixture.*Draft/ })).toBeTruthy();
});

test("keeps selected posts visible and reports an error when batch trash fails", async () => {
  batchTrashFailure = true;
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("checkbox", { name: "Select Batch fixture" }));
  await user.click(screen.getByRole("button", { name: "Move selected to Trash" }));
  await user.click(within(screen.getByRole("alertdialog")).getByRole("button", { name: "Move to Trash" }));

  expect(await screen.findByText("Unable to update selected posts.")).toBeTruthy();
  expect(screen.getByRole("checkbox", { name: "Select Batch fixture" }).getAttribute("data-state")).toBe("checked");
  expect(batchRequests).toHaveLength(1);
});

test("keeps retryable posts selected after a partial batch trash conflict", async () => {
  batchTrashResults = [{ id: "52", outcome: "This post changed before it could be moved to Trash.", retryable: true }];
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("checkbox", { name: "Select Batch fixture" }));
  await user.click(screen.getByRole("button", { name: "Move selected to Trash" }));
  await user.click(within(screen.getByRole("alertdialog")).getByRole("button", { name: "Move to Trash" }));

  expect(await screen.findByText("0 of 1 posts updated.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Results by post" }));
  expect(screen.getByText("Batch fixture · This post changed before it could be moved to Trash.")).toBeTruthy();
  expect(screen.getByRole("checkbox", { name: "Select Batch fixture" }).getAttribute("data-state")).toBe("checked");
  expect(screen.getByRole("row", { name: /Batch fixture.*Draft/ })).toBeTruthy();
  expect(batchRequests).toHaveLength(1);
});

test("lets an author submit their draft for review against the current version", async () => {
  const user = await renderAdminPostsPage("author");
  expect(await screen.findByRole("heading", { name: "My drafts" })).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Submit for review" }));

  await waitFor(() => expect(reviewRequests).toHaveLength(1));
  expect(reviewRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/posts/52/review", method: "PATCH",
    body: { action: "submit", expected_updated_at: "2026-11-22T02:00:00Z" },
  });
  expect(await screen.findByText("Review: submitted")).toBeTruthy();
  expect(screen.queryByRole("button", { name: "Submit for review" })).toBeNull();
});

test("moves an author's draft to Trash with its current version and offers recovery", async () => {
  const user = await renderAdminPostsPage("author");
  await user.click(screen.getByRole("button", { name: "Move to Trash" }));

  await waitFor(() => expect(authorTrashRequests).toHaveLength(1));
  expect(authorTrashRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts/52/trash", method: "POST",
    body: { expected_updated_at: "2026-11-22T02:00:00Z" },
  });
  expect(await screen.findByText("In Trash")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Recover" }));
  await waitFor(() => expect(authorTrashRequests).toHaveLength(2));
  expect(authorTrashRequests[1]).toMatchObject({ path: "/api/v1/admin/posts/52/recover", method: "POST" });
  expect(await screen.findByRole("button", { name: "Move to Trash" })).toBeTruthy();
});

test("keeps an author's draft available when review submission fails", async () => {
  authorActionFailure = "review";
  const user = await renderAdminPostsPage("author");
  await user.click(screen.getByRole("button", { name: "Submit for review" }));

  expect(await screen.findByText("Review service is unavailable.")).toBeTruthy();
  expect(screen.getByRole("button", { name: "Submit for review" })).toBeTruthy();
  expect(screen.getByRole("link", { name: postTitle })).toBeTruthy();
});

test("redirects an author away from the administrator user-management route", async () => {
  await renderAdminPostsPage("author", "/admin/users");

  expect(await screen.findByRole("heading", { name: "My drafts" })).toBeTruthy();
  await waitFor(() => expect(window.location.pathname).toBe("/admin/posts"));
  expect(screen.queryByText("Only administrators can manage users.")).toBeNull();
});

test("changes the post author from the row actions and refreshes the assignment", async () => {
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("button", { name: "More actions for Batch fixture" }));
  await user.click(screen.getByRole("menuitem", { name: "Change author" }));
  const form = screen.getByRole("form", { name: "Change author for Batch fixture" });
  await user.click(within(form).getByRole("button", { name: "Find author" }));
  await user.click(await screen.findByRole("button", { name: "Editor (@editor)" }));
  await user.click(within(form).getByRole("button", { name: "Save author" }));

  await waitFor(() => expect(authorRequests).toHaveLength(1));
  expect(authorRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts/52/author", method: "PATCH",
    body: { author_id: "2", expected_updated_at: "2026-11-22T02:00:00Z" },
  });
  await waitFor(() => expect(screen.getByText("Editor", { selector: "small" })).toBeTruthy());
  expect(screen.queryByRole("form", { name: "Change author for Batch fixture" })).toBeNull();
});

test("explains when an author search has no assignable results", async () => {
  authorSearchEmpty = true;
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("button", { name: "More actions for Batch fixture" }));
  await user.click(screen.getByRole("menuitem", { name: "Change author" }));
  const form = screen.getByRole("form", { name: "Change author for Batch fixture" });
  await user.click(within(form).getByRole("button", { name: "Find author" }));
  await user.type(within(form).getByRole("searchbox", { name: "Search authors" }), "Nobody");
  await user.click(within(form).getByRole("button", { name: "Search authors" }));

  expect(await within(form).findByText("No authors found.")).toBeTruthy();
  expect(within(form).queryByRole("button", { name: "Editor (@editor)" })).toBeNull();
  expect(authorRequests).toHaveLength(0);
});

test("confirms and applies a category change to selected posts", async () => {
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("checkbox", { name: "Select Batch fixture" }));
  await user.click(screen.getByRole("button", { name: "Change categories or tags" }));
  const taxonomy = screen.getByRole("group", { name: "Batch taxonomy" });
  await user.click(within(taxonomy).getByRole("button", { name: "Find categories" }));
  await user.click(await within(taxonomy).findByLabelText("Engineering"));
  await user.click(within(taxonomy).getByRole("button", { name: "Apply taxonomy" }));

  const confirmation = screen.getByRole("alertdialog");
  expect(taxonomyRequests).toHaveLength(0);
  await user.click(within(confirmation).getByRole("button", { name: "Apply taxonomy" }));

  await waitFor(() => expect(taxonomyRequests).toHaveLength(1));
  expect(taxonomyRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts/batch-taxonomy", method: "PATCH",
    body: { kind: "category", operation: "add", term_id: "8", items: [{ id: "52", expected_updated_at: "2026-11-22T02:00:00Z" }] },
  });
  expect(await screen.findByText("1 of 1 posts updated.")).toBeTruthy();
});

test("removes a selected tag from posts after confirmation", async () => {
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("checkbox", { name: "Select Batch fixture" }));
  await user.click(screen.getByRole("button", { name: "Change categories or tags" }));
  const taxonomy = screen.getByRole("group", { name: "Batch taxonomy" });
  await user.selectOptions(within(taxonomy).getByRole("combobox", { name: "Term type" }), "tag");
  await user.selectOptions(within(taxonomy).getByRole("combobox", { name: "Operation" }), "remove");
  await user.click(within(taxonomy).getByRole("button", { name: "Find tags" }));
  await user.click(await within(taxonomy).findByLabelText("Release"));
  await user.click(within(taxonomy).getByRole("button", { name: "Apply taxonomy" }));

  const confirmation = screen.getByRole("alertdialog");
  expect(confirmation.textContent).toContain("Remove the selected Tag");
  await user.click(within(confirmation).getByRole("button", { name: "Apply taxonomy" }));

  await waitFor(() => expect(taxonomyRequests).toHaveLength(1));
  expect(taxonomyRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts/batch-taxonomy", method: "PATCH",
    body: { kind: "tag", operation: "remove", term_id: "12", items: [{ id: "52", expected_updated_at: "2026-11-22T02:00:00Z" }] },
  });
});

test("quick edits a post and refreshes the row after the versioned save", async () => {
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("button", { name: "Quick Edit" }));
  const form = screen.getByRole("form", { name: "Quick edit Batch fixture" });
  await user.clear(within(form).getByLabelText("Title"));
  await user.type(within(form).getByLabelText("Title"), "Quick edited title");
  await user.click(within(form).getByRole("button", { name: "Save changes" }));

  await waitFor(() => expect(quickEditRequests).toHaveLength(1));
  expect(quickEditRequests[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/posts/52/quick-edit",
    method: "PATCH",
    body: {
      title: "Quick edited title", slug: "batch-fixture", status: "draft",
      expected_updated_at: "2026-11-22T02:00:00Z",
    },
  });
  expect(await screen.findByText("Quick edited title")).toBeTruthy();
  expect(screen.queryByRole("form", { name: "Quick edit Batch fixture" })).toBeNull();
});

test("locks quick edit after a version conflict until the list is reloaded", async () => {
  quickEditFailure = true;
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("button", { name: "Quick Edit" }));
  const form = screen.getByRole("form", { name: "Quick edit Batch fixture" });
  await user.clear(within(form).getByLabelText("Title"));
  await user.type(within(form).getByLabelText("Title"), "Stale title");
  await user.click(within(form).getByRole("button", { name: "Save changes" }));

  expect(await screen.findByText("This post changed. Reload the latest list.")).toBeTruthy();
  expect((within(form).getByRole("button", { name: "Save changes" }) as HTMLButtonElement).disabled).toBe(true);
  expect(quickEditRequests).toHaveLength(1);
  await user.click(within(form).getByRole("button", { name: "Reload list" }));

  expect(screen.queryByRole("form", { name: "Quick edit Batch fixture" })).toBeNull();
  expect(screen.getByText("Batch fixture")).toBeTruthy();
});

test("closes and reopens comments from the row menu with the current discussion state", async () => {
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("button", { name: "More actions for Batch fixture" }));
  await user.click(screen.getByRole("menuitem", { name: "Close comments" }));

  await waitFor(() => expect(discussionRequests).toHaveLength(1));
  expect(discussionRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts/52/discussion",
    method: "PATCH",
    body: { accepting_comments: "0", expected_updated_at: "2026-11-22T02:00:00Z" },
  });

  await user.click(screen.getByRole("button", { name: "More actions for Batch fixture" }));
  await user.click(await screen.findByRole("menuitem", { name: "Open comments" }));
  await waitFor(() => expect(discussionRequests).toHaveLength(2));
  expect(discussionRequests[1]).toMatchObject({
    path: "/api/v1/admin/posts/52/discussion",
    method: "PATCH",
    body: { accepting_comments: "1", expected_updated_at: "2026-11-22T02:00:00Z" },
  });
  await user.click(screen.getByRole("button", { name: "More actions for Batch fixture" }));
  expect(await screen.findByRole("menuitem", { name: "Close comments" })).toBeTruthy();
});

test("requires confirmation before permanently deleting a trashed post", async () => {
  initialPostStatus = "trash";
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("button", { name: "More actions for Batch fixture" }));
  await user.click(screen.getByRole("menuitem", { name: "Delete permanently" }));

  const confirmation = screen.getByRole("alertdialog", { name: "Delete post permanently?" });
  expect(confirmation.textContent).toContain("Batch fixture");
  expect(deleteRequests).toHaveLength(0);

  await user.click(within(confirmation).getByRole("button", { name: "Delete permanently" }));

  await waitFor(() => expect(deleteRequests).toHaveLength(1));
  expect(deleteRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts/52",
    method: "DELETE",
    body: { expected_updated_at: "2026-11-22T02:00:00Z" },
  });
  expect(await screen.findByText("No posts found.")).toBeTruthy();
});

test("confirms the selected publication status and refreshes the post row", async () => {
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("checkbox", { name: "Select Batch fixture" }));
  await user.selectOptions(screen.getByRole("combobox", { name: "Change status" }), "published");
  await user.click(screen.getByRole("button", { name: "Apply status" }));

  const confirmation = screen.getByRole("alertdialog", { name: "Change publication status?" });
  expect(confirmation.textContent).toContain("Published");
  expect(statusRequests).toHaveLength(0);
  await user.click(within(confirmation).getByRole("button", { name: "Change status" }));

  await waitFor(() => expect(statusRequests).toHaveLength(1));
  expect(statusRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts/batch-status",
    method: "PATCH",
    body: { status: "published", items: [{ id: "52", expected_updated_at: "2026-11-22T02:00:00Z" }] },
  });
  expect(await screen.findByText("1 of 1 posts updated.")).toBeTruthy();
  await waitFor(() => expect(screen.getByRole("row", { name: /Batch fixture.*Published/ })).toBeTruthy());
});

test("submits a draft for review with its current version and opens the review queue", async () => {
  const user = await renderAdminPostsPage();
  await user.click(screen.getByRole("button", { name: "More actions for Batch fixture" }));
  await user.click(screen.getByRole("menuitem", { name: "Submit for review" }));

  await waitFor(() => expect(reviewRequests).toHaveLength(1));
  expect(reviewRequests[0]).toMatchObject({
    path: "/api/v1/admin/posts/52/review",
    method: "PATCH",
    body: { action: "submit", expected_updated_at: "2026-11-22T02:00:00Z" },
  });
  expect(await screen.findByRole("heading", { name: "Post reviews" })).toBeTruthy();
  expect(await screen.findByRole("link", { name: "Batch fixture" })).toBeTruthy();
});
