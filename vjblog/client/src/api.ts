import type { ArchiveIndexPayload, ArchivePayload, ArchivePeriod, ArchivePost, FeedPayload, MetadataPayload, PageResponse, PostResponse, PostsPayload, SearchPayload, TaxonomyItem, TaxonomyResponse } from "./api.generated";

export type { ArchiveIndexPayload, ArchivePeriod, ArchivePayload, ArchivePost, FeedPayload, MetadataPayload, Page, PageResponse, Post, PostResponse, PostSummary, PostsPayload, SearchPayload, TaxonomyItem, TaxonomyResponse } from "./api.generated";

const apiBaseUrl = import.meta.env.VITE_API_BASE_URL ?? "";

type WorkerResponse = { type?: "signedOut"; id: number; ok: boolean; value?: unknown; error?: { status: number; code: string; message: string } };
let workerRequestId = 0;
const tokenWorker = new Worker(new URL("./authWorker.ts", import.meta.url), { type: "module" });
const sessionEndListeners = new Set<() => void>();

export function onSessionEnd(listener: () => void): () => void {
  sessionEndListeners.add(listener);
  return () => { sessionEndListeners.delete(listener); };
}

const workerWaiters = new Map<number, { resolve: (value: unknown) => void; reject: (reason: unknown) => void }>();
tokenWorker.addEventListener("message", (event: MessageEvent<WorkerResponse>) => {
  if (event.data.type === "signedOut") {
    for (const listener of sessionEndListeners) listener();
    return;
  }
  const waiter = workerWaiters.get(event.data.id);
  if (!waiter) return;
  workerWaiters.delete(event.data.id);
  if (event.data.ok) waiter.resolve(event.data.value);
  else waiter.reject(event.data.error ?? { status: 0, code: "request_failed", message: "The VJ Blog API is unavailable." });
});

export class ApiError extends Error {
  readonly status: number;
  readonly code: string;

  constructor(status: number, code: string, message: string) {
    super(message);
    this.name = "ApiError";
    this.status = status;
    this.code = code;
  }
}

async function getJson<T>(path: string, body?: Record<string, string>): Promise<T> {
  const response = await fetch(`${apiBaseUrl}${path}`, {
    credentials: "omit",
    cache: "no-store",
    headers: body ? { Accept: "application/json", "Content-Type": "application/json" } : { Accept: "application/json" },
    ...(body && { method: "POST", body: JSON.stringify(body) }),
  });
  let payload: unknown = null;
  try {
    payload = await response.json();
  } catch {
    payload = null;
  }
  if (!response.ok) {
    const errorPayload = payload as { error?: unknown; message?: unknown } | null;
    const code = typeof errorPayload?.error === "string" ? errorPayload.error : "request_failed";
    const message = typeof errorPayload?.message === "string"
      ? errorPayload.message
      : `VJ Blog API returned ${response.status}`;
    throw new ApiError(response.status, code, message);
  }
  return payload as T;
}

function workerCall<T>(message: { type: "login" | "session" | "request" | "logout"; username?: string; password?: string; path?: string; method?: "POST" | "PATCH" | "DELETE"; body?: unknown; binary?: boolean }): Promise<T> {
  const id = workerRequestId + 1;
  workerRequestId = id;
  return new Promise<T>((resolve, reject) => {
    workerWaiters.set(id, { resolve: (value) => resolve(value as T), reject: (reason) => {
      const error = reason as { status?: number; code?: string; message?: string };
      reject(new ApiError(error.status ?? 0, error.code ?? "request_failed", error.message ?? "The VJ Blog API is unavailable."));
    } });
    const { body, ...request } = message;
    try {
      const input = body instanceof FormData ? { multipart: Array.from(body.entries()) } : { body };
      tokenWorker.postMessage({ ...request, ...input, id });
    } catch (error) {
      workerWaiters.delete(id);
      reject(error);
    }
  });
}

