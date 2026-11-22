// @vitest-environment jsdom
import { cleanup, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };

const moderationRequests: WorkerMessage[] = [];
const eraseRequests: WorkerMessage[] = [];
const replyRequests: WorkerMessage[] = [];
const exportRequests: WorkerMessage[] = [];
let commentStatus = "pending";
let initialCommentStatus = "pending";
let moderationFailure: { status: number; code: string; message: string } | null = null;
let exportFailure = false;
let replyFailure = false;
let sessionRole: "admin" | "author" = "admin";
let moderationResults: { id: string; outcome: string; error?: string; retryable?: boolean }[] | null = null;

class ApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown;
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: sessionRole, role: sessionRole, display_name: sessionRole } };
    } else if (message.path?.startsWith("/api/v1/admin/preferences/comments")) {
      value = { page_size: "20" };
    } else if (message.path?.startsWith("/api/v1/admin/preferences/posts")) {
      value = { page_size: "20" };
    } else if (message.path?.startsWith("/api/v1/admin/posts?")) {
      value = { items: [], page: "1", page_size: "20", total_items: "0", total_pages: "1", status_counts: {} };
    } else if (message.path === "/api/v1/admin/comments/42/reply") {
      replyRequests.push(message);
      value = { status: "approved" };
    } else if (message.path === "/api/v1/admin/comments/export/7") {
      exportRequests.push(message);
      value = { post_id: "7", comments: [{ id: "42", body: "Please approve this comment." }] };
    } else if (message.path?.startsWith("/api/v1/admin/comments/moderate")) {
      moderationRequests.push(message);
      if (!moderationFailure) {
        if (!moderationResults) commentStatus = String((message.body as { status: string }).status);
        value = { results: moderationResults ?? [{ id: "42", outcome: "" }] };
      }
    } else if (message.path === "/api/v1/admin/comments/erase") {
      eraseRequests.push(message);
      value = { results: [{ id: "42", outcome: "" }] };
    } else if (message.path?.startsWith("/api/v1/admin/comments?")) {
      value = {
        items: [{
          id: "42", post_id: "7", post_title: "Moderation fixture", post_slug: "moderation-fixture",
          parent_comment_id: "0", author_name: "Reader", body: "Please approve this comment.",
          status: commentStatus, created_at: "2026-11-22 00:00:00", post_is_public: "1", version: JSON.stringify([commentStatus, 0]),
        }],
        page: "1", page_size: "20", total_items: "1", total_pages: "1",
      };
    } else {
      value = {};
    }
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
      data: moderationFailure && message.path?.startsWith("/api/v1/admin/comments/moderate")
        ? { id: message.id, ok: false, error: moderationFailure }
        : exportFailure && message.path === "/api/v1/admin/comments/export/7"
          ? { id: message.id, ok: false, error: { status: 503, code: "service_unavailable", message: "Comment export is unavailable." } }
        : replyFailure && message.path === "/api/v1/admin/comments/42/reply"
          ? { id: message.id, ok: false, error: { status: 503, code: "service_unavailable", message: "Reply could not be published." } }
        : { id: message.id, ok: true, value },
    })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  moderationRequests.length = 0;
  eraseRequests.length = 0;
  replyRequests.length = 0;
  exportRequests.length = 0;
  commentStatus = initialCommentStatus;
  initialCommentStatus = "pending";
  moderationFailure = null;
  exportFailure = false;
  replyFailure = false;
  sessionRole = "admin";
  moderationResults = null;
});

