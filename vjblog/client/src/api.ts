import type { ArchiveIndexPayload, ArchivePayload, FeedPayload, MetadataPayload, PageResponse, PostResponse, PostsPayload, SearchPayload, TaxonomyResponse } from "./api.generated";

export type { ArchiveIndexPayload, ArchivePeriod, ArchivePayload, ArchivePost, FeedPayload, MetadataPayload, Page, PageResponse, Post, PostResponse, PostSummary, PostsPayload, SearchPayload, TaxonomyItem, TaxonomyResponse } from "./api.generated";

const apiBaseUrl = import.meta.env.VITE_API_BASE_URL ?? "";

type WorkerResponse = { id: number; ok: boolean; value?: unknown; error?: { status: number; code: string; message: string } };
let workerRequestId = 0;
const tokenWorker = new Worker(new URL("./authWorker.ts", import.meta.url), { type: "module" });
const workerWaiters = new Map<number, { resolve: (value: unknown) => void; reject: (reason: unknown) => void }>();
tokenWorker.addEventListener("message", (event: MessageEvent<WorkerResponse>) => {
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

async function getJson<T>(path: string): Promise<T> {
  const response = await fetch(`${apiBaseUrl}${path}`, {
    credentials: "omit",
    cache: "no-store",
    headers: { Accept: "application/json" },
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

function workerCall<T>(message: Omit<Parameters<typeof tokenWorker.postMessage>[0], "id">): Promise<T> {
  const id = workerRequestId + 1;
  workerRequestId = id;
  return new Promise<T>((resolve, reject) => {
    workerWaiters.set(id, { resolve: (value) => resolve(value as T), reject: (reason) => {
      const error = reason as { status?: number; code?: string; message?: string };
      reject(new ApiError(error.status ?? 0, error.code ?? "request_failed", error.message ?? "The VJ Blog API is unavailable."));
    } });
    tokenWorker.postMessage({ ...message, id });
  });
}

export interface AuthUser { id: string; username: string; role: string; display_name: string; }
export interface SessionPayload { authenticated: boolean; user?: AuthUser; }
export interface AdminPost { id: string; title: string; slug: string; excerpt: string; body_source: string; status: string; updated_at: string; published_at: string; }
export interface AdminPostsPayload { items: AdminPost[]; }
export interface AdminPostPayload { post: AdminPost; }
export interface AdminPage { id: string; title: string; slug: string; excerpt: string; body_source: string; status: string; show_in_nav: string; nav_order: string; nav_label: string; cover_media_id: string; seo_title: string; seo_description: string; updated_at: string; }
export interface AdminPagesPayload { items: AdminPage[]; }
export interface AdminPagePayload { page: AdminPage; }
export interface AdminTaxonomy { id: string; name: string; slug: string; description: string; }
export interface AdminTaxonomiesPayload { items: AdminTaxonomy[]; }
export interface AdminMedia { id: string; original_name: string; storage_path: string; mime_type: string; size_bytes: string; alt_text: string; }
export interface AdminMediaPayload { items: AdminMedia[]; }
export interface AdminMediaUploadPayload { media: AdminMedia[]; }
export interface AdminSettingsPayload { settings: Record<string, string>; }

export async function getSession(): Promise<SessionPayload> {
  return workerCall<SessionPayload>({ type: "session" });
}

export async function login(username: string, password: string): Promise<SessionPayload> {
  return workerCall<SessionPayload>({ type: "login", username, password });
}

export async function logout(): Promise<void> { await workerCall<unknown>({ type: "logout" }); }
export function listAdminPosts(): Promise<AdminPostsPayload> { return workerCall<AdminPostsPayload>({ type: "request", path: "/api/v1/admin/posts" }); }
export function getAdminPost(id: string): Promise<AdminPostPayload> { return workerCall<AdminPostPayload>({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}` }); }
export function createAdminPost(input: Record<string, unknown>): Promise<AdminPostPayload> { return workerCall<AdminPostPayload>({ type: "request", path: "/api/v1/admin/posts", method: "POST", body: input }); }
export function updateAdminPost(id: string, input: Record<string, unknown>): Promise<AdminPostPayload> { return workerCall<AdminPostPayload>({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}`, method: "PATCH", body: input }); }
export function deleteAdminPost(id: string): Promise<{ ok: boolean }> { return workerCall<{ ok: boolean }>({ type: "request", path: `/api/v1/admin/posts/${encodeURIComponent(id)}`, method: "DELETE" }); }
export function listAdminPages(): Promise<AdminPagesPayload> { return workerCall<AdminPagesPayload>({ type: "request", path: "/api/v1/admin/pages" }); }
export function getAdminPage(id: string): Promise<AdminPagePayload> { return workerCall<AdminPagePayload>({ type: "request", path: `/api/v1/admin/pages/${encodeURIComponent(id)}` }); }
export function createAdminPage(input: Record<string, unknown>): Promise<AdminPagePayload> { return workerCall<AdminPagePayload>({ type: "request", path: "/api/v1/admin/pages", method: "POST", body: input }); }
export function updateAdminPage(id: string, input: Record<string, unknown>): Promise<AdminPagePayload> { return workerCall<AdminPagePayload>({ type: "request", path: `/api/v1/admin/pages/${encodeURIComponent(id)}`, method: "PATCH", body: input }); }
export function deleteAdminPage(id: string): Promise<{ ok: boolean }> { return workerCall<{ ok: boolean }>({ type: "request", path: `/api/v1/admin/pages/${encodeURIComponent(id)}`, method: "DELETE" }); }
export function listAdminCategories(): Promise<AdminTaxonomiesPayload> { return workerCall<AdminTaxonomiesPayload>({ type: "request", path: "/api/v1/admin/categories" }); }
export function listAdminTags(): Promise<AdminTaxonomiesPayload> { return workerCall<AdminTaxonomiesPayload>({ type: "request", path: "/api/v1/admin/tags" }); }
export function createAdminTaxonomy(kind: "categories" | "tags", input: Record<string, unknown>): Promise<{ item: AdminTaxonomy }> { return workerCall<{ item: AdminTaxonomy }>({ type: "request", path: `/api/v1/admin/${kind}`, method: "POST", body: input }); }
export function updateAdminTaxonomy(kind: "categories" | "tags", id: string, input: Record<string, unknown>): Promise<{ item: AdminTaxonomy }> { return workerCall<{ item: AdminTaxonomy }>({ type: "request", path: `/api/v1/admin/${kind}/${encodeURIComponent(id)}`, method: "PATCH", body: input }); }
export function deleteAdminTaxonomy(kind: "categories" | "tags", id: string): Promise<{ ok: boolean }> { return workerCall<{ ok: boolean }>({ type: "request", path: `/api/v1/admin/${kind}/${encodeURIComponent(id)}`, method: "DELETE" }); }
export function listAdminMedia(): Promise<AdminMediaPayload> { return workerCall<AdminMediaPayload>({ type: "request", path: "/api/v1/admin/media" }); }
export function uploadAdminMedia(form: FormData): Promise<AdminMediaUploadPayload> { return workerCall<AdminMediaUploadPayload>({ type: "request", path: "/api/v1/admin/media", method: "POST", body: form }); }
export function updateAdminMedia(id: string, input: Record<string, unknown> | FormData): Promise<{ media: AdminMedia }> { return workerCall<{ media: AdminMedia }>({ type: "request", path: `/api/v1/admin/media/${encodeURIComponent(id)}`, method: "PATCH", body: input }); }
export function deleteAdminMedia(id: string): Promise<{ ok: boolean }> { return workerCall<{ ok: boolean }>({ type: "request", path: `/api/v1/admin/media/${encodeURIComponent(id)}`, method: "DELETE" }); }
export function bulkUpdateAdminMedia(ids: string[], altText: string): Promise<{ ok: boolean }> { return workerCall<{ ok: boolean }>({ type: "request", path: "/api/v1/admin/media/bulk", method: "POST", body: { operation: "update_alt_text", ids, alt_text: altText } }); }
export function bulkDeleteAdminMedia(ids: string[]): Promise<{ ok: boolean }> { return workerCall<{ ok: boolean }>({ type: "request", path: "/api/v1/admin/media/bulk", method: "POST", body: { operation: "delete", ids } }); }
export function getAdminSettings(): Promise<AdminSettingsPayload> { return workerCall<AdminSettingsPayload>({ type: "request", path: "/api/v1/admin/settings" }); }
export function updateAdminSettings(input: Record<string, unknown>): Promise<AdminSettingsPayload> { return workerCall<AdminSettingsPayload>({ type: "request", path: "/api/v1/admin/settings", method: "PATCH", body: input }); }

export function listPosts(page = 1): Promise<PostsPayload> {
  return getJson<PostsPayload>(`/api/posts?page=${page}`);
}

export function getPost(slug: string): Promise<PostResponse> {
  return getJson<PostResponse>(`/api/posts/${encodeURIComponent(slug)}`);
}

export function getPage(slug: string): Promise<PageResponse> {
  return getJson<PageResponse>(`/api/pages/${encodeURIComponent(slug)}`);
}

export function listCategories(): Promise<TaxonomyResponse> {
  return getJson<TaxonomyResponse>("/api/categories");
}

export function listTags(): Promise<TaxonomyResponse> {
  return getJson<TaxonomyResponse>("/api/tags");
}

export function searchPosts(query: string, page = 1): Promise<SearchPayload> {
  return getJson<SearchPayload>(`/api/search?q=${encodeURIComponent(query)}&page=${page}`);
}

export function getArchive(): Promise<ArchiveIndexPayload> {
  return getJson<ArchiveIndexPayload>("/api/archive");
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

export function getMetadata(): Promise<MetadataPayload> {
  return getJson<MetadataPayload>("/api/metadata");
}