export interface AuthUser { id: string; username: string; role: string; display_name: string; }
export interface SessionPayload { authenticated: boolean; user?: AuthUser; }
export interface AdminPost { is_private: string; id: string; title: string; slug: string; excerpt: string; body_source: string; status: string; updated_at: string; published_at: string; cover_media_id: string; seo_title: string; seo_description: string; category_ids: string[]; tag_ids: string[]; accepting_comments: string; }
export interface ListPage<T> {
  items: T[];
  page: string;
  page_size: string;
  total_items: string;
  total_pages: string;
  status_counts?: Record<string, string>;
}
export interface AdminPostPayload { post: AdminPost; }
export interface AdminPage { is_private: string; id: string; title: string; slug: string; excerpt: string; body_source: string; status: string; show_in_nav: string; nav_order: string; nav_label: string; cover_media_id: string; seo_title: string; seo_description: string; updated_at: string; }
export interface AdminPagePayload { page: AdminPage; }
export interface AdminTaxonomy { id: string; name: string; slug: string; description: string; }
export interface AdminMedia { id: string; original_name: string; storage_path: string; mime_type: string; size_bytes: string; alt_text: string; caption: string; }
export interface AdminMediaUploadPayload { media: (AdminMedia & { storage_provider: MediaStorageProvider })[]; reused?: boolean; }
export interface AdminSettingsPayload { settings: Record<string, string>; }

export async function getSession(): Promise<SessionPayload> {
  return workerCall<SessionPayload>({ type: "session" });
}

export async function login(username: string, password: string): Promise<SessionPayload> {
  return workerCall<SessionPayload>({ type: "login", username, password });
}

export async function logout(): Promise<void> { await workerCall<unknown>({ type: "logout" }); }
export interface AdminComment {
  id: string;
  post_id: string;
  post_title: string;
  post_slug: string;
  parent_comment_id: string;
  author_name: string;
  body: string;
  status: string;
  created_at: string;
  post_is_public: string;
  version: string;
}

export function replyToAdminComment(id: string, body: string, version: string): Promise<{ status: "approved" }> {
  return workerCall({ type: "request", path: `/api/v1/admin/comments/${encodeURIComponent(id)}/reply`,
    method: "POST", body: { body, expected_version: version } });
}

export function exportAdminPostComments(postId: string): Promise<Record<string, unknown>> {
  return workerCall({ type: "request", path: `/api/v1/admin/comments/export/${encodeURIComponent(postId)}` });
}

export function moderateAdminComments(status: string, items: { id: string; expected_version: string }[]):
  Promise<{ results: ContentBatchOutcome[] }> {
  return workerCall({ type: "request", path: "/api/v1/admin/comments/moderate", method: "PATCH", body: { status, items } });
}

export function eraseAdminComments(items: { id: string; expected_version: string }[]):
  Promise<{ results: ContentBatchOutcome[] }> {
  return workerCall({ type: "request", path: "/api/v1/admin/comments/erase", method: "PATCH", body: { items } });
}

export function listAdminAuthors(query: URLSearchParams): Promise<ListPage<Pick<AuthUser, "id" | "username" | "display_name">>> {
  return workerCall({ type: "request", path: `/api/v1/admin/authors?${query}` });
}

export function resetAdminUserPassword(id: string, passwordHash: string): Promise<Record<string, never>> {
  return workerCall({ type: "request", path: `/api/v1/admin/users/${encodeURIComponent(id)}/password`,
    method: "PATCH", body: { password_hash: passwordHash } });
}

export function setAdminUserRole(id: string, role: string, expectedRole: string): Promise<Record<string, never>> {
  return workerCall({ type: "request", path: `/api/v1/admin/users/${encodeURIComponent(id)}/role`,
    method: "PATCH", body: { role, expected_role: expectedRole } });
}

export function setAdminUserActive(id: string, active: boolean): Promise<Record<string, never>> {
  return workerCall({ type: "request", path: `/api/v1/admin/users/${encodeURIComponent(id)}/active`,
    method: "PATCH", body: { is_active: active ? "1" : "0" } });
}

export function createAdminUser(input: { username: string; display_name: string; role: string; password_hash: string }): Promise<Record<string, never>> {
  return workerCall({ type: "request", path: "/api/v1/admin/users", method: "POST", body: input });
}

export function recordWordPressAttachmentTransfer(entry: {
  source: string; source_id: string; status: "uploaded" | "already_imported" | "failed"; failure_stage: string;
}): Promise<Record<string, never>> {
  return workerCall({ type: "request", path: "/api/v1/admin/wordpress-attachment-transfers", method: "POST", body: [entry] });
}

