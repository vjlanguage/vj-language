import { afterEach, expect, test, vi } from "vitest";

type CapturedRequest = {
  id: number;
  type: string;
  path?: string;
  method?: string;
  body?: unknown;
  binary?: boolean;
  multipart?: [string, FormDataEntryValue][];
};

function captureWorkerRequests() {
  const requests: CapturedRequest[] = [];
  class TestWorker extends EventTarget {
    postMessage(message: CapturedRequest) {
      requests.push(message);
      queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
        data: { id: message.id, ok: true, value: {} },
      })));
    }
  }
  vi.stubGlobal("Worker", TestWorker);
  return requests;
}

afterEach(() => {
  vi.unstubAllGlobals();
  vi.resetModules();
});

test("preserves a public post's 404 status when the server error is not JSON", async () => {
  vi.stubGlobal("Worker", class extends EventTarget {});
  const fetch = vi.fn().mockResolvedValue(new Response("Not found", { status: 404 }));
  vi.stubGlobal("fetch", fetch);
  const { ApiError, getPost } = await import("../src/api");

  await expect(getPost("missing/post")).rejects.toMatchObject({
    status: 404, code: "request_failed", message: "VJ Blog API returned 404",
  } satisfies Partial<InstanceType<typeof ApiError>>);
  expect(fetch).toHaveBeenCalledWith("/api/posts/missing%2Fpost", expect.objectContaining({
    credentials: "omit",
  }));
});

test("sends selected comment IDs and their versions to the approval endpoint", async () => {
  const results = [{ id: "42", outcome: "" }];
  const postMessage = vi.fn();
  class TestWorker extends EventTarget {
    postMessage(message: { id: number }) {
      postMessage(message);
      this.dispatchEvent(new MessageEvent("message", { data: {
        id: message.id, ok: true, value: { results },
      } }));
    }
  }
  vi.stubGlobal("Worker", TestWorker);
  const { moderateAdminComments } = await import("../src/api");
  const items = [{ id: "42", expected_version: "7" }];

  await expect(moderateAdminComments("approved", items)).resolves.toEqual({ results });
  expect(postMessage).toHaveBeenCalledExactlyOnceWith({
    id: expect.any(Number), type: "request", path: "/api/v1/admin/comments/moderate",
    method: "PATCH", body: { status: "approved", items },
  });
});

test("routes comment replies and erasure with optimistic versions", async () => {
  const sent: Array<Record<string, unknown>> = [];
  class TestWorker extends EventTarget {
    postMessage(message: Record<string, unknown> & { id: number }) {
      sent.push(message);
      queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
        data: { id: message.id, ok: true, value: {} },
      })));
    }
  }
  vi.stubGlobal("Worker", TestWorker);
  const { eraseAdminComments, replyToAdminComment } = await import("../src/api");

  await replyToAdminComment("parent/42", "Moderator response", ' ["approved",1] ');
  await eraseAdminComments([{ id: "42", expected_version: '["approved",2]' }]);

  expect(sent.map(({ path, method, body }) => ({ path, method, body }))).toEqual([
    {
      path: "/api/v1/admin/comments/parent%2F42/reply",
      method: "POST",
      body: { body: "Moderator response", expected_version: ' ["approved",1] ' },
    },
    {
      path: "/api/v1/admin/comments/erase",
      method: "PATCH",
      body: { items: [{ id: "42", expected_version: '["approved",2]' }] },
    },
  ]);
});

test("routes public comment submission with its reply target and honeypot field", async () => {
  vi.stubGlobal("Worker", class extends EventTarget {});
  const fetch = vi.fn().mockResolvedValue(new Response(JSON.stringify({ status: "pending" }), {
    headers: { "Content-Type": "application/json" },
  }));
  vi.stubGlobal("fetch", fetch);
  const { submitPostComment } = await import("../src/api");

  await expect(submitPostComment("hello/world", {
    author_name: "Reader", body: "A comment", parent_id: "7", website: "",
  })).resolves.toEqual({ status: "pending" });
  expect(fetch).toHaveBeenCalledExactlyOnceWith("/api/posts/hello%2Fworld/comments", expect.objectContaining({
    method: "POST",
    credentials: "omit",
    body: JSON.stringify({ author_name: "Reader", body: "A comment", parent_id: "7", website: "" }),
  }));
  expect(fetch.mock.calls[0][1]).toMatchObject({
    headers: { Accept: "application/json", "Content-Type": "application/json" },
  });
});

