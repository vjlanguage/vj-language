import { Fragment, createContext, useCallback, useContext, useEffect, useRef, useState, lazy, Suspense, type ReactNode } from "react";
import { createBrowserRouter, createRoutesFromElements, Link, NavLink, Navigate, Outlet, Route, RouterProvider, useBlocker, useLocation, useNavigate, useParams, useSearchParams } from "react-router-dom";
import {
  ApiError,
  getArchive,
  getArchiveMonth,
  getArchiveYear,
  getMetadata,
  getNavigation,
  getPage,
  getPost,
  getPostComments,
  submitPostComment,
  setAdminPostDiscussion,
  recordWordPressAttachmentTransfer, retryAdminPublication, setAdminUserActive, setAdminUserRole,
  listAdminAuthors, setAdminPostAuthor,
  createAdminUser,
  moderateAdminComments,
  eraseAdminComments,
  replyToAdminComment,
  exportAdminPostComments,
  type AdminComment,
  type PublicComment,
  getTaxonomyDirectory,
  getTermArticles,
  listPosts,
  searchPosts,
  createAdminPost,
  getAdminWorkingCopy,
  updateAdminWorkingCopy,
  deleteAdminWorkingCopy,
  type AdminWorkingCopy,
  createAdminPage,
  createAdminTaxonomy,
  updateAdminTaxonomy,
  deleteAdminTaxonomy,
  getAdminPost,
  quickEditAdminContent,
  batchAdminContentStatus,
  batchAdminContentTrash,
  batchAdminPostTaxonomy,
  getAdminPage,
  getAdminMedia,
  uploadAdminMedia,
  updateAdminMedia,
  deleteAdminMedia,
  bulkUpdateAdminMedia,
  bulkDeleteAdminMedia,
  getAdminSettings,
  updateAdminPage,
  updateAdminPageNavigation,
  updateAdminSettings,
  getSession,
  listAdminCollection,
  changePostReview,
  changeAdminPageTrash,
  deleteAdminPage,
  deleteAdminPost,
  publishReviewedPost,
  getPostReviewHistory,
  getAdminListPreference,
  saveAdminListPreference,
  type ListPage,
  listAdminPlugins,
  updateMediaPluginSettings, setWordPressImporterEnabled, getWordPressImporter,
  testOssPlugin,
  type AdminPlugins,
  type MediaStorageProvider,
  listAdminRevisions,
  getAdminRevision,
  restoreAdminRevision,
  login,
  logout,
  onSessionEnd,
  updateAdminPost,
  changeAdminPostTrash,
  type AdminPost,
  type AdminPage,
  type AdminTaxonomy,
  type AdminMedia,
  type AdminMediaBulkResult,
  type AuthUser,
  type ArchivePayload,
  type Post,
  type PostSummary,
} from "./api";
import { TaxonomyPicker } from "./TaxonomyPicker";
import { MediaImagePicker } from "./MediaImagePicker";
import { useResource } from "./useResource";
import { narrowMediaImage, narrowMediaQuery, styledMediaImage } from "./mediaImages";
import { isUploadedMediaPath, SafeHtml } from "./safeHtml";
import "./styles.css";

const MarkdownEditor = lazy(() => import("./MarkdownEditor"));

const SiteContext = createContext({ title: "VJ Blog", tagline: "", homeSlug: "", loading: false });
function useSiteTitle() { return useContext(SiteContext).title; }
function useDocumentTitle(title: string) { useEffect(() => { document.title = title; }, [title]); }
function errorMessage(reason: unknown, fallback: string) { return reason instanceof Error && reason.message ? reason.message : fallback; }
function isNotFound(reason: unknown) { return reason instanceof ApiError && reason.status === 404; }
function positivePage(value: string | null) { const parsed = Number(value ?? "1"); return Number.isInteger(parsed) && parsed > 0 ? parsed : 1; }

function requestedPublicPage(params: URLSearchParams, parameter = "page") {
  const values = params.getAll(parameter);
  return values.length === 1 && /^\d{1,9}$/.test(values[0]) ? Math.max(1, Number(values[0])) : 1;
}

function StatusPanel({ label, detail, tone, busy, children }: { label: string; detail?: string; tone?: "error"; busy?: boolean; children?: ReactNode }) {
  return <div className={`status-panel${tone ? ` ${tone}` : ""}`} role={tone ? "alert" : "status"} aria-live="polite" aria-busy={busy}><p>{label}</p>{detail && <p className="status-detail">{detail}</p>}{children}</div>;
}
function ErrorState({ error, fallback, retry }: { error: unknown; fallback: string; retry: () => void }) {
  return <StatusPanel label={errorMessage(error, fallback)} tone="error"><button type="button" onClick={retry}>Try again</button></StatusPanel>;
}
function usePublicPageLinks(resolvedPage: string | undefined, parameter = "page", anchor?: string) {
  const [params] = useSearchParams();
  const { pathname, hash } = useLocation();
  const navigate = useNavigate();

  function queryFor(page: number) {
    const next = new URLSearchParams(params);
    if (page > 1) next.set(parameter, String(page));
    else next.delete(parameter);
    return next;
  }

  useEffect(() => {
    if (!resolvedPage) return;
    const next = queryFor(Number(resolvedPage));
    if (next.toString() !== params.toString()) navigate({ pathname, search: next.toString(), hash }, { replace: true });
  }, [resolvedPage, params, navigate, pathname, hash, parameter]);

  return (page: number) => {
    const query = queryFor(page).toString();
    return `${pathname}${query ? `?${query}` : ""}${anchor ?? hash}`;
  };
}

function Pagination({ page, totalPages, createHref, label = "Pagination" }: {
  page: number; totalPages: number; createHref: (page: number) => string; label?: string;
}) {
  if (totalPages <= 1) return null;
  const firstNearby = Math.max(1, Math.min(page - 2, totalPages - 4));
  const nearby = Array.from({ length: Math.min(5, totalPages) }, (_, index) => firstNearby + index);
  const pages = [...new Set([1, ...nearby, totalPages])];
  return <nav className="pagination public-pagination" aria-label={label}>
    {page > 1 ? <Link to={createHref(page - 1)}>Previous</Link> : <span aria-disabled="true">Previous</span>}
    <ul>
      {pages.map((target, index) => <li key={target}>
        {index > 0 && target - pages[index - 1] > 1 && <span aria-hidden="true">…</span>}
        {target === page
          ? <span aria-current="page" aria-label={`Page ${target} of ${totalPages}`}>{target}</span>
          : <Link to={createHref(target)} aria-label={`Page ${target}`}>{target}</Link>}
      </li>)}
    </ul>
    {page < totalPages ? <Link to={createHref(page + 1)}>Next</Link> : <span aria-disabled="true">Next</span>}
  </nav>;
}
function ContentCover({ item, card = false }: {
  item: Pick<PostSummary, "cover_storage_path" | "cover_alt_text" | "cover_mime_type"> & { cover_caption?: string };
  card?: boolean;
}) {
  const path = item.cover_storage_path;
  if (!item.cover_mime_type.startsWith("image/") || !isUploadedMediaPath(path)) return null;
  const image = <img className="content-cover" src={styledMediaImage(path, card ? "card" : "cover")}
    alt={item.cover_alt_text} loading={card ? "lazy" : undefined} decoding="async" />;
  const narrow = card ? undefined : narrowMediaImage(path);
  const cover = narrow ? <picture><source media={narrowMediaQuery} srcSet={narrow} />{image}</picture> : image;
  return !card && item.cover_caption
    ? <figure className="content-cover-figure">{cover}<figcaption>{item.cover_caption}</figcaption></figure>
    : cover;
}

function PostCard({ post, preview = false }: { post: PostSummary; preview?: boolean }) {
  return <article className="post-card"><ContentCover item={post} card /><p className="date">{post.published_at.slice(0, 10)}</p><h2><Link to={`/posts/${post.slug}`} target={preview ? "_blank" : undefined} rel={preview ? "noreferrer" : undefined}>{post.title}</Link></h2><p>{post.excerpt}</p>{post.author_display_name && <p className="post-byline">{post.author_display_name}</p>}</article>;
}

type NavigationLink = { label: string; href: string; order?: string; parent_slug?: string; disabled?: string };

function compareNavigationOrder(left: NavigationLink, right: NavigationLink) {
  return Number(left.order || Infinity) - Number(right.order || Infinity);
}

function SiteNavigation({ showArticles, pages, links, preview = false }: {
  showArticles: boolean;
  pages?: { slug: string; label: string; order: string; parent_slug?: string }[];
  links?: NavigationLink[];
  preview?: boolean;
}) {
  const entries: NavigationLink[] = [
    ...(showArticles ? [{ label: "Articles", href: "/posts" }] : []),
    { label: "Search", href: "/search" }, { label: "Archive", href: "/archive" },
    { label: "Categories", href: "/categories" }, { label: "Tags", href: "/tags" },
  ];
  const pageEntries = (pages ?? []).map(({ slug, label, order, parent_slug }) => ({
    slug, label, parent_slug, href: `/pages/${encodeURIComponent(slug)}`, order, external: false,
  }));
  const activeLinks = (links ?? []).filter(({ disabled }) => disabled !== "1");
  const ordered = [
    ...pageEntries.filter(({ parent_slug }) => !parent_slug),
    ...activeLinks.filter(({ parent_slug }) => !parent_slug).map((item) => ({ ...item, slug: "", external: true })),
  ].sort(compareNavigationOrder);
  function renderEntry({ label, href }: NavigationLink, external: boolean) {
    if (preview) return <span title={href}>{label || "Untitled link"}</span>;
    return external ? <a href={href}>{label}</a> : <Link to={href}>{label}</Link>;
  }

  return <nav className="site-nav" aria-label={preview ? "Navigation preview" : "Primary navigation"}>
    {entries.map((entry) => <Fragment key={entry.href}>{renderEntry(entry, false)}</Fragment>)}
    {ordered.map((entry, index) => {
      const children = entry.slug ? [
        ...pageEntries.filter(({ parent_slug }) => parent_slug === entry.slug),
        ...activeLinks.filter(({ parent_slug }) => parent_slug === entry.slug).map((link) => ({ ...link, external: true })),
      ].sort(compareNavigationOrder) : [];
      return children.length ? <details key={entry.slug} className="site-submenu">
        <summary>{entry.label}</summary>
        <ul>
          <li>{renderEntry(entry, false)}</li>
          {children.map((child, position) => <li key={position}>{renderEntry(child, child.external)}</li>)}
        </ul>
      </details> : <Fragment key={`item-${index}`}>{renderEntry(entry, entry.external)}</Fragment>;
    })}
  </nav>;
}

function AppShell({ children }: { children: ReactNode }) {
  const { pathname } = useLocation();
  const auth = useAuth();
  const isAdmin = pathname === "/admin" || pathname.startsWith("/admin/");
  const metadata = useResource(getMetadata, isAdmin ? "admin" : "public");
  const navigation = useResource(getNavigation, isAdmin ? "admin" : "public", !isAdmin);
  const identity = metadata.data;
  const site = { title: identity?.site_title.trim() || "VJ Blog", tagline: identity?.site_tagline.trim() || "", homeSlug: identity?.home_page_slug ?? "", loading: metadata.loading };
  const logo = identity?.site_logo_storage_path ?? "";
  const favicon = identity?.site_favicon_storage_path ?? "";
  useEffect(() => {
    if (!isUploadedMediaPath(favicon)) return;
    const link = document.createElement("link");
    link.rel = "icon";
    link.href = styledMediaImage(favicon, "thumb");
    document.head.append(link);
    return () => link.remove();
  }, [favicon]);
  if (isAdmin) {
    return (
      <SiteContext.Provider value={site}>
        <div className={auth.status === "signedIn" ? "cms-shell" : "cms-shell cms-signed-out"}>
          <aside className="cms-sidebar">
            <Link className="cms-brand" to="/admin">{site.title}</Link>
            {auth.status === "signedIn" && <AdminNavigation />}
            <div className="cms-account">
              <Link to="/">View site</Link>
              {auth.user && <>
                <span>{auth.user.display_name || auth.user.username}</span>
                <button type="button" data-testid="admin-sign-out" onClick={() => void auth.signOut()}>Sign out</button>
              </>}
            </div>
          </aside>
          <main id="main-content" className="cms-main">{children}</main>
        </div>
      </SiteContext.Provider>
    );
  }
  return <SiteContext.Provider value={site}>
    <div className={identity?.public_theme === "classic" ? "app-shell classic-theme" : "app-shell"}>
      <header className="site-header">
        <Link className="brand" to="/">
          {isUploadedMediaPath(logo) && <img src={styledMediaImage(logo, "thumb")} alt={identity?.site_logo_alt_text ?? ""} width="32" height="32" style={{ objectFit: "contain", verticalAlign: "middle", marginInlineEnd: "0.5rem" }} />}
          {site.title}
        </Link>
        <SiteNavigation showArticles={!!site.homeSlug} pages={navigation.data?.items} links={navigation.data?.links} />
      </header>
      <main id="main-content">{children}</main>
      {identity?.site_footer_text && <footer>{identity.site_footer_text}</footer>}
    </div>
  </SiteContext.Provider>;
}

function HomePage() {
  const { homeSlug, loading } = useContext(SiteContext);
  if (loading) return <section className="content-column"><StatusPanel label="Loading homepage…" busy /></section>;
  return homeSlug ? <StaticPage slug={homeSlug} homepage /> : <ArticleIndex />;
}