export function retryAdminPublication(): Promise<{ status: "ok" | "error"; published_count: number; message: string }> {
  return workerCall({ type: "request", path: "/api/v1/admin/publication-runs/retry", method: "POST" });
}

export function runAdminOssCleanup(): Promise<{ ok: boolean; queue_remaining: string; queue_failed: string }> {
  return workerCall({ type: "request", path: "/api/v1/admin/oss-cleanup", method: "POST", body: {} });
}

export function retryAdminOssCleanup(objectKey: string): Promise<{ ok: boolean }> {
  return workerCall({ type: "request", path: "/api/v1/admin/oss-cleanup/retry", method: "POST", body: { object_key: objectKey } });
}

interface AdminListItems {
  "oss-cleanup": { object_key: string; state: "queued" | "expired"; expired_at: string; failed_at: string };
  "media-upload-history": { id: string; original_name: string; provider: string; outcome: string; media_id: string; created_at: string };
  "wordpress-attachment-transfers": { source: string; source_id: string; status: "uploaded" | "already_imported" | "failed";
    failure_stage: string; updated_at: string };
  "wordpress-imports": { source: string; source_id: string; kind: "post" | "page"; content_id: string;
    source_status: string; source_published_at: string; title: string; current_status: string };
  "publication-runs": { id: string; status: "ok" | "error"; published_count: string; message: string; created_at: string };
  reviews: { id: string; title: string; slug: string; updated_at: string;
    state: "submitted" | "returned" | "approved" | "changed"; actor: string; changed_at: string; return_note: string };
  activity: {
    kind: "post" | "page"; revision_id: string; content_id: string; title: string;
    status: string; previous_status: string; actor: string; created_at: string;
  };
  comments: AdminComment;
  users: AuthUser & { is_active: string; created_at: string };
  posts: Pick<AdminPost, "id" | "title" | "slug" | "status" | "updated_at"> & { accepting_comments: string; review_state: string; author_id: string; author_name: string; is_private: string };
  pages: Pick<AdminPage, "id" | "title" | "slug" | "status" | "updated_at" | "show_in_nav" | "nav_order" | "nav_label" | "is_private"> & { nav_parent_slug: string };
  categories: AdminTaxonomy;
  tags: AdminTaxonomy;
  media: AdminMedia & { storage_provider: string; created_at: string; reference_status?: "referenced" | "revision_only" | "no_current_reference" };
}

export function changePostReview(id: string, action: "submit" | "return" | "approve", updatedAt: string, returnNote = ""): Promise<{ ok: boolean }> {
  return workerCall({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}/review`,
    method: "PATCH", body: { action, expected_updated_at: updatedAt, ...(returnNote ? { return_note: returnNote } : {}) } });
}

export function publishReviewedPost(id: string, updatedAt: string): Promise<{ id: string }> {
  return workerCall({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}/review/publish`,
    method: "POST", body: { expected_updated_at: updatedAt } });
}

