// @vitest-environment jsdom
import { act, cleanup, render, screen, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type CommentSubmission = { author_name: string; body: string; parent_id: string; website: string };
const submissions: CommentSubmission[] = [];
let submissionFailure: { status: number; error: string; message: string } | null = null;
let acceptingComments = true;
let commentsLoadFailures = 0;

class PublicApiWorker extends EventTarget {
  postMessage() {}
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  submissions.length = 0;
  submissionFailure = null;
  acceptingComments = true;
  commentsLoadFailures = 0;
});

async function renderPostWithComments(waitForComment = true) {
  vi.stubGlobal("Worker", PublicApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL, init?: RequestInit) => {
    const path = String(input);
    let payload: unknown = {};
    if (path === "/api/metadata") {
      payload = { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" };
    } else if (path === "/api/navigation") {
      payload = { items: [], links: [] };
    } else if (path === "/api/posts/comment-fixture") {
      payload = { post: {
        id: "7", slug: "comment-fixture", title: "Comment fixture", excerpt: "A test article.",
        published_at: "2026-11-22", author_display_name: "Author", cover_media_id: "0",
        cover_storage_path: "", cover_alt_text: "", cover_mime_type: "",
        body_html: "<p>Article body text.</p><h2 id=\"first-section\">First section</h2><h3 id=\"nested-section\">Nested section</h3>",
        categories: [], tags: [], body_page: "1", body_total_pages: "1",
      } };
    } else if (path === "/api/posts/comment-fixture/comments?page=1" && init?.method !== "POST") {
      if (commentsLoadFailures > 0) {
        commentsLoadFailures -= 1;
        return new Response(JSON.stringify({ error: "temporary", message: "Comments are unavailable." }), {
          status: 503, headers: { "Content-Type": "application/json" },
        });
      }
      payload = {
        items: [{
          id: "24", author_name: "Reader", body: "Original comment", created_at: "2026-11-21 12:00:00 UTC",
          replies: [{ id: "25", author_name: "Moderator", body: "Thanks for reading.", created_at: "2026-11-21 13:00:00 UTC", replies: [] }],
        }],
        page: "1", page_size: "20", total_items: "1", total_pages: "1", accepting_comments: acceptingComments ? "1" : "0",
      };
    } else if (path === "/api/posts/comment-fixture/comments" && init?.method === "POST") {
      submissions.push(JSON.parse(String(init.body)) as CommentSubmission);
      if (submissionFailure) {
        return new Response(JSON.stringify({ error: submissionFailure.error, message: submissionFailure.message }), {
          status: submissionFailure.status, headers: { "Content-Type": "application/json" },
        });
      }
      payload = { status: "pending" };
    }
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({
    matches: false,
    addEventListener: vi.fn(),
    removeEventListener: vi.fn(),
  })));

  window.history.replaceState({}, "", "/posts/comment-fixture");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  if (waitForComment) await screen.findByText("Original comment");
  return user;
}

test("replies to a selected public comment and submits the reply target for moderation", async () => {
  const user = await renderPostWithComments();
  expect(await screen.findByText("Thanks for reading.")).toBeTruthy();
  const outline = screen.getByRole("navigation", { name: "Article outline" });
  expect(within(outline).getByRole("link", { name: "First section" }).getAttribute("href"))
    .toBe("/posts/comment-fixture#first-section");
  expect(within(outline).getByRole("link", { name: "Nested section" }).getAttribute("href"))
    .toBe("/posts/comment-fixture#nested-section");
  const form = screen.getByRole("form", { name: "Leave a comment" });
  await user.click(screen.getByRole("button", { name: "Reply", exact: true }));
  expect(within(form).getByRole("heading", { name: "Reply to Reader", exact: true })).toBeTruthy();

  await user.type(within(form).getByLabelText("Name", { exact: true }), "Reply author");
  await user.type(within(form).getByLabelText("Comment", { exact: true }), "A reply awaiting moderation.");
  await user.click(within(form).getByRole("button", { name: "Submit comment", exact: true }));

  expect(await screen.findByText("Your comment was submitted for moderation.", { exact: true })).toBeTruthy();
  expect(submissions).toEqual([{
    author_name: "Reply author",
    body: "A reply awaiting moderation.",
    parent_id: "24",
    website: "",
  }]);
  expect(within(form).getByRole("heading", { name: "Leave a comment", exact: true })).toBeTruthy();
});