function ArticleIndex() {
  const { title: siteTitle, tagline } = useContext(SiteContext); const [params] = useSearchParams(); const page = requestedPublicPage(params); const resource = useResource(() => listPosts(page), `posts:${page}`); useDocumentTitle(siteTitle);
  const pageHref = usePublicPageLinks(resource.data?.page);
  return <section className="content-column blog-index"><h1>Latest articles</h1>{tagline && <p className="lede">{tagline}</p>}{resource.loading && <StatusPanel label="Loading posts…" busy />}{!resource.loading && resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load posts." retry={resource.retry} />}{!resource.loading && !resource.error && resource.data?.items.length === 0 && <StatusPanel label="No posts yet." detail="Published posts will appear here when the API has content." />}{!resource.loading && !resource.error && resource.data && resource.data.items.length > 0 && <><div className="post-list">{resource.data.items.map((post) => <PostCard key={post.slug} post={post} />)}</div><Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={pageHref} /></>}</section>;
}

function CommentBody({ comment }: { comment: PublicComment }) {
  return <div id={`comment-${comment.id}`} className="comment-body">
    <strong>{comment.author_name}</strong> <time>{comment.created_at} UTC</time>
    <p>{comment.body}</p>
  </div>;
}

function PostComments({ slug }: { slug: string }) {
  const [params] = useSearchParams();
  const { hash } = useLocation();
  const requested = requestedPublicPage(params, "comments_page");
  const resource = useResource(() => getPostComments(slug, requested), `${slug}:${requested}`);
  const data = resource.data;
  const [name, setName] = useState("");
  const [body, setBody] = useState("");
  const [replyTo, setReplyTo] = useState<PublicComment | null>(null);
  const [submitting, setSubmitting] = useState(false);
  const [submitError, setSubmitError] = useState("");
  const [submitted, setSubmitted] = useState(false);
  const accepting = data?.accepting_comments === "1";
  const pageHref = usePublicPageLinks(data?.page, "comments_page", "#comments");
  useEffect(() => {
    if (!data || !/^#comment(?:s|-\d+)$/.test(hash)) return;
    document.getElementById(hash.slice(1))?.scrollIntoView();
  }, [data, hash]);

  if (resource.error !== null) return <ErrorState error={resource.error} retry={resource.retry} fallback="Unable to load comments." />;
  if (!data || (!data.items.length && !accepting)) return null;
  async function submit(form: HTMLFormElement) {
    const fields = new FormData(form);
    setSubmitting(true);
    setSubmitError("");
    setSubmitted(false);
    try {
      await submitPostComment(slug, {
        author_name: String(fields.get("author_name")), body: String(fields.get("body")), parent_id: replyTo?.id ?? "0",
      });
      setBody("");
      setReplyTo(null);
      setSubmitted(true);
    } catch (reason) {
      setSubmitError(errorMessage(reason, "Unable to submit your comment."));
    } finally {
      setSubmitting(false);
    }
  }
  return <section id="comments" aria-label="Comments" className="post-comments">
    <h2>Comments</h2>
    <ol>{data.items.map((thread) => <li key={thread.id}>
      <CommentBody comment={thread} />
      {accepting && <button type="button" className="secondary-button" disabled={submitting} onClick={() => {
        setReplyTo(thread);
        document.getElementById("comment-name")?.focus();
      }}>Reply</button>}
      {thread.replies.length > 0 && <ol>{thread.replies.map((reply) => <li key={reply.id}><CommentBody comment={reply} /></li>)}</ol>}
    </li>)}</ol>
    <Pagination page={Number(data.page)} totalPages={Number(data.total_pages)} createHref={pageHref} label="Comment pages" />
    {accepting && <form className="admin-form" onSubmit={(event) => {
      event.preventDefault();
      if (!submitting) void submit(event.currentTarget);
    }}>
      <h3>{replyTo ? `Reply to ${replyTo.author_name}` : "Leave a comment"}</h3>
      {replyTo && <button type="button" className="secondary-button" disabled={submitting} onClick={() => setReplyTo(null)}>Cancel reply</button>}
      <label htmlFor="comment-name">Name</label><input id="comment-name" name="author_name" value={name} onChange={(event) => setName(event.target.value)} maxLength={80} required disabled={submitting} />
      <label htmlFor="comment-text">Comment</label><textarea id="comment-text" name="body" value={body} onChange={(event) => setBody(event.target.value)} maxLength={4000} rows={4} required disabled={submitting} />
      {submitError && <StatusPanel label={submitError} tone="error" />}
      {submitted && <StatusPanel label="Your comment was submitted for moderation." />}
      <button type="submit" disabled={submitting}>{submitting ? "Submitting…" : "Submit comment"}</button>
    </form>}
  </section>;
}

function PostPage() {
  const { slug = "" } = useParams(); const siteTitle = useSiteTitle(); const resource = useResource(() => getPost(slug), `post:${slug}`); useDocumentTitle(resource.data?.post.title ? `${resource.data.post.title} · ${siteTitle}` : `Post · ${siteTitle}`);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading post…" busy /></section>;
  if (resource.error && isNotFound(resource.error)) return <NotFoundPage />;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load the post." retry={resource.retry} /><Link to="/posts">Back to posts</Link></section>;
  if (!resource.data) return <NotFoundPage />;
  const post = resource.data.post;
  return <article className="content-column post-detail"><Link to="/posts">← All posts</Link><p className="date">{post.published_at}</p><h1>{post.title}</h1>
    {post.author_display_name && <p className="post-byline">By {post.author_display_name}</p>}
    <p className="lede">{post.excerpt}</p><ContentCover item={post} /><SafeHtml html={post.body_html} />
    {(post.categories.length > 0 || post.tags.length > 0) && <nav className="article-taxonomy" aria-label="Article categories and tags">
      {post.categories.map((term) => <Link key={term.id} to={`/categories/${encodeURIComponent(term.slug)}`}>{term.name}</Link>)}
      {post.tags.map((term) => <Link key={term.id} to={`/tags/${encodeURIComponent(term.slug)}`}>#{term.name}</Link>)}
    </nav>}
    <PostComments key={post.slug} slug={post.slug} />
  </article>;
}

function PagePage() {
  const { slug = "" } = useParams();
  return <StaticPage slug={slug} />;
}

function StaticPage({ slug, homepage = false }: { slug: string; homepage?: boolean }) {
  const siteTitle = useSiteTitle(); const resource = useResource(() => getPage(slug), `page:${slug}`); useDocumentTitle(resource.data?.page.title ? `${resource.data.page.title} · ${siteTitle}` : `Page · ${siteTitle}`);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading page…" busy /></section>;
  if (resource.error && isNotFound(resource.error)) return homepage ? <ArticleIndex /> : <NotFoundPage />;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load the page." retry={resource.retry} /></section>;
  if (!resource.data) return <NotFoundPage />;
  const page = resource.data.page;
  return <article className="content-column post-detail"><Link to="/posts">← All posts</Link>{!homepage && <p className="eyebrow">Page</p>}<h1>{page.title}</h1><p className="lede">{page.excerpt}</p><ContentCover item={page} /><SafeHtml html={page.body_html} /></article>;
}

function SearchPage() {
  const siteTitle = useSiteTitle(); const [params] = useSearchParams(); const query = (params.get("q") ?? "").trim(); const page = requestedPublicPage(params); const resource = useResource(() => searchPosts(query, page), `search:${query}:${page}`, query.length > 0); useDocumentTitle(query ? `Search: ${query} · ${siteTitle}` : `Search · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  return <section className="content-column"><p className="eyebrow">Search</p><h1>Find a post.</h1><SearchForm initialQuery={query} />{!query && <StatusPanel label="Enter a search term." detail="Search covers public post titles, excerpts, and content." />}{query && resource.loading && <StatusPanel label="Searching…" busy />}{query && !resource.loading && resource.error !== null && <ErrorState error={resource.error} fallback="Unable to search posts." retry={resource.retry} />}{query && !resource.loading && !resource.error && resource.data?.items.length === 0 && <StatusPanel label="No matching posts." detail={`No public posts matched “${query}”.`} />}{query && !resource.loading && !resource.error && resource.data && resource.data.items.length > 0 && <><p className="result-count">Results for “{resource.data.query}”</p><div className="post-list">{resource.data.items.map((post) => <PostCard key={post.slug} post={post} />)}</div><Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={pageHref} /></>}</section>;
}
function SearchForm({ initialQuery }: { initialQuery: string }) {
  const [value, setValue] = useState(initialQuery); const navigate = useNavigate(); useEffect(() => setValue(initialQuery), [initialQuery]);
  return <form className="search-form" onSubmit={(event) => { event.preventDefault(); const query = value.trim(); navigate(query ? `/search?q=${encodeURIComponent(query)}` : "/search"); }}><label htmlFor="search-query">Search posts</label><div className="search-controls"><input id="search-query" value={value} onChange={(event) => setValue(event.target.value)} placeholder="Try a title or topic" /><button type="submit">Search</button></div></form>;
}

function TaxonomyPage({ kind }: { kind: "categories" | "tags" }) {
  const title = kind === "categories" ? "Categories" : "Tags";
  const siteTitle = useSiteTitle();
  const [params] = useSearchParams();
  const page = requestedPublicPage(params);
  const resource = useResource(() => getTaxonomyDirectory(kind, page), `${kind}:${page}`);
  useDocumentTitle(`${title} · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  return <section className="content-column">
    <h1>{title}</h1>
    {resource.loading && <StatusPanel label={`Loading ${kind}…`} busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback={`Unable to load ${kind}.`} retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={`No ${kind} yet.`} />}
    {resource.data && <>
      <div className="taxonomy-list">{resource.data.items.map((item) => <article className="taxonomy-card" key={item.slug}>
        <h2><Link to={`/${kind}/${encodeURIComponent(item.slug)}`}>{item.name}</Link></h2>
        {item.description && <p>{item.description}</p>}
        {item.public_post_count !== undefined && <span>{item.public_post_count} public posts</span>}
      </article>)}</div>
      <Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)}
        createHref={pageHref} />
    </>}
  </section>;
}

function TaxonomyTermPage({ kind }: { kind: "categories" | "tags" }) {
  const { slug = "" } = useParams();
  const siteTitle = useSiteTitle();
  const [params] = useSearchParams();
  const page = requestedPublicPage(params);
  const href = `/${kind}/${encodeURIComponent(slug)}`;
  const resource = useResource(() => getTermArticles(kind, slug, page), `${href}:${page}`);
  useDocumentTitle(`${resource.data?.term.name ?? slug} · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  if (resource.error && isNotFound(resource.error)) return <NotFoundPage />;
  return <section className="content-column">
    <Link to={`/${kind}`}>← {kind === "categories" ? "Categories" : "Tags"}</Link>
    {resource.loading && <StatusPanel label="Loading articles…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load articles." retry={resource.retry} />}
    {resource.data && <>
      <h1>{resource.data.term.name}</h1>
      {resource.data.term.description && <p className="lede">{resource.data.term.description}</p>}
      <div className="post-list">{resource.data.items.map((post) => <article className="post-card" key={post.id}>
        <p className="date">{post.published_at.slice(0, 10)}</p>
        <h2><Link to={`/posts/${encodeURIComponent(post.slug)}`}>{post.title}</Link></h2><p>{post.excerpt}</p>
      </article>)}</div>
      <Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)}
        createHref={pageHref} />
    </>}
  </section>;
}

function ArchiveIndexPage() {
  const siteTitle = useSiteTitle();
  const [params] = useSearchParams();
  const page = requestedPublicPage(params);
  const resource = useResource(() => getArchive(page), `archive:${page}`);
  useDocumentTitle(`Archive · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  return <section className="content-column">
    <h1>Browse by date</h1>
    {resource.loading && <StatusPanel label="Loading archive…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load the archive." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="The archive is empty." />}
    {resource.data && <>
      <div className="archive-list">{resource.data.items.map((period) => <article className="archive-card" key={`${period.year}-${period.month}`}>
        <Link to={`/archive/${period.year}/${period.month}`}><strong>{period.label}</strong><span>{period.post_count} posts</span></Link>
      </article>)}</div>
      <Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)}
        createHref={pageHref} />
    </>}
  </section>;
}

function ArchivePeriodPage() {
  const { year = "", month } = useParams(); const siteTitle = useSiteTitle(); const [params] = useSearchParams(); const page = requestedPublicPage(params); const resource = useResource<ArchivePayload>(() => month ? getArchiveMonth(year, month, page) : getArchiveYear(year, page), `archive:${year}:${month ?? "year"}:${page}`); useDocumentTitle(`${month ? `${year}-${month}` : year} archive · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading archive posts…" busy /></section>;
  if (resource.error && isNotFound(resource.error)) return <NotFoundPage />;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load archive posts." retry={resource.retry} /></section>;
  if (!resource.data) return <NotFoundPage />;
  return <section className="content-column"><Link to="/archive">← Full archive</Link><p className="eyebrow">Archive</p><h1>{month ? `${year}-${month}` : year}</h1>{resource.data.items.length === 0 ? <StatusPanel label="No posts in this period." /> : <div className="post-list">{resource.data.items.map((post) => <article className="post-card" key={post.slug}><p className="date">{post.published_at}</p><h2><Link to={`/posts/${post.slug}`}>{post.title}</Link></h2><p>{post.excerpt}</p></article>)}</div>}<Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={pageHref} /></section>;
}

function NotFoundPage() {
  const siteTitle = useSiteTitle(); useDocumentTitle(`Not found · ${siteTitle}`);
  return <section className="content-column status-page"><p className="eyebrow">404</p><h1>That page does not exist.</h1><p className="lede">The link may be outdated or the content may no longer be public.</p><Link className="button-link" to="/">Back to posts</Link></section>;
}

type AuthState = {
  status: "loading" | "signedOut" | "signedIn" | "unavailable";
  user: AuthUser | null;
  error: unknown;
  refresh: () => Promise<void>;
  signIn: (user: AuthUser) => void;
  signOut: () => Promise<void>;
};
const AuthContext = createContext<AuthState>({ status: "loading", user: null, error: null, refresh: async () => {}, signIn: () => {}, signOut: async () => {} });
function useAuth() { return useContext(AuthContext); }

function AuthProvider({ children }: { children: ReactNode }) {
  const { pathname } = useLocation();
  const inAdmin = pathname.startsWith("/admin/") || pathname === "/admin";
  const [status, setStatus] = useState<AuthState["status"]>("loading");
  const [user, setUser] = useState<AuthUser | null>(null);
  const [error, setError] = useState<unknown>(null);
  const refreshVersion = useRef(0);
  const refresh = useCallback(async () => {
    const version = ++refreshVersion.current;
    setError(null);
    try {
      const session = await getSession();
      if (version !== refreshVersion.current) return;
      setUser(session.user ?? null);
      setStatus(session.user ? "signedIn" : "signedOut");
    } catch (reason) {
      if (version !== refreshVersion.current) return;
      setError(reason);
      setStatus((current) => current === "signedIn" ? current : "unavailable");
    }
  }, []);
  const markSignedOut = useCallback(() => {
    refreshVersion.current += 1;
    setError(null);
    setUser(null);
    setStatus("signedOut");
  }, []);
  useEffect(() => onSessionEnd(markSignedOut), [markSignedOut]);
  useEffect(() => {
    if (inAdmin) void refresh();
  }, [inAdmin, refresh]);

  const signIn = (nextUser: AuthUser) => {
    refreshVersion.current += 1;
    setError(null);
    setUser(nextUser);
    setStatus("signedIn");
  };
  const signOut = async () => {
    try {
      await logout();
      markSignedOut();
    } catch (reason) {
      setError(reason);
    }
  };
  return <AuthContext.Provider value={{ status, user, error, refresh, signIn, signOut }}>{children}</AuthContext.Provider>;
}

function AdminLoginPage() {
  const auth = useAuth();
  const { state } = useLocation();
  const navigate = useNavigate();
  const destination = typeof state?.returnTo === "string" && /^\/admin(?:[/?#]|$)/.test(state.returnTo)
    ? state.returnTo : "/admin/posts";
  const [username, setUsername] = useState("");
  const [password, setPassword] = useState("");
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);
  useDocumentTitle("Admin login");

  if (auth.status === "loading") return <StatusPanel label="Checking admin session…" busy />;
  if (auth.status === "signedIn") return <Navigate to={destination} replace />;
  if (auth.status === "unavailable") return <ErrorState error={auth.error} fallback="Unable to check the admin session." retry={() => void auth.refresh()} />;
  return (
    <section className="content-column admin-page">
      <h1>Sign in to publish</h1>
      <form className="admin-form" data-testid="admin-login-form" onSubmit={async (event) => {
        event.preventDefault();
        setBusy(true);
        setError("");
        try {
          const session = await login(username, password);
          if (!session.user) throw new Error("The API did not return an authenticated user.");
          auth.signIn(session.user);
          navigate(destination, { replace: true });
        } catch (reason) {
          setError(errorMessage(reason, "Unable to sign in."));
        } finally {
          setBusy(false);
        }
      }}>
        <label htmlFor="admin-username">Username</label>
        <input id="admin-username" value={username} onChange={(event) => setUsername(event.target.value)} autoComplete="username" required />
        <label htmlFor="admin-password">Password</label>
        <input id="admin-password" type="password" value={password} onChange={(event) => setPassword(event.target.value)} autoComplete="current-password" required />
        {error && <StatusPanel label={error} tone="error" />}
        <button type="submit" data-testid="admin-sign-in" disabled={busy}>{busy ? "Signing in…" : "Sign in"}</button>
      </form>
    </section>
  );
}

function AdminRoute({ children }: { children: ReactNode }) {
  const auth = useAuth();
  const { pathname, search, hash } = useLocation();
  if (auth.status === "loading") return <StatusPanel label="Checking admin session…" busy />;
  if (auth.status === "unavailable") return <ErrorState error={auth.error} fallback="Unable to check the admin session." retry={() => void auth.refresh()} />;
  if (auth.status === "signedOut") return <Navigate to="/admin/login" replace state={{ returnTo: pathname + search + hash }} />;
  if (auth.user?.role === "author" && !/^\/admin\/posts(?:\/(?:new|[0-9]+(?:\/(?:review-history|revisions))?))?$/.test(pathname)) return <Navigate to="/admin/posts" replace />;
  return <>{auth.error !== null && <ErrorState error={auth.error} fallback="Unable to complete the session request." retry={() => void auth.refresh()} />}{children}</>;
}

const adminPageSizes = ["20", "50", "100"] as const;
type AdminCollection = Parameters<typeof listAdminCollection>[0];
type ListFilter = { name: string; label: string; options: readonly (readonly [string, string])[] };

const publicationStatuses = [
  ["", "All statuses"], ["draft", "Draft"], ["published", "Published"],
] as const;
const visibilityFilter = { name: "visibility", label: "Visibility", options: [
  ["", "All visibility"], ["public", "Public"], ["private", "Private"],
] } as const;
const postStatuses = [...publicationStatuses, ["scheduled", "Scheduled"], ["archived", "Archived"], ["trash", "Trash"]] as const;

function useAdminList<K extends AdminCollection>(collection: K, showReferences = false) {
  const [params, setParams] = useSearchParams();
  const { pathname } = useLocation();
  const query = new URLSearchParams(params);
  const explicitSize = adminPageSizes.find((size) => size === params.get("page_size"));
  const preference = useResource(() => getAdminListPreference(collection), collection, !explicitSize);
  query.set("page", String(positivePage(params.get("page"))));
  query.set("page_size", explicitSize ?? preference.data?.page_size ?? "20");
  const waitingForPreference = !explicitSize && preference.loading;
  const requestQuery = new URLSearchParams(query);
  if (collection === "posts" || collection === "pages") requestQuery.set("status_counts", "1");
  if (collection === "media" && showReferences) requestQuery.set("references", "1");
  const list = useResource(() => listAdminCollection(collection, requestQuery), `${collection}:${requestQuery}`, !waitingForPreference);
  const resource = { ...list, loading: waitingForPreference || list.loading };
  const resolvedPage = resource.data?.page;

  useEffect(() => {
    if (!resolvedPage) return;
    const supplied = params.getAll("page");
    if (supplied.length === 0 && resolvedPage === "1") return;
    if (supplied.length === 1 && supplied[0] === resolvedPage) return;
    const next = new URLSearchParams(params);
    next.set("page", resolvedPage);
    setParams(next, { replace: true });
  }, [resolvedPage, params, pathname]);

  function pageHref(page: number) {
    const next = new URLSearchParams(query);
    next.set("page", String(page));
    return `${pathname}?${next}`;
  }

  async function applyFilters(form: HTMLFormElement) {
    const submittedLocation = window.location.href;
    const next = new URLSearchParams(params);
    for (const [name, value] of new FormData(form)) {
      const entry = String(value).trim();
      if (entry) next.set(name, entry);
      else next.delete(name);
    }
    next.delete("page");
    const newSize = adminPageSizes.find((size) => size === next.get("page_size"));
    if (newSize && newSize !== query.get("page_size")) await saveAdminListPreference(collection, newSize);
    if (window.location.href === submittedLocation) setParams(next);
  }

  return { resource, query, pageHref, applyFilters };
}

function AdminListFilters({ query, apply, filters, dateField, taxonomy = false, postFilter = false }: {
  query: URLSearchParams;
  apply: (form: HTMLFormElement) => Promise<void>;
  filters: readonly ListFilter[];
  dateField?: "uploaded" | "published" | "recorded";
  taxonomy?: boolean;
  postFilter?: boolean;
}) {
  const [applying, setApplying] = useState(false);
  const [applyError, setApplyError] = useState("");
  const key = JSON.stringify(["q", "page_size", "category_id", "tag_id", "author_id", "post_id", `${dateField}_from`, `${dateField}_through`, ...filters.map(({ name }) => name)].map((name) => query.get(name)));
  const dateLabel = dateField ? dateField[0].toUpperCase() + dateField.slice(1) : "";
  return <form className="cms-filters" key={key} onSubmit={(event) => {
    event.preventDefault();
    if (applying) return;
    setApplying(true);
    setApplyError("");
    void apply(event.currentTarget)
      .catch(() => setApplyError("Could not save the page size. Try again."))
      .finally(() => setApplying(false));
  }}>
    <label>Search <input type="search" name="q" defaultValue={query.get("q") ?? ""} /></label>
    {filters.map(({ name, label, options }) =>
      <label key={name}>{label}<select name={name} defaultValue={query.get(name) ?? ""}>
        {options.map(([value, text]) => <option key={value} value={value}>{text}</option>)}
      </select></label>,
    )}
    {postFilter && <label>Post ID <input name="post_id" inputMode="numeric" pattern="[0-9]+" defaultValue={query.get("post_id") ?? ""} /></label>}
    {dateField && <>
      <label>{dateLabel} from (UTC) <input type="date" name={`${dateField}_from`} defaultValue={query.get(`${dateField}_from`) ?? ""} /></label>
      <label>{dateLabel} through (UTC) <input type="date" name={`${dateField}_through`} defaultValue={query.get(`${dateField}_through`) ?? ""} /></label>
    </>}
    {taxonomy && <>
      <AdminTermFilter collection="categories" field="category_id" value={query.get("category_id")} />
      <AdminTermFilter collection="tags" field="tag_id" value={query.get("tag_id")} />
      <AdminAuthorFilter value={query.get("author_id")} />
    </>}
    <label>Items per page <select name="page_size" defaultValue={query.get("page_size") ?? "20"}>
      {adminPageSizes.map((size) => <option key={size} value={size}>{size}</option>)}
    </select></label>
    <button type="submit" disabled={applying}>Filter</button>
    {applyError && <StatusPanel label={applyError} tone="error" />}
  </form>;
}

function AdminAuthorFilter({ value, assignable = false }: { value: string | null; assignable?: boolean }) {
  const [authorId, setAuthorId] = useState(value ?? "");
  const [open, setOpen] = useState(false);
  const [input, setInput] = useState("");
  const [search, setSearch] = useState({ q: "", page: 1 });
  const mode: Record<string, string> = assignable ? { assignable: "1" } : {};
  const selection = useResource(() => listAdminAuthors(new URLSearchParams({ id: authorId, page_size: "1" })), authorId, !!authorId && authorId !== "unassigned");
  const query = new URLSearchParams({ ...mode, q: search.q, page: String(search.page), page_size: "20" });
  const results = useResource(() => listAdminAuthors(query), query.toString(), open);
  const author = selection.data?.items[0];
  const data = results.data;
  const page = Number(data?.page ?? 1);
  const totalPages = Number(data?.total_pages ?? 1);
  function applySearch() { setSearch({ q: input.trim(), page: 1 }); }

  return <fieldset>
    <legend>Author</legend>
    <input type="hidden" name="author_id" value={authorId} />
    {authorId && <p>
      {authorId === "unassigned" ? "Unassigned" : author ? author.display_name || author.username : `#${authorId}`}
      {" "}<button type="button" className="secondary-button" onClick={() => setAuthorId("")}>Clear author filter</button>
    </p>}
    <button type="button" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>Find author</button>
    {open && <div>
      <label>Search authors <input type="search" value={input} onChange={(event) => setInput(event.target.value)}
        onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            applySearch();
          }
        }} /></label>
      <button type="button" onClick={applySearch}>Search authors</button>
      <button type="button" className="secondary-button" onClick={() => { setAuthorId("unassigned"); setOpen(false); }}>Unassigned</button>
      {results.loading && <StatusPanel label="Loading authors…" busy />}
      {results.error !== null && <ErrorState error={results.error} retry={results.retry} fallback="Unable to load authors." />}
      {data?.items.length === 0 && <p>No authors found.</p>}
      {data?.items.map((item) => <button type="button" key={item.id} className="secondary-button" onClick={() => {
        setAuthorId(item.id);
        setOpen(false);
      }}>{item.display_name ? `${item.display_name} (@${item.username})` : item.username}</button>)}
      {totalPages > 1 && <nav aria-label="Author result pages" className="pagination">
        <button type="button" disabled={page <= 1} onClick={() => setSearch({ ...search, page: page - 1 })}>Previous</button>
        <span>Page {page} of {totalPages}</span>
        <button type="button" disabled={page >= totalPages} onClick={() => setSearch({ ...search, page: page + 1 })}>Next</button>
      </nav>}
    </div>}
  </fieldset>;
}

function AdminTermFilter({ collection, field, value }: {
  collection: "categories" | "tags";
  field: string;
  value: string | null;
}) {
  const [selected, setSelected] = useState(value ? [value] : []);
  return <>
    <input type="hidden" name={field} value={selected[0] ?? ""} />
    <TaxonomyPicker collection={collection} selected={selected} onChange={setSelected} single />
  </>;
}

function AdminStatusViews({ query, counts, statuses }: {
  query: URLSearchParams;
  counts?: Record<string, string>;
  statuses: readonly (readonly [string, string])[];
}) {
  const active = query.get("status") ?? "";
  const all = Object.entries(counts ?? {}).reduce((total, [status, count]) =>
    status === "trash" ? total : total + Number(count), 0);
  return <nav className="admin-status-views" aria-label="Publication status">
    {statuses.map(([status, label]) => {
      const next = new URLSearchParams(query);
      next.delete("page");
      if (status) next.set("status", status);
      else next.delete("status");
      const count = status ? counts?.[status] ?? "0" : all;
      return <Link key={status} to={`?${next}`} aria-current={active === status ? "page" : undefined}
        >{status ? label : "All"}{counts && ` (${count})`}</Link>;
    })}
  </nav>;
}