async function renderCommentsPage(path = "/admin/comments?status=pending", authorRedirect = false) {
  commentStatus = initialCommentStatus;
  vi.stubGlobal("Worker", ApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const url = String(input);
    if (url === "/api/metadata") {
      return new Response(JSON.stringify({ site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }), {
        headers: { "Content-Type": "application/json" },
      });
    }
    return new Response(JSON.stringify({}), { headers: { "Content-Type": "application/json" } });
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
  if (authorRedirect) await screen.findByRole("heading", { name: "My drafts" });
  else await screen.findByText("Please approve this comment.");
  return user;
}

test("the comments page submits the selected comment to approval and refreshes its status", async () => {
  const user = await renderCommentsPage();
  await user.click(screen.getByRole("checkbox", { name: "Select comment 42" }));
  await user.click(screen.getByRole("button", { name: "Approve selected" }));

  await waitFor(() => expect(moderationRequests).toHaveLength(1));
  expect(moderationRequests[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/comments/moderate",
    method: "PATCH",
    body: { status: "approved", items: [{ id: "42", expected_version: '["pending",0]' }] },
  });
  expect(await screen.findByText("1 comment updated.")).toBeTruthy();
  await waitFor(() => expect(screen.getByRole("row", { name: /Reader.*Approved/ })).toBeTruthy());
});

test("clears the old comment selection when the moderation filter scope changes", async () => {
  const user = await renderCommentsPage();
  const checkbox = screen.getByRole("checkbox", { name: "Select comment 42" });
  await user.click(checkbox);
  expect(screen.getByRole("group", { name: "Selected comment actions" })).toBeTruthy();

  await user.type(screen.getByRole("searchbox", { name: "Search" }), "updated scope");
  await user.click(screen.getByRole("button", { name: "Filter" }));

  await waitFor(() => expect(window.location.search).toContain("q=updated+scope"));
  await waitFor(() => expect(screen.queryByRole("group", { name: "Selected comment actions" })).toBeNull());
  expect(screen.getByRole("checkbox", { name: "Select comment 42" }).getAttribute("aria-checked")).toBe("false");
  expect(moderationRequests).toHaveLength(0);
});

test("the row-level approve button submits approval without requiring selection", async () => {
  const user = await renderCommentsPage();
  await user.click(screen.getByRole("button", { name: "Approve comment 42" }));

  await waitFor(() => expect(moderationRequests).toHaveLength(1));
  expect(moderationRequests[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/comments/moderate",
    method: "PATCH",
    body: { status: "approved", items: [{ id: "42", expected_version: '["pending",0]' }] },
  });
  expect(await screen.findByText("1 comment updated.")).toBeTruthy();
  await waitFor(() => expect(screen.getByRole("row", { name: /Reader.*Approved/ })).toBeTruthy());
});

test("redirects authors away from comment moderation to their drafts", async () => {
  sessionRole = "author";
  await renderCommentsPage("/admin/comments?post_id=7&status=pending", true);

  expect(await screen.findByRole("heading", { name: "My drafts" })).toBeTruthy();
  expect(window.location.pathname).toBe("/admin/posts");
  expect(screen.queryByRole("heading", { name: "Comments" })).toBeNull();
  expect(exportRequests).toHaveLength(0);
  expect(eraseRequests).toHaveLength(0);
});

test("keeps a comment pending and selected when approval is rejected", async () => {
  moderationFailure = {
    status: 409,
    code: "comment_conflict",
    message: "This comment changed. Refresh the list and try again.",
  };
  const user = await renderCommentsPage();

  await user.click(screen.getByRole("checkbox", { name: "Select comment 42" }));
  await user.click(screen.getByRole("button", { name: "Approve selected" }));

  expect(await screen.findByText("This comment changed. Refresh the list and try again.")).toBeTruthy();
  expect(screen.getByRole("checkbox", { name: "Select comment 42" }).getAttribute("aria-checked")).toBe("true");
  expect(screen.getByRole("row", { name: /Reader.*Pending/ })).toBeTruthy();
  expect(moderationRequests).toHaveLength(1);
});

test("retains retryable comments and explains partial moderation conflicts", async () => {
  moderationResults = [{ id: "42", outcome: "conflict", error: "comment_conflict", retryable: true }];
  const user = await renderCommentsPage();

  await user.click(screen.getByRole("checkbox", { name: "Select comment 42" }));
  await user.click(screen.getByRole("button", { name: "Approve selected" }));

  expect(await screen.findByText("0 of 1 comments updated. Review the results below.")).toBeTruthy();
  expect(screen.getByText("#42 · Comment changed or was removed. Reload the queue.")).toBeTruthy();
  expect(screen.getByRole("checkbox", { name: "Select comment 42" }).getAttribute("aria-checked")).toBe("true");
});

test("applies the selected spam action with the comment version and refreshes the row", async () => {
  const user = await renderCommentsPage();
  await user.click(screen.getByRole("checkbox", { name: "Select comment 42" }));
  await user.selectOptions(screen.getByRole("combobox", { name: "Moderation action" }), "spam");
  await user.click(screen.getByRole("button", { name: "Apply moderation" }));

  await waitFor(() => expect(moderationRequests).toHaveLength(1));
  expect(moderationRequests[0]).toMatchObject({
    path: "/api/v1/admin/comments/moderate",
    method: "PATCH",
    body: { status: "spam", items: [{ id: "42", expected_version: '["pending",0]' }] },
  });
  expect(await screen.findByText("1 comment updated.")).toBeTruthy();
  await waitFor(() => expect(screen.getByRole("row", { name: /Reader.*Spam/ })).toBeTruthy());
});

test("requires confirmation before erasing selected comment data and sends its current version", async () => {
  const user = await renderCommentsPage();
  await user.click(screen.getByRole("checkbox", { name: "Select comment 42" }));
  await user.click(screen.getByRole("button", { name: "Erase selected comment data" }));

  const confirmation = screen.getByRole("alertdialog", { name: "Erase comment data?" });
  expect(confirmation.textContent).toContain("1");
  expect(eraseRequests).toHaveLength(0);
  await user.click(within(confirmation).getByRole("button", { name: "Erase data" }));

  await waitFor(() => expect(eraseRequests).toHaveLength(1));
  expect(eraseRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/comments/erase", method: "PATCH",
    body: { items: [{ id: "42", expected_version: '["pending",0]' }] },
  });
  expect(await screen.findByText("1 comment updated.")).toBeTruthy();
  expect(screen.queryByRole("alertdialog")).toBeNull();
});