test("uses the settings and plugin management endpoints with explicit methods", async () => {
  const sent: Array<Record<string, unknown>> = [];
  class TestWorker extends EventTarget {
    postMessage(message: Record<string, unknown> & { id: number }) {
      sent.push(message);
      queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
        data: { id: message.id, ok: true, value: {} },
      })));
    }
  }
  vi.stubGlobal("Worker", TestWorker);
  const { getAdminSettings, setPluginEnabled, updateAdminSettings } = await import("../src/api");

  await getAdminSettings();
  await updateAdminSettings({ site_title: "Updated" });
  await setPluginEnabled("oss/aliyun", true);

  expect(sent.map(({ path, method, body }) => ({ path, method, body }))).toEqual([
    { path: "/api/v1/admin/settings", method: undefined, body: undefined },
    { path: "/api/v1/admin/settings", method: "PATCH", body: { site_title: "Updated" } },
    { path: "/api/v1/admin/plugins/oss%2Faliyun", method: "PATCH", body: { enabled: true } },
  ]);
});

test("routes review transitions and publication with the version shown in the queue", async () => {
  const sent: Array<Record<string, unknown>> = [];
  class TestWorker extends EventTarget {
    postMessage(message: Record<string, unknown> & { id: number }) {
      sent.push(message);
      queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
        data: { id: message.id, ok: true, value: {} },
      })));
    }
  }
  vi.stubGlobal("Worker", TestWorker);
  const { changePostReview, getPostReviewHistory, publishReviewedPost } = await import("../src/api");

  await changePostReview("post/42", "return", "2026-11-22T02:00:00Z", "Add a source link.");
  await changePostReview("post/42", "approve", "2026-11-22T02:01:00Z");
  await publishReviewedPost("post/42", "2026-11-22T02:02:00Z");
  await getPostReviewHistory("post/42", 3);

  expect(sent.map(({ path, method, body }) => ({ path, method, body }))).toEqual([
    {
      path: "/api/v1/admin/posts/post%2F42/review",
      method: "PATCH",
      body: { action: "return", expected_updated_at: "2026-11-22T02:00:00Z", return_note: "Add a source link." },
    },
    {
      path: "/api/v1/admin/posts/post%2F42/review",
      method: "PATCH",
      body: { action: "approve", expected_updated_at: "2026-11-22T02:01:00Z" },
    },
    {
      path: "/api/v1/admin/posts/post%2F42/review/publish",
      method: "POST",
      body: { expected_updated_at: "2026-11-22T02:02:00Z" },
    },
    { path: "/api/v1/admin/posts/post%2F42/review/history?page=3", method: undefined, body: undefined },
  ]);
});

test("uses a consistent path and version contract for post and page working copies", async () => {
  const sent: Array<Record<string, unknown>> = [];
  class TestWorker extends EventTarget {
    postMessage(message: Record<string, unknown> & { id: number }) {
      sent.push(message);
      queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
        data: { id: message.id, ok: true, value: {} },
      })));
    }
  }
  vi.stubGlobal("Worker", TestWorker);
  const { deleteAdminWorkingCopy, getAdminWorkingCopy, updateAdminWorkingCopy } = await import("../src/api");

  await getAdminWorkingCopy("posts", "");
  await updateAdminWorkingCopy("pages", "page/7", { title: "Unsaved" }, "revision-2");
  await deleteAdminWorkingCopy("pages", "page/7", "revision-3");

  expect(sent.map(({ path, method, body }) => ({ path, method, body }))).toEqual([
    { path: "/api/v1/admin/working-copies/posts/new", method: undefined, body: undefined },
    {
      path: "/api/v1/admin/working-copies/pages/page%2F7",
      method: "PATCH",
      body: { content: { title: "Unsaved" }, version: "revision-2" },
    },
    {
      path: "/api/v1/admin/working-copies/pages/page%2F7",
      method: "DELETE",
      body: { version: "revision-3" },
    },
  ]);
});