function AdminListPager({ data, createHref }: {
  data: ListPage<unknown>;
  createHref: (page: number) => string;
}) {
  const navigate = useNavigate();
  const page = Number(data.page);
  const totalPages = Number(data.total_pages);
  return <nav className="pagination admin-list-pager" aria-label="List pagination">
    <span>{data.total_items} results</span>
    {totalPages > 1 && <>
      {page > 1 && <><Link to={createHref(1)}>First</Link><Link to={createHref(page - 1)}>Previous</Link></>}
      <form key={page} onSubmit={(event) => {
        event.preventDefault();
        const target = Number(new FormData(event.currentTarget).get("page"));
        if (Number.isInteger(target) && target >= 1 && target <= totalPages) navigate(createHref(target));
      }}>
        <label>Page <input type="number" name="page" min={1} max={totalPages} defaultValue={page} required /></label>
        <span> of {totalPages}</span>
        <button type="submit">Go</button>
      </form>
      {page < totalPages && <><Link to={createHref(page + 1)}>Next</Link><Link to={createHref(totalPages)}>Last</Link></>}
    </>}
  </nav>;
}

const contentColumns = ["Status", "Updated"] as const;
const mediaColumns = ["Type", "Size", "Storage", "Uploaded (UTC)", "Content reference"] as const;

function useAdminColumns<T extends string>(screen: "posts" | "pages" | "media", columns: readonly T[]) {
  const { user } = useAuth();
  const key = `vjblog.columns.${user?.id ?? ""}.${screen}`;
  const [hidden, setHidden] = useState<T[]>(() => {
    try {
      const saved: unknown = JSON.parse(localStorage.getItem(key) ?? "[]");
      return Array.isArray(saved) ? columns.filter((column) => saved.includes(column)) : [];
    } catch {
      return [];
    }
  });

  function toggle(column: T) {
    const next = hidden.includes(column) ? hidden.filter((item) => item !== column) : [...hidden, column];
    setHidden(next);
    try { localStorage.setItem(key, JSON.stringify(next)); }
    catch { /* Keep the selection for the current visit. */ }
  }

  return {
    visible: (column: T) => !hidden.includes(column),
    controls: <details className="admin-columns">
      <summary>Table columns</summary>
      <div role="group" aria-label="Optional columns">
        {columns.map((column) => <label key={column}>
          <input type="checkbox" checked={!hidden.includes(column)} onChange={() => toggle(column)} /> {column}
        </label>)}
      </div>
    </details>,
  };
}

type QuickEditItem = { id: string; title: string; slug: string; status: string; updated_at: string };

function BatchStatusAction({ collection, disabled, apply }: {
  collection: "posts" | "pages";
  disabled: boolean;
  apply: (status: string) => void;
}) {
  const [status, setStatus] = useState("");
  return <>
    <label>Change status <select value={status} disabled={disabled} onChange={(event) => setStatus(event.target.value)}>
      <option value="">Choose status</option>
      <option value="draft">Draft</option>
      <option value="published">Published</option>
      {collection === "posts" && <option value="archived">Archived</option>}
    </select></label>
    <button type="button" disabled={disabled || !status} onClick={() => apply(status)}>Apply status</button>
  </>;
}

function BatchTaxonomyAction({ disabled, apply }: {
  disabled: boolean;
  apply: (kind: "category" | "tag", operation: "add" | "remove", termId: string) => void;
}) {
  const [kind, setKind] = useState<"category" | "tag">("category");
  const [operation, setOperation] = useState<"add" | "remove">("add");
  const [selected, setSelected] = useState<string[]>([]);
  return <details>
    <summary>Change categories or tags</summary>
    <fieldset disabled={disabled}>
      <legend>Batch taxonomy</legend>
      <label>Term type <select value={kind} onChange={(event) => {
        setKind(event.target.value === "tag" ? "tag" : "category");
        setSelected([]);
      }}>
        <option value="category">Category</option><option value="tag">Tag</option>
      </select></label>
      <label>Operation <select value={operation} onChange={(event) => setOperation(event.target.value === "remove" ? "remove" : "add")}>
        <option value="add">Add</option><option value="remove">Remove</option>
      </select></label>
      <TaxonomyPicker key={kind} collection={kind === "category" ? "categories" : "tags"} selected={selected} onChange={setSelected} single />
      <button type="button" disabled={!selected.length} onClick={() => apply(kind, operation, selected[0])}>Apply taxonomy</button>
    </fieldset>
  </details>;
}

async function changeContentStatuses(collection: "posts" | "pages", selected: QuickEditItem[], status: string) {
  const { results } = await batchAdminContentStatus(collection, status,
    selected.map(({ id, updated_at }) => ({ id, expected_updated_at: updated_at })),
  );
  const titles = new Map(selected.map(({ id, title, slug }) => [id, title || slug]));
  return results.map((result) => ({ ...result, title: titles.get(result.id) ?? result.id }));
}

function QuickEditRow({ item, collection, colSpan, close, saved }: {
  item: QuickEditItem;
  collection: "posts" | "pages";
  colSpan: number;
  close: () => void;
  saved: () => void;
}) {
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [conflict, setConflict] = useState(false);
  const statuses = (collection === "posts" ? postStatuses : publicationStatuses)
    .filter(([state]) => state && state !== "trash" && (state !== "scheduled" || item.status === "scheduled"));

  async function submit(form: HTMLFormElement) {
    const data = new FormData(form);
    setBusy(true);
    setError("");
    try {
      await quickEditAdminContent(collection, item.id, {
        title: String(data.get("title")), slug: String(data.get("slug")),
        status: String(data.get("status")), expected_updated_at: item.updated_at,
      });
      saved();
    } catch (reason) {
      setConflict(reason instanceof ApiError && reason.code === "content_conflict");
      setError(errorMessage(reason, "Unable to save changes."));
    } finally {
      setBusy(false);
    }
  }

  return <tr><td colSpan={colSpan}>
    <form className="cms-filters" aria-label={`Quick edit ${item.title}`} onSubmit={(event) => {
      event.preventDefault();
      if (!busy && !conflict) void submit(event.currentTarget);
    }}>
      <label>Title <input name="title" defaultValue={item.title} required /></label>
      <label>Slug <input name="slug" defaultValue={item.slug} required /></label>
      <label>Status <select name="status" defaultValue={item.status}>{statuses.map(([state, label]) =>
        <option value={state} key={state}>{label}</option>
      )}</select></label>
      <button type="submit" disabled={busy || conflict}>Save changes</button>
      <button type="button" className="secondary-button" disabled={busy} onClick={close}>Cancel</button>
      {conflict && <button type="button" className="secondary-button" onClick={saved}>Reload list</button>}
      {error && <StatusPanel label={error} tone="error" />}
    </form>
  </td></tr>;
}

function AdminPostsRoute() {
  const { user } = useAuth();
  return user?.role === "author" ? <AuthorDraftsPage /> : <AdminPostsPage />;
}

function AuthorDraftsPage() {
  const { resource, query, pageHref, applyFilters } = useAdminList("posts");
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  useDocumentTitle("My drafts");

  async function submit(post: QuickEditItem) {
    setBusy(true);
    setError("");
    try {
      await changePostReview(post.id, "submit", post.updated_at);
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to submit the draft for review."));
    } finally {
      setBusy(false);
    }
  }

  async function changeTrash(post: QuickEditItem) {
    setBusy(true);
    setError("");
    try {
      await changeAdminPostTrash(post.id, post.status === "trash" ? "recover" : "trash", post.updated_at);
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to change the draft’s Trash state."));
    } finally {
      setBusy(false);
    }
  }

  return <section className="content-column admin-page">
    <div className="admin-heading"><h1>My drafts</h1><Link className="button-link" to="/admin/posts/new">New draft</Link></div>
    <AdminStatusViews query={query} counts={resource.data?.status_counts}
      statuses={[["", "All statuses"], ["draft", "Draft"], ["trash", "Trash"]]} />
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "sort", label: "Sort", options: [["", "Recently updated"], ["oldest", "Oldest update"], ["title", "Title"]] },
    ]} />
    {error && <StatusPanel label={error} tone="error" />}
    {resource.loading && <StatusPanel label="Loading drafts…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load drafts." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No drafts found." />}
    {resource.data && <>
      <div className="taxonomy-list">
        {resource.data.items.map((post) => <article className="taxonomy-card" key={post.id}>
          <h2>{post.status === "draft" && post.review_state !== "submitted" && post.review_state !== "approved"
            ? <Link to={`/admin/posts/${post.id}`}>{post.title || post.slug}</Link> : post.title || post.slug}</h2>
          <p>{post.status === "trash" ? "In Trash" : post.review_state ? `Review: ${post.review_state}` : "Draft"}</p>
          {post.status === "draft" && <Link to={`/admin/posts/${post.id}/review-history`}>Review history</Link>}
          {post.status === "draft" && <Link to={`/admin/posts/${post.id}/revisions`}>Revisions</Link>}
          {post.status === "draft" && !post.review_state &&
            <button type="button" disabled={busy} onClick={() => void submit(post)}>Submit for review</button>}
          {(post.status === "trash" || (post.status === "draft" && post.review_state !== "submitted" && post.review_state !== "approved")) &&
            <button type="button" className="secondary-button" disabled={busy} onClick={() => void changeTrash(post)}>
              {post.status === "trash" ? "Recover" : "Move to Trash"}
            </button>}
        </article>)}
      </div>
      <AdminListPager data={resource.data} createHref={pageHref} />
    </>}
  </section>;
}