test("cancels a reply and submits the next comment as a top-level comment", async () => {
  const user = await renderPostWithComments();
  const form = screen.getByRole("form", { name: "Leave a comment" });
  await user.click(screen.getByRole("button", { name: "Reply", exact: true }));
  expect(within(form).getByRole("heading", { name: "Reply to Reader", exact: true })).toBeTruthy();
  await user.click(within(form).getByRole("button", { name: "Cancel reply", exact: true }));
  expect(within(form).getByRole("heading", { name: "Leave a comment", exact: true })).toBeTruthy();
  expect(within(form).queryByRole("button", { name: "Cancel reply", exact: true })).toBeNull();

  await user.type(within(form).getByLabelText("Name", { exact: true }), "New thread author");
  await user.type(within(form).getByLabelText("Comment", { exact: true }), "A new top-level comment.");
  await user.click(within(form).getByRole("button", { name: "Submit comment", exact: true }));

  expect(await screen.findByText("Your comment was submitted for moderation.", { exact: true })).toBeTruthy();
  expect(submissions).toEqual([{
    author_name: "New thread author", body: "A new top-level comment.", parent_id: "0", website: "",
  }]);
});

test("shows when discussion is disabled and hides the comment form", async () => {
  acceptingComments = false;
  await renderPostWithComments();

  expect(screen.getByText("Comments are closed for this article.")).toBeTruthy();
  expect(screen.queryByRole("form", { name: "Leave a comment" })).toBeNull();
  expect(screen.queryByRole("button", { name: "Reply", exact: true })).toBeNull();
});

test("reports when discussion is temporarily unavailable", async () => {
  submissionFailure = { status: 503, error: "discussion_unavailable", message: "Comments are temporarily unavailable." };
  const user = await renderPostWithComments();
  const form = screen.getByRole("form", { name: "Leave a comment" });
  await user.type(within(form).getByLabelText("Name", { exact: true }), "Reader");
  await user.type(within(form).getByLabelText("Comment", { exact: true }), "Comment body");
  await user.click(within(form).getByRole("button", { name: "Submit comment", exact: true }));

  expect(await screen.findByText("Comments may be closed, the reply may be unavailable, or this comment may already have been submitted.", { exact: true })).toBeTruthy();
  expect((within(form).getByLabelText("Comment", { exact: true }) as HTMLTextAreaElement).value).toBe("Comment body");
});

test("retries after the comment thread fails to load", async () => {
  commentsLoadFailures = 1;
  const user = await renderPostWithComments(false);

  expect(await screen.findByRole("alert")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Try again" }));

  expect(await screen.findByText("Original comment")).toBeTruthy();
});

test("preserves a comment after a server rejection and lets the reader retry", async () => {
  submissionFailure = { status: 429, error: "rate_limited", message: "Please wait before submitting another comment." };
  const user = await renderPostWithComments();
  const form = screen.getByRole("form", { name: "Leave a comment" });
  const name = within(form).getByLabelText("Name", { exact: true });
  const body = within(form).getByLabelText("Comment", { exact: true });
  await user.type(name, "Careful reader");
  await user.type(body, "Please keep this text while I retry.");
  await user.click(within(form).getByRole("button", { name: "Submit comment", exact: true }));

  expect(await screen.findByText("Please wait before submitting another comment.", { exact: true })).toBeTruthy();
  expect((name as HTMLInputElement).value).toBe("Careful reader");
  expect((body as HTMLTextAreaElement).value).toBe("Please keep this text while I retry.");
  expect(submissions).toHaveLength(1);

  const { default: i18n } = await import("../src/i18n");
  await act(async () => { await i18n.changeLanguage("zh-CN"); });
  expect(screen.getByText("请稍候再提交评论。")).toBeTruthy();
  const timestamp = screen.getByLabelText(i18n.t("commentLink", { name: "Reader" })).querySelector("time");
  expect(timestamp?.getAttribute("datetime")).toBe("2026-11-21T12:00:00.000Z");
  expect(timestamp?.textContent).toContain("2026年11月21日");
  await act(async () => { await i18n.changeLanguage("en"); });

  submissionFailure = null;
  await user.click(within(form).getByRole("button", { name: "Submit comment", exact: true }));
  expect(await screen.findByText("Your comment was submitted for moderation.", { exact: true })).toBeTruthy();
  expect(submissions).toHaveLength(2);
  expect(submissions[1]).toMatchObject({ author_name: "Careful reader", body: "Please keep this text while I retry.", parent_id: "0" });
});