test("routes the remaining post, page, transfer, and list-preference mutations", async () => {
  const sent = captureWorkerRequests();
  const {
    changeAdminPageTrash,
    changeAdminPostTrash,
    deleteAdminPage,
    recordWordPressAttachmentTransfer,
    saveAdminListPreference,
    updateAdminPage,
    updateAdminPost,
  } = await import("../src/api");
  const version = "2026-11-22T03:00:00Z";
  const post = { title: "Updated post", expected_updated_at: version };
  const page = { title: "Updated page", expected_updated_at: version };
  const transfer = { source: "wordpress", source_id: "media/7", status: "failed" as const, failure_stage: "download" };

  await updateAdminPost("post/42", post);
  await changeAdminPostTrash("post/42", "trash", version);
  await updateAdminPage("page/7", page);
  await deleteAdminPage("page/7", version);
  await changeAdminPageTrash("page/7", "recover", version);
  await recordWordPressAttachmentTransfer(transfer);
  await saveAdminListPreference("media", "50");

  expect(sent.map(({ path, method, body }) => ({ path, method, body }))).toEqual([
    { path: "/api/v1/admin/posts/post%2F42", method: "PATCH", body: post },
    { path: "/api/v1/admin/posts/post%2F42/trash", method: "POST", body: { expected_updated_at: version } },
    { path: "/api/v1/admin/pages/page%2F7", method: "PATCH", body: page },
    { path: "/api/v1/admin/pages/page%2F7", method: "DELETE", body: { expected_updated_at: version } },
    { path: "/api/v1/admin/pages/page%2F7/recover", method: "POST", body: { expected_updated_at: version } },
    { path: "/api/v1/admin/wordpress-attachment-transfers", method: "POST", body: [transfer] },
    { path: "/api/v1/admin/preferences/media", method: "PATCH", body: { page_size: "50" } },
  ]);
});

test("routes the Markdown template lifecycle with encoded IDs and list filters", async () => {
  const sent = captureWorkerRequests();
  const {
    createMarkdownTemplate,
    deleteMarkdownTemplate,
    getMarkdownTemplate,
    listMarkdownTemplates,
    updateMarkdownTemplate,
  } = await import("../src/api");
  const query = new URLSearchParams({ page: "2", q: "release notes" });
  const current = { name: "Release notes", body_source: "## Release", expected_name: "Old name", expected_body_source: "Old body" };

  await listMarkdownTemplates(query);
  await getMarkdownTemplate("template/7");
  await createMarkdownTemplate("Release notes", "## Release");
  await updateMarkdownTemplate("template/7", current);
  await deleteMarkdownTemplate("template/7", "Release notes", "## Release");

  expect(sent.map(({ path, method, body }) => ({ path, method, body }))).toEqual([
    { path: "/api/v1/admin/templates?page=2&q=release+notes", method: undefined, body: undefined },
    { path: "/api/v1/admin/templates/template%2F7", method: undefined, body: undefined },
    { path: "/api/v1/admin/templates", method: "POST", body: { name: "Release notes", body_source: "## Release" } },
    { path: "/api/v1/admin/templates/template%2F7", method: "PATCH", body: current },
    { path: "/api/v1/admin/templates/template%2F7", method: "DELETE", body: { expected_name: "Release notes", expected_body_source: "## Release" } },
  ]);
});

test("routes private attachments and media operations with the correct transport shapes", async () => {
  const sent = captureWorkerRequests();
  const {
    bulkDeleteAdminMedia,
    deleteAdminMedia,
    deletePrivateAttachment,
    getAdminMedia,
    getPrivateAttachment,
    listPrivateAttachments,
    uploadPrivateAttachment,
  } = await import("../src/api");
  const form = new FormData();
  form.append("file_name", "source.txt");
  form.append("file", new Blob(["source"]), "source.txt");

  await getAdminMedia("media/4");
  await uploadPrivateAttachment("post", "post/42", form);
  await getPrivateAttachment("/api/v1/admin/private-attachments/download/key");
  await listPrivateAttachments("page", "page/7", 3, "source link");
  await deletePrivateAttachment("attachment/9");
  await deleteAdminMedia("media/4");
  await bulkDeleteAdminMedia(["media/4", "media/5"]);

  expect(sent.map(({ path, method, binary, body, multipart }) => ({ path, method, binary, body, multipart }))).toEqual([
    { path: "/api/v1/admin/media/media%2F4/preview", method: undefined, binary: undefined, body: undefined, multipart: undefined },
    {
      path: "/api/v1/admin/private-attachments/post/post%2F42", method: "POST", binary: undefined, body: undefined,
      multipart: [["file_name", "source.txt"], ["file", expect.any(File)]],
    },
    { path: "/api/v1/admin/private-attachments/download/key", method: undefined, binary: true, body: undefined, multipart: undefined },
    { path: "/api/v1/admin/private-attachments/page/page%2F7?page=3&page_size=20&q=source+link", method: undefined, binary: undefined, body: undefined, multipart: undefined },
    { path: "/api/v1/admin/private-attachments/attachment%2F9", method: "DELETE", binary: undefined, body: undefined, multipart: undefined },
    { path: "/api/v1/admin/media/media%2F4", method: "DELETE", binary: undefined, body: undefined, multipart: undefined },
    { path: "/api/v1/admin/media/bulk", method: "POST", binary: undefined, body: { operation: "delete", ids: ["media/4", "media/5"] }, multipart: undefined },
  ]);
});