function AdminPostsPage() {
  const navigate = useNavigate();
  const { search } = useLocation();
  const editorState = { listSearch: search };
  const { resource, query, pageHref, applyFilters } = useAdminList("posts");
  const columns = useAdminColumns("posts", contentColumns);
  const [assigning, setAssigning] = useState<string | null>(null);
  const [edit, setEdit] = useState<QuickEditItem | null>(null);
  const scopeQuery = new URLSearchParams(query);
  scopeQuery.delete("page");
  const scope = scopeQuery.toString();
  const [selection, setSelection] = useState<{ scope: string; rows: QuickEditItem[] }>({ scope, rows: [] });
  const selected = selection.scope === scope ? selection.rows : [];
  const [batchResults, setBatchResults] = useState<{ title: string; id: string; outcome: string }[]>([]);
  const colSpan = 3 + contentColumns.filter(columns.visible).length;
  const [deleting, setDeleting] = useState<string | null>(null);
  const [error, setError] = useState("");
  useDocumentTitle("Posts");

  useEffect(() => {
    setSelection((current) => current.scope === scope ? current : { scope, rows: [] });
    setEdit(null);
    setAssigning(null);
    setBatchResults([]);
  }, [scope]);

  function togglePost(post: QuickEditItem, checked: boolean) {
    if (checked && selected.length >= 100) {
      setError("You can select up to 100 posts at a time.");
      return;
    }
    setError("");
    setSelection({ scope, rows: checked ? [...selected, post] : selected.filter((row) => row.id !== post.id) });
  }

  async function changeSelectedTrash() {
    if (!selected.length || deleting !== null) return;
    const recovering = query.get("status") === "trash";
    if (!recovering && !window.confirm(`Move ${selected.length} selected posts to Trash?`)) return;
    setDeleting("batch");
    setEdit(null);
    setError("");
    setBatchResults([]);
    try {
      const { results } = await batchAdminContentTrash("posts", recovering ? "recover" : "trash",
        selected.map(({ id, updated_at }) => ({ id, expected_updated_at: updated_at })),
      );
      const titles = new Map(selected.map(({ id, title, slug }) => [id, title || slug]));
      setBatchResults(results.map((result) => ({ ...result, title: titles.get(result.id) ?? result.id })));
      setSelection((current) => current.scope === scope ? { scope, rows: [] } : current);
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to update selected posts."));
    } finally {
      setDeleting(null);
    }
  }

  async function changeSelectedStatus(status: string) {
    if (deleting !== null || !selected.length || !window.confirm(`Change the status of ${selected.length} selected posts to ${status}?`)) return;
    setDeleting("batch");
    setEdit(null);
    setError("");
    setBatchResults([]);
    try {
      setBatchResults(await changeContentStatuses("posts", selected, status));
      setSelection((current) => current.scope === scope ? { scope, rows: [] } : current);
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to change status."));
    } finally {
      setDeleting(null);
    }
  }

  async function changeSelectedTaxonomy(kind: "category" | "tag", operation: "add" | "remove", termId: string) {
    if (deleting !== null || !selected.length ||
      !window.confirm(`${operation === "add" ? "Add" : "Remove"} the selected ${kind} for ${selected.length} posts?`)) return;
    setDeleting("batch");
    setEdit(null);
    setError("");
    setBatchResults([]);
    try {
      const { results } = await batchAdminPostTaxonomy(kind, operation, termId,
        selected.map(({ id, updated_at }) => ({ id, expected_updated_at: updated_at })),
      );
      const titles = new Map(selected.map(({ id, title, slug }) => [id, title || slug]));
      setBatchResults(results.map((result) => ({ ...result, title: titles.get(result.id) ?? result.id })));
      setSelection((current) => current.scope === scope ? { scope, rows: [] } : current);
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to change taxonomy."));
    } finally {
      setDeleting(null);
    }
  }

  async function changeTrash(post: QuickEditItem, permanently = false) {
    const recovering = post.status === "trash";
    if (permanently && !window.confirm(`Permanently delete “${post.title || post.slug}”?`)) return;
    if (!recovering && !window.confirm("Move this post to Trash?")) return;
    setDeleting(post.id);
    setError("");
    try {
      if (permanently) await deleteAdminPost(post.id, post.updated_at);
      else await changeAdminPostTrash(post.id, recovering ? "recover" : "trash", post.updated_at);
      setEdit((current) => current?.id === post.id ? null : current);
      setSelection((current) => ({ ...current, rows: current.rows.filter((row) => row.id !== post.id) }));
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to update the post."));
    } finally {
      setDeleting(null);
    }
  }

  async function changeDiscussion(id: string, accepting: boolean, version: string) {
    setDeleting(id);
    setError("");
    try {
      await setAdminPostDiscussion(id, accepting, version);
    } catch (reason) {
      setError(errorMessage(reason, "Unable to update comments."));
      if (!(reason instanceof ApiError && reason.code === "content_conflict")) return;
    } finally {
      setDeleting(null);
    }
    setSelection((current) => ({ ...current, rows: current.rows.filter((row) => row.id !== id) }));
    resource.retry();
  }

  async function assignAuthor(post: QuickEditItem & { author_id: string }, form: HTMLFormElement) {
    const author = String(new FormData(form).get("author_id") ?? "");
    if (!author) { setError("Choose an author or Unassigned."); return; }
    if (author === (post.author_id || "unassigned")) { setAssigning(null); return; }
    setDeleting(post.id);
    setError("");
    try {
      await setAdminPostAuthor(post.id, author, post.updated_at);
      setAssigning(null);
      setSelection((current) => ({ ...current, rows: current.rows.filter(({ id }) => id !== post.id) }));
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to change the author."));
    } finally {
      setDeleting(null);
    }
  }

  async function submitReview(id: string, version: string) {
    setDeleting(id);
    setError("");
    try {
      await changePostReview(id, "submit", version);
      navigate("/admin/reviews");
    } catch (reason) {
      setError(errorMessage(reason, "Unable to submit the draft for review."));
    } finally {
      setDeleting(null);
    }
  }

  return (
    <section className="content-column admin-page">
      <div className="admin-heading">
        <h1>Posts</h1>
        <Link className="button-link" data-testid="admin-new-post" to="/admin/posts/new" state={editorState}>New post</Link>
      </div>
      <AdminStatusViews query={query} counts={resource.data?.status_counts} statuses={postStatuses} />
      <AdminListFilters query={query} apply={applyFilters} dateField="published" taxonomy filters={[
        visibilityFilter,
        { name: "sort", label: "Sort", options: [["", "Recently updated"], ["oldest", "Oldest update"], ["title", "Title"]] },
      ]} />
      {columns.controls}
      {selected.length > 0 && <div className="admin-actions">
        <span role="status">{selected.length} posts selected across pages</span>
        <button type="button" disabled={deleting !== null} onClick={() => void changeSelectedTrash()}>
          {query.get("status") === "trash" ? "Recover selected" : "Move selected to Trash"}
        </button>
        <button type="button" className="secondary-button" disabled={deleting !== null} onClick={() => setSelection({ scope, rows: [] })}>Clear selection</button>
        {query.get("status") !== "trash" && <BatchStatusAction collection="posts" disabled={deleting !== null} apply={(status) => void changeSelectedStatus(status)} />}
        {query.get("status") !== "trash" && <BatchTaxonomyAction disabled={deleting !== null} apply={(kind, operation, termId) => void changeSelectedTaxonomy(kind, operation, termId)} />}
      </div>}
      {batchResults.length > 0 && <StatusPanel label={`${batchResults.filter(({ outcome }) => !outcome).length} of ${batchResults.length} posts updated.`}>
        <details><summary>Results by post</summary><ul>{batchResults.map(({ id, title, outcome }) =>
          <li key={id}>{title} · {outcome || "Completed"}</li>
        )}</ul></details>
      </StatusPanel>}
      {error && <StatusPanel label={error} tone="error" />}
      {resource.loading && <StatusPanel label="Loading posts…" busy />}
      {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load posts." retry={resource.retry} />}
      {resource.data?.items.length === 0 && <StatusPanel label="No posts found." />}
      {!!resource.data?.items.length && <>
        <div className="admin-table-wrap">
          <table className="admin-table">
            <caption className="sr-only">Admin posts</caption>
            <thead><tr><th scope="col">Select</th><th scope="col">Title</th>{columns.visible("Status") && <th scope="col">Status</th>}{columns.visible("Updated") && <th scope="col">Updated</th>}<th scope="col">Actions</th></tr></thead>
            <tbody>
              {resource.data.items.map((post) => (
                <Fragment key={post.id}><tr>
                  <td><input type="checkbox" aria-label={`Select ${post.title || post.slug}`}
                    checked={selected.some((row) => row.id === post.id)} disabled={deleting !== null}
                    onChange={(event) => togglePost(post, event.target.checked)} /></td>
                  <td>{post.status === "trash" ? post.title || post.slug : <Link to={`/admin/posts/${post.id}`} state={editorState}>{post.title || post.slug}</Link>}<small>{post.slug}</small><small>{post.author_name || "Unassigned"}</small>{post.is_private === "1" && <small>Private</small>}</td>
                  {columns.visible("Status") && <td><span className={`status-badge status-${post.status}`}>{post.status}</span></td>}
                  {columns.visible("Updated") && <td>{post.updated_at}</td>}
                  <td><div className="cms-row-actions">{post.status !== "trash" && <>
                    <Link to={`/admin/posts/${post.id}/revisions`}>Revisions</Link>
                    <Link to={`/admin/posts/${post.id}/review-history`}>Review history</Link>
                    {post.status === "draft" && (post.review_state
                      ? <Link to={`/admin/reviews?status=${encodeURIComponent(post.review_state)}`}>Review: {post.review_state}</Link>
                      : <button type="button" className="secondary-button" disabled={deleting !== null}
                          onClick={() => void submitReview(post.id, post.updated_at)}>Submit for review</button>)}
                    <button type="button" className="secondary-button" disabled={deleting !== null}
                      onClick={() => void changeDiscussion(post.id, post.accepting_comments !== "1", post.updated_at)}>
                      {post.accepting_comments === "1" ? "Close comments" : "Open comments"}
                    </button>
                    <button type="button" className="secondary-button" disabled={deleting !== null} onClick={() => { setAssigning(null); setEdit(post); }}>Quick Edit</button>
                    <button type="button" className="secondary-button" disabled={deleting !== null}
                      onClick={() => { setEdit(null); setAssigning(post.id); }}>Change author</button>
                  </>}
                    <button type="button" className="secondary-button" disabled={deleting !== null} onClick={() => void changeTrash(post)}>{post.status === "trash" ? "Recover" : "Move to Trash"}</button>
                    {post.status === "trash" && <button type="button" className="danger-button" disabled={deleting !== null}
                      onClick={() => void changeTrash(post, true)}>Delete permanently</button>}
                  </div></td>
                </tr>
                {post.status !== "trash" && assigning === post.id && <tr><td colSpan={colSpan}>
                  <form aria-label={`Change author for ${post.title || post.slug}`} onSubmit={(event) => {
                    event.preventDefault();
                    if (deleting === null) void assignAuthor(post, event.currentTarget);
                  }}>
                    <fieldset disabled={deleting !== null}>
                      <AdminAuthorFilter value={post.author_id || "unassigned"} assignable />
                      <button type="submit">Save author</button>
                      <button type="button" className="secondary-button" onClick={() => setAssigning(null)}>Cancel</button>
                    </fieldset>
                  </form>
                </td></tr>}
                {post.status !== "trash" && edit?.id === post.id && <QuickEditRow item={edit} collection="posts" colSpan={colSpan}
                  close={() => setEdit(null)} saved={() => {
                    setEdit(null);
                    setSelection((current) => ({ ...current, rows: current.rows.filter((row) => row.id !== post.id) }));
                    resource.retry();
                  }} />}
                </Fragment>
              ))}
            </tbody>
          </table>
        </div>
      </>}
      {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
    </section>
  );
}

function AdminRevisionsPage({ collection }: { collection: "posts" | "pages" }) {
  const { id = "" } = useParams();
  const navigate = useNavigate();
  const [params] = useSearchParams();
  const page = positivePage(params.get("page"));
  const selected = params.get("revision") ?? "";
  const [restoring, setRestoring] = useState(false);
  const [error, setError] = useState("");
  const documentUrl = `/admin/${collection}/${id}`;
  const resource = useResource(() => listAdminRevisions(collection, id, page), `revisions:${collection}:${id}:${page}`);
  const current = useResource<AdminPost | AdminPage>(
    () => collection === "posts" ? getAdminPost(id).then(({ post }) => post) : getAdminPage(id).then(({ page }) => page),
    `revision-current:${collection}:${id}`,
  );
  const detail = useResource(() => getAdminRevision(collection, id, selected), `revision-detail:${collection}:${id}:${selected}`, !!selected);
  const revision = detail.data?.item;
  useDocumentTitle("Revision history");

  async function restore() {
    if (!revision || !current.data || !window.confirm("Restore this revision as the current content?")) return;
    setRestoring(true);
    setError("");
    try {
      await restoreAdminRevision(collection, id, revision.id, current.data.updated_at);
      navigate(documentUrl);
    } catch (reason) {
      setError(errorMessage(reason, "Unable to restore the revision."));
    } finally {
      setRestoring(false);
    }
  }
  return (
    <section className="content-column admin-page">
      <Link to={documentUrl}>← Back to editor</Link>
      <h1>Revision history</h1>
      {resource.loading && <StatusPanel label="Loading revisions…" busy />}
      {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load revisions." retry={resource.retry} />}
      {error && <StatusPanel label={error} tone="error" />}
      {resource.data && (resource.data.items.length === 0 ? <StatusPanel label="No revisions yet." /> : <>
        <label className="cms-revision-select">Revision
          <select value={selected} onChange={(event) => {
            const next = new URLSearchParams(params);
            if (event.target.value) next.set("revision", event.target.value);
            else next.delete("revision");
            navigate(`?${next}`);
          }}>
            <option value="">Choose a revision</option>
            {resource.data.items.map((item) => <option key={item.id} value={item.id}>{item.created_at} · {item.title} · {item.editor_display_name || "Editor"}</option>)}
          </select>
        </label>
        {current.error !== null && <ErrorState error={current.error} fallback="Unable to load current content." retry={current.retry} />}
        {detail.error !== null && <ErrorState error={detail.error} fallback="Unable to load revision details." retry={detail.retry} />}
        {detail.loading && <StatusPanel label="Loading revision…" busy />}
        {revision && current.data && <>
          <div className="cms-revision-compare">
            <article><h2>Current · {current.data.status}</h2><pre>{current.data.body_source}</pre></article>
            <article><h2>Revision · {revision.status}</h2><pre>{revision.body_source}</pre></article>
          </div>
          <button type="button" disabled={restoring} onClick={() => void restore()}>{restoring ? "Restoring…" : "Restore revision"}</button>
        </>}
      </>)}
      {resource.data && <AdminListPager data={resource.data} createHref={(target) =>
        `${documentUrl}/revisions?page=${target}`
      } />}
    </section>
  );
}

function AdminNavigation() {
  const auth = useAuth();
  const sections = auth.user?.role === "author" ? [["/posts", "My drafts"]] : [
    ["", "Overview"], ["/posts", "Posts"], ["/pages", "Pages"], ["/reviews", "Reviews"], ["/activity", "Activity"], ["/publication-runs", "Publication runs"], ["/wordpress-imports", "WordPress imports"],
    ["/media", "Media"], ["/comments", "Comments"], ["/categories", "Categories"], ["/tags", "Tags"],
    ...(auth.user?.role === "admin" ? [["/plugins", "Plugins"], ["/settings", "Settings"], ["/users", "Users"]] : []),
  ];
  return (
    <nav className="cms-nav" aria-label="Admin sections">
      {sections.map(([path, label]) => <NavLink key={path} end={path === ""} to={`/admin${path}`}>{label}</NavLink>)}
    </nav>
  );
}

function AdminOverview() {
  useDocumentTitle("Overview");
  return (
    <section className="content-column admin-page">
      <h1>Overview</h1>
      <div className="cms-shortcuts">
        <Link to="/admin/posts/new"><strong>Write a post</strong><span>Create a draft or publish an article</span></Link>
        <Link to="/admin/posts?status=draft"><strong>Continue writing</strong><span>Open the draft list</span></Link>
        <Link to="/admin/media"><strong>Media library</strong><span>Upload and manage files</span></Link>
      </div>
    </section>
  );
}

function PageNavigationRow({ item, colSpan, close, saved }: {
  item: QuickEditItem & { show_in_nav: string; nav_order: string; nav_label: string; nav_parent_slug: string };
  colSpan: number;
  close: () => void;
  saved: () => void;
}) {
  const navigation = useResource(getNavigation, "page-parent-menu");
  const parents = navigation.data?.items.filter(({ slug, parent_slug }) => !parent_slug && slug !== item.slug) ?? [];
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [conflict, setConflict] = useState(false);
  async function submit(form: HTMLFormElement) {
    const data = new FormData(form);
    setBusy(true);
    setError("");
    try {
      await updateAdminPageNavigation(item.id, {
        show_in_nav: data.has("show_in_nav") ? "1" : "0",
        nav_order: String(data.get("nav_order")), nav_label: String(data.get("nav_label")),
        nav_parent_slug: String(data.get("nav_parent_slug") ?? ""),
        expected_updated_at: item.updated_at,
      });
      saved();
    } catch (reason) {
      setConflict(reason instanceof ApiError && reason.code === "content_conflict");
      setError(errorMessage(reason, "Unable to save navigation."));
    } finally {
      setBusy(false);
    }
  }
  return <tr><td colSpan={colSpan}>
    <form className="cms-filters" aria-label={`Navigation for ${item.title}`} onSubmit={(event) => {
      event.preventDefault();
      if (!busy && !conflict) void submit(event.currentTarget);
    }}>
      <label><input name="show_in_nav" type="checkbox" defaultChecked={item.show_in_nav === "1"} /> Show in navigation</label>
      <label>Navigation label <input name="nav_label" defaultValue={item.nav_label} placeholder={item.title} /></label>
      <label>Position <input name="nav_order" type="number" min="0" step="1" required defaultValue={item.nav_order} /></label>
      <label>Parent menu <select name="nav_parent_slug" defaultValue={item.nav_parent_slug}>
        <option value="">Top level</option>
        {item.nav_parent_slug && !parents.some(({ slug }) => slug === item.nav_parent_slug) &&
          <option value={item.nav_parent_slug}>{item.nav_parent_slug} (hidden)</option>}
        {parents.map(({ slug, label }) => <option key={slug} value={slug}>{label}</option>)}
      </select></label>
      <button type="submit" disabled={busy || conflict}>Save navigation</button>
      <button type="button" className="secondary-button" disabled={busy} onClick={close}>Cancel</button>
      {conflict && <button type="button" className="secondary-button" onClick={saved}>Reload pages</button>}
      {error && <StatusPanel label={error} tone="error" />}
    </form>
  </td></tr>;
}

function AdminPagesPage() {
  const { resource, query, pageHref, applyFilters } = useAdminList("pages");
  const columns = useAdminColumns("pages", contentColumns);
  const [navigationEdit, setNavigationEdit] = useState<(QuickEditItem & { show_in_nav: string; nav_order: string; nav_label: string; nav_parent_slug: string }) | null>(null);
  const [edit, setEdit] = useState<QuickEditItem | null>(null);
  const scopeQuery = new URLSearchParams(query);
  scopeQuery.delete("page");
  const scope = scopeQuery.toString();
  const currentScope = useRef(scope);
  const [feedbackScope, setFeedbackScope] = useState(scope);
  const [selection, setSelection] = useState<{ scope: string; rows: QuickEditItem[] }>({ scope, rows: [] });
  const selected = selection.scope === scope ? selection.rows : [];
  const [busy, setBusy] = useState(false);
  const [batchError, setBatchError] = useState("");
  const [results, setResults] = useState<{ id: string; title: string; outcome: string }[]>([]);
  const colSpan = 3 + contentColumns.filter(columns.visible).length;
  const { search } = useLocation();
  const editorState = { listSearch: search };
  useDocumentTitle("Pages");
  useEffect(() => {
    currentScope.current = scope;
    setSelection((current) => current.scope === scope ? current : { scope, rows: [] });
    setEdit(null);
    setNavigationEdit(null);
    setResults([]);
    setBatchError("");
  }, [scope]);
  async function changeSelectedStatus(status: string) {
    if (busy || !selected.length || !window.confirm(`Change the status of ${selected.length} selected pages to ${status}?`)) return;
    setFeedbackScope(scope);
    setBusy(true);
    setEdit(null);
    setNavigationEdit(null);
    setBatchError("");
    setResults([]);
    try {
      const outcomes = await changeContentStatuses("pages", selected, status);
      if (currentScope.current === scope) setResults(outcomes);
      setSelection((current) => current.scope === scope ? { scope, rows: [] } : current);
      resource.retry();
    } catch (reason) {
      if (currentScope.current === scope) setBatchError(errorMessage(reason, "Unable to change status."));
    } finally {
      setBusy(false);
    }
  }
  async function changeTrash(page: QuickEditItem, permanently = false) {
    const recovering = page.status === "trash";
    if (permanently && !window.confirm(`Permanently delete “${page.title || page.slug}”?`)) return;
    if (!recovering && !window.confirm("Move this page to Trash?")) return;
    setFeedbackScope(scope);
    setBusy(true);
    setBatchError("");
    try {
      if (permanently) await deleteAdminPage(page.id, page.updated_at);
      else await changeAdminPageTrash(page.id, recovering ? "recover" : "trash", page.updated_at);
      setEdit(null);
      setNavigationEdit(null);
      setSelection((current) => ({ ...current, rows: current.rows.filter((item) => item.id !== page.id) }));
      resource.retry();
    } catch (reason) {
      setBatchError(errorMessage(reason, "Unable to change the page’s Trash status."));
    } finally {
      setBusy(false);
    }
  }
  async function changeSelectedTrash() {
    const recovering = query.get("status") === "trash";
    if (busy || !selected.length || (!recovering && !window.confirm(`Move ${selected.length} selected pages to Trash?`))) return;
    setFeedbackScope(scope);
    setBusy(true);
    setEdit(null);
    setNavigationEdit(null);
    setBatchError("");
    setResults([]);
    try {
      const { results } = await batchAdminContentTrash("pages", recovering ? "recover" : "trash",
        selected.map(({ id, updated_at }) => ({ id, expected_updated_at: updated_at })));
      const titles = new Map(selected.map(({ id, title, slug }) => [id, title || slug]));
      if (currentScope.current === scope) {
        setResults(results.map((result) => ({ ...result, title: titles.get(result.id) ?? result.id })));
      }
      setSelection((current) => current.scope === scope ? { scope, rows: [] } : current);
      resource.retry();
    } catch (reason) {
      if (currentScope.current === scope) setBatchError(errorMessage(reason, "Unable to change the selected pages’ Trash status."));
    } finally {
      setBusy(false);
    }
  }

  return <section className="content-column admin-page">
    <div className="admin-heading">
      <h1>Pages</h1><Link className="button-link" to="/admin/pages/new" state={editorState}>New page</Link>
    </div>
    <AdminStatusViews query={query} counts={resource.data?.status_counts} statuses={[...publicationStatuses, ["trash", "Trash"]]} />
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "sort", label: "Sort", options: [["", "Navigation order"], ["navigation", "Public navigation order"], ["title", "Title"], ["oldest", "Oldest update"]] },
      visibilityFilter,
      { name: "navigation", label: "Navigation", options: [["", "All pages"], ["visible", "Shown in navigation"]] },
    ]} />
    {columns.controls}
    {selected.length > 0 && <div className="admin-actions">
      <span role="status">{selected.length} pages selected across pages</span>
      <button type="button" disabled={busy} onClick={() => void changeSelectedTrash()}>
        {query.get("status") === "trash" ? "Recover selected" : "Move selected to Trash"}
      </button>
      {query.get("status") !== "trash" && <BatchStatusAction collection="pages" disabled={busy} apply={(status) => void changeSelectedStatus(status)} />}
      <button type="button" className="secondary-button" disabled={busy} onClick={() => setSelection({ scope, rows: [] })}>Clear selection</button>
    </div>}
    {scope === feedbackScope && batchError && <StatusPanel label={batchError} tone="error" />}
    {scope === feedbackScope && results.length > 0 && <StatusPanel label={`${results.filter(({ outcome }) => !outcome).length} of ${results.length} pages updated.`}>
      <details><summary>Results by page</summary><ul>{results.map(({ id, title, outcome }) =>
        <li key={id}>{title} · {outcome || "Completed"}</li>
      )}</ul></details>
    </StatusPanel>}
    {resource.loading && <StatusPanel label="Loading pages…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load pages." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No pages found." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap">
      <table className="admin-table">
        <caption className="sr-only">Admin pages</caption>
        <thead><tr><th scope="col">Select</th><th scope="col">Title</th>{columns.visible("Status") && <th scope="col">Status</th>}{columns.visible("Updated") && <th scope="col">Updated</th>}<th>Actions</th></tr></thead>
        <tbody>{resource.data.items.map((page) => <Fragment key={page.id}><tr>
          <td><input type="checkbox" aria-label={`Select ${page.title || page.slug}`}
            checked={selected.some((row) => row.id === page.id)} disabled={busy} onChange={(event) => {
              if (event.target.checked && selected.length >= 100) {
                setFeedbackScope(scope);
                setBatchError("You can select up to 100 pages at a time.");
                return;
              }
              setBatchError("");
              setSelection({ scope, rows: event.target.checked ? [...selected, page] : selected.filter((row) => row.id !== page.id) });
            }} /></td>
          <td>{page.status === "trash" ? page.title || page.slug : <Link to={`/admin/pages/${page.id}`} state={editorState}>{page.title || page.slug}</Link>}<small>{page.slug}</small>{page.is_private === "1" && <small>Private</small>}</td>
          {columns.visible("Status") && <td><span className={`status-badge status-${page.status}`}>{page.status}</span></td>}
          {columns.visible("Updated") && <td>{page.updated_at}</td>}<td><div className="cms-row-actions">
          {page.status !== "trash" && <><Link to={`/admin/pages/${page.id}/revisions`}>Revisions</Link>
          <button type="button" className="secondary-button" disabled={busy} onClick={() => { setNavigationEdit(null); setEdit(page); }}>Quick Edit</button></>}
          {page.status === "published" && <button type="button" className="secondary-button" disabled={busy}
            onClick={() => { setEdit(null); setNavigationEdit(page); }}>Edit navigation</button>}
          <button type="button" className="secondary-button" disabled={busy}
            onClick={() => void changeTrash(page)}>{page.status === "trash" ? "Recover" : "Move to Trash"}</button>
          {page.status === "trash" && <button type="button" className="danger-button" disabled={busy}
            onClick={() => void changeTrash(page, true)}>Delete permanently</button>}
          </div></td>
        </tr>
          {edit?.id === page.id && <QuickEditRow item={edit} collection="pages" colSpan={colSpan}
            close={() => setEdit(null)} saved={() => {
                    setEdit(null);
                    setSelection((current) => ({ ...current, rows: current.rows.filter((row) => row.id !== page.id) }));
                    resource.retry();
                  }} />}
          {page.status === "published" && navigationEdit?.id === page.id && <PageNavigationRow item={navigationEdit} colSpan={colSpan}
            close={() => setNavigationEdit(null)} saved={() => {
                    setNavigationEdit(null);
                    setSelection((current) => ({ ...current, rows: current.rows.filter((row) => row.id !== page.id) }));
                    resource.retry();
                  }} />}
        </Fragment>)}</tbody>
      </table>
    </div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminTaxonomyPage({ kind }: { kind: "categories" | "tags" }) {
  const { resource, query, pageHref, applyFilters } = useAdminList(kind);
  const title = kind === "categories" ? "Categories" : "Tags";
  const [form, setForm] = useState({ name: "", slug: "", description: "" });
  const [editing, setEditing] = useState<AdminTaxonomy | null>(null);
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);
  useDocumentTitle(title);
  const update = (key: keyof typeof form, value: string) => setForm((current) => ({ ...current, [key]: value }));
  const submit = async () => { setBusy(true); setError(""); try { if (editing) await updateAdminTaxonomy(kind, editing.id, form); else await createAdminTaxonomy(kind, form); setForm({ name: "", slug: "", description: "" }); setEditing(null); resource.retry(); } catch (reason) { setError(errorMessage(reason, `Unable to save the ${title.toLowerCase().slice(0, -1)}.`)); } finally { setBusy(false); } };
  const remove = async (id: string) => { setBusy(true); setError(""); try { await deleteAdminTaxonomy(kind, id); if (editing?.id === id) { setEditing(null); setForm({ name: "", slug: "", description: "" }); } resource.retry(); } catch (reason) { setError(errorMessage(reason, `Unable to delete the ${title.toLowerCase().slice(0, -1)}.`)); } finally { setBusy(false); } };
  return <section className="content-column admin-page"><h1>{title}</h1><form className="admin-form" onSubmit={(event) => { event.preventDefault(); void submit(); }}><label htmlFor="taxonomy-name">Name</label><input id="taxonomy-name" value={form.name} onChange={(event) => update("name", event.target.value)} required /><label htmlFor="taxonomy-slug">Slug</label><input id="taxonomy-slug" value={form.slug} onChange={(event) => update("slug", event.target.value)} placeholder="Generated from name when empty" /><label htmlFor="taxonomy-description">Description</label><textarea id="taxonomy-description" value={form.description} onChange={(event) => update("description", event.target.value)} rows={3} />{error && <StatusPanel label={error} tone="error" />}<button type="submit" disabled={busy}>{busy ? "Saving…" : editing ? `Update ${title.slice(0, -1).toLowerCase()}` : `Create ${title.slice(0, -1).toLowerCase()}`}</button>{editing && <button type="button" className="secondary-button" onClick={() => { setEditing(null); setForm({ name: "", slug: "", description: "" }); }}>Cancel edit</button>}</form><AdminListFilters query={query} apply={applyFilters} filters={[
    { name: "sort", label: "Sort", options: [["", "Name A–Z"], ["name_desc", "Name Z–A"]] },
  ]} />
  {resource.loading && <StatusPanel label={`Loading ${title.toLowerCase()}…`} busy />}
  {resource.error !== null && <ErrorState error={resource.error} fallback={`Unable to load ${title.toLowerCase()}.`} retry={resource.retry} />}
  {resource.data?.items.length === 0 && <StatusPanel label={`No ${title.toLowerCase()} found.`} />}
  {!!resource.data?.items.length && <div className="taxonomy-list">{resource.data.items.map((item) => <article className="taxonomy-card" key={item.id}><h2>{item.name}</h2><p>{item.slug}</p><span>{item.description}</span><div className="admin-actions"><button type="button" className="secondary-button" onClick={() => { setEditing(item); setForm({ name: item.name, slug: item.slug, description: item.description }); }}>Edit</button><button type="button" className="danger-button" disabled={busy} onClick={() => void remove(item.id)}>Delete</button></div></article>)}</div>}{resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}</section>;
}

function AdminPluginsRoute() {
  const auth = useAuth();
  return auth.user?.role === "admin"
    ? <AdminPluginsPage />
    : <StatusPanel tone="error" label="Only administrators can manage plugins." />;
}

function AdminPluginsPage() {
  useDocumentTitle("Plugins");
  const resource = useResource(listAdminPlugins, "admin-plugins");
  const [notice, setNotice] = useState("");
  const reload = () => {
    setNotice("");
    resource.retry();
  };
  return (
    <section className="content-column admin-page">
      <div className="admin-heading">
        <h1>Plugins</h1>
        <button type="button" onClick={reload} disabled={resource.loading}>Refresh status</button>
      </div>
      {resource.loading && <StatusPanel label="Loading plugins…" busy />}
      {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load plugins." retry={resource.retry} />}
      {notice && <StatusPanel label={notice} />}
      {resource.data && <AdminPluginControls plugins={resource.data} onSaved={() => {
        setNotice("Plugin settings saved.");
        resource.retry();
      }} />}
    </section>
  );
}

function AdminPluginControls({ plugins, onSaved }: { plugins: AdminPlugins; onSaved: () => void }) {
  const local = plugins.items.find((plugin) => plugin.id === "local");
  const oss = plugins.items.find((plugin) => plugin.id === "oss");
  const [localEnabled, setLocalEnabled] = useState(local?.enabled ?? true);
  const [ossEnabled, setOssEnabled] = useState(oss?.enabled ?? false);
  const [uploadFolder, setUploadFolder] = useState(oss?.configuration?.upload_folder ?? "");
  const [defaultProvider, setDefaultProvider] = useState(plugins.default_media_storage);
  const [action, setAction] = useState<"save" | "test" | "importer" | null>(null);
  const [feedback, setFeedback] = useState<{ text: string; error?: true } | null>(null);
  const changed = localEnabled !== (local?.enabled ?? true) || ossEnabled !== (oss?.enabled ?? false) ||
    uploadFolder !== (oss?.configuration?.upload_folder ?? "") || defaultProvider !== plugins.default_media_storage;
  const needsDefault = defaultProvider === "oss" ? !ossEnabled : !localEnabled;

  async function save() {
    setAction("save");
    setFeedback(null);
    try {
      await updateMediaPluginSettings({
        local_enabled: localEnabled,
        oss_enabled: ossEnabled,
        oss_upload_prefix: uploadFolder,
        default_media_storage: defaultProvider,
      });
      onSaved();
    } catch (error) {
      setFeedback({ text: errorMessage(error, "Unable to save plugin settings."), error: true });
    } finally {
      setAction(null);
    }
  }

  async function test() {
    setAction("test");
    setFeedback(null);
    try {
      await testOssPlugin();
      setFeedback({ text: "OSS connection test passed." });
    } catch (error) {
      setFeedback({ text: errorMessage(error, "OSS connection test failed."), error: true });
    } finally {
      setAction(null);
    }
  }

  async function toggleImporter(enabled: boolean) {
    setAction("importer");
    setFeedback(null);
    try {
      await setWordPressImporterEnabled(enabled);
      onSaved();
    } catch (error) {
      setFeedback({ text: errorMessage(error, "Unable to update the WordPress importer."), error: true });
    } finally {
      setAction(null);
    }
  }

  return <>
    <div className="taxonomy-list">
      {plugins.items.map((plugin) => (
        <article key={plugin.id} className="taxonomy-card">
          <h2>{plugin.name}</h2>
          {plugin.id === plugins.default_media_storage && <p>Default media storage</p>}
          {plugin.capability === "content-import" ? <>
            <p>{plugin.enabled ? "Enabled for WordPress imports" : "Disabled for WordPress imports"}</p>
            <button type="button" disabled={action !== null} onClick={() => void toggleImporter(!plugin.enabled)}>
              {plugin.enabled ? "Disable WordPress importer" : "Enable WordPress importer"}
            </button>
          </> : <p>{plugin.enabled ? "Enabled for uploads" : "Disabled for uploads"} · {
            plugin.id === "oss"
              ? (plugin.ready ? "Configured" : "Not configured")
              : (plugin.ready ? "Storage directory available" : "Storage directory unavailable")
          }</p>}
          {plugin.configuration && <dl className="plugin-config">
            {Object.entries(plugin.configuration).map(([name, value]) => (
              <div key={name}><dt>{name.replaceAll("_", " ")}</dt><dd>{value || "—"}</dd></div>
            ))}
          </dl>}
          {plugin.id === "oss" && <button type="button" disabled={action !== null} onClick={() => void test()}>
            {action === "test" ? "Testing…" : "Test OSS connection"}
          </button>}
        </article>
      ))}
    </div>
    {feedback && <StatusPanel label={feedback.text} tone={feedback.error ? "error" : undefined} />}
    {oss && <form className="admin-form plugin-settings" onSubmit={(event) => {
      event.preventDefault();
      if (changed && !needsDefault && action === null) void save();
    }}>
      <h2>Storage settings</h2>
      <p>Changing the default applies to new uploads. Existing media stays with its current provider.</p>
      <label className="plugin-toggle">
        <input type="checkbox" checked={localEnabled} disabled={action !== null}
          onChange={(event) => setLocalEnabled(event.target.checked)} />
        Enable local filesystem for new uploads
      </label>
      <label className="plugin-toggle">
        <input type="checkbox" checked={ossEnabled} disabled={action !== null}
          onChange={(event) => setOssEnabled(event.target.checked)} />
        Enable Alibaba Cloud OSS for new uploads
      </label>
      <label htmlFor="default-media-storage">Default for new uploads</label>
      <select id="default-media-storage" value={defaultProvider} disabled={action !== null}
        onChange={(event) => setDefaultProvider(event.target.value as MediaStorageProvider)}>
        <option value="local" disabled={!localEnabled}>Local filesystem</option>
        <option value="oss" disabled={!ossEnabled}>Alibaba Cloud OSS</option>
      </select>
      <label htmlFor="oss-upload-folder">OSS upload folder</label>
      <input id="oss-upload-folder" value={uploadFolder} disabled={action !== null} maxLength={64}
        pattern="[A-Za-z0-9_\-]{1,64}" aria-describedby="oss-upload-folder-help"
        onChange={(event) => setUploadFolder(event.target.value)} />
      <p id="oss-upload-folder-help">Optional folder under the configured OSS prefix. Use letters, digits, hyphens, or underscores. Only new uploads use the updated folder.</p>
      {needsDefault && <p>Select an enabled provider as the default before saving.</p>}
      <button type="submit" disabled={!changed || needsDefault || action !== null}>
        {action === "save" ? "Saving…" : "Save storage settings"}
      </button>
    </form>}
  </>;
}

function AdminUsersRoute() {
  const { user } = useAuth();
  return user?.role === "admin" ? <AdminUsersPage /> : <StatusPanel label="Only administrators can manage users." tone="error" />;
}

function AdminUsersPage() {
  const { user } = useAuth();
  const { resource, query, pageHref, applyFilters } = useAdminList("users");
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [notice, setNotice] = useState("");
  useDocumentTitle("Users");

  async function createAccount(form: HTMLFormElement) {
    const fields = new FormData(form);
    const password = String(fields.get("password"));
    if ([...password].length < 12 || new TextEncoder().encode(password).length > 72 || password.includes("\0")) {
      setError("Use at least 12 characters and at most 72 UTF-8 bytes for the password.");
      return;
    }
    setBusy(true);
    setError("");
    setNotice("");
    try {
      const { hash } = await import("bcryptjs");
      await createAdminUser({
        username: String(fields.get("username")), display_name: String(fields.get("display_name")),
        role: String(fields.get("role")), password_hash: await hash(password, 12),
      });
      form.reset();
      setNotice("Account created.");
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to create the account."));
    } finally {
      setBusy(false);
    }
  }

  async function changeActive(id: string, username: string, active: boolean) {
    if (busy || (!active && !window.confirm(`Deactivate ${username} and revoke their sessions?`))) return;
    setBusy(true);
    setError("");
    try { await setAdminUserActive(id, active); resource.retry(); }
    catch (reason) { setError(errorMessage(reason, "Unable to change account status.")); }
    finally { setBusy(false); }
  }

  async function changeRole(id: string, username: string, currentRole: string, role: string) {
    if (busy || role === currentRole || !window.confirm(`Change ${username} to ${role} and revoke their sessions?`)) return;
    setBusy(true);
    setError("");
    setNotice("");
    try {
      await setAdminUserRole(id, role, currentRole);
      setNotice("Account role changed. Existing sessions were revoked.");
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to change account role."));
    } finally {
      setBusy(false);
    }
  }

  return <section className="content-column admin-page">
    <h1>Users</h1>
    <details>
      <summary>Create account</summary>
      <form className="admin-form" aria-label="Create account" onSubmit={(event) => {
        event.preventDefault();
        if (!busy) void createAccount(event.currentTarget);
      }}>
        <fieldset className="editor-fields" disabled={busy}>
          <label>Username <input name="username" autoComplete="off" maxLength={40} required /></label>
          <label>Display name <input name="display_name" maxLength={80} /></label>
          <label>Role <select name="role"><option value="editor">Editor</option><option value="author">Author</option><option value="admin">Administrator</option></select></label>
          <label>Initial password <input name="password" type="password" autoComplete="new-password" minLength={12} required /></label>
          <button type="submit">Create account</button>
        </fieldset>
      </form>
    </details>
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "status", label: "Status", options: [["", "All accounts"], ["active", "Active"], ["inactive", "Inactive"]] },
      { name: "role", label: "Role", options: [["", "All roles"], ["admin", "Administrator"], ["editor", "Editor"], ["author", "Author"]] },
      { name: "sort", label: "Order", options: [["", "Username"], ["newest", "Newest accounts"], ["oldest", "Oldest accounts"]] },
    ]} />
    {error && <StatusPanel label={error} tone="error" />}
    {notice && <StatusPanel label={notice} />}
    {resource.loading && <StatusPanel label="Loading users…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load users." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No matching users." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><table className="admin-table">
      <caption className="sr-only">User accounts</caption>
      <thead><tr><th scope="col">Account</th><th scope="col">Role</th><th scope="col">Status</th><th scope="col">Created (UTC)</th><th scope="col">Actions</th></tr></thead>
      <tbody>{resource.data.items.map((item) => <tr key={item.id}>
        <td><strong>{item.username}</strong><small>{item.display_name}</small></td>
        <td>{item.id === user?.id ? item.role : <form key={item.role} onSubmit={(event) => {
          event.preventDefault();
          const role = String(new FormData(event.currentTarget).get("role") ?? "");
          void changeRole(item.id, item.username, item.role, role);
        }}>
          <select name="role" aria-label={`Role for ${item.username}`} defaultValue={item.role} disabled={busy}>
            <option value="admin">Administrator</option><option value="editor">Editor</option><option value="author">Author</option>
          </select>
          <button type="submit" disabled={busy}>Save role</button>
        </form>}</td><td>{item.is_active === "1" ? "Active" : "Inactive"}</td>
        <td>{item.created_at}</td>
        <td>{item.id !== user?.id && <button type="button" className="secondary-button" disabled={busy}
          onClick={() => void changeActive(item.id, item.username, item.is_active !== "1")}>
          {item.is_active === "1" ? "Deactivate" : "Reactivate"}
        </button>}</td>
      </tr>)}</tbody>
    </table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminReviewsPage() {
  useDocumentTitle("Post reviews");
  const { resource, query, pageHref, applyFilters } = useAdminList("reviews");
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [returnTarget, setReturnTarget] = useState<{ id: string; version: string } | null>(null);
  const [returnNote, setReturnNote] = useState("");
  async function transition(id: string, version: string, action: "return" | "approve" | "submit" | "publish", note = "") {
    setBusy(true);
    setError("");
    try {
      if (action === "publish") await publishReviewedPost(id, version);
      else await changePostReview(id, action, version, note);
      setReturnTarget(null);
      setReturnNote("");
    } catch (reason) {
      setError(errorMessage(reason, "Unable to change the review."));
    } finally {
      resource.retry();
      setBusy(false);
    }
  }
  return <section className="content-column admin-page">
    <h1>Post reviews</h1>
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "status", label: "Review status", options: [["", "All reviews"], ["submitted", "Submitted"],
        ["returned", "Returned"], ["approved", "Approved"], ["changed", "Draft changed"]] },
    ]} />
    {error && <StatusPanel label={error} tone="error" />}
    {resource.loading && <StatusPanel label="Loading reviews…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load reviews." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No matching reviews." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><table className="admin-table">
      <caption className="sr-only">Post review queue</caption>
      <thead><tr><th scope="col">Post</th><th scope="col">Review status</th><th scope="col">Last action (UTC)</th><th scope="col">Actions</th></tr></thead>
      <tbody>{resource.data.items.map((item) => <tr key={item.id}>
        <td><Link to={`/admin/posts/${item.id}`}>{item.title}</Link>
          <small><Link to={`/admin/posts/${item.id}/review-history`}>Review history</Link></small>
        </td>
        <td>{item.state === "changed" ? "Draft changed" : item.state}
          {item.return_note && <p>{item.return_note}</p>}
        </td>
        <td>{item.actor}<small>{item.changed_at}</small></td>
        <td><div className="cms-row-actions">
          {item.state === "submitted" && <>
            <button type="button" disabled={busy} onClick={() => void transition(item.id, item.updated_at, "approve")}>Approve</button>
            <button type="button" className="secondary-button" disabled={busy}
              onClick={() => { setReturnTarget({ id: item.id, version: item.updated_at }); setReturnNote(""); }}>Return for changes</button>
          </>}
          {item.state === "changed" && <button type="button" disabled={busy}
            onClick={() => void transition(item.id, item.updated_at, "submit")}>Submit new version</button>}
          {item.state === "approved" && <button type="button" disabled={busy}
            onClick={() => void transition(item.id, item.updated_at, "publish")}>Publish approved draft</button>}
        </div>
        {item.state === "submitted" && returnTarget?.id === item.id && returnTarget.version === item.updated_at && <form className="admin-form" onSubmit={(event) => {
          event.preventDefault();
          if (!busy) void transition(item.id, item.updated_at, "return", returnNote.trim());
        }}>
          <label>Review notes <textarea rows={3} maxLength={1000} value={returnNote} disabled={busy}
            onChange={(event) => setReturnNote(event.target.value)} /></label>
          <div className="admin-actions">
            <button type="submit" disabled={busy}>Confirm return</button>
            <button type="button" className="secondary-button" disabled={busy} onClick={() => setReturnTarget(null)}>Cancel</button>
          </div>
        </form>}
        </td>
      </tr>)}</tbody>
    </table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminReviewHistoryPage() {
  const { user } = useAuth();
  const { id = "" } = useParams();
  const [params] = useSearchParams();
  const page = positivePage(params.get("page"));
  const resource = useResource(() => getPostReviewHistory(id, page), `${id}:${page}`);
  useDocumentTitle("Review history");
  return <section className="content-column admin-page">
    <Link to={user?.role === "author" ? "/admin/posts" : `/admin/posts/${id}`}>{user?.role === "author" ? "Back to my drafts" : "Back to post"}</Link>
    <h1>Review history</h1>
    {resource.loading && <StatusPanel label="Loading review history…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load review history." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No recorded review actions." />}
    {!!resource.data?.items.length && <ol>
      {resource.data.items.map((item) => <li key={item.id}>
        <p><strong>{item.state}</strong> · {item.actor} · {item.changed_at} UTC</p>
        <p>Draft version {item.post_version} UTC</p>
        {item.return_note && <p>{item.return_note}</p>}
      </li>)}
    </ol>}
    {resource.data && <AdminListPager data={resource.data}
      createHref={(target) => `/admin/posts/${id}/review-history?page=${target}`} />}
  </section>;
}

function AdminWordPressImportsPage() {
  const { resource, query, pageHref, applyFilters } = useAdminList("wordpress-imports");
  useDocumentTitle("WordPress imports");
  return <section className="content-column admin-page">
    <h1>WordPress imports</h1>
    <Link to="/admin/wordpress-imports/attachments">Attachment transfers</Link>
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "kind", label: "Content type", options: [["", "All types"], ["post", "Posts"], ["page", "Pages"]] },
      { name: "status", label: "Source status", options: [["", "All statuses"], ["publish", "Published"], ["draft", "Draft"], ["pending", "Pending"], ["private", "Private"], ["future", "Scheduled"]] },
    ]} />
    {resource.loading && <StatusPanel label="Loading WordPress imports…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load WordPress imports." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No WordPress imports found." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><table className="admin-table">
      <thead><tr><th scope="col">Source</th><th scope="col">Content</th><th scope="col">Source status</th><th scope="col">Current status</th></tr></thead>
      <tbody>{resource.data.items.map((item) => <tr key={JSON.stringify([item.source, item.source_id])}>
        <td>{item.source}<small>#{item.source_id} · {item.kind}</small></td>
        <td>{item.current_status === "trash" || item.current_status === "removed"
          ? item.title || "Removed content"
          : <Link to={`/admin/${item.kind === "post" ? "posts" : "pages"}/${item.content_id}`}>{item.title}</Link>}</td>
        <td>{item.source_status}<small>{item.source_published_at}</small></td>
        <td>{item.current_status}</td>
      </tr>)}</tbody>
    </table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminWordPressAttachmentsPage() {
  const { resource, query, pageHref, applyFilters } = useAdminList("wordpress-attachment-transfers");
  const importer = useResource(getWordPressImporter, "wordpress-importer");
  const importerEnabled = importer.data?.enabled === true;
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [notice, setNotice] = useState("");
  useDocumentTitle("WordPress attachment transfers");
  const stages: Record<string, string> = {
    preflight: "Preflight", lookup: "Media lookup", local_file: "Local file check", upload: "Upload",
  };
  const statuses = { uploaded: "Uploaded", already_imported: "Already imported", failed: "Failed" };
  async function retry(source: string, sourceId: string, form: HTMLFormElement) {
    const fields = new FormData(form);
    const file = fields.get("file");
    if (!(file instanceof File) || file.size === 0) { setError("Choose the reviewed source file."); return; }
    const extension = file.name.match(/\.([a-z0-9]+)$/i)?.[1].toLowerCase();
    if (!extension) { setError("Choose a file with a supported extension."); return; }
    const prefix = `wxr-${source}-${sourceId}.`;
    setBusy(true);
    setError("");
    setNotice("");
    let outcome: "uploaded" | "already_imported" | "failed" = "failed";
    let stage = "lookup";
    try {
      const result = await listAdminCollection("media", new URLSearchParams({ q: prefix, page_size: "100" }));
      const matches = result.items.filter(({ original_name }) => original_name.startsWith(prefix));
      if (Number(result.total_pages) > 1 || matches.length > 1) throw new Error("Multiple media files match this attachment.");
      if (matches.length === 0) {
        stage = "upload";
        const upload = new FormData();
        upload.set("wordpress_transfer", "1");
        upload.set("file", file, prefix + extension);
        upload.set("alt_text", String(fields.get("alt_text") ?? ""));
        upload.set("caption", String(fields.get("caption") ?? ""));
        const uploaded = await uploadAdminMedia(upload);
        outcome = uploaded.reused === true ? "already_imported" : "uploaded";
      } else {
        outcome = "already_imported";
      }
    } catch (reason) {
      if (reason instanceof ApiError && (reason.code === "attachment_upload_in_progress" || reason.code === "plugin_disabled")) {
        if (reason.code === "plugin_disabled") importer.retry();
        setNotice(reason.message);
        resource.retry();
        setBusy(false);
        return;
      }
      setError(errorMessage(reason, "Unable to retry the attachment."));
    }

    try {
      await recordWordPressAttachmentTransfer({
        source, source_id: sourceId, status: outcome, failure_stage: outcome === "failed" ? stage : "",
      });
      if (outcome !== "failed") {
        form.reset();
        setNotice(outcome === "uploaded" ? "Attachment uploaded." : "Existing attachment reused.");
      }
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to save the attachment result."));
    } finally {
      setBusy(false);
    }
  }

  return <section className="content-column admin-page">
    <Link to="/admin/wordpress-imports">← WordPress imports</Link>
    <h1>Attachment transfers</h1>
    {importer.data?.enabled === false && <StatusPanel label="WordPress importer is disabled." detail="Enable it in Plugins to retry attachments." />}
    {importer.error !== null && <ErrorState error={importer.error} fallback="Unable to check the WordPress importer." retry={importer.retry} />}
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "status", label: "Result", options: [["", "All results"], ["failed", "Failed"], ["uploaded", "Uploaded"], ["already_imported", "Already imported"]] },
    ]} />
    {notice && <StatusPanel label={notice} />}
    {error && <StatusPanel label={error} tone="error" />}
    {resource.loading && <StatusPanel label="Loading attachment transfers…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load attachment transfers." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No matching attachment transfers." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><table className="admin-table">
      <thead><tr><th scope="col">Source</th><th scope="col">Attachment ID</th><th scope="col">Latest result</th><th scope="col">Failure stage</th><th scope="col">Updated (UTC)</th><th scope="col">Actions</th></tr></thead>
      <tbody>{resource.data.items.map((item) => <tr key={JSON.stringify([item.source, item.source_id])}>
        <td>{item.source}</td><td>{item.source_id}</td><td>{statuses[item.status]}</td>
        <td>{stages[item.failure_stage] ?? "—"}</td><td>{item.updated_at}</td>
        <td>{importerEnabled && item.status === "failed" && (item.failure_stage === "local_file" || item.failure_stage === "upload") &&
          <details><summary>Retry with file</summary>
            <form aria-label={`Retry attachment ${item.source_id}`} onSubmit={(event) => {
              event.preventDefault();
              if (!busy) void retry(item.source, item.source_id, event.currentTarget);
            }}>
              <fieldset className="editor-fields" disabled={busy}>
                <label>Reviewed file <input type="file" name="file" required /></label>
                <label>Alt text <input name="alt_text" /></label>
                <label>Caption <textarea name="caption" maxLength={500} rows={2} /></label>
                <button type="submit">Retry attachment</button>
              </fieldset>
            </form>
          </details>}
        </td>
      </tr>)}</tbody>
    </table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminPublicationRunsPage() {
  const { resource, query, pageHref, applyFilters } = useAdminList("publication-runs");
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [notice, setNotice] = useState("");
  useDocumentTitle("Publication runs");

  async function retryPublication() {
    setBusy(true);
    setError("");
    setNotice("");
    try {
      const result = await retryAdminPublication();
      if (result.status === "error") setError(result.message);
      else setNotice(result.published_count === 0 ? "No scheduled posts are due." : `Published ${result.published_count} scheduled posts.`);
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to run scheduled publication."));
    } finally {
      setBusy(false);
    }
  }

  return <section className="content-column admin-page">
    <div className="admin-heading">
      <h1>Publication runs</h1>
      <button type="button" disabled={busy} onClick={() => void retryPublication()}>{busy ? "Checking…" : "Run due publication"}</button>
    </div>
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "status", label: "Result", options: [["", "All results"], ["ok", "Succeeded"], ["error", "Failed"]] },
    ]} />
    {notice && <StatusPanel label={notice} />}
    {error && <StatusPanel label={error} tone="error" />}
    {resource.loading && <StatusPanel label="Loading publication runs…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load publication runs." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No publication runs found." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><table className="admin-table">
      <thead><tr><th scope="col">Time (UTC)</th><th scope="col">Result</th><th scope="col">Published</th><th scope="col">Details</th></tr></thead>
      <tbody>{resource.data.items.map((run) => <tr key={run.id}>
        <td>{run.created_at}</td><td>{run.status === "ok" ? "Succeeded" : "Failed"}</td><td>{run.published_count}</td><td>{run.message}</td>
      </tr>)}</tbody>
    </table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminActivityPage() {
  useDocumentTitle("Publication activity");
  const { resource, query, pageHref, applyFilters } = useAdminList("activity");
  return <section className="admin-section">
    <h1>Publication activity</h1>
    <AdminListFilters query={query} apply={applyFilters} dateField="recorded" filters={[
      { name: "kind", label: "Content type", options: [["", "All content"], ["post", "Posts"], ["page", "Pages"]] },
      { name: "status", label: "Resulting status", options: [["", "All statuses"], ["draft", "Draft"], ["scheduled", "Scheduled"], ["published", "Published"], ["archived", "Archived"]] },
    ]} />
    {resource.loading && <StatusPanel label="Loading activity…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load activity." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No matching activity." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><table className="admin-table">
      <caption className="sr-only">Recorded publication status changes</caption>
      <thead><tr><th scope="col">Content</th><th scope="col">Previous status</th><th scope="col">Status</th><th scope="col">Account</th><th scope="col">Time (UTC)</th></tr></thead>
      <tbody>{resource.data.items.map((item) => <tr key={`${item.kind}:${item.revision_id}`}>
        <td><strong>{item.title}</strong><small>{item.kind} #{item.content_id}</small></td>
        <td>{item.previous_status || "—"}</td><td>{item.status}</td>
        <td>{item.actor}</td><td>{item.created_at}</td>
      </tr>)}</tbody>
    </table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminSettingsRoute() {
  const auth = useAuth();
  return auth.user?.role === "admin"
    ? <AdminSettingsPage />
    : <StatusPanel tone="error" label="Only administrators can manage site settings." />;
}

function HomePagePicker({ value, onChange }: { value: string; onChange: (id: string) => void }) {
  const [open, setOpen] = useState(false);
  const [input, setInput] = useState("");
  const [search, setSearch] = useState({ q: "", page: 1 });
  const query = new URLSearchParams({ status: "published", visibility: "public", q: search.q, page: String(search.page), page_size: "20" });
  const list = useResource(() => listAdminCollection("pages", query), `homepage:${query}`, open);
  const current = useResource(() => getAdminPage(value), `homepage-selected:${value}`, value !== "0");
  const selected = current.data?.page;
  return <fieldset>
    <legend>Homepage</legend>
    <p>{value === "0" ? "Latest articles" : selected?.title ?? (current.loading ? "Loading selected page…" : "Selected page unavailable")}</p>
    {selected?.status === "published" && <Link to={`/pages/${encodeURIComponent(selected.slug)}`} target="_blank" rel="noreferrer">Preview selected page</Link>}
    <div className="admin-actions">
      <button type="button" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>Choose published page</button>
      {value !== "0" && <button type="button" className="secondary-button" onClick={() => { onChange("0"); setOpen(false); }}>Use latest articles</button>}
    </div>
    {open && <section aria-label="Published pages">
      <div className="cms-filters">
        <label>Find page <input type="search" value={input} onChange={(event) => setInput(event.target.value)} onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            setSearch({ q: input.trim(), page: 1 });
          }
        }} /></label>
        <button type="button" onClick={() => setSearch({ q: input.trim(), page: 1 })}>Search pages</button>
      </div>
      {list.loading && <StatusPanel label="Loading published pages…" busy />}
      {list.error !== null && <ErrorState error={list.error} fallback="Unable to load published pages." retry={list.retry} />}
      {list.data?.items.length === 0 && <p>No matching published pages.</p>}
      {list.data && <>
        <ul>{list.data.items.map((page) => <li key={page.id}>
          <button type="button" className="secondary-button" onClick={() => { onChange(page.id); setOpen(false); }}>{page.title}</button>
        </li>)}</ul>
        {Number(list.data.total_pages) > 1 && <div className="admin-actions">
          <button type="button" disabled={Number(list.data.page) <= 1} onClick={() => setSearch({ ...search, page: Number(list.data?.page) - 1 })}>Previous pages</button>
          <button type="button" disabled={Number(list.data.page) >= Number(list.data.total_pages)} onClick={() => setSearch({ ...search, page: Number(list.data?.page) + 1 })}>Next pages</button>
        </div>}
      </>}
    </section>}
  </fieldset>;
}