export function getPostReviewHistory(id: string, page: number): Promise<ListPage<{
  id: string; post_version: string; state: string; actor: string; changed_at: string; return_note: string;
}>> {
  return workerCall({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}/review/history?page=${page}` });
}

export function listAdminCollection<K extends keyof AdminListItems>(
  collection: K, query: URLSearchParams,
): Promise<ListPage<AdminListItems[K]>> {
  return workerCall({ type: "request", path: `/api/v1/admin/${collection}?${query}` });
}
export function listMarkdownTemplates(query: URLSearchParams): Promise<ListPage<{ id: string; name: string }>> {
  return workerCall({ type: "request", path: `/api/v1/admin/templates?${query}` });
}

export function getMarkdownTemplate(id: string): Promise<{ id: string; name: string; body_source: string }> {
  return workerCall({ type: "request", path: `/api/v1/admin/templates/${encodeURIComponent(id)}` });
}

export function updateMarkdownTemplate(id: string, input: {
  name: string; body_source: string; expected_name: string; expected_body_source: string;
}): Promise<{ id: string }> {
  return workerCall({ type: "request", path: `/api/v1/admin/templates/${encodeURIComponent(id)}`,
    method: "PATCH", body: input });
}

export function deleteMarkdownTemplate(id: string, name: string, bodySource: string): Promise<{ ok: boolean }> {
  return workerCall({ type: "request", path: `/api/v1/admin/templates/${encodeURIComponent(id)}`, method: "DELETE",
    body: { expected_name: name, expected_body_source: bodySource } });
}

export function createMarkdownTemplate(name: string, bodySource: string): Promise<{ id: string }> {
  return workerCall({ type: "request", path: "/api/v1/admin/templates", method: "POST",
    body: { name, body_source: bodySource } });
}
export function getAdminListPreference(collection: keyof AdminListItems): Promise<{ page_size: string }> {
  return workerCall({ type: "request", path: `/api/v1/admin/preferences/${collection}` });
}

export function saveAdminListPreference(collection: keyof AdminListItems, pageSize: string): Promise<{ page_size: string }> {
  return workerCall({
    type: "request", path: `/api/v1/admin/preferences/${collection}`,
    method: "PATCH", body: { page_size: pageSize },
  });
}
export function adminColumnPreference(collection: "posts" | "pages" | "media", hiddenColumns?: string): Promise<{ hidden_columns: string }> {
  const path = `/api/v1/admin/preferences/${collection}/columns`;
  return hiddenColumns === undefined
    ? workerCall({ type: "request", path })
    : workerCall({ type: "request", path, method: "PATCH", body: { hidden_columns: hiddenColumns } });
}

export function adminMediaView(view?: "grid" | "list"): Promise<{ media_view: "grid" | "list" }> {
  const path = "/api/v1/admin/preferences/media/view";
  return view === undefined
    ? workerCall({ type: "request", path })
    : workerCall({ type: "request", path, method: "PATCH", body: { media_view: view } });
}

export type ContentBatchOutcome = { id: string; outcome: string; error?: string; retryable?: boolean };

export function batchAdminContentTrash(collection: "posts" | "pages", operation: "trash" | "recover", items: { id: string; expected_updated_at: string }[],
): Promise<{ results: ContentBatchOutcome[] }> {
  return workerCall({ type: "request", path: `/api/v1/admin/${collection}/batch-trash`, method: "POST", body: { operation, items } });
}

export function batchAdminPostTaxonomy(kind: "category" | "tag", operation: "add" | "remove", termId: string,
  items: { id: string; expected_updated_at: string }[],
): Promise<{ results: ContentBatchOutcome[] }> {
  return workerCall({ type: "request", path: "/api/v1/admin/posts/batch-taxonomy", method: "PATCH",
    body: { kind, operation, term_id: termId, items } });
}

export function batchAdminContentStatus(collection: "posts" | "pages", status: string,
  items: { id: string; expected_updated_at: string }[],
): Promise<{ results: ContentBatchOutcome[] }> {
  return workerCall({ type: "request", path: `/api/v1/admin/${collection}/batch-status`, method: "PATCH", body: { status, items } });
}

export function updateAdminPageNavigation(id: string,
  input: { show_in_nav: string; nav_order: string; nav_label: string; nav_parent_slug: string; expected_updated_at: string },
): Promise<{ id: string }> {
  return workerCall({ type: "request", path: `/api/v1/admin/pages/${encodeURIComponent(id)}/navigation`, method: "PATCH", body: input });
}

export function quickEditAdminContent(collection: "posts" | "pages", id: string,
  input: { title: string; slug: string; status: string; expected_updated_at: string }
    | { mode: "status"; status: string; expected_updated_at: string },
): Promise<{ id: string }> {
  return workerCall({ type: "request", path: `/api/v1/admin/${collection}/${encodeURIComponent(id)}/quick-edit`, method: "PATCH", body: input });
}

export function setAdminPostAuthor(id: string, authorId: string, version: string): Promise<{ updated_at: string }> {
  return workerCall({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}/author`,
    method: "PATCH", body: { author_id: authorId, expected_updated_at: version } });
}
export function getAdminPost(id: string): Promise<{ post: AdminPost & Pick<PostResponse["post"], "body_html" | "cover_storage_path" | "cover_alt_text" | "cover_mime_type"> }> { return workerCall({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}` }); }
export function createAdminPost(input: Record<string, unknown>): Promise<AdminPostPayload> { return workerCall<AdminPostPayload>({ type: "request", path: "/api/v1/admin/posts", method: "POST", body: input }); }
export function updateAdminPost(id: string, input: Record<string, unknown>): Promise<AdminPostPayload> { return workerCall<AdminPostPayload>({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}`, method: "PATCH", body: input }); }
export function deleteAdminPost(id: string, updatedAt: string): Promise<{ ok: boolean }> {
  return workerCall({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}`,
    method: "DELETE", body: { expected_updated_at: updatedAt } });
}
export function changeAdminPostTrash(id: string, action: "trash" | "recover", updatedAt: string): Promise<unknown> {
  return workerCall({
    type: "request",
    path: `/api/v1/admin/posts/${encodeURIComponent(id)}/${action}`,
    method: "POST",
    body: { expected_updated_at: updatedAt },
  });
}
export interface AdminRevision {
  id: string;
  title: string;
  slug: string;
  excerpt: string;
  status: string;
  created_at: string;
  editor_display_name: string;
  body_source: string;
}
export function listAdminRevisions(kind: "posts" | "pages", id: string, page: number): Promise<ListPage<Omit<AdminRevision, "body_source">>> {
  return workerCall({ type: "request", path: `/api/v1/admin/${kind}/${encodeURIComponent(id)}/revisions?page=${page}&page_size=20` });
}
export function getAdminRevision(kind: "posts" | "pages", id: string, revisionId: string): Promise<{ item: AdminRevision }> {
  return workerCall({ type: "request", path: `/api/v1/admin/${kind}/${encodeURIComponent(id)}/revisions/${encodeURIComponent(revisionId)}` });
}
export function restoreAdminRevision(kind: "posts" | "pages", id: string, revisionId: string, updatedAt: string): Promise<unknown> {
  return workerCall({
    type: "request",
    path: `/api/v1/admin/${kind}/${encodeURIComponent(id)}/revisions/${encodeURIComponent(revisionId)}/restore`,
    method: "POST",
    body: { expected_updated_at: updatedAt },
  });
}
export function getAdminPage(id: string): Promise<{ page: AdminPage & Pick<PageResponse["page"], "body_html" | "cover_storage_path" | "cover_alt_text" | "cover_mime_type"> }> {
  return workerCall({ type: "request", path: `/api/v1/admin/pages/${encodeURIComponent(id)}` });
}
export function createAdminPage(input: Record<string, unknown>): Promise<AdminPagePayload> { return workerCall<AdminPagePayload>({ type: "request", path: "/api/v1/admin/pages", method: "POST", body: input }); }
export function updateAdminPage(id: string, input: Record<string, unknown>): Promise<AdminPagePayload> { return workerCall<AdminPagePayload>({ type: "request", path: `/api/v1/admin/pages/${encodeURIComponent(id)}`, method: "PATCH", body: input }); }
export function deleteAdminPage(id: string, updatedAt: string): Promise<{ ok: boolean }> {
  return workerCall({ type: "request", path: `/api/v1/admin/pages/${encodeURIComponent(id)}`,
    method: "DELETE", body: { expected_updated_at: updatedAt } });
}
export function changeAdminPageTrash(id: string, action: "trash" | "recover", updatedAt: string): Promise<{ id: string }> {
  return workerCall({ type: "request", path: `/api/v1/admin/pages/${encodeURIComponent(id)}/${action}`,
    method: "POST", body: { expected_updated_at: updatedAt } });
}
export function createAdminTaxonomy(kind: "categories" | "tags", input: Record<string, unknown>): Promise<{ item: AdminTaxonomy }> { return workerCall<{ item: AdminTaxonomy }>({ type: "request", path: `/api/v1/admin/${kind}`, method: "POST", body: input }); }
export function updateAdminTaxonomy(kind: "categories" | "tags", id: string, input: Record<string, unknown>): Promise<{ item: AdminTaxonomy }> { return workerCall<{ item: AdminTaxonomy }>({ type: "request", path: `/api/v1/admin/${kind}/${encodeURIComponent(id)}`, method: "PATCH", body: input }); }
export function deleteAdminTaxonomy(kind: "categories" | "tags", id: string): Promise<{ ok: boolean }> { return workerCall<{ ok: boolean }>({ type: "request", path: `/api/v1/admin/${kind}/${encodeURIComponent(id)}`, method: "DELETE" }); }
export function listAdminMediaReferences(id: string, page: number): Promise<ListPage<{
  kind: "post" | "page" | "post_history" | "page_history" | "profile" | "setting" | "working_copy" | "template"; id: string; label: string; state: string;
}>> {
  return workerCall({ type: "request", path: `/api/v1/admin/media/${encodeURIComponent(id)}/references?page=${page}&page_size=20` });
}

export function getAdminMedia(id: string): Promise<{ media: AdminMedia }> {
  return workerCall({ type: "request", path: `/api/v1/admin/media/${encodeURIComponent(id)}/preview` });
}
export function uploadAdminMedia(form: FormData): Promise<AdminMediaUploadPayload> { return workerCall<AdminMediaUploadPayload>({ type: "request", path: "/api/v1/admin/media", method: "POST", body: form }); }
export function uploadPrivateAttachment(kind: "post" | "page", id: string, form: FormData): Promise<{ id: string; storage_path: string; mime_type: string }> {
  return workerCall({ type: "request", path: `/api/v1/admin/private-attachments/${kind}/${encodeURIComponent(id)}`, method: "POST", body: form });
}
export function getPrivateAttachment(path: string): Promise<Blob> {
  return workerCall({ type: "request", path, binary: true });
}
export function listPrivateAttachments(kind: "post" | "page", id: string, page: number, search = ""): Promise<ListPage<{
  id: string; original_name: string; mime_type: string; size_bytes: string; storage_path: string;
}>> {
  const query = new URLSearchParams({ page: String(page), page_size: "20" });
  if (search) query.set("q", search);
  return workerCall({ type: "request", path: `/api/v1/admin/private-attachments/${kind}/${encodeURIComponent(id)}?${query}` });
}
export function deletePrivateAttachment(id: string): Promise<{ ok: boolean }> {
  return workerCall({ type: "request", path: `/api/v1/admin/private-attachments/${encodeURIComponent(id)}`, method: "DELETE" });
}
export function updateAdminMedia(id: string, input: Record<string, unknown> | FormData): Promise<{ media: AdminMedia }> { return workerCall<{ media: AdminMedia }>({ type: "request", path: `/api/v1/admin/media/${encodeURIComponent(id)}`, method: "PATCH", body: input }); }
export function deleteAdminMedia(id: string): Promise<{ ok: boolean }> { return workerCall<{ ok: boolean }>({ type: "request", path: `/api/v1/admin/media/${encodeURIComponent(id)}`, method: "DELETE" }); }
export interface AdminMediaBulkResult {
  ok: boolean;
  results: { id: string; status: "updated" | "deleted" | "not_found" | "referenced" | "failed" }[];
}
export function bulkUpdateAdminMedia(ids: string[], altText: string): Promise<AdminMediaBulkResult> { return workerCall<AdminMediaBulkResult>({ type: "request", path: "/api/v1/admin/media/bulk", method: "POST", body: { operation: "update_alt_text", ids, alt_text: altText } }); }
export function bulkDeleteAdminMedia(ids: string[]): Promise<AdminMediaBulkResult> { return workerCall<AdminMediaBulkResult>({ type: "request", path: "/api/v1/admin/media/bulk", method: "POST", body: { operation: "delete", ids } }); }
export function getAdminOverview(): Promise<{
  draft_posts: string; scheduled_posts: string; pending_comments: string; failed_uploads: string;
  uploads_needing_review: string;
  failed_publication_runs: string;
  failed_attachment_transfers: string;
  submitted_reviews: string; approved_reviews: string;
}> {
  return workerCall({ type: "request", path: "/api/v1/admin/overview" });
}
export function getAdminSettings(): Promise<AdminSettingsPayload> { return workerCall<AdminSettingsPayload>({ type: "request", path: "/api/v1/admin/settings" }); }
export function updateAdminSettings(input: Record<string, unknown>): Promise<AdminSettingsPayload> { return workerCall<AdminSettingsPayload>({ type: "request", path: "/api/v1/admin/settings", method: "PATCH", body: input }); }

export function listPosts(page = 1, limit?: number): Promise<PostsPayload> {
  const query = new URLSearchParams({ page: String(page) });
  if (limit !== undefined) query.set("limit", String(limit));
  return getJson<PostsPayload>(`/api/posts?${query}`);
}

export function getPost(slug: string, bodyPages: string[] = []): Promise<PostResponse> {
  return getJson<PostResponse>(`/api/posts/${encodeURIComponent(slug)}${bodyPages.length ? `?${new URLSearchParams(bodyPages.map((page) => ["body_page", page])).toString()}` : ""}`);
}

export interface PostEngagement { views: string; likes: string; liked_by_visitor: boolean; }

const engagementVisitorKey = "vjblog.engagement.visitor";

async function engagementVisitor(): Promise<string> {
  const saved = window.localStorage.getItem(engagementVisitorKey);
  if (saved) return saved;
  const session = await getJson<{ visitor_token: string }>("/api/engagement/session", {});
  window.localStorage.setItem(engagementVisitorKey, session.visitor_token);
  return session.visitor_token;
}

export async function recordPostView(slug: string): Promise<PostEngagement> {
  const visitor_token = await engagementVisitor();
  return getJson(`/api/posts/${encodeURIComponent(slug)}/engagement`, { action: "view", visitor_token });
}

export async function getPostEngagement(slug: string): Promise<PostEngagement> {
  const visitor_token = await engagementVisitor();
  return getJson(`/api/posts/${encodeURIComponent(slug)}/engagement?${new URLSearchParams({ visitor_token })}`);
}

export async function setPostLiked(slug: string, liked: boolean): Promise<PostEngagement> {
  const visitor_token = await engagementVisitor();
  return getJson(`/api/posts/${encodeURIComponent(slug)}/engagement`, { action: liked ? "like" : "unlike", visitor_token });
}

export function getContentRedirect(collection: "posts" | "pages", slug: string): Promise<{ kind: "post" | "page"; slug: string }> {
  const query = new URLSearchParams({ path: `/${collection}/${slug}` });
  return getJson(`/api/legacy-redirect?${query}`);
}

export interface PublicComment {
  id: string;
  author_name: string;
  body: string;
  created_at: string;
}

export function getPostComments(slug: string, page: number, focus?: string): Promise<ListPage<PublicComment & { replies: PublicComment[] }> & { accepting_comments: string }> {
  const query = new URLSearchParams({ page: String(page) });
  if (focus) query.set("focus", focus);
  return getJson(`/api/posts/${encodeURIComponent(slug)}/comments?${query}`);
}

export function submitPostComment(slug: string, comment: { author_name: string; body: string; parent_id: string; website?: string }): Promise<{ status: "pending" }> {
  return getJson(`/api/posts/${encodeURIComponent(slug)}/comments`, comment);
}

export function setAdminPostDiscussion(id: string, accepting: boolean, version: string): Promise<{ accepting_comments: string }> {
  return workerCall({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}/discussion`,
    method: "PATCH", body: { accepting_comments: accepting ? "1" : "0", expected_updated_at: version } });
}