test("routes media plugin settings, storage checks, and content previews", async () => {
  const sent = captureWorkerRequests();
  const { previewAdminContent, testStoragePlugin, updateMediaPluginSettings } = await import("../src/api");
  const settings = {
    local_enabled: true,
    oss_enabled: true,
    oss_upload_prefix: "vjblog",
    default_media_storage: "oss" as const,
  };

  await updateMediaPluginSettings(settings);
  await testStoragePlugin("oss/aliyun");
  await previewAdminContent("## Preview");

  expect(sent.map(({ path, method, body }) => ({ path, method, body }))).toEqual([
    { path: "/api/v1/admin/plugins", method: "PATCH", body: settings },
    { path: "/api/v1/admin/plugins/oss%2Faliyun/test", method: "POST", body: {} },
    { path: "/api/v1/admin/content/preview", method: "POST", body: { body_source: "## Preview" } },
  ]);
});

test("logout clears the worker session and public feed APIs build escaped queries", async () => {
  const sent = captureWorkerRequests();
  const fetch = vi.fn().mockResolvedValue(new Response(JSON.stringify({ items: [] }), {
    headers: { "Content-Type": "application/json" },
  }));
  vi.stubGlobal("fetch", fetch);
  const { getArchiveMonth, getContentRedirect, getFeed, logout } = await import("../src/api");

  await logout();
  await getContentRedirect("posts", "article/with space");
  await getArchiveMonth("2026", "02", 3);
  await getFeed();

  expect(sent).toMatchObject([{ type: "logout" }]);
  expect(fetch.mock.calls.map(([url]) => url)).toEqual([
    "/api/legacy-redirect?path=%2Fposts%2Farticle%2Fwith+space",
    "/api/archive/2026/02?page=3",
    "/api/feed",
  ]);
});

test("session-end subscribers are notified and can unsubscribe", async () => {
  let worker: TestWorker | undefined;
  class TestWorker extends EventTarget {
    postMessage(message: CapturedRequest) {
      queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
        data: { id: message.id, ok: true, value: { authenticated: true } },
      })));
    }
    constructor() {
      super();
      worker = this;
    }
  }
  vi.stubGlobal("Worker", TestWorker);
  const { getSession, onSessionEnd } = await import("../src/api");
  const listener = vi.fn();
  const unsubscribe = onSessionEnd(listener);

  await expect(getSession()).resolves.toEqual({ authenticated: true });
  worker?.dispatchEvent(new MessageEvent("message", { data: { id: -1, type: "signedOut", ok: true } }));
  expect(listener).toHaveBeenCalledTimes(1);
  worker?.dispatchEvent(new MessageEvent("message", { data: { id: -2, ok: true, value: {} } }));
  unsubscribe();
  worker?.dispatchEvent(new MessageEvent("message", { data: { id: -2, type: "signedOut", ok: true } }));
  expect(listener).toHaveBeenCalledTimes(1);
});

test("rejects a worker post failure and allows later requests to resolve", async () => {
  const failure = new Error("Worker is unavailable");
  let firstRequest = true;
  class TestWorker extends EventTarget {
    postMessage(message: CapturedRequest) {
      if (firstRequest) {
        firstRequest = false;
        throw failure;
      }
      queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
        data: { id: message.id, ok: true, value: { authenticated: false } },
      })));
    }
  }
  vi.stubGlobal("Worker", TestWorker);
  const { getSession } = await import("../src/api");

  await expect(getSession()).rejects.toBe(failure);
  await expect(getSession()).resolves.toEqual({ authenticated: false });
});

test("includes optional focus and body-page query parameters only when supplied", async () => {
  vi.stubGlobal("Worker", class extends EventTarget {});
  const fetch = vi.fn().mockResolvedValue(new Response(JSON.stringify({ items: [] }), {
    headers: { "Content-Type": "application/json" },
  }));
  vi.stubGlobal("fetch", fetch);
  const { getPage, getPostComments } = await import("../src/api");

  await getPostComments("article/42", 2, "comment/7");
  await getPostComments("article/42", 1);
  await getPage("about");
  await getPage("release notes", ["2", "3"]);

  expect(fetch.mock.calls.map(([url]) => url)).toEqual([
    "/api/posts/article%2F42/comments?page=2&focus=comment%2F7",
    "/api/posts/article%2F42/comments?page=1",
    "/api/pages/about",
    "/api/pages/release%20notes?body_page=2&body_page=3",
  ]);
});