test("publishes a moderator reply against the approved comment version", async () => {
  initialCommentStatus = "approved";
  const user = await renderCommentsPage();
  await user.click(screen.getByRole("button", { name: "Reply" }));
  const form = screen.getByRole("form", { name: "Moderator reply" });
  await user.type(within(form).getByRole("textbox"), "A moderator response.");
  await user.click(within(form).getByRole("button", { name: "Publish reply" }));

  await waitFor(() => expect(replyRequests).toHaveLength(1));
  expect(replyRequests[0]).toMatchObject({
    path: "/api/v1/admin/comments/42/reply",
    method: "POST",
    body: { body: "A moderator response.", expected_version: '["approved",0]' },
  });
  expect(await screen.findByText("Reply published.")).toBeTruthy();
  expect(screen.queryByRole("form", { name: "Moderator reply" })).toBeNull();
});

test("cancels a moderator reply without submitting or retaining its draft", async () => {
  initialCommentStatus = "approved";
  const user = await renderCommentsPage();
  await user.click(screen.getByRole("button", { name: "Reply" }));
  const form = screen.getByRole("form", { name: "Moderator reply" });
  const body = within(form).getByRole("textbox");
  await user.type(body, "Draft reply to discard.");
  expect((within(form).getByRole("button", { name: "Publish reply" }) as HTMLButtonElement).disabled).toBe(false);

  await user.click(within(form).getByRole("button", { name: "Cancel reply" }));
  expect(screen.queryByRole("form", { name: "Moderator reply" })).toBeNull();
  expect(replyRequests).toHaveLength(0);

  await user.click(screen.getByRole("button", { name: "Reply" }));
  expect((within(screen.getByRole("form", { name: "Moderator reply" })).getByRole("textbox") as HTMLTextAreaElement).value).toBe("");
  expect(replyRequests).toHaveLength(0);
});

test("preserves a moderator reply draft when publishing temporarily fails", async () => {
  initialCommentStatus = "approved";
  replyFailure = true;
  const user = await renderCommentsPage();
  await user.click(screen.getByRole("button", { name: "Reply" }));
  const form = screen.getByRole("form", { name: "Moderator reply" });
  const body = within(form).getByRole("textbox");
  await user.type(body, "Please check the linked reference.");
  await user.click(within(form).getByRole("button", { name: "Publish reply" }));

  expect(await screen.findByText("Reply could not be published.")).toBeTruthy();
  expect((body as HTMLTextAreaElement).value).toBe("Please check the linked reference.");
  expect((within(form).getByRole("button", { name: "Publish reply" }) as HTMLButtonElement).disabled).toBe(false);
  expect(replyRequests).toHaveLength(1);
});

test("exports all comments for the filtered post as a downloadable JSON file", async () => {
  const createObjectURL = vi.fn(() => "blob:comment-export");
  const revokeObjectURL = vi.fn();
  class ExportURL extends URL {
    static createObjectURL = createObjectURL;
    static revokeObjectURL = revokeObjectURL;
  }
  vi.stubGlobal("URL", ExportURL);
  let downloadName = "";
  let downloadHref = "";
  const download = vi.spyOn(HTMLAnchorElement.prototype, "click").mockImplementation(function (this: HTMLAnchorElement) {
    downloadName = this.download;
    downloadHref = this.href;
  });
  const user = await renderCommentsPage("/admin/comments?post_id=7&status=pending");

  await user.click(screen.getByRole("button", { name: "Export all comments for post #7" }));

  await waitFor(() => expect(exportRequests).toHaveLength(1));
  expect(exportRequests[0]).toMatchObject({ type: "request", path: "/api/v1/admin/comments/export/7" });
  expect(createObjectURL).toHaveBeenCalledOnce();
  expect(download).toHaveBeenCalledOnce();
  expect(downloadName).toBe("post-7-comments.json");
  expect(downloadHref).toBe("blob:comment-export");
});

test("reports comment export failures and restores the export action", async () => {
  exportFailure = true;
  const user = await renderCommentsPage("/admin/comments?post_id=7&status=pending");

  const exportButton = screen.getByRole("button", { name: "Export all comments for post #7" });
  await user.click(exportButton);

  expect(await screen.findByText("Comment export is unavailable.")).toBeTruthy();
  expect(exportButton.hasAttribute("disabled")).toBe(false);
  expect(exportRequests).toHaveLength(1);
});