function SettingsPreview({ settings }: { settings: Record<string, string> }) {
  const homeId = settings.home_page_id || "0";
  const logoId = settings.site_logo_media_id || "0";
  const iconId = settings.site_favicon_media_id || "0";
  const requestedLimit = Number(settings.public_article_page_size);
  const limit = Number.isInteger(requestedLimit) && requestedLimit >= 1 && requestedLimit <= 50 ? requestedLimit : 10;
  const page = useResource(() => getAdminPage(homeId), homeId, homeId !== "0");
  const posts = useResource(() => listPosts(1, limit), String(limit), homeId === "0");
  const logo = useResource(() => getAdminMedia(logoId), logoId, logoId !== "0");
  const icon = useResource(() => getAdminMedia(iconId), iconId, iconId !== "0");
  const home = page.data?.page;
  const navigation = useResource(getNavigation, "settings-preview-navigation");
  const links: NavigationLink[] = JSON.parse(settings.navigation_links || "[]");

  function brandImage(media: AdminMedia | undefined, size: number) {
    if (!media?.mime_type.startsWith("image/") || !isUploadedMediaPath(media.storage_path)) return null;
    return <img src={styledMediaImage(media.storage_path, "thumb")} alt={media.alt_text} width={size} height={size} />;
  }

  return <section className={`settings-preview${settings.public_theme === "classic" ? " classic-theme" : ""}`} aria-label="Unpublished homepage preview">
    <header className="site-header">
      <strong className="brand">{brandImage(logo.data?.media, 32)} {settings.site_title || "VJ Blog"}</strong>
      {icon.data && <span>Site icon {brandImage(icon.data.media, 20)}</span>}
      <SiteNavigation showArticles={homeId !== "0"} pages={navigation.data?.items} links={links} preview />
    </header>
    {[logo, icon].some(({ error }) => error !== null) && <StatusPanel label="A selected brand image could not be loaded." tone="error" />}
    {homeId === "0" ? <div className="blog-index">
      <h2>Latest articles</h2>
      {settings.site_tagline && <p className="lede">{settings.site_tagline}</p>}
      {posts.loading && <StatusPanel label="Loading posts…" busy />}
      {posts.error !== null && <ErrorState error={posts.error} retry={posts.retry} fallback="Unable to load preview posts." />}
      {posts.data?.items.length === 0 && <p>No posts yet.</p>}
      <div className="post-list">{posts.data?.items.map((post) => <PostCard key={post.id} post={post} preview />)}</div>
    </div> : <article className="post-detail">
      {page.loading && <StatusPanel label="Loading selected homepage…" busy />}
      {page.error !== null && <ErrorState error={page.error} retry={page.retry} fallback="Unable to load the selected page." />}
      {home?.status === "published" && home.is_private !== "1" && <>
        <h2>{home.title}</h2><p className="lede">{home.excerpt}</p>
        <ContentCover item={home} /><SafeHtml html={home.body_html} openLinksInNewTab />
      </>}
      {home && (home.status !== "published" || home.is_private === "1") && <StatusPanel label="Choose a publicly published page before publishing these settings." tone="error" />}
    </article>}
    {settings.site_footer_text && <footer>{settings.site_footer_text}</footer>}
  </section>;
}