export function getPage(slug: string, bodyPages: string[] = []): Promise<PageResponse> {
  return getJson<PageResponse>(`/api/pages/${encodeURIComponent(slug)}${bodyPages.length ? `?${new URLSearchParams(bodyPages.map((page) => ["body_page", page])).toString()}` : ""}`);
}

export function getTaxonomyDirectory(kind: "categories" | "tags", page: number): Promise<ListPage<TaxonomyItem>> {
  return getJson(`/api/${kind}?page=${page}`);
}

export function getTermArticles(kind: "categories" | "tags", slug: string, page: number): Promise<ListPage<ArchivePost> & { term: TaxonomyItem }> {
  return getJson(`/api/${kind}/${encodeURIComponent(slug)}?page=${page}`);
}

export function searchPosts(query: string, page = 1, kind: "" | "post" | "page" = ""): Promise<SearchPayload> {
  const params = new URLSearchParams({ q: query, page: String(page) });
  if (kind) params.set("kind", kind);
  return getJson<SearchPayload>(`/api/search?${params}`);
}

export function getArchive(page: number): Promise<ListPage<ArchivePeriod>> {
  return getJson(`/api/archive?page=${page}`);
}

export function getArchiveYear(year: string, page = 1): Promise<ArchivePayload> {
  return getJson<ArchivePayload>(`/api/archive/${encodeURIComponent(year)}?page=${page}`);
}

