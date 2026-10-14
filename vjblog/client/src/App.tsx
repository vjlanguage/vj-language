import { createContext, useContext, useEffect, useRef, useState, type ReactNode } from "react";
import { BrowserRouter, Link, Navigate, Route, Routes, useNavigate, useParams, useSearchParams } from "react-router-dom";
import {
  ApiError,
  getArchive,
  getArchiveMonth,
  getArchiveYear,
  getMetadata,
  getPage,
  getPost,
  listCategories,
  listPosts,
  listTags,
  searchPosts,
  createAdminPost,
  createAdminPage,
  createAdminTaxonomy,
  updateAdminTaxonomy,
  deleteAdminTaxonomy,
  getAdminPost,
  getAdminPage,
  listAdminPages,
  listAdminCategories,
  listAdminTags,
  listAdminMedia,
  uploadAdminMedia,
  updateAdminMedia,
  deleteAdminMedia,
  bulkUpdateAdminMedia,
  bulkDeleteAdminMedia,
  getAdminSettings,
  updateAdminPage,
  updateAdminSettings,
  getSession,
  listAdminPosts,
  login,
  logout,
  updateAdminPost,
  deleteAdminPost,
  type AdminPost,
  type AdminPage,
  type AdminTaxonomy,
  type AdminMedia,
  type AuthUser,
  type ArchiveIndexPayload,
  type ArchivePayload,
  type Post,
  type PostSummary,
  type TaxonomyItem,
} from "./api";
import { SafeHtml } from "./safeHtml";
import "./styles.css";

const SiteTitleContext = createContext("VJ Blog");
function useSiteTitle() { return useContext(SiteTitleContext); }
function useDocumentTitle(title: string) { useEffect(() => { document.title = title; }, [title]); }
function errorMessage(reason: unknown, fallback: string) { return reason instanceof Error && reason.message ? reason.message : fallback; }
function isNotFound(reason: unknown) { return reason instanceof ApiError && reason.status === 404; }
function positivePage(value: string | null) { const parsed = Number(value ?? "1"); return Number.isInteger(parsed) && parsed > 0 ? parsed : 1; }

function useResource<T>(loader: () => Promise<T>, key: string, enabled = true) {
  const [data, setData] = useState<T | null>(null);
  const [error, setError] = useState<unknown>(null);
  const [loading, setLoading] = useState(enabled);
  const [attempt, setAttempt] = useState(0);
  useEffect(() => {
    let active = true;
    if (!enabled) { setData(null); setError(null); setLoading(false); return () => { active = false; }; }
    setData(null); setError(null); setLoading(true);
    loader().then((value) => { if (active) setData(value); }).catch((reason: unknown) => { if (active) setError(reason); }).finally(() => { if (active) setLoading(false); });
    return () => { active = false; };
  }, [attempt, enabled, key]);
  return { data, error, loading, retry: () => setAttempt((value) => value + 1) };
}

function StatusPanel({ label, detail, tone, busy, children }: { label: string; detail?: string; tone?: "error"; busy?: boolean; children?: ReactNode }) {
  return <div className={`status-panel${tone ? ` ${tone}` : ""}`} role={tone ? "alert" : "status"} aria-live="polite" aria-busy={busy}><p>{label}</p>{detail && <p className="status-detail">{detail}</p>}{children}</div>;
}
function ErrorState({ error, fallback, retry }: { error: unknown; fallback: string; retry: () => void }) {
  return <StatusPanel label={errorMessage(error, fallback)} tone="error"><button type="button" onClick={retry}>Try again</button></StatusPanel>;
}
function Pagination({ page, totalPages, createHref }: { page: number; totalPages: number; createHref: (page: number) => string }) {
  if (totalPages <= 1) return null;
  const previous = Math.max(1, page - 1); const next = Math.min(totalPages, page + 1);
  return <nav className="pagination" aria-label="Pagination">{page > 1 ? <Link to={createHref(previous)}>Previous</Link> : <span aria-disabled="true">Previous</span>}<span>Page {page} of {totalPages}</span>{page < totalPages ? <Link to={createHref(next)}>Next</Link> : <span aria-disabled="true">Next</span>}</nav>;
}
function PostCard({ post }: { post: PostSummary }) {
  return <article className="post-card"><p className="date">{post.published_at}</p><h2><Link to={`/posts/${post.slug}`}>{post.title}</Link></h2><p>{post.excerpt}</p></article>;
}