function NavigationLinkFields({ value, onChange }: { value: string; onChange: (value: string) => void }) {
  const links: NavigationLink[] = JSON.parse(value || "[]");
  const navigation = useResource(getNavigation, "navigation-link-parents");
  const pages = navigation.data?.items.filter(({ parent_slug }) => !parent_slug) ?? [];
  const setLinks = (next: typeof links) => onChange(JSON.stringify(next));
  function update(index: number, key: keyof NavigationLink, value: string) {
    setLinks(links.map((link, position) => position === index ? { ...link, [key]: value } : link));
  }
  function move(index: number, target: number) {
    const next = [...links];
    next[index] = { ...links[target], order: links[index].order };
    next[target] = { ...links[index], order: links[target].order };
    setLinks(next);
  }
  return <fieldset>
    <legend>External navigation links</legend>
    <p>Lower order numbers appear first. Leave the order blank to place a link after page links.</p>
    {links.map(({ label, href, order, parent_slug, disabled }, index) => {
      const siblings = links.map((link, position) => ({ link, position }))
        .filter(({ link }) => (link.parent_slug || "") === (parent_slug || ""))
        .sort((left, right) => compareNavigationOrder(left.link, right.link));
      const position = siblings.findIndex((sibling) => sibling.position === index);
      const previous = siblings[position - 1];
      const next = siblings[position + 1];
      return <fieldset key={index} className="editor-fields">
          <legend>{label || "New navigation link"}</legend>
          <label>Label <input required maxLength={80} value={label} onChange={(event) => update(index, "label", event.target.value)} /></label>
          <label>HTTPS URL <input type="url" required maxLength={512} value={href} onChange={(event) => update(index, "href", event.target.value)} /></label>
          <label><input type="checkbox" checked={disabled === "1"}
            onChange={(event) => update(index, "disabled", event.target.checked ? "1" : "0")} /> Hide from public navigation</label>
          <label>Navigation order <input type="number" min="0" max="1000000" value={order ?? ""} onChange={(event) => update(index, "order", event.target.value)} /></label>
          <label>Parent menu <select value={parent_slug ?? ""} onChange={(event) => update(index, "parent_slug", event.target.value)}>
            <option value="">Top level</option>
            {parent_slug && !pages.some(({ slug }) => slug === parent_slug) &&
              <option value={parent_slug}>{parent_slug} (hidden)</option>}
            {pages.map(({ slug, label }) => <option key={slug} value={slug}>{label}</option>)}
          </select></label>
          <div className="admin-actions">
            <button type="button" className="secondary-button" disabled={!previous} onClick={() => move(index, previous.position)}>Move up</button>
            <button type="button" className="secondary-button" disabled={!next} onClick={() => move(index, next.position)}>Move down</button>
            <button type="button" className="secondary-button" onClick={() => setLinks(links.filter((_, position) => position !== index))}>Remove</button>
          </div>
      </fieldset>;
    })}
    <button type="button" className="secondary-button" disabled={links.length >= 20}
      onClick={() => setLinks([...links, { label: "", href: "" }])}>Add navigation link</button>
  </fieldset>;
}

function AdminSettingsPage() {
  const auth = useAuth();
  const resource = useResource(getAdminSettings, "admin-settings", auth.status === "signedIn");
  const [form, setForm] = useState<Record<string, string>>({});
  const [published, setPublished] = useState<Record<string, string>>({});
  const [error, setError] = useState("");
  const [saved, setSaved] = useState(false);
  const [busy, setBusy] = useState(false);
  const [preview, setPreview] = useState(false);
  useDocumentTitle("Admin settings");
  useEffect(() => {
    if (resource.data?.settings) {
      setForm(resource.data.settings);
      setPublished(resource.data.settings);
    }
  }, [resource.data]);

  function update(field: string, value: string) {
    setForm((current) => ({ ...current, [field]: value }));
    setSaved(false);
  }

  async function save() {
    if (busy) return;
    setBusy(true);
    setError("");
    setSaved(false);
    try {
      const result = await updateAdminSettings(form);
      setForm(result.settings);
      setPublished(result.settings);
      setSaved(true);
    } catch (reason) {
      setError(errorMessage(reason, "Unable to save settings."));
    } finally {
      setBusy(false);
    }
  }

  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading admin settings…" busy /></section>;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load admin settings." retry={resource.retry} /></section>;

  const hasChanges = Object.keys(form).some((field) => form[field] !== published[field]);
  const fields = [
    ["site_title", "Site title"], ["site_tagline", "Tagline"], ["site_description", "Description"],
    ["site_footer_text", "Footer"], ["site_about_url", "About URL"], ["site_github_url", "GitHub URL"],
    ["site_x_url", "X URL"], ["public_theme", "Public theme"], ["public_article_page_size", "Articles per page"],
    ["public_comment_page_size", "Comment threads per page"],
    ["default_accepting_comments", "Comments on new posts"],
    ["author_display_name", "Author name"], ["author_bio", "Author bio"], ["author_website_url", "Author website"],
    ["author_github_url", "Author GitHub URL"], ["author_x_url", "Author X URL"],
  ];
  const assets = [["site_logo_media_id", "Site logo"], ["site_favicon_media_id", "Site icon"], ["author_avatar_media_id", "Author avatar"]];
  return <section className="content-column admin-page">
    <h1>Settings</h1>
    <form className="admin-form" onSubmit={(event) => { event.preventDefault(); void save(); }}>
      <fieldset disabled={busy} className="editor-fields">
        {fields.map(([field, label]) => {
          const pageSize = field === "public_article_page_size" || field === "public_comment_page_size";
          return <label key={field} htmlFor={`setting-${field}`}>{label}
          {field === "public_theme"
            ? <select id={`setting-${field}`} value={form[field] ?? "default"} onChange={(event) => update(field, event.target.value)}>
                <option value="default">Default</option><option value="classic">Classic</option>
              </select>
            : field === "default_accepting_comments"
              ? <select id={`setting-${field}`} value={form[field] ?? "0"} onChange={(event) => update(field, event.target.value)}>
                  <option value="0">Closed</option><option value="1">Open</option>
                </select>
              : <input id={`setting-${field}`} type={pageSize ? "number" : "text"}
                min={1} max={50} value={form[field] ?? ""} onChange={(event) => update(field, event.target.value)}
                required={field === "site_title" || pageSize} />}
        </label>;
        })}
      </fieldset>
      <fieldset disabled={busy}><HomePagePicker value={form.home_page_id || "0"} onChange={(id) => update("home_page_id", id)} /></fieldset>
      <fieldset disabled={busy}><NavigationLinkFields value={form.navigation_links ?? "[]"} onChange={(value) => update("navigation_links", value)} /></fieldset>
      <fieldset disabled={busy}>
        <legend>Site and author images</legend>
        {assets.map(([field, label]) => <div key={field}>
          <label htmlFor={`setting-${field}`}>{label}</label>
          <CoverImageSelect id={`setting-${field}`} label={label.toLowerCase()} version={0}
            value={form[field] === "0" ? "" : form[field] ?? ""} onChange={(id) => update(field, id)} />
        </div>)}
      </fieldset>
      {error && <StatusPanel label={error} tone="error" />}
      {saved && <StatusPanel label="Settings saved." />}
      <div className="admin-actions">
        <button type="button" className="secondary-button" aria-expanded={preview} onClick={() => setPreview(!preview)}>
          {preview ? "Hide preview" : "Preview homepage"}
        </button>
        {hasChanges && <button type="button" className="secondary-button" disabled={busy} onClick={() => {
          setForm(published);
          setError("");
        }}>Discard unpublished changes</button>}
        <button type="submit" disabled={busy}>{busy ? "Publishing…" : "Publish settings"}</button>
      </div>
    </form>
    {preview && <SettingsPreview settings={form} />}
  </section>;
}

const commentStatuses = [["pending", "Pending"], ["approved", "Approved"], ["spam", "Spam"], ["trash", "Trash"]] as const;