export function getArchiveMonth(year: string, month: string, page = 1): Promise<ArchivePayload> {
  return getJson<ArchivePayload>(`/api/archive/${encodeURIComponent(year)}/${encodeURIComponent(month)}?page=${page}`);
}

export function getFeed(): Promise<FeedPayload> {
  return getJson<FeedPayload>("/api/feed");
}

export function getMetadata() {
  return getJson<MetadataPayload & {
    site_logo_storage_path?: string;
    site_logo_alt_text?: string;
    site_favicon_storage_path?: string;
    site_footer_text?: string;
    home_page_slug?: string;
    public_theme?: string;
  }>("/api/metadata");
}

export function getNavigation() {
  return getJson<{ items: { slug: string; label: string; order: string; parent_slug?: string }[]; links?: { href: string; label: string; order?: string; parent_slug?: string }[] }>("/api/navigation");
}

export function previewAdminContent(bodySource: string): Promise<{ body_html: string }> {
  return workerCall({ type: "request", path: "/api/v1/admin/content/preview", method: "POST", body: { body_source: bodySource } });
}

export type AdminWorkingCopy = {
  content: Record<string, unknown>;
  version: string;
  updated_at: string;
};

type AdminWorkingCopyPayload = { draft: AdminWorkingCopy | null };
type ContentCollection = "posts" | "pages";