function AppShell({ children }: { children: ReactNode }) {
  const [siteTitle, setSiteTitle] = useState("VJ Blog");
  useEffect(() => {
    let active = true;
    getMetadata().then((metadata) => { if (!active) return; const title = metadata.site_title.trim() || "VJ Blog"; setSiteTitle(title); document.querySelector('meta[name="description"]')?.setAttribute("content", metadata.site_description || metadata.site_tagline || "A VJ Blog site"); }).catch(() => { /* static metadata remains usable */ });
    return () => { active = false; };
  }, []);
  return <SiteTitleContext.Provider value={siteTitle}><div className="app-shell"><header className="site-header"><Link className="brand" to="/">{siteTitle}</Link><nav className="site-nav" aria-label="Primary navigation"><Link to="/search">Search</Link><Link to="/archive">Archive</Link><Link to="/categories">Categories</Link><Link to="/tags">Tags</Link></nav></header><main id="main-content">{children}</main></div></SiteTitleContext.Provider>;
}

function HomePage() {
  const siteTitle = useSiteTitle(); const [params] = useSearchParams(); const page = positivePage(params.get("page")); const resource = useResource(() => listPosts(page), `posts:${page}`); useDocumentTitle(siteTitle);
  return <section className="content-column"><p className="eyebrow">VJ Blog starter</p><h1>Write once. Publish through a VJ Express API.</h1><p className="lede">This frontend is a separate React application. The VJ process owns data, authentication, and JSON APIs.</p>{resource.loading && <StatusPanel label="Loading posts…" busy />}{!resource.loading && resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load posts." retry={resource.retry} />}{!resource.loading && !resource.error && resource.data?.items.length === 0 && <StatusPanel label="No posts yet." detail="Published posts will appear here when the API has content." />}{!resource.loading && !resource.error && resource.data && resource.data.items.length > 0 && <><div className="post-list">{resource.data.items.map((post) => <PostCard key={post.slug} post={post} />)}</div><Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={(nextPage) => `/?page=${nextPage}`} /></>}</section>;
}

function PostPage() {
  const { slug = "" } = useParams(); const siteTitle = useSiteTitle(); const resource = useResource(() => getPost(slug), `post:${slug}`); useDocumentTitle(resource.data?.post.title ? `${resource.data.post.title} · ${siteTitle}` : `Post · ${siteTitle}`);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading post…" busy /></section>;
  if (resource.error && isNotFound(resource.error)) return <NotFoundPage />;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load the post." retry={resource.retry} /><Link to="/">Back to posts</Link></section>;
  if (!resource.data) return <NotFoundPage />;
  const post = resource.data.post;
  return <article className="content-column post-detail"><Link to="/">← All posts</Link><p className="date">{post.published_at}</p><h1>{post.title}</h1><p className="lede">{post.excerpt}</p><SafeHtml html={post.body_html} /></article>;
}

function PagePage() {
  const { slug = "" } = useParams(); const siteTitle = useSiteTitle(); const resource = useResource(() => getPage(slug), `page:${slug}`); useDocumentTitle(resource.data?.page.title ? `${resource.data.page.title} · ${siteTitle}` : `Page · ${siteTitle}`);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading page…" busy /></section>;
  if (resource.error && isNotFound(resource.error)) return <NotFoundPage />;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load the page." retry={resource.retry} /></section>;
  if (!resource.data) return <NotFoundPage />;
  const page = resource.data.page;
  return <article className="content-column post-detail"><Link to="/">← All posts</Link><p className="eyebrow">Page</p><h1>{page.title}</h1><p className="lede">{page.excerpt}</p><SafeHtml html={page.body_html} /></article>;
}

function SearchPage() {
  const siteTitle = useSiteTitle(); const [params] = useSearchParams(); const query = (params.get("q") ?? "").trim(); const page = positivePage(params.get("page")); const resource = useResource(() => searchPosts(query, page), `search:${query}:${page}`, query.length > 0); useDocumentTitle(query ? `Search: ${query} · ${siteTitle}` : `Search · ${siteTitle}`);
  return <section className="content-column"><p className="eyebrow">Search</p><h1>Find a post.</h1><SearchForm initialQuery={query} />{!query && <StatusPanel label="Enter a search term." detail="Search covers public post titles, excerpts, and content." />}{query && resource.loading && <StatusPanel label="Searching…" busy />}{query && !resource.loading && resource.error !== null && <ErrorState error={resource.error} fallback="Unable to search posts." retry={resource.retry} />}{query && !resource.loading && !resource.error && resource.data?.items.length === 0 && <StatusPanel label="No matching posts." detail={`No public posts matched “${query}”.`} />}{query && !resource.loading && !resource.error && resource.data && resource.data.items.length > 0 && <><p className="result-count">Results for “{resource.data.query}”</p><div className="post-list">{resource.data.items.map((post) => <PostCard key={post.slug} post={post} />)}</div><Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={(nextPage) => `/search?q=${encodeURIComponent(query)}&page=${nextPage}`} /></>}</section>;
}
function SearchForm({ initialQuery }: { initialQuery: string }) {
  const [value, setValue] = useState(initialQuery); const navigate = useNavigate(); useEffect(() => setValue(initialQuery), [initialQuery]);
  return <form className="search-form" onSubmit={(event) => { event.preventDefault(); const query = value.trim(); navigate(query ? `/search?q=${encodeURIComponent(query)}&page=1` : "/search"); }}><label htmlFor="search-query">Search posts</label><div className="search-controls"><input id="search-query" value={value} onChange={(event) => setValue(event.target.value)} placeholder="Try a title or topic" /><button type="submit">Search</button></div></form>;
}

function TaxonomyPage({ kind, loader }: { kind: "Categories" | "Tags"; loader: () => Promise<{ items: TaxonomyItem[] }> }) {
  const siteTitle = useSiteTitle(); const resource = useResource(loader, kind); useDocumentTitle(`${kind} · ${siteTitle}`);
  return <section className="content-column"><p className="eyebrow">Public taxonomy</p><h1>{kind}</h1>{resource.loading && <StatusPanel label={`Loading ${kind.toLowerCase()}…`} busy />}{!resource.loading && resource.error !== null && <ErrorState error={resource.error} fallback={`Unable to load ${kind.toLowerCase()}.`} retry={resource.retry} />}{!resource.loading && !resource.error && resource.data?.items.length === 0 && <StatusPanel label={`No ${kind.toLowerCase()} yet.`} />}{!resource.loading && !resource.error && resource.data && resource.data.items.length > 0 && <div className="taxonomy-list">{resource.data.items.map((item) => <article className="taxonomy-card" key={item.slug}><h2>{item.name}</h2><p>{item.description}</p>{item.public_post_count !== undefined && <span>{item.public_post_count} public posts</span>}</article>)}</div>}</section>;
}

function ArchiveIndexPage() {
  const siteTitle = useSiteTitle(); const resource = useResource<ArchiveIndexPayload>(getArchive, "archive"); useDocumentTitle(`Archive · ${siteTitle}`);
  return <section className="content-column"><p className="eyebrow">Public archive</p><h1>Browse by date.</h1>{resource.loading && <StatusPanel label="Loading archive…" busy />}{!resource.loading && resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load the archive." retry={resource.retry} />}{!resource.loading && !resource.error && resource.data?.items.length === 0 && <StatusPanel label="The archive is empty." />}{!resource.loading && !resource.error && resource.data && resource.data.items.length > 0 && <div className="archive-list">{resource.data.items.map((period) => <article className="archive-card" key={`${period.year}-${period.month}`}><Link to={`/archive/${period.year}/${period.month}`}><strong>{period.label}</strong><span>{period.post_count} posts</span></Link></article>)}</div>}</section>;
}

function ArchivePeriodPage() {
  const { year = "", month } = useParams(); const siteTitle = useSiteTitle(); const [params] = useSearchParams(); const page = positivePage(params.get("page")); const resource = useResource<ArchivePayload>(() => month ? getArchiveMonth(year, month, page) : getArchiveYear(year, page), `archive:${year}:${month ?? "year"}:${page}`); useDocumentTitle(`${month ? `${year}-${month}` : year} archive · ${siteTitle}`);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading archive posts…" busy /></section>;
  if (resource.error && isNotFound(resource.error)) return <NotFoundPage />;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load archive posts." retry={resource.retry} /></section>;
  if (!resource.data) return <NotFoundPage />;
  return <section className="content-column"><Link to="/archive">← Full archive</Link><p className="eyebrow">Archive</p><h1>{month ? `${year}-${month}` : year}</h1>{resource.data.items.length === 0 ? <StatusPanel label="No posts in this period." /> : <div className="post-list">{resource.data.items.map((post) => <article className="post-card" key={post.slug}><p className="date">{post.published_at}</p><h2><Link to={`/posts/${post.slug}`}>{post.title}</Link></h2><p>{post.excerpt}</p></article>)}</div>}<Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={(nextPage) => `${month ? `/archive/${year}/${month}` : `/archive/${year}`}?page=${nextPage}`} /></section>;
}

function NotFoundPage() {
  const siteTitle = useSiteTitle(); useDocumentTitle(`Not found · ${siteTitle}`);
  return <section className="content-column status-page"><p className="eyebrow">404</p><h1>That page does not exist.</h1><p className="lede">The link may be outdated or the content may no longer be public.</p><Link className="button-link" to="/">Back to posts</Link></section>;
}

type AuthState = { status: "loading" | "signedOut" | "signedIn"; user: AuthUser | null; refresh: () => Promise<void>; signIn: (user: AuthUser) => void; signOut: () => Promise<void> };
const AuthContext = createContext<AuthState>({ status: "loading", user: null, refresh: async () => {}, signIn: () => {}, signOut: async () => {} });
function useAuth() { return useContext(AuthContext); }
function AuthProvider({ children }: { children: ReactNode }) {
  const [status, setStatus] = useState<AuthState["status"]>("loading");
  const [user, setUser] = useState<AuthUser | null>(null);
  const refreshVersion = useRef(0);
  const refresh = async () => {
    const version = refreshVersion.current + 1;
    refreshVersion.current = version;
    try {
      const session = await getSession();
      if (version !== refreshVersion.current) return;
      setUser(session.user ?? null);
      setStatus(session.user ? "signedIn" : "signedOut");
    } catch (reason) {
      if (version !== refreshVersion.current) return;
      if (reason instanceof ApiError && reason.status === 401) { setUser(null); setStatus("signedOut"); }
      else { setUser(null); setStatus("signedOut"); }
    }
  };
  useEffect(() => { void refresh(); }, []);
  const signIn = (nextUser: AuthUser) => { refreshVersion.current += 1; setUser(nextUser); setStatus("signedIn"); };
  const signOut = async () => { try { await logout(); } finally { refreshVersion.current += 1; setUser(null); setStatus("signedOut"); } };
  return <AuthContext.Provider value={{ status, user, refresh, signIn, signOut }}>{children}</AuthContext.Provider>;
}
function AdminLoginPage() {
  const authState = useAuth(); const navigate = useNavigate(); const [username, setUsername] = useState("admin"); const [password, setPassword] = useState(""); const [error, setError] = useState(""); const [busy, setBusy] = useState(false);
  useDocumentTitle("Admin login");
  if (authState.status === "signedIn") return <Navigate to="/admin/posts" replace />;
  return <section className="content-column admin-page"><p className="eyebrow">VJ Blog admin</p><h1>Sign in to publish.</h1><form className="admin-form" data-testid="admin-login-form" onSubmit={async (event) => { event.preventDefault(); setBusy(true); setError(""); try { const session = await login(username, password); if (!session.user) throw new Error("The API did not return an authenticated user."); authState.signIn(session.user); navigate("/admin/posts"); } catch (reason) { setError(errorMessage(reason, "Unable to sign in.")); } finally { setBusy(false); } }}><label htmlFor="admin-username">Username</label><input id="admin-username" value={username} onChange={(event) => setUsername(event.target.value)} autoComplete="username" /><label htmlFor="admin-password">Password</label><input id="admin-password" type="password" value={password} onChange={(event) => setPassword(event.target.value)} autoComplete="current-password" />{error && <StatusPanel label={error} tone="error" />}<button type="submit" data-testid="admin-sign-in" disabled={busy}>{busy ? "Signing in…" : "Sign in"}</button></form></section>;
}
function AdminRoute({ children }: { children: ReactNode }) {
  const authState = useAuth();
  if (authState.status === "loading") return <section className="content-column"><StatusPanel label="Checking admin session…" busy /></section>;
  if (authState.status !== "signedIn") return <Navigate to="/admin/login" replace />;
  return <>{children}</>;
}
function AdminPostsPage() {
  const authState = useAuth(); const resource = useResource(listAdminPosts, "admin-posts", authState.status === "signedIn"); const [busy, setBusy] = useState(false); const [error, setError] = useState(""); useDocumentTitle("Admin posts");
  useEffect(() => { if (resource.error instanceof ApiError && resource.error.status === 401) void authState.refresh(); }, [authState.refresh, resource.error]);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading admin posts…" busy /></section>;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load admin posts." retry={resource.retry} /></section>;
  const remove = async (id: string) => { if (!window.confirm("Delete this post?")) return; setBusy(true); setError(""); try { await deleteAdminPost(id); resource.retry(); } catch (reason) { setError(errorMessage(reason, "Unable to delete the post.")); } finally { setBusy(false); } };
  return <section className="content-column admin-page"><div className="admin-heading"><div><p className="eyebrow">VJ Blog admin</p><h1>Posts</h1></div><Link className="button-link" data-testid="admin-new-post" to="/admin/posts/new">New post</Link></div><AdminNavigation /><p className="admin-user">Signed in as {authState.user?.display_name || authState.user?.username} · <button type="button" className="link-button" data-testid="admin-sign-out" onClick={() => void authState.signOut()}>Sign out</button></p>{error && <StatusPanel label={error} tone="error" />}{!resource.data || resource.data.items.length === 0 ? <StatusPanel label="No posts yet." detail="Create the first draft from the admin editor." /> : <div className="admin-table-wrap"><table className="admin-table"><caption className="sr-only">Admin posts</caption><thead><tr><th>Title</th><th>Status</th><th>Updated</th><th><span className="sr-only">Actions</span></th></tr></thead><tbody>{resource.data.items.map((post) => <tr key={post.id}><td><Link to={`/admin/posts/${post.id}`}>{post.title || post.slug}</Link><small>{post.slug}</small></td><td><span className={`status-badge status-${post.status}`}>{post.status}</span></td><td>{post.updated_at}</td><td><Link to={`/admin/posts/${post.id}`}>Edit</Link> <button type="button" className="danger-button" data-testid={`admin-delete-post-${post.id}`} disabled={busy} onClick={() => void remove(post.id)}>Delete</button></td></tr>)}</tbody></table></div>}</section>;
}

function AdminNavigation() {
  return <nav className="admin-nav" aria-label="Admin sections"><Link to="/admin/posts">Posts</Link><Link to="/admin/pages">Pages</Link><Link to="/admin/categories">Categories</Link><Link to="/admin/tags">Tags</Link><Link to="/admin/media">Media</Link><Link to="/admin/settings">Settings</Link></nav>;
}

function AdminPagesPage() {
  const authState = useAuth(); const resource = useResource(listAdminPages, "admin-pages", authState.status === "signedIn"); useDocumentTitle("Admin pages");
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading admin pages…" busy /></section>;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load admin pages." retry={resource.retry} /></section>;
  return <section className="content-column admin-page"><div className="admin-heading"><div><p className="eyebrow">VJ Blog admin</p><h1>Pages</h1></div><Link className="button-link" to="/admin/pages/new">New page</Link></div><AdminNavigation />{!resource.data?.items.length ? <StatusPanel label="No pages yet." /> : <div className="admin-table-wrap"><table className="admin-table"><thead><tr><th>Title</th><th>Status</th><th>Updated</th></tr></thead><tbody>{resource.data.items.map((page) => <tr key={page.id}><td><Link to={`/admin/pages/${page.id}`}>{page.title || page.slug}</Link><small>{page.slug}</small></td><td><span className={`status-badge status-${page.status}`}>{page.status}</span></td><td>{page.updated_at}</td></tr>)}</tbody></table></div>}</section>;
}

function AdminPageEditor({ isNew }: { isNew: boolean }) {
  const authState = useAuth(); const { id = "" } = useParams(); const navigate = useNavigate(); const resource = useResource(() => getAdminPage(id), `admin-page:${id}`, !isNew && authState.status === "signedIn");
  const [form, setForm] = useState({ title: "", slug: "", excerpt: "", body_source: "", status: "draft", show_in_nav: "0", nav_order: "0", nav_label: "" }); const [error, setError] = useState(""); const [busy, setBusy] = useState(false);
  useEffect(() => { if (!isNew && resource.data?.page) { const page = resource.data.page; setForm({ title: page.title ?? "", slug: page.slug ?? "", excerpt: page.excerpt ?? "", body_source: page.body_source ?? "", status: page.status ?? "draft", show_in_nav: page.show_in_nav ?? "0", nav_order: page.nav_order ?? "0", nav_label: page.nav_label ?? "" }); } }, [isNew, resource.data]);
  useDocumentTitle(isNew ? "New page" : "Edit page");
  if (!isNew && resource.loading) return <section className="content-column"><StatusPanel label="Loading page editor…" busy /></section>;
  if (!isNew && resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load the page editor." retry={resource.retry} /></section>;
  const update = (key: keyof typeof form, value: string) => setForm((current) => ({ ...current, [key]: value }));
  const save = async () => { setBusy(true); setError(""); try { if (isNew) await createAdminPage(form); else await updateAdminPage(id, form); navigate("/admin/pages"); } catch (reason) { setError(errorMessage(reason, "Unable to save the page.")); } finally { setBusy(false); } };
  return <section className="content-column admin-page"><AdminNavigation /><Link to="/admin/pages">← Pages</Link><p className="eyebrow">{isNew ? "New page" : "Edit page"}</p><h1>{isNew ? "Create a page." : "Edit page."}</h1><form className="admin-form editor-form" onSubmit={(event) => { event.preventDefault(); void save(); }}><label htmlFor="page-title">Title</label><input id="page-title" value={form.title} onChange={(event) => update("title", event.target.value)} required /><label htmlFor="page-slug">Slug</label><input id="page-slug" value={form.slug} onChange={(event) => update("slug", event.target.value)} required /><label htmlFor="page-excerpt">Excerpt</label><textarea id="page-excerpt" value={form.excerpt} onChange={(event) => update("excerpt", event.target.value)} rows={3} /><label htmlFor="page-body">Body (Markdown)</label><textarea id="page-body" value={form.body_source} onChange={(event) => update("body_source", event.target.value)} rows={14} required /><label htmlFor="page-status">Status</label><select id="page-status" value={form.status} onChange={(event) => update("status", event.target.value)}><option value="draft">Draft</option><option value="published">Published</option></select>{error && <StatusPanel label={error} tone="error" />}<button type="submit" disabled={busy}>{busy ? "Saving…" : "Save page"}</button></form></section>;
}

function AdminTaxonomyPage({ kind }: { kind: "categories" | "tags" }) {
  const authState = useAuth(); const resource = useResource(kind === "categories" ? listAdminCategories : listAdminTags, `admin-${kind}`, authState.status === "signedIn"); const title = kind === "categories" ? "Categories" : "Tags"; const [form, setForm] = useState({ name: "", slug: "", description: "" }); const [editing, setEditing] = useState<AdminTaxonomy | null>(null); const [error, setError] = useState(""); const [busy, setBusy] = useState(false); useDocumentTitle(`Admin ${title.toLowerCase()}`);
  if (resource.loading) return <section className="content-column"><StatusPanel label={`Loading admin ${title.toLowerCase()}…`} busy /></section>;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback={`Unable to load admin ${title.toLowerCase()}.`} retry={resource.retry} /></section>;
  const update = (key: keyof typeof form, value: string) => setForm((current) => ({ ...current, [key]: value }));
  const submit = async () => { setBusy(true); setError(""); try { if (editing) await updateAdminTaxonomy(kind, editing.id, form); else await createAdminTaxonomy(kind, form); setForm({ name: "", slug: "", description: "" }); setEditing(null); resource.retry(); } catch (reason) { setError(errorMessage(reason, `Unable to save the ${title.toLowerCase().slice(0, -1)}.`)); } finally { setBusy(false); } };
  const remove = async (id: string) => { setBusy(true); setError(""); try { await deleteAdminTaxonomy(kind, id); if (editing?.id === id) { setEditing(null); setForm({ name: "", slug: "", description: "" }); } resource.retry(); } catch (reason) { setError(errorMessage(reason, `Unable to delete the ${title.toLowerCase().slice(0, -1)}.`)); } finally { setBusy(false); } };
  return <section className="content-column admin-page"><AdminNavigation /><p className="eyebrow">VJ Blog admin</p><h1>{title}</h1><form className="admin-form" onSubmit={(event) => { event.preventDefault(); void submit(); }}><label htmlFor="taxonomy-name">Name</label><input id="taxonomy-name" value={form.name} onChange={(event) => update("name", event.target.value)} required /><label htmlFor="taxonomy-slug">Slug</label><input id="taxonomy-slug" value={form.slug} onChange={(event) => update("slug", event.target.value)} placeholder="Generated from name when empty" /><label htmlFor="taxonomy-description">Description</label><textarea id="taxonomy-description" value={form.description} onChange={(event) => update("description", event.target.value)} rows={3} />{error && <StatusPanel label={error} tone="error" />}<button type="submit" disabled={busy}>{busy ? "Saving…" : editing ? `Update ${title.slice(0, -1).toLowerCase()}` : `Create ${title.slice(0, -1).toLowerCase()}`}</button>{editing && <button type="button" className="secondary-button" onClick={() => { setEditing(null); setForm({ name: "", slug: "", description: "" }); }}>Cancel edit</button>}</form>{!resource.data?.items.length ? <StatusPanel label={`No ${title.toLowerCase()} yet.`} /> : <div className="taxonomy-list">{resource.data.items.map((item) => <article className="taxonomy-card" key={item.id}><h2>{item.name}</h2><p>{item.slug}</p><span>{item.description}</span><div className="admin-actions"><button type="button" className="secondary-button" onClick={() => { setEditing(item); setForm({ name: item.name, slug: item.slug, description: item.description }); }}>Edit</button><button type="button" className="danger-button" disabled={busy} onClick={() => void remove(item.id)}>Delete</button></div></article>)}</div>}</section>;
}

function AdminSettingsPage() {
  const authState = useAuth(); const resource = useResource(getAdminSettings, "admin-settings", authState.status === "signedIn"); const [form, setForm] = useState<Record<string, string>>({}); const [error, setError] = useState(""); const [saved, setSaved] = useState(false); useDocumentTitle("Admin settings");
  useEffect(() => { if (resource.data?.settings) setForm(resource.data.settings); }, [resource.data]);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading admin settings…" busy /></section>;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load admin settings." retry={resource.retry} /></section>;
  const fields = ["site_title", "site_tagline", "site_description", "site_footer_text", "site_about_url", "site_github_url", "site_x_url", "site_logo_media_id", "site_favicon_media_id", "public_theme", "author_display_name", "author_bio", "author_website_url", "author_github_url", "author_x_url", "author_avatar_media_id"];
  const save = async () => { setError(""); setSaved(false); try { await updateAdminSettings(form); setSaved(true); } catch (reason) { setError(errorMessage(reason, "Unable to save settings.")); } };
  return <section className="content-column admin-page"><AdminNavigation /><p className="eyebrow">VJ Blog admin</p><h1>Settings</h1><form className="admin-form" onSubmit={(event) => { event.preventDefault(); void save(); }}>{fields.map((field) => <label key={field} htmlFor={`setting-${field}`}>{field.replaceAll("_", " ")}<input id={`setting-${field}`} value={form[field] ?? ""} onChange={(event) => setForm((current) => ({ ...current, [field]: event.target.value }))} required={field === "site_title" || field === "public_theme"} /></label>)}{error && <StatusPanel label={error} tone="error" />}{saved && <StatusPanel label="Settings saved." />}<button type="submit">Save settings</button></form></section>;
}

function AdminMediaPage() {
  const authState = useAuth(); const resource = useResource(listAdminMedia, "admin-media", authState.status === "signedIn"); const [file, setFile] = useState<File | null>(null); const [replacement, setReplacement] = useState<File | null>(null); const [altText, setAltText] = useState(""); const [selected, setSelected] = useState<string[]>([]); const [error, setError] = useState(""); const [busy, setBusy] = useState(false); useDocumentTitle("Admin media");
  const upload = async () => { if (!file) { setError("Choose a file first."); return; } setBusy(true); setError(""); try { const form = new FormData(); form.append("file", file); form.append("alt_text", altText); await uploadAdminMedia(form); setFile(null); setAltText(""); resource.retry(); } catch (reason) { setError(errorMessage(reason, "Unable to upload media.")); } finally { setBusy(false); } };
  const updateSelected = async () => { if (!selected.length || !altText.trim()) { setError("Select media and provide alt text first."); return; } setBusy(true); setError(""); try { await bulkUpdateAdminMedia(selected, altText); resource.retry(); } catch (reason) { setError(errorMessage(reason, "Unable to update selected media.")); } finally { setBusy(false); } };
  const deleteSelected = async () => { if (!selected.length) { setError("Select media first."); return; } setBusy(true); setError(""); try { await bulkDeleteAdminMedia(selected); setSelected([]); resource.retry(); } catch (reason) { setError(errorMessage(reason, "Unable to delete selected media.")); } finally { setBusy(false); } };
  const replaceFirstSelected = async () => { if (!selected.length || !replacement || !altText.trim()) { setError("Select one media item, a replacement file, and alt text first."); return; } setBusy(true); setError(""); try { const form = new FormData(); form.append("replacement_file", replacement); form.append("alt_text", altText); await updateAdminMedia(selected[0], form); setReplacement(null); resource.retry(); } catch (reason) { setError(errorMessage(reason, "Unable to replace media.")); } finally { setBusy(false); } };
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading admin media…" busy /></section>;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load admin media." retry={resource.retry} /></section>;
  return <section className="content-column admin-page"><AdminNavigation /><p className="eyebrow">VJ Blog admin</p><h1>Media</h1><form className="admin-form" onSubmit={(event) => { event.preventDefault(); void upload(); }}><label htmlFor="media-file">Upload file</label><input id="media-file" type="file" onChange={(event) => setFile(event.target.files?.[0] ?? null)} /><label htmlFor="media-alt">Alt text</label><input id="media-alt" value={altText} onChange={(event) => setAltText(event.target.value)} required />{error && <StatusPanel label={error} tone="error" />}<button type="submit" disabled={busy}>{busy ? "Uploading…" : "Upload media"}</button></form><div className="admin-form"><label htmlFor="media-replacement">Replacement file for first selected item</label><input id="media-replacement" type="file" onChange={(event) => setReplacement(event.target.files?.[0] ?? null)} /><div className="admin-actions"><button type="button" disabled={busy} onClick={() => void updateSelected()}>Update selected alt text</button><button type="button" className="secondary-button" disabled={busy} onClick={() => void replaceFirstSelected()}>Replace first selected</button><button type="button" className="danger-button" disabled={busy} onClick={() => void deleteSelected()}>Delete selected</button></div></div>{!resource.data?.items.length ? <StatusPanel label="No media yet." /> : <div className="taxonomy-list">{resource.data.items.map((item: AdminMedia) => <article className="taxonomy-card" key={item.id}><label><input type="checkbox" checked={selected.includes(item.id)} onChange={(event) => setSelected((current) => event.target.checked ? [...current, item.id] : current.filter((id) => id !== item.id))} /> Select</label><h2>{item.original_name}</h2><p>{item.mime_type} · {item.size_bytes} bytes</p><span>{item.alt_text}</span></article>)}</div>}</section>;
}
function AdminPostEditor({ isNew }: { isNew: boolean }) {
  const authState = useAuth(); const { id = "" } = useParams(); const navigate = useNavigate(); const resource = useResource(() => getAdminPost(id), `admin-post:${id}`, !isNew && authState.status === "signedIn");
  useEffect(() => { if (resource.error instanceof ApiError && resource.error.status === 401) void authState.refresh(); }, [authState.refresh, resource.error]);
  const [form, setForm] = useState({ title: "", slug: "", excerpt: "", body_source: "", status: "draft" }); const [error, setError] = useState(""); const [busy, setBusy] = useState(false);
  useEffect(() => { if (!isNew && resource.data?.post) { const post = resource.data.post; setForm({ title: post.title ?? "", slug: post.slug ?? "", excerpt: post.excerpt ?? "", body_source: post.body_source ?? "", status: post.status ?? "draft" }); } }, [isNew, resource.data]);
  useDocumentTitle(isNew ? "New post" : "Edit post");
  if (!isNew && resource.loading) return <section className="content-column"><StatusPanel label="Loading post editor…" busy /></section>;
  if (!isNew && resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load the post editor." retry={resource.retry} /></section>;
  const update = (key: keyof typeof form, value: string) => setForm((current) => ({ ...current, [key]: value }));
  const save = async () => { setBusy(true); setError(""); try { if (isNew) await createAdminPost(form); else await updateAdminPost(id, form); navigate("/admin/posts"); } catch (reason) { if (reason instanceof ApiError && reason.status === 401) { await authState.refresh(); return; } setError(errorMessage(reason, "Unable to save the post.")); } finally { setBusy(false); } };
  return <section className="content-column admin-page"><Link to="/admin/posts">← Posts</Link><p className="eyebrow">{isNew ? "New post" : "Edit post"}</p><h1>{isNew ? "Create a draft." : "Edit post."}</h1><form className="admin-form editor-form" data-testid="admin-post-editor" onSubmit={(event) => { event.preventDefault(); void save(); }}><label htmlFor="post-title">Title</label><input id="post-title" value={form.title} onChange={(event) => update("title", event.target.value)} required /><label htmlFor="post-slug">Slug</label><input id="post-slug" value={form.slug} onChange={(event) => update("slug", event.target.value)} required /><label htmlFor="post-excerpt">Excerpt</label><textarea id="post-excerpt" value={form.excerpt} onChange={(event) => update("excerpt", event.target.value)} rows={3} /><label htmlFor="post-body">Body (Markdown)</label><textarea id="post-body" value={form.body_source} onChange={(event) => update("body_source", event.target.value)} rows={14} required /><label htmlFor="post-status">Status</label><select id="post-status" data-testid="post-status" value={form.status} onChange={(event) => update("status", event.target.value)}><option value="draft">Draft</option><option value="published">Published</option><option value="scheduled">Scheduled</option></select>{error && <StatusPanel label={error} tone="error" />}<button type="button" data-testid="admin-save-post" onClick={() => void save()} disabled={busy}>{busy ? "Saving…" : isNew ? "Create post" : "Save changes"}</button></form></section>;
}

export default function App() {
  return <BrowserRouter><AuthProvider><AppShell><Routes><Route path="/" element={<HomePage />} /><Route path="/posts/:slug" element={<PostPage />} /><Route path="/pages/:slug" element={<PagePage />} /><Route path="/search" element={<SearchPage />} /><Route path="/categories" element={<TaxonomyPage kind="Categories" loader={listCategories} />} /><Route path="/tags" element={<TaxonomyPage kind="Tags" loader={listTags} />} /><Route path="/archive" element={<ArchiveIndexPage />} /><Route path="/archive/:year/:month" element={<ArchivePeriodPage />} /><Route path="/archive/:year" element={<ArchivePeriodPage />} /><Route path="/admin/login" element={<AdminLoginPage />} /><Route path="/admin/posts" element={<AdminRoute><AdminPostsPage /></AdminRoute>} /><Route path="/admin/posts/new" element={<AdminRoute><AdminPostEditor isNew /></AdminRoute>} /><Route path="/admin/posts/:id" element={<AdminRoute><AdminPostEditor isNew={false} /></AdminRoute>} /><Route path="/admin/pages" element={<AdminRoute><AdminPagesPage /></AdminRoute>} /><Route path="/admin/pages/new" element={<AdminRoute><AdminPageEditor isNew /></AdminRoute>} /><Route path="/admin/pages/:id" element={<AdminRoute><AdminPageEditor isNew={false} /></AdminRoute>} /><Route path="/admin/categories" element={<AdminRoute><AdminTaxonomyPage kind="categories" /></AdminRoute>} /><Route path="/admin/tags" element={<AdminRoute><AdminTaxonomyPage kind="tags" /></AdminRoute>} /><Route path="/admin/media" element={<AdminRoute><AdminMediaPage /></AdminRoute>} /><Route path="/admin/settings" element={<AdminRoute><AdminSettingsPage /></AdminRoute>} /><Route path="*" element={<NotFoundPage />} /></Routes></AppShell></AuthProvider></BrowserRouter>;
}