function AdminCommentsPage() {
  const { resource, query, pageHref, applyFilters } = useAdminList("comments");
  const { user } = useAuth();
  const exportPostId = query.get("post_id") ?? "";
  const [selected, setSelected] = useState<AdminComment[]>([]);
  const [status, setStatus] = useState("");
  const [busy, setBusy] = useState(false);
  const [replyTarget, setReplyTarget] = useState<AdminComment | null>(null);
  const [replyBody, setReplyBody] = useState("");
  const [replyNotice, setReplyNotice] = useState("");
  const [exporting, setExporting] = useState(false);
  const [error, setError] = useState("");
  const [outcomes, setOutcomes] = useState<{ id: string; outcome: string }[]>([]);
  const scopeQuery = new URLSearchParams(query);
  scopeQuery.delete("page");
  const scope = scopeQuery.toString();
  useEffect(() => { setSelected([]); setOutcomes([]); setError(""); }, [scope]);
  useDocumentTitle("Comments");

  async function applyStatus(erase = false) {
    if (busy || selected.length === 0 || (!erase && !status)) return;
    if (erase && !window.confirm(`Permanently remove the author details and text from ${selected.length} selected comments? Replies will be kept.`)) return;
    setBusy(true);
    setError("");
    try {
      const items = selected.map((item) => ({ id: item.id, expected_version: item.version }));
      const { results } = erase ? await eraseAdminComments(items) : await moderateAdminComments(status, items);
      setOutcomes(results);
      setSelected([]);
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, erase ? "Unable to erase comment data." : "Unable to moderate comments."));
    } finally {
      setBusy(false);
    }
  }

  async function publishReply() {
    if (busy || !replyTarget || !replyBody.trim()) return;
    setBusy(true);
    setError("");
    setReplyNotice("");
    try {
      await replyToAdminComment(replyTarget.id, replyBody, replyTarget.version);
      setReplyTarget(null);
      setReplyBody("");
      setReplyNotice("Reply published.");
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to publish the reply."));
    } finally {
      setBusy(false);
    }
  }

  async function downloadComments() {
    if (exporting || !/^[1-9]\d*$/.test(exportPostId)) return;
    setExporting(true);
    setError("");
    try {
      const payload = await exportAdminPostComments(exportPostId);
      const url = URL.createObjectURL(new Blob([JSON.stringify(payload, null, 2)], { type: "application/json" }));
      const link = document.createElement("a");
      link.href = url;
      link.download = `post-${exportPostId}-comments.json`;
      document.body.append(link);
      link.click();
      link.remove();
      window.setTimeout(() => URL.revokeObjectURL(url), 1000);
    } catch (reason) {
      setError(errorMessage(reason, "Unable to export comments."));
    } finally {
      setExporting(false);
    }
  }

  return <section className="content-column admin-page">
    <h1>Comments</h1>
    <AdminListFilters query={query} apply={applyFilters} postFilter filters={[
      { name: "status", label: "Status", options: [["", "All statuses"], ...commentStatuses] },
    ]} />
    {user?.role === "admin" && /^[1-9]\d*$/.test(exportPostId) &&
      <button type="button" className="secondary-button" disabled={exporting}
        onClick={() => void downloadComments()}>{exporting ? "Exporting…" : `Export all comments for post #${exportPostId}`}</button>}
    {selected.length > 0 && <div className="admin-actions">
      <span role="status">{selected.length} comments selected</span>
      <label>Moderation action <select value={status} disabled={busy} onChange={(event) => setStatus(event.target.value)}>
        <option value="">Choose action</option>
        {commentStatuses.map(([value, label]) => <option key={value} value={value}>{label}</option>)}
      </select></label>
      <button type="button" disabled={busy || !status} onClick={() => void applyStatus()}>Apply moderation</button>
      {user?.role === "admin" && <button type="button" className="danger-button" disabled={busy}
        onClick={() => void applyStatus(true)}>Erase selected comment data</button>}
      <button type="button" disabled={busy} className="secondary-button" onClick={() => setSelected([])}>Clear selection</button>
    </div>}
    {error && <StatusPanel label={error} tone="error" />}
    {replyNotice && <StatusPanel label={replyNotice} />}
    {replyTarget && <form className="admin-form" aria-label="Moderator reply" onSubmit={(event) => {
      event.preventDefault();
      void publishReply();
    }}>
      <label htmlFor="moderator-reply">Reply to {replyTarget.author_name} (#{replyTarget.id})</label>
      <textarea id="moderator-reply" rows={4} required maxLength={4000} value={replyBody} disabled={busy}
        onChange={(event) => setReplyBody(event.target.value)} />
      <div className="admin-actions">
        <button type="submit" disabled={busy}>Publish reply</button>
        <button type="button" className="secondary-button" disabled={busy} onClick={() => { setReplyTarget(null); setReplyBody(""); }}>Cancel reply</button>
      </div>
    </form>}
    {outcomes.length > 0 && <StatusPanel label={`${outcomes.filter((item) => !item.outcome).length} of ${outcomes.length} comments updated.`}>
      <details><summary>Results by comment ID</summary><ul>{outcomes.map(({ id, outcome }) => <li key={id}>#{id} · {outcome || "Completed"}</li>)}</ul></details>
    </StatusPanel>}
    {resource.loading && <StatusPanel label="Loading comments…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load comments." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No matching comments." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><table className="admin-table">
      <caption className="sr-only">Comment moderation queue</caption>
      <thead><tr><th scope="col">Select</th><th scope="col">Comment</th><th scope="col">Post</th><th scope="col">Status</th><th scope="col">Submitted (UTC)</th><th scope="col">Actions</th></tr></thead>
      <tbody>{resource.data.items.map((item) => <tr key={item.id}>
        <td><input type="checkbox" aria-label={`Select comment ${item.id}`} checked={selected.some(({ id }) => id === item.id)} disabled={busy}
          onChange={(event) => {
            if (event.target.checked && selected.length >= 100) { setError("You can select up to 100 comments."); return; }
            setError("");
            setSelected(event.target.checked ? [...selected, item] : selected.filter(({ id }) => id !== item.id));
          }} /></td>
        <td><strong>{item.author_name}</strong><small>#{item.id}{item.parent_comment_id !== "0" && ` · Reply to #${item.parent_comment_id}`}</small><p>{item.body}</p></td>
        <td><Link to={`/admin/comments?post_id=${item.post_id}`}>{item.post_title}</Link><small>#{item.post_id}</small></td>
        <td>{item.status}</td><td>{item.created_at}</td>
        <td>{item.status === "approved" && item.parent_comment_id === "0" && item.post_is_public === "1" &&
          <button type="button" className="secondary-button" disabled={busy || !!replyTarget} onClick={() => {
            setReplyNotice("");
            setReplyTarget(item);
          }}>Reply</button>}</td>
      </tr>)}</tbody>
    </table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminMediaPage() {
  const columns = useAdminColumns("media", mediaColumns);
  const { user } = useAuth();
  const viewKey = `vjblog.media-view.${user?.id ?? ""}`;
  const [view, setView] = useState<"grid" | "list">(() => {
    try { return localStorage.getItem(viewKey) === "list" ? "list" : "grid"; }
    catch { return "grid"; }
  });
  const { resource, query, pageHref, applyFilters } = useAdminList("media", view === "list" && columns.visible("Content reference"));
  function changeView(next: "grid" | "list") {
    setView(next);
    try { localStorage.setItem(viewKey, next); }
    catch { /* Keep the selected view for the current visit. */ }
  }
  type PendingUpload = { id: number; file: File; altText: string; caption: string };
  const [files, setFiles] = useState<PendingUpload[]>([]);
  const [replacement, setReplacement] = useState<File | null>(null);
  const [selectedAltText, setSelectedAltText] = useState("");
  const [mediaDetails, setMediaDetails] = useState<AdminMedia | null>(null);
  const [detailsError, setDetailsError] = useState("");
  function openMediaDetails(item: AdminMedia) {
    setDetailsError("");
    setMediaDetails(item);
  }
  const [selection, setSelection] = useState<{ scope: string; ids: string[] }>({ scope: "", ids: [] });
  const queryScope = new URLSearchParams(query);
  queryScope.delete("page");
  const scope = queryScope.toString();
  const selected = selection.scope === scope ? selection.ids : [];
  const setSelected = (ids: string[]) => setSelection({ scope, ids });
  useEffect(() => {
    setSelection((current) => current.scope === scope ? current : { scope, ids: [] });
  }, [scope]);
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);
  const [bulkResult, setBulkResult] = useState<AdminMediaBulkResult | null>(null);
  const items = resource.data?.items ?? [];
  const pageIds = items.map((item) => item.id);
  const selectedOnPage = pageIds.filter((id) => selected.includes(id)).length;
  const maxMediaSelection = 100;
  function selectItem(id: string, checked: boolean) {
    if (checked && selected.length >= maxMediaSelection) {
      setError("You can select up to 100 files at a time.");
      return;
    }
    setSelected(checked ? [...selected, id] : selected.filter((item) => item !== id));
  }
  function togglePageSelection() {
    const next = selectedOnPage === pageIds.length
      ? selected.filter((id) => !pageIds.includes(id))
      : [...new Set([...selected, ...pageIds])];
    if (next.length > maxMediaSelection) {
      setError("Selecting this page would exceed the 100-file limit.");
      return;
    }
    setError("");
    setSelected(next);
  }
  useDocumentTitle("Media");
  function changeUploadMetadata(id: number, field: "altText" | "caption", value: string) {
    setFiles((current) => current.map((entry) => entry.id === id ? { ...entry, [field]: value } : entry));
  }
  async function upload(uploadForm: HTMLFormElement) {
    if (!files.length) { setError("Choose at least one file."); return; }
    setBusy(true);
    setError("");
    const failedFiles: PendingUpload[] = [];
    const failures: string[] = [];
    try {
      for (const entry of files) {
        const { file, altText, caption } = entry;
        const form = new FormData();
        form.set("file", file);
        form.set("alt_text", altText);
        form.set("caption", caption);
        try {
          await uploadAdminMedia(form);
        } catch (reason) {
          failedFiles.push(entry);
          failures.push(`${file.name}: ${errorMessage(reason, "Upload failed.")}`);
        }
      }
      uploadForm.reset();
      setFiles(failedFiles);
      if (failedFiles.length) setError(failures.join(" · "));
      if (failedFiles.length < files.length) resource.retry();
    } finally {
      setBusy(false);
    }
  }
  const updateSelected = async () => { if (!selected.length || !selectedAltText.trim()) { setError("Select media and provide alt text first."); return; } setBusy(true); setError(""); setBulkResult(null); try { setBulkResult(await bulkUpdateAdminMedia(selected, selectedAltText)); resource.retry(); } catch (reason) { setError(errorMessage(reason, "Unable to update selected media.")); } finally { setBusy(false); } };
  const deleteSelected = async () => { if (!selected.length) { setError("Select media first."); return; } if (!window.confirm(`Delete ${selected.length} selected media items?`)) return; setBusy(true); setError(""); setBulkResult(null); try { const result = await bulkDeleteAdminMedia(selected); setBulkResult(result);
    const failedIds = result.results.filter((item) => item.status === "failed").map((item) => item.id);
    setSelection((current) => current.scope === scope ? { scope, ids: failedIds } : current);
    resource.retry(); } catch (reason) { setError(errorMessage(reason, "Unable to delete selected media.")); } finally { setBusy(false); } };
  const replaceFirstSelected = async () => { if (selected.length !== 1 || !replacement || !selectedAltText.trim()) { setError("Select one media item, a replacement file, and alt text first."); return; } setBusy(true); setError(""); try { const form = new FormData(); form.append("replacement_file", replacement); form.append("alt_text", selectedAltText); await updateAdminMedia(selected[0], form); setReplacement(null); resource.retry(); } catch (reason) { setError(errorMessage(reason, "Unable to replace media.")); } finally { setBusy(false); } };
  return <section className="content-column admin-page"><h1>Media</h1>
  <form className="admin-form" onSubmit={(event) => { event.preventDefault(); if (!busy) void upload(event.currentTarget); }}>
    <fieldset className="editor-fields" disabled={busy}>
      <label>Upload files <input id="media-file" type="file" multiple onChange={(event) => setFiles(Array.from(event.target.files ?? [], (file, id) => ({ id, file, altText: "", caption: "" })))} /></label>
      {files.length > 0 && <p role="status">{files.length} {files.length === 1 ? "file" : "files"} ready to upload</p>}
      {files.map(({ id, file, altText, caption }, index) => <fieldset key={id} className="editor-fields">
        <legend>{file.name}</legend>
        <label>Alt text <input id={index === 0 ? "media-alt" : undefined} value={altText} onChange={(event) => changeUploadMetadata(id, "altText", event.target.value)} required /></label>
        <label>Caption <textarea rows={2} value={caption} onChange={(event) => changeUploadMetadata(id, "caption", event.target.value)} /></label>
      </fieldset>)}
      <button type="submit">{busy ? "Uploading…" : "Upload media"}</button>
    </fieldset>
    {error && <StatusPanel label={error} tone="error" />}
  </form>
  <div className="admin-form"><label htmlFor="media-replacement">Replacement file for selected item</label><input id="media-replacement" type="file" onChange={(event) => setReplacement(event.target.files?.[0] ?? null)} /><label>Alt text for selected media <input value={selectedAltText} disabled={busy} onChange={(event) => setSelectedAltText(event.target.value)} /></label><p role="status">{selected.length} selected across pages</p>
  {selected.length > 0 && <button type="button" className="secondary-button" disabled={busy} onClick={() => setSelected([])}>Clear selection</button>}
  <div className="admin-actions"><button type="button" disabled={busy} onClick={() => void updateSelected()}>Update selected alt text</button><button type="button" className="secondary-button" disabled={busy || selected.length !== 1} onClick={() => void replaceFirstSelected()}>Replace selected file</button><button type="button" className="danger-button" disabled={busy} onClick={() => void deleteSelected()}>Delete selected</button></div></div><AdminListFilters dateField="uploaded" query={query} apply={applyFilters} filters={[
    { name: "provider", label: "Storage", options: [["", "All storage"], ["oss", "Alibaba Cloud OSS"], ["local", "Local filesystem"]] },
    { name: "mime", label: "File type", options: [["", "All file types"], ["image", "Images"], ["audio", "Audio"], ["video", "Video"], ["application/pdf", "PDF"]] },
    { name: "sort", label: "Sort", options: [["", "Most recent"], ["oldest", "Oldest"], ["name", "File name"]] },
  ]} />
  {bulkResult && <StatusPanel label={bulkResult.ok ? "Media operation completed." : "Some media operations did not complete."}>
    <details><summary>Results by media ID</summary><ul>
      {bulkResult.results.map(({ id, status }) => <li key={id}>#{id} · {status.replaceAll("_", " ")}</li>)}
    </ul></details>
  </StatusPanel>}
  {mediaDetails && <form key={mediaDetails.id} className="admin-form" aria-label="Media details" onSubmit={(event) => {
    event.preventDefault();
    if (busy) return;
    const fields = new FormData(event.currentTarget);
    setBusy(true);
    setDetailsError("");
    void updateAdminMedia(mediaDetails.id, { alt_text: fields.get("alt_text"), caption: fields.get("caption") })
      .then(() => { setMediaDetails(null); resource.retry(); })
      .catch((reason: unknown) => setDetailsError(errorMessage(reason, "Unable to save media details.")))
      .finally(() => setBusy(false));
  }}>
    <p>{mediaDetails.original_name}</p>
    {isUploadedMediaPath(mediaDetails.storage_path) && <>
      {mediaDetails.mime_type.startsWith("image/") &&
        <img src={styledMediaImage(mediaDetails.storage_path, "card")} alt={mediaDetails.alt_text} width={320} />}
      <p><a href={mediaDetails.storage_path}>Open original file</a></p>
    </>}
    <label>Alt text <input name="alt_text" defaultValue={mediaDetails.alt_text} disabled={busy} /></label>
    <label>Caption <textarea name="caption" defaultValue={mediaDetails.caption} rows={2} disabled={busy} /></label>
    {detailsError && <StatusPanel label={detailsError} tone="error" />}
    <div className="admin-actions">
      <button type="submit" disabled={busy}>Save details</button>
      <button type="button" className="secondary-button" disabled={busy} onClick={() => setMediaDetails(null)}>Cancel</button>
    </div>
  </form>}
  {resource.loading && <StatusPanel label="Loading media…" busy />}
  {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load media." retry={resource.retry} />}
  {resource.data?.items.length === 0 && <StatusPanel label="No media found." />}
  <div className="admin-actions" role="group" aria-label="Media view">
    <button type="button" className="secondary-button" aria-pressed={view === "grid"} onClick={() => changeView("grid")}>Grid view</button>
    <button type="button" className="secondary-button" aria-pressed={view === "list"} onClick={() => changeView("list")}>List view</button>
  </div>
  {view === "list" && columns.controls}
  {items.length > 0 && <div className="admin-actions">
    <button type="button" className="secondary-button" disabled={busy} onClick={togglePageSelection}>
      {selectedOnPage === pageIds.length ? "Deselect current page" : "Select current page"}
    </button>
    <span>{selectedOnPage} of {pageIds.length} selected on this page</span>
  </div>}
  {items.length > 0 && (view === "grid" ? <div className="cms-media-grid">{items.map((item) => <article className="taxonomy-card" key={item.id}>
    <label><input type="checkbox" aria-label={`Select ${item.original_name}`} checked={selected.includes(item.id)} disabled={busy} onChange={(event) => selectItem(item.id, event.target.checked)} /> Select</label>
    {item.mime_type.startsWith("image/") && isUploadedMediaPath(item.storage_path) && <img loading="lazy" src={styledMediaImage(item.storage_path, "thumb")} alt={item.alt_text} />}
    <h2><a href={isUploadedMediaPath(item.storage_path) ? item.storage_path : undefined}>{item.original_name}</a></h2>
    <p>{item.mime_type} · {item.size_bytes} bytes</p><span>{item.alt_text}</span>
    {item.caption && <p>{item.caption}</p>}
    <button type="button" className="secondary-button" disabled={busy} onClick={() => openMediaDetails(item)}>Edit details</button>
  </article>)}</div> : <div className="admin-table-wrap"><table className="admin-table">
    <caption className="sr-only">Media library</caption>
    <thead><tr><th scope="col">Select</th><th scope="col">File</th>{columns.visible("Type") && <th scope="col">Type</th>}{columns.visible("Size") && <th scope="col">Size</th>}{columns.visible("Storage") && <th scope="col">Storage</th>}{columns.visible("Uploaded (UTC)") && <th scope="col">Uploaded (UTC)</th>}{columns.visible("Content reference") && <th scope="col">Content reference</th>}</tr></thead>
    <tbody>{items.map((item) => <tr key={item.id}>
      <td><input type="checkbox" aria-label={`Select ${item.original_name}`} checked={selected.includes(item.id)} disabled={busy} onChange={(event) => selectItem(item.id, event.target.checked)} /></td>
      <td><a href={isUploadedMediaPath(item.storage_path) ? item.storage_path : undefined}>{item.original_name}</a><small>{item.alt_text}</small>
        {item.caption && <small>{item.caption}</small>}
        <button type="button" className="secondary-button" disabled={busy} onClick={() => openMediaDetails(item)}>Edit details</button>
      </td>
      {columns.visible("Type") && <td>{item.mime_type}</td>}{columns.visible("Size") && <td>{item.size_bytes} bytes</td>}
      {columns.visible("Storage") && <td>{item.storage_provider === "oss" ? "Alibaba Cloud OSS" : "Local filesystem"}</td>}{columns.visible("Uploaded (UTC)") && <td>{item.created_at}</td>}
      {columns.visible("Content reference") && <td>{item.reference_status === "referenced" ? "Referenced" : item.reference_status === "no_current_reference" ? "No current post or page reference" : "—"}</td>}
    </tr>)}</tbody>
  </table></div>)}
  {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}</section>;
}
function AdminContentRoute({ kind, isNew }: { kind: "post" | "page"; isNew: boolean }) {
  const { id = "" } = useParams();
  return <AdminContentLoader key={`${kind}:${isNew ? "new" : id}`} kind={kind} id={isNew ? "" : id} />;
}

function AdminPrivateReader({ collection }: { collection: "posts" | "pages" }) {
  const { id = "" } = useParams();
  const { user } = useAuth();
  const resource = useResource(
    async () => collection === "posts" ? getAdminPost(id).then(({ post }) => post) : getAdminPage(id).then(({ page }) => page),
    `private:${user?.id ?? ""}:${collection}:${id}`,
  );
  const item = resource.data;
  useDocumentTitle(item?.is_private === "1" ? `${item.title} · Private` : "Private content");
  if (resource.loading) return <StatusPanel label="Loading private content…" busy />;
  if (resource.error !== null) return <ErrorState error={resource.error} fallback="Unable to load private content." retry={resource.retry} />;
  if (!item || item.is_private !== "1" || item.status !== "published") return <NotFoundPage />;
  return <article className="content-column post-detail">
    <Link to={`/admin/${collection}/${id}`}>Back to editor</Link>
    <p className="eyebrow">Private</p>
    <h1>{item.title}</h1>
    <p className="lede">{item.excerpt}</p>
    <ContentCover item={item} />
    <SafeHtml html={item.body_html} />
  </article>;
}

function AdminContentLoader({ kind, id }: { kind: "post" | "page"; id: string }) {
  const auth = useAuth();
  const author = auth.user?.role === "author";
  const resource = useResource(async () => {
    const collection = kind === "post" ? "posts" : "pages";
    const [item, { draft }] = await Promise.all([
      id ? (kind === "post" ? getAdminPost(id).then((result) => result.post) : getAdminPage(id).then((result) => result.page)) : null,
      getAdminWorkingCopy(collection, id),
    ]);
    return { item, draft };
  }, `admin-${kind}:${id}:${auth.user?.id ?? ""}`, auth.status === "signedIn");
  useDocumentTitle(id ? `Edit ${kind}` : `New ${kind}`);
  if (resource.loading) return <StatusPanel label="Loading editor…" busy />;
  if (resource.error) return <ErrorState error={resource.error} fallback="Unable to load the editor." retry={resource.retry} />;
  if (!resource.data) return null;
  return <AdminContentForm kind={kind} id={id} item={resource.data.item} recovered={resource.data.draft} author={author} />;
}

function localPublishTime(value: string) {
  if (!value) return "";
  const date = new Date(value.includes("T") ? value : value.replace(" ", "T") + "Z");
  if (!Number.isFinite(date.getTime())) return "";
  return new Date(date.getTime() - date.getTimezoneOffset() * 60_000).toISOString().slice(0, 19);
}

function sqlitePublishTime(local: string) {
  return new Date(local).toISOString().slice(0, 19).replace("T", " ");
}

function AdminContentForm({ kind, id, item, recovered, author }: {
  kind: "post" | "page";
  id: string;
  item: AdminPost | AdminPage | null;
  recovered: AdminWorkingCopy | null;
  author: boolean;
}) {
  const navigate = useNavigate();
  const { state } = useLocation();
  const isPost = kind === "post";
  const collection = isPost ? "posts" : "pages";
  const base = `/admin/${collection}`;
  const listSearch = typeof state?.listSearch === "string" && state.listSearch.startsWith("?") ? state.listSearch : "";
  const listDestination = { pathname: base, search: listSearch };
  const post = item && "published_at" in item ? item : null;
  const page = item && "nav_order" in item ? item : null;
  const [savedForm, setSavedForm] = useState({
    title: item?.title ?? "",
    slug: item?.slug ?? "",
    excerpt: item?.excerpt ?? "",
    body_source: item?.body_source ?? "",
    status: item?.status ?? "draft",
    is_private: item?.is_private ?? "0",
    published_at: localPublishTime(post?.published_at ?? ""),
    cover_media_id: item?.cover_media_id === "0" ? "" : item?.cover_media_id ?? "",
    seo_title: item?.seo_title ?? "",
    seo_description: item?.seo_description ?? "",
    show_in_nav: page?.show_in_nav ?? "0",
    nav_order: page?.nav_order ?? "0",
    nav_label: page?.nav_label ?? "",
    category_ids: post?.category_ids ?? [],
    tag_ids: post?.tag_ids ?? [],
    accepting_comments: post?.accepting_comments ?? "",
  });
  const [form, setForm] = useState(savedForm);
  const [baseUpdatedAt, setBaseUpdatedAt] = useState(item?.updated_at ?? "");
  const [draftVersion, setDraftVersion] = useState(recovered?.version ?? "0");
  const [recovery, setRecovery] = useState(recovered);
  const [draftSnapshot, setDraftSnapshot] = useState("");
  const [draftSaving, setDraftSaving] = useState(false);
  const [draftError, setDraftError] = useState("");
  const [oldDraftVersion, setOldDraftVersion] = useState<string>(typeof state?.oldDraftVersion === "string" ? state.oldDraftVersion : "");
  const [message, setMessage] = useState("");
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);
  const [uploading, setUploading] = useState(false);
  const [mediaVersion, setMediaVersion] = useState(0);
  const snapshot = JSON.stringify(form);
  const dirty = snapshot !== JSON.stringify(savedForm);
  const backedUp = snapshot === draftSnapshot;
  const needsDraftCleanup = !dirty && !recovery && draftVersion !== "0";
  const navigationRisk = (dirty && !backedUp) || needsDraftCleanup || busy || uploading;
  const allowNavigation = useRef(false);
  const blocker = useBlocker(({ currentLocation, nextLocation }) => {
    const clearingDraftWarning = currentLocation.pathname === nextLocation.pathname
      && currentLocation.search === nextLocation.search
      && !!currentLocation.state?.oldDraftVersion && !nextLocation.state?.oldDraftVersion;
    return navigationRisk && !allowNavigation.current && !clearingDraftWarning;
  });

  useEffect(() => {
    if ((!dirty && !needsDraftCleanup) || (dirty && backedUp) || busy || draftSaving || draftError || recovery) return;
    const timer = window.setTimeout(() => {
      setDraftSaving(true);
      const persist = async () => {
        if (needsDraftCleanup) {
          await deleteAdminWorkingCopy(collection, id, draftVersion);
          setDraftVersion("0");
          setDraftSnapshot("");
          return;
        }
        const { draft } = await updateAdminWorkingCopy(collection, id, { ...form, base_updated_at: baseUpdatedAt }, draftVersion);
        if (!draft) throw new Error("Autosave did not return a working copy.");
        setDraftVersion(draft.version);
        setDraftSnapshot(snapshot);
      };
      void persist()
        .catch((reason: unknown) => setDraftError(errorMessage(reason, "Unable to autosave. Your changes are still in the editor.")))
        .finally(() => setDraftSaving(false));
    }, needsDraftCleanup ? 0 : 900);
    return () => window.clearTimeout(timer);
  }, [backedUp, baseUpdatedAt, busy, collection, dirty, draftError, draftSaving, draftVersion, form, id, needsDraftCleanup, recovery, snapshot]);

  function restoreDraft() {
    if (!recovery) return;
    const restored = { ...savedForm };
    for (const key of Object.keys(restored) as (keyof typeof restored)[]) {
      const value = recovery.content[key];
      if (key === "category_ids" || key === "tag_ids") {
        if (Array.isArray(value) && value.every((id) => typeof id === "string")) restored[key] = value;
      } else if (typeof value === "string") {
        restored[key] = value;
      }
    }
    setForm(restored);
    setDraftSnapshot(JSON.stringify(restored));
    setRecovery(null);
  }

  async function discardDraft() {
    try {
      await deleteAdminWorkingCopy(collection, id, draftVersion);
      setDraftVersion("0");
      setDraftSnapshot("");
      setDraftError("");
      setRecovery(null);
      return true;
    } catch (reason) {
      setDraftError(errorMessage(reason, "Unable to discard the working copy."));
      return false;
    }
  }

  async function refreshDraft() {
    try {
      const { draft } = await getAdminWorkingCopy(collection, id);
      setDraftVersion(draft?.version ?? "0");
      setDraftSnapshot("");
      setRecovery(draft);
      setDraftError("");
    } catch (reason) {
      setDraftError(errorMessage(reason, "Unable to reload the working copy."));
    }
  }

  useEffect(() => {
    if (!navigationRisk) return;
    const confirm = (event: BeforeUnloadEvent) => {
      event.preventDefault();
      event.returnValue = "";
    };
    window.addEventListener("beforeunload", confirm);
    return () => window.removeEventListener("beforeunload", confirm);
  }, [navigationRisk]);

  useEffect(() => {
    if (blocker.state !== "blocked") return;
    if (window.confirm("Leave the editor before your changes are secured?")) blocker.proceed();
    else blocker.reset();
  }, [blocker]);

  function update<Key extends keyof typeof form>(key: Key, value: (typeof form)[Key]) {
    setForm((current) => ({ ...current, [key]: value }));
    setMessage("");
  }

  async function save(returnToList: boolean) {
    const { published_at, is_private, category_ids, tag_ids, show_in_nav, nav_order, nav_label, accepting_comments, ...common } = form;
    setBusy(true);
    setError("");
    setMessage("");
    try {
      let savedId: string;
      let savedUpdatedAt: string;
      let saved = form;
      if (isPost) {
        const publishTime = common.status === "published" && savedForm.status !== "published"
          ? localPublishTime(new Date().toISOString()) : published_at;
        const input = {
          ...common,
          ...(!author ? { is_private } : {}),
          category_ids,
          tag_ids,
          ...(accepting_comments && accepting_comments !== savedForm.accepting_comments ? { accepting_comments } : {}),
          published_at: publishTime && (common.status === "scheduled" || common.status === "published") ? sqlitePublishTime(publishTime) : "",
        };
        if (common.status === "scheduled" && (!published_at || new Date(published_at).getTime() <= Date.now())) {
          throw new Error("Choose a future publish time.");
        }
        const result = id ? await updateAdminPost(id, { ...input, expected_updated_at: baseUpdatedAt }) : await createAdminPost(input);
        savedId = result.post.id;
        savedUpdatedAt = result.post.updated_at;
        saved = { ...form, published_at: input.published_at ? publishTime : "" };
      } else {
        const input = { ...common, is_private, show_in_nav, nav_order, nav_label };
        const result = id ? await updateAdminPage(id, { ...input, expected_updated_at: baseUpdatedAt }) : await createAdminPage(input);
        savedId = result.page.id;
        savedUpdatedAt = result.page.updated_at;
      }
      setBaseUpdatedAt(savedUpdatedAt);
      setForm(saved);
      setSavedForm(saved);
      if (draftVersion !== "0" && !await discardDraft()) {
        if (!id) {
          allowNavigation.current = true;
          navigate(`${base}/${savedId}`, { replace: true, state: { ...state, oldDraftVersion: draftVersion } });
        } else {
          setMessage("Changes saved. The working copy still needs attention.");
        }
        return;
      }
      setMessage("Changes saved.");
      if (returnToList) {
        allowNavigation.current = true;
        navigate(listDestination, { replace: true });
      } else if (!id) {
        allowNavigation.current = true;
        navigate(`${base}/${savedId}`, { replace: true, state });
      }
    } catch (reason) {
      setError(errorMessage(reason, `Unable to save the ${kind}.`));
    } finally {
      setBusy(false);
    }
  }

  const saveLabel = form.status === "published" ? (item?.status === "published" ? "Update published content" : "Publish")
    : form.status === "scheduled" ? "Schedule publication"
    : form.status === "archived" ? "Archive post" : "Save draft";

  return <section className="content-column admin-page admin-editor-page">
    <Link to={listDestination}>← {isPost ? "Posts" : "Pages"}</Link>
    <h1>{id ? `Edit ${kind}` : `New ${kind}`}</h1>
    {!author && !!id && savedForm.is_private === "1" && savedForm.status === "published" &&
      <Link to={`${base}/${id}/read`}>Read private content</Link>}
    {oldDraftVersion && <StatusPanel label="Content saved. The working copy from the new editor still exists.">
      <button type="button" onClick={async () => {
        try {
          try {
            await deleteAdminWorkingCopy(collection, "", oldDraftVersion);
          } catch (reason) {
            if (!(reason instanceof ApiError && reason.status === 409)) throw reason;
            const { draft } = await getAdminWorkingCopy(collection, "");
            if (draft) {
              setError("The original working copy has changed. It is available in the new editor.");
            }
          }
          setOldDraftVersion("");
          navigate(`${base}/${id}`, { replace: true, state: { ...state, oldDraftVersion: undefined } });
        } catch (reason) {
          setError(errorMessage(reason, "Unable to clear the original working copy."));
        }
      }}>Clear original working copy</button>
    </StatusPanel>}
    {recovery && <StatusPanel label="A working copy is available." detail={recovery.content.base_updated_at !== baseUpdatedAt ? "The saved article changed after this working copy was created. Review the recovered content before publishing." : "Resume your autosaved changes or discard the working copy."}>
      <div className="editor-save">
        <button type="button" onClick={restoreDraft}>Restore working copy</button>
        <button type="button" className="secondary-button" onClick={() => void discardDraft()}>Discard working copy</button>
      </div>
    </StatusPanel>}
    {draftError && <StatusPanel label={draftError} tone="error"><button type="button" onClick={() => void refreshDraft()}>Reload working copy</button></StatusPanel>}
    <form className="admin-form editor-form" data-testid={`admin-${kind}-editor`} onSubmit={(event) => {
      event.preventDefault();
      if (!busy && !uploading && !draftSaving && !recovery && !draftError) {
        const submitter = (event.nativeEvent as SubmitEvent).submitter;
        void save(submitter?.getAttribute("value") === "return");
      }
    }}>
      <fieldset className="editor-fields" disabled={busy || !!recovery}>
        <label htmlFor={`${kind}-title`}>Title</label>
        <input id={`${kind}-title`} value={form.title} onChange={(event) => update("title", event.target.value)} required />
        <label htmlFor={`${kind}-body`}>Body (Markdown)</label>
        <Suspense fallback={<StatusPanel label="Loading Markdown editor…" busy />}>
          <MarkdownEditor id={`${kind}-body`} value={form.body_source} onChange={(value) => update("body_source", value)} onBusyChange={setUploading} author={author} onUploaded={() => setMediaVersion((version) => version + 1)} />
        </Suspense>
        <label htmlFor={`${kind}-slug`}>Slug</label>
        <input id={`${kind}-slug`} value={form.slug} onChange={(event) => update("slug", event.target.value)} required={!isPost} />
        <label htmlFor={`${kind}-excerpt`}>Excerpt</label>
        <textarea id={`${kind}-excerpt`} value={form.excerpt} onChange={(event) => update("excerpt", event.target.value)} rows={3} />
        {!author && <>
        <label htmlFor={`${kind}-status`}>Status</label>
        <select id={`${kind}-status`} data-testid={`${kind}-status`} value={form.status} onChange={(event) => update("status", event.target.value)}>
          <option value="draft">Draft</option><option value="published">Published</option>
          {isPost && <><option value="scheduled">Scheduled</option><option value="archived">Archived</option></>}
        </select>
        <label htmlFor={`${kind}-visibility`}>Visibility</label>
        <select id={`${kind}-visibility`} value={form.is_private} onChange={(event) => update("is_private", event.target.value)}>
          <option value="0">Public</option><option value="1">Private</option>
        </select></>}
        {isPost && form.status === "scheduled" && <>
          <label htmlFor="post-publish-time">Publish time ({Intl.DateTimeFormat().resolvedOptions().timeZone})</label>
          <input id="post-publish-time" type="datetime-local" step="1" required value={form.published_at} onChange={(event) => update("published_at", event.target.value)} />
        </>}
        {isPost && <>
          <label htmlFor="post-comments">Comments</label>
          <select id="post-comments" value={form.accepting_comments} onChange={(event) => update("accepting_comments", event.target.value)}>
            {!id && <option value="">Use site default</option>}
            <option value="0">Closed</option><option value="1">Open</option>
          </select>
          <TaxonomyPicker collection="categories" selected={form.category_ids} onChange={(ids) => update("category_ids", ids)} />
          <TaxonomyPicker collection="tags" selected={form.tag_ids} onChange={(ids) => update("tag_ids", ids)} />
        </>}
        {!isPost && <div className="editor-page-navigation">
          <label><input type="checkbox" checked={form.show_in_nav === "1"} onChange={(event) => update("show_in_nav", event.target.checked ? "1" : "0")} /> Show in navigation</label>
          {form.show_in_nav === "1" && <>
            <label htmlFor="page-nav-label">Navigation label</label>
            <input id="page-nav-label" value={form.nav_label} onChange={(event) => update("nav_label", event.target.value)} />
            <label htmlFor="page-nav-order">Navigation order</label>
            <input id="page-nav-order" type="number" min="0" value={form.nav_order} onChange={(event) => update("nav_order", event.target.value)} />
          </>}
        </div>}
        <label htmlFor={`${kind}-cover`}>Cover image</label>
        <CoverImageSelect id={`${kind}-cover`} value={form.cover_media_id} version={mediaVersion} onChange={(value) => update("cover_media_id", value)} />
        <details>
          <summary>Search metadata</summary>
          <label htmlFor={`${kind}-seo-title`}>Search title</label>
          <input id={`${kind}-seo-title`} value={form.seo_title} onChange={(event) => update("seo_title", event.target.value)} />
          <label htmlFor={`${kind}-seo-description`}>Search description</label>
          <textarea id={`${kind}-seo-description`} value={form.seo_description} onChange={(event) => update("seo_description", event.target.value)} rows={3} />
        </details>
      </fieldset>
      {error && <StatusPanel label={error} tone="error" />}
      <div className="editor-save">
        <button type="submit" data-testid={`admin-save-${kind}`} disabled={busy || uploading || draftSaving || !!recovery || !!draftError}>{busy ? "Saving…" : saveLabel}</button>
        <button type="submit" value="return" className="secondary-button" disabled={busy || uploading || draftSaving || !!recovery || !!draftError}>Save and return to {collection}</button>
        <span role="status">{draftSaving ? "Autosaving…" : dirty ? (backedUp ? "Working copy saved" : "Unsaved changes") : message}</span>
      </div>
    </form>
  </section>;
}

function CoverImageSelect({ id, value, version, onChange, label = "cover image" }: { id: string; label?: string; value: string; version: number; onChange: (id: string) => void }) {
  const [open, setOpen] = useState(false);
  const item = useResource(() => getAdminMedia(value), `${value}:${version}`, !!value);
  return <>
    {value && <p>{item.data?.media.original_name ?? (item.loading ? `Loading ${label}…` : `Current ${label}`)}</p>}
    {item.error !== null && <ErrorState error={item.error} fallback={`Unable to resolve the ${label}.`} retry={item.retry} />}
    <div className="editor-save">
      <button id={id} type="button" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>
        {value ? `Change ${label}` : `Choose ${label}`}
      </button>
      {value && <button type="button" className="secondary-button" onClick={() => { onChange(""); setOpen(false); }}>Remove {label}</button>}
    </div>
    {open && <MediaImagePicker label={`Choose ${label} from media library`} version={version} onSelect={(media) => {
      onChange(media.id);
      setOpen(false);
    }} />}
  </>;
}

const router = createBrowserRouter(createRoutesFromElements(
  <Route element={<AuthProvider><AppShell><Outlet /></AppShell></AuthProvider>}>
    <Route path="/" element={<HomePage />} />
    <Route path="/posts" element={<ArticleIndex />} />
    <Route path="/posts/:slug" element={<PostPage />} />
    <Route path="/pages/:slug" element={<PagePage />} />
    <Route path="/search" element={<SearchPage />} />
    <Route path="/categories" element={<TaxonomyPage kind="categories" />} />
    <Route path="/tags" element={<TaxonomyPage kind="tags" />} />
    <Route path="/categories/:slug" element={<TaxonomyTermPage kind="categories" />} />
    <Route path="/tags/:slug" element={<TaxonomyTermPage kind="tags" />} />
    <Route path="/archive" element={<ArchiveIndexPage />} />
    <Route path="/archive/:year/:month" element={<ArchivePeriodPage />} />
    <Route path="/archive/:year" element={<ArchivePeriodPage />} />
    <Route path="/admin" element={<AdminRoute><AdminOverview /></AdminRoute>} />
    <Route path="/admin/login" element={<AdminLoginPage />} />
    <Route path="/admin/posts" element={<AdminRoute><AdminPostsRoute /></AdminRoute>} />
    <Route path="/admin/posts/new" element={<AdminRoute><AdminContentRoute kind="post" isNew /></AdminRoute>} />
    <Route path="/admin/posts/:id" element={<AdminRoute><AdminContentRoute kind="post" isNew={false} /></AdminRoute>} />
    <Route path="/admin/posts/:id/read" element={<AdminRoute><AdminPrivateReader collection="posts" /></AdminRoute>} />
    <Route path="/admin/pages/:id/read" element={<AdminRoute><AdminPrivateReader collection="pages" /></AdminRoute>} />
    <Route path="/admin/posts/:id/revisions" element={<AdminRoute><AdminRevisionsPage collection="posts" /></AdminRoute>} />
    <Route path="/admin/pages/:id/revisions" element={<AdminRoute><AdminRevisionsPage collection="pages" /></AdminRoute>} />
    <Route path="/admin/pages" element={<AdminRoute><AdminPagesPage /></AdminRoute>} />
    <Route path="/admin/pages/new" element={<AdminRoute><AdminContentRoute kind="page" isNew /></AdminRoute>} />
    <Route path="/admin/pages/:id" element={<AdminRoute><AdminContentRoute kind="page" isNew={false} /></AdminRoute>} />
    <Route path="/admin/categories" element={<AdminRoute><AdminTaxonomyPage key="categories" kind="categories" /></AdminRoute>} />
    <Route path="/admin/tags" element={<AdminRoute><AdminTaxonomyPage key="tags" kind="tags" /></AdminRoute>} />
    <Route path="/admin/comments" element={<AdminRoute><AdminCommentsPage /></AdminRoute>} />
    <Route path="/admin/media" element={<AdminRoute><AdminMediaPage /></AdminRoute>} />
    <Route path="/admin/plugins" element={<AdminRoute><AdminPluginsRoute /></AdminRoute>} />
    <Route path="/admin/users" element={<AdminRoute><AdminUsersRoute /></AdminRoute>} />
    <Route path="/admin/wordpress-imports/attachments" element={<AdminRoute><AdminWordPressAttachmentsPage /></AdminRoute>} />
    <Route path="/admin/wordpress-imports" element={<AdminRoute><AdminWordPressImportsPage /></AdminRoute>} />
    <Route path="/admin/publication-runs" element={<AdminRoute><AdminPublicationRunsPage /></AdminRoute>} />
    <Route path="/admin/activity" element={<AdminRoute><AdminActivityPage /></AdminRoute>} />
    <Route path="/admin/reviews" element={<AdminRoute><AdminReviewsPage /></AdminRoute>} />
    <Route path="/admin/posts/:id/review-history" element={<AdminRoute><AdminReviewHistoryPage /></AdminRoute>} />
    <Route path="/admin/settings" element={<AdminRoute><AdminSettingsRoute /></AdminRoute>} />
    <Route path="*" element={<NotFoundPage />} />
  </Route>,
));

export default function App() {
  return <RouterProvider router={router} />;
}