function workingCopyPath(kind: ContentCollection, id: string) {
  return `/api/v1/admin/working-copies/${kind}/${encodeURIComponent(id || "new")}`;
}

export function getAdminWorkingCopy(kind: ContentCollection, id: string): Promise<AdminWorkingCopyPayload> {
  return workerCall({ type: "request", path: workingCopyPath(kind, id) });
}

export function updateAdminWorkingCopy(kind: ContentCollection, id: string, content: Record<string, unknown>, version: string): Promise<AdminWorkingCopyPayload> {
  return workerCall({ type: "request", path: workingCopyPath(kind, id), method: "PATCH", body: { content, version } });
}

export function deleteAdminWorkingCopy(kind: ContentCollection, id: string, version: string): Promise<{ ok: boolean }> {
  return workerCall({ type: "request", path: workingCopyPath(kind, id), method: "DELETE", body: { version } });
}

export interface AdminPlugins {
  contract_version: "1";
  default_media_storage: MediaStorageProvider;
  items: {
    id: string;
    name: string;
    capability: string;
    enabled: boolean;
    ready: boolean;
    connection_test: boolean;
    toggle_enabled: boolean;
    pending_cleanup?: string;
    failed_cleanup?: string;
    configuration?: { region: string; endpoint: string; public_origin?: string; bucket: string; prefix: string; upload_folder?: string };
  }[];
}

export type MediaStorageProvider = "local" | "oss";
export interface MediaPluginSettings {
  local_enabled: boolean;
  oss_enabled: boolean;
  oss_upload_prefix: string;
  default_media_storage: MediaStorageProvider;
}

export function listAdminPlugins(): Promise<AdminPlugins> {
  return workerCall({ type: "request", path: "/api/v1/admin/plugins" });
}

export function updateMediaPluginSettings(settings: MediaPluginSettings): Promise<unknown> {
  return workerCall({ type: "request", path: "/api/v1/admin/plugins", method: "PATCH", body: settings });
}

export function getWordPressImporter(): Promise<{ enabled: boolean; max_upload_bytes: number }> {
  return workerCall({ type: "request", path: "/api/v1/admin/plugins/wordpress-importer" });
}

export function setPluginEnabled(id: string, enabled: boolean): Promise<{ enabled: boolean }> {
  return workerCall({ type: "request", path: `/api/v1/admin/plugins/${encodeURIComponent(id)}`, method: "PATCH", body: { enabled } });
}

export function testStoragePlugin(id: string): Promise<{ ok: true }> {
  return workerCall({ type: "request", path: `/api/v1/admin/plugins/${encodeURIComponent(id)}/test`, method: "POST", body: {} });
}
