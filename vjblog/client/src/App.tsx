import { canRetryWordPressAttachment, wordpressAttachmentExtension } from "./wordpressAttachment";
import { isValidAccountPassword } from "./accountPassword";
import { Collapsible, CollapsibleContent, CollapsibleTrigger } from "./components/ui/collapsible";
import { FieldLegend, FieldSet } from "./components/ui/field";
import { Label } from "./components/ui/label";
import { Table, TableCaption, TableHeader, TableBody, TableRow, TableHead, TableCell } from "./components/ui/table";
import { adminPageSizes, applyAdminListFilters, positivePage } from "./adminListQuery";
import { compareNavigationOrder, siteNavigation, type NavigationLink, type NavigationPage } from "./siteNavigation";
import { publicPageQuery, requestedPublicPage } from "./publicPagination";
import { Checkbox } from "./components/ui/checkbox";
import { NativeSelect, NativeSelectOption } from "./components/ui/native-select";
import { Textarea } from "./components/ui/textarea";
import { Button as ShadcnButton } from "./components/ui/button";
import { moderationAction, moderationActions, moderationSummary, moderationTargets, type ModerationAction } from "./commentModeration";
import { ArrowDown, ArrowRight, Archive, BookOpen, Hash, Layers, Rss } from "lucide-react";
import { Badge } from "./components/ui/badge";
import { Card } from "./components/ui/card";
import { Input } from "./components/ui/input";
import { useTranslation } from "react-i18next";
import { languages } from "./i18n";
import { ReaderSearch } from "./ReaderSearch";
import ridgePhoto from "./assets/ridge-at-dawn.jpg";
import { AdminPluginControls } from "./AdminPluginControls";
import { errorMessage, StatusPanel } from "./StatusPanel";
import { Fragment, createContext, useCallback, useContext, useEffect, useId, useRef, useState, lazy, Suspense, type ReactNode } from "react";
import { createBrowserRouter, createRoutesFromElements, Link, NavLink, Navigate, Outlet, Route, RouterProvider, useBlocker, useLocation, useNavigate, useParams, useSearchParams } from "react-router-dom";
import {
  ApiError,
  getArchive,
  getArchiveMonth,
  getArchiveYear,
  getAdminOverview,
  getMetadata,
  getNavigation,
  getContentRedirect,
  getPage,
  getPost,
  getPostComments,
  submitPostComment,
  setAdminPostDiscussion,
  recordWordPressAttachmentTransfer, retryAdminPublication, runAdminOssCleanup, retryAdminOssCleanup, setAdminUserActive, setAdminUserRole, resetAdminUserPassword,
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
  adminColumnPreference,
  adminMediaView,
  saveAdminListPreference,
  type ListPage,
  listAdminPlugins, listAdminMediaReferences,
  getWordPressImporter,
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
import { articleThumbnailQuery, cardThumbnailQuery, compactArticleImageQuery, compactCardImageQuery, narrowMediaImage, restoreOriginalMediaImage, responsiveMediaWidths, styledMediaImage } from "./mediaImages";
import { isUploadedMediaPath, PrivateHtml, SafeHtml } from "./safeHtml";
import "./styles.css";
import "./reader.css";

const MarkdownEditor = lazy(() => import("./MarkdownEditor"));

const SiteContext = createContext({ title: "VJ Blog", tagline: "", homeSlug: "", loading: false });
function useSiteTitle() { return useContext(SiteContext).title; }
function useDocumentTitle(title: string) { useEffect(() => { document.title = title; }, [title]); }
function isNotFound(reason: unknown) { return reason instanceof ApiError && reason.status === 404; }

function ErrorState({ error, fallback, retry }: { error: unknown; fallback: string; retry: () => void }) {
  return <StatusPanel label={errorMessage(error, fallback)} tone="error"><ShadcnButton type="button" onClick={retry}>Try again</ShadcnButton></StatusPanel>;
}
function usePublicPageLinks(resolvedPage: string | undefined, parameter = "page", anchor?: string) {
  const [params] = useSearchParams();
  const { pathname, hash, state } = useLocation();
  const navigate = useNavigate();

  useEffect(() => {
    if (!resolvedPage) return;
    const next = publicPageQuery(params, Number(resolvedPage), parameter);
    if (next.toString() !== params.toString()) navigate({ pathname, search: next.toString(), hash }, { replace: true, state });
  }, [resolvedPage, params, navigate, pathname, hash, parameter, state]);

  return (page: number) => {
    const query = publicPageQuery(params, page, parameter).toString();
    return `${pathname}${query ? `?${query}` : ""}${anchor ?? hash}`;
  };
}

function Pagination({ page, totalPages, createHref, label = "Pagination" }: {
  page: number; totalPages: number; createHref: (page: number) => string; label?: string;
}) {
  const { state } = useLocation();
  if (totalPages <= 1) return null;
  const firstNearby = Math.max(1, Math.min(page - 2, totalPages - 4));
  const nearby = Array.from({ length: Math.min(5, totalPages) }, (_, index) => firstNearby + index);
  const pages = [...new Set([1, ...nearby, totalPages])];
  return <nav className="pagination public-pagination" aria-label={label}>
    {page > 1 ? <Link to={createHref(page - 1)} state={state}>Previous</Link> : <span aria-disabled="true">Previous</span>}
    <ul>
      {pages.map((target, index) => <li key={target}>
        {index > 0 && target - pages[index - 1] > 1 && <span aria-hidden="true">…</span>}
        {target === page
          ? <span aria-current="page" aria-label={`Page ${target} of ${totalPages}`}>{target}</span>
          : <Link to={createHref(target)} state={state} aria-label={`Page ${target}`}>{target}</Link>}
      </li>)}
    </ul>
    {page < totalPages ? <Link to={createHref(page + 1)} state={state}>Next</Link> : <span aria-disabled="true">Next</span>}
  </nav>;
}
function ContentCover({ item, card = false, priority = !card }: {
  item: Pick<PostSummary, "cover_storage_path" | "cover_alt_text" | "cover_mime_type" | "cover_intrinsic_width"> & { cover_caption?: string };
  card?: boolean;
  priority?: boolean;
}) {
  const path = item.cover_storage_path;
  if (!item.cover_mime_type.startsWith("image/") || !isUploadedMediaPath(path)) return null;
  const widths = responsiveMediaWidths(path, Number(item.cover_intrinsic_width));
  const image = <img key={path} className="content-cover" src={styledMediaImage(path, "cover")}
    srcSet={widths} sizes={widths ? (card ? "(max-width: 56rem) calc(100vw - 98px), 798px" : "(max-width: 56rem) calc(100vw - 3rem), 53rem") : undefined}
    onError={(event) => restoreOriginalMediaImage(event.currentTarget, path)}
    alt={item.cover_alt_text} loading={priority ? "eager" : "lazy"}
    fetchPriority={priority ? "high" : undefined} decoding="async" />;
  const narrow = narrowMediaImage(path);
  const cover = narrow && !widths ? <picture key={path}>
    <source media={card ? cardThumbnailQuery : articleThumbnailQuery}
      srcSet={styledMediaImage(path, "thumb")} />
    <source media={card ? compactCardImageQuery : compactArticleImageQuery} srcSet={narrow} />
    {image}
  </picture> : image;
  return !card && item.cover_caption
    ? <figure className="content-cover-figure">{cover}<figcaption>{item.cover_caption}</figcaption></figure>
    : cover;
}

type PostCardSummary = Pick<PostSummary, "title" | "slug" | "excerpt" | "published_at" | "author_display_name" |
  "cover_storage_path" | "cover_alt_text" | "cover_mime_type" | "cover_intrinsic_width">;

function PostCard({ post, preview = false, collection = "posts", priority = false }: { post: PostCardSummary; preview?: boolean; collection?: "posts" | "pages"; priority?: boolean }) {
  const { pathname, search, state } = useLocation();
  const returnList = { pathname, search, directorySearch: state?.directorySearch };
  const href = `/${collection}/${encodeURIComponent(post.slug)}`;
  return <article><Card className="post-card reader-post-card">
    <ContentCover item={post} card priority={priority} />
    {post.published_at && <time className="date">{post.published_at.slice(0, 10)}</time>}
    <h2><Link to={href} state={preview ? undefined : { returnList }} target={preview ? "_blank" : undefined}
      rel={preview ? "noreferrer" : undefined}>{post.title}</Link></h2>
    {post.excerpt && <p>{post.excerpt}</p>}
    {post.author_display_name && <p className="post-byline">{post.author_display_name}</p>}
  </Card></article>;
}

function PublicContentBackLink() {
  const { state } = useLocation();
  const list = state?.returnList;
  if (!list || typeof list.pathname !== "string" || typeof list.search !== "string") {
    return <Link to="/posts">← All posts</Link>;
  }
  return <Link to={{ pathname: list.pathname, search: list.search }}
    state={{ directorySearch: list.directorySearch }}>← Back to results</Link>;
}

function SiteNavigation({ showArticles, pages, links, preview = false }: {
  showArticles: boolean;
  pages?: NavigationPage[];
  links?: NavigationLink[];
  preview?: boolean;
}) {
  const { t } = useTranslation();
  const { key: locationKey } = useLocation();
  const entries: NavigationLink[] = [
    ...(showArticles ? [{ label: t("articles"), href: "/posts" }] : []),
    ...(preview ? [{ label: t("search"), href: "/search" }] : []), { label: t("archive"), href: "/archive" },
    { label: t("categories"), href: "/categories" }, { label: t("tags"), href: "/tags" },
  ];
  const ordered = siteNavigation(pages ?? [], links ?? []);
  function renderEntry({ label, href }: NavigationLink) {
    if (preview) return <span title={href}>{label || "Untitled link"}</span>;
    return href.startsWith("https://") ? <a href={href}>{label}</a> : <NavLink to={href} end>{label}</NavLink>;
  }

  return <nav className="site-nav" aria-label={preview ? "Navigation preview" : t("navigation")}>
    {entries.map((entry) => <Fragment key={entry.href}>{renderEntry(entry)}</Fragment>)}
    {ordered.map(({ entry, children }, index) => {
      return children.length ? <SiteNavigationSubmenu key={`${entry.slug}:${preview ? "" : locationKey}`} label={entry.label}>
        <ul>
          <li>{renderEntry(entry)}</li>
          {children.map((child, position) => <li key={position}>{renderEntry(child)}</li>)}
        </ul>
      </SiteNavigationSubmenu> : <Fragment key={`item-${index}`}>{renderEntry(entry)}</Fragment>;
    })}
  </nav>;
}

function SiteNavigationSubmenu({ label, children }: { label: string; children: ReactNode }) {
  const [open, setOpen] = useState(false);
  const trigger = useRef<HTMLButtonElement>(null);
  return <Collapsible className="site-submenu" open={open} onOpenChange={setOpen} onKeyDown={(event) => {
    if (event.key !== "Escape" || !open) return;
    event.preventDefault();
    setOpen(false);
    trigger.current?.focus();
  }}>
    <CollapsibleTrigger ref={trigger}>{label}</CollapsibleTrigger>
    <CollapsibleContent forceMount>{children}</CollapsibleContent>
  </Collapsible>;
}

function AppShell({ children }: { children: ReactNode }) {
  const { t, i18n } = useTranslation();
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
                <ShadcnButton type="button" data-testid="admin-sign-out" onClick={() => void auth.signOut()}>Sign out</ShadcnButton>
              </>}
            </div>
          </aside>
          <main id="main-content" className="cms-main">{children}</main>
        </div>
      </SiteContext.Provider>
    );
  }
  return <SiteContext.Provider value={site}>
    <div className={identity?.public_theme === "classic" ? "app-shell public-reader classic-theme" : "app-shell public-reader"}>
      <a href="#main-content" className="reader-skip">{t("skip")}</a>
      <header className="site-header">
        <Link className="brand" to="/">
          {isUploadedMediaPath(logo) && <img src={styledMediaImage(logo, "thumb")} alt={identity?.site_logo_alt_text ?? ""} width="32" height="32" style={{ objectFit: "contain", verticalAlign: "middle", marginInlineEnd: "0.5rem" }} />}
          {!isUploadedMediaPath(logo) && <BookOpen className="reader-brand-mark" size={32} aria-hidden="true" />}
          {site.title}
        </Link>
        <SiteNavigation showArticles pages={navigation.data?.items} links={navigation.data?.links} />
        <div className="reader-header-actions">
          <ReaderSearch />
          <NativeSelect aria-label={t("language")} value={i18n.resolvedLanguage ?? "en"}
            onChange={(event) => void i18n.changeLanguage(event.target.value)}>
            {Object.entries(languages).map(([language, label]) => <NativeSelectOption key={language} value={language} lang={language}>
              {label}
            </NativeSelectOption>)}
          </NativeSelect>
        </div>
      </header>
      <main id="main-content">{children}</main>
      <footer className="reader-footer"><Link className="brand" to="/">{site.title}</Link>
        {identity?.site_footer_text && <p>{identity.site_footer_text}</p>}
        <a href="/rss.xml"><Rss size={16} aria-hidden="true" /> RSS</a>
      </footer>
    </div>
  </SiteContext.Provider>;
}

function HomePage() {
  const { homeSlug, loading } = useContext(SiteContext);
  if (loading) return <section className="content-column"><StatusPanel label="Loading homepage…" busy /></section>;
  return homeSlug ? <StaticPage slug={homeSlug} homepage /> : <ArticleIndex />;
}

function ArticleIndex() {
  const { t } = useTranslation();
  const { title: siteTitle, tagline } = useContext(SiteContext);
  const { pathname } = useLocation();
  const [params] = useSearchParams();
  const page = requestedPublicPage(params);
  const resource = useResource(() => listPosts(page), `posts:${page}`);
  const showHero = pathname === "/" && page === 1;
  useDocumentTitle(pathname === "/" ? siteTitle : `Articles · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  return <section className="content-column blog-index reader-index">
    {showHero ? <div className="reader-hero">
      <img src={ridgePhoto} alt="" className="reader-hero-photo" fetchPriority="high" />
      <div className="reader-hero-copy">
        <h1>{siteTitle}</h1>
        {tagline && <p>{tagline}</p>}
        <ShadcnButton asChild><a href="#latest-articles">Read the latest <ArrowDown size={17} aria-hidden="true" /></a></ShadcnButton>
      </div>
    </div> : <h1>Articles</h1>}
    <nav className="reader-explore" aria-label="Explore the blog">
      {([{ name: "Archive", target: "/archive", icon: Archive },
        { name: "Categories", target: "/categories", icon: Layers },
        { name: "Tags", target: "/tags", icon: Hash }]).map(({ name, target, icon: Icon }) =>
        <ShadcnButton asChild variant="outline" key={target}><Link to={target}><Icon size={17} aria-hidden="true" />{name}<ArrowRight size={15} aria-hidden="true" /></Link></ShadcnButton>)}
    </nav>
    <div className="reader-section-heading"><h2 id="latest-articles">{t("latest")}</h2>
      {resource.data && Number(resource.data.total_pages) > 1 && <span>Page {resource.data.page} of {resource.data.total_pages}</span>}
    </div>
    {resource.loading && <StatusPanel label="Loading articles…" busy />}
    {!resource.loading && resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load articles." retry={resource.retry} />}
    {!resource.loading && !resource.error && resource.data?.items.length === 0 && <StatusPanel label="No articles published yet." />}
    {!resource.loading && !resource.error && resource.data && resource.data.items.length > 0 && <>
      <div className="post-list reader-grid">{resource.data.items.map((post, index) =>
        <PostCard key={post.slug} post={post} priority={!showHero && index === 0} />)}</div>
      <Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={pageHref} />
    </>}
  </section>;
}

function CommentBody({ comment }: { comment: PublicComment }) {
  const { pathname, search, state } = useLocation();
  return <div id={`comment-${comment.id}`} className="comment-body">
    <strong>{comment.author_name}</strong>{" "}
    <Link to={{ pathname, search, hash: `#comment-${comment.id}` }} state={state}
      aria-label={`Link to comment by ${comment.author_name}`}>
      <time>{comment.created_at} UTC</time>
    </Link>
    <p>{comment.body}</p>
  </div>;
}

function PostComments({ slug }: { slug: string }) {
  const { t } = useTranslation();
  const [params] = useSearchParams();
  const { hash } = useLocation();
  const requested = requestedPublicPage(params, "comments_page");
  const focus = /^#comment-([1-9][0-9]*)$/.exec(hash)?.[1];
  const resource = useResource(() => getPostComments(slug, requested, focus), JSON.stringify([slug, focus ?? requested]));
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

  async function submit(form: HTMLFormElement) {
    const fields = new FormData(form);
    setSubmitting(true);
    setSubmitError("");
    setSubmitted(false);
    try {
      await submitPostComment(slug, {
        author_name: String(fields.get("author_name")), body: String(fields.get("body")), parent_id: replyTo?.id ?? "0",
        website: String(fields.get("website") ?? ""),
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
  return <section id="comments" aria-label={t("comments")} className="post-comments">
    <h2>{t("comments")}</h2>
    {resource.loading && <StatusPanel label="Loading comments…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} retry={resource.retry} fallback="Unable to load comments." />}
    {data && !accepting && <p className="reader-discussion-note">{t("closed")}</p>}
    {data && accepting && data.items.length === 0 && <p className="reader-discussion-note">{t("empty")}</p>}
    <ol>{data?.items.map((thread) => <li key={thread.id}>
      <CommentBody comment={thread} />
      {accepting && <ShadcnButton type="button" className="secondary-button" disabled={submitting} onClick={() => {
        setReplyTo(thread);
        document.getElementById("comment-name")?.focus();
      }}>{t("reply")}</ShadcnButton>}
      {thread.replies.length > 0 && <ol>{thread.replies.map((reply) => <li key={reply.id}><CommentBody comment={reply} /></li>)}</ol>}
    </li>)}</ol>
    {data && <Pagination page={Number(data.page)} totalPages={Number(data.total_pages)} createHref={pageHref} label="Comment pages" />}
    {accepting && <form className="admin-form reader-comment-form" aria-label={t("leaveComment")} onSubmit={(event) => {
      event.preventDefault();
      if (!submitting) void submit(event.currentTarget);
    }}>
      <h3>{replyTo ? t("replyTo", { name: replyTo.author_name }) : t("leaveComment")}</h3>
      {replyTo && <ShadcnButton type="button" className="secondary-button" disabled={submitting} onClick={() => setReplyTo(null)}>{t("cancelReply")}</ShadcnButton>}
      <p>{t("moderation")}</p>
      <div hidden><Label htmlFor="comment-website">Leave blank</Label>
        <Input id="comment-website" name="website" tabIndex={-1} autoComplete="off" />
      </div>
      <Label htmlFor="comment-name">{t("name")}</Label><Input id="comment-name" name="author_name" value={name} onChange={(event) => setName(event.target.value)} maxLength={80} required disabled={submitting} />
      <Label htmlFor="comment-text">{t("comment")}</Label><Textarea id="comment-text" name="body" value={body} onChange={(event) => setBody(event.target.value)} maxLength={4000} rows={4} required disabled={submitting} />
      {submitError && <StatusPanel label={submitError} tone="error" />}
      {submitted && <StatusPanel label={t("pending")} />}
      <ShadcnButton type="submit" disabled={submitting}>{submitting ? t("submitting") : t("submit")}</ShadcnButton>
    </form>}
  </section>;
}

function FormerContentAddress({ collection, slug }: { collection: "posts" | "pages"; slug: string }) {
  const { search, hash, state } = useLocation();
  const redirect = useResource(() => getContentRedirect(collection, slug), `${collection}:${slug}`);
  if (redirect.loading) return <StatusPanel label="Looking up the current address…" busy />;
  if (redirect.error !== null && !isNotFound(redirect.error)) {
    return <ErrorState error={redirect.error} fallback="Unable to look up the current address." retry={redirect.retry} />;
  }
  if (!redirect.data?.slug || `${redirect.data.kind}s` !== collection || redirect.data.slug === slug) return <NotFoundPage />;
  return <Navigate replace to={{ pathname: `/${collection}/${encodeURIComponent(redirect.data.slug)}`, search, hash }} state={state} />;
}

function BodyPagination({ content }: { content: { body_page?: string; body_total_pages?: string } }) {
  const { pathname } = useLocation();
  const { t } = useTranslation();
  const [params] = useSearchParams();
  return <Pagination page={Number(content.body_page ?? 1)} totalPages={Number(content.body_total_pages ?? 1)}
    label="Content pages" createHref={(page) => {
      const query = new URLSearchParams(params);
      query.delete("body_page");
      if (page > 1) query.set("body_page", String(page));
      const search = query.toString();
      return pathname + (search ? "?" + search : "");
    }} />;
}

function isMissingBodyPage(error: unknown) {
  return error instanceof ApiError && error.code === "body_page_not_found";
}

function useBodyPageScroll(slug: string, page: string | undefined) {
  const previous = useRef<{ slug: string; page: string }>(undefined);
  const { hash } = useLocation();
  useEffect(() => {
    if (page === undefined) return;
    const prior = previous.current;
    previous.current = { slug, page };
    if (!hash && prior?.slug === slug && prior.page !== page) {
      document.getElementById("content-body")?.scrollIntoView();
    }
  }, [slug, page, hash]);
}

function ArticleOutline({ html }: { html: string }) {
  const { pathname, search, state } = useLocation();
  const template = document.createElement("template");
  template.innerHTML = html;
  const headings = [...template.content.querySelectorAll("h2[id], h3[id]")]
    .map((heading) => ({ id: heading.id, title: heading.textContent?.trim(), nested: heading.tagName === "H3" }))
    .filter(({ id, title }) => id && title);
  if (headings.length < 2) return null;
  return <nav className="reader-outline" aria-label="Article outline">
    <h2>In this article</h2>
    <ul>{headings.map(({ id, title, nested }) =>
      <li key={id} className={nested ? "reader-outline-nested" : undefined}><Link to={{ pathname, search, hash: `#${encodeURIComponent(id)}` }} state={state}
        onClick={() => document.getElementById(id)?.scrollIntoView()}>{title}</Link></li>)}</ul>
  </nav>;
}

function PostPage() {
  const { t } = useTranslation();
  const { pathname, search, state } = useLocation();
  const { slug = "" } = useParams();
  const [params] = useSearchParams();
  const bodyPages = params.getAll("body_page");
  const siteTitle = useSiteTitle(); const resource = useResource(() => getPost(slug, bodyPages), JSON.stringify(["post", slug, bodyPages])); useDocumentTitle(resource.data?.post.title ? `${resource.data.post.title} · ${siteTitle}` : `Post · ${siteTitle}`);
  useBodyPageScroll(slug, resource.loading ? undefined : resource.data?.post.body_page);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading post…" busy /></section>;
  if (isMissingBodyPage(resource.error)) return <NotFoundPage />;
  if (resource.error && isNotFound(resource.error)) return <FormerContentAddress collection="posts" slug={slug} />;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load the post." retry={resource.retry} /><Link to="/posts">Back to posts</Link></section>;
  if (!resource.data) return <NotFoundPage />;
  const post = resource.data.post;
  return <article className="content-column post-detail"><PublicContentBackLink /><p className="date">{post.published_at}</p><h1>{post.title}</h1>
    {post.author_display_name && <p className="post-byline">By {post.author_display_name}</p>}
    <Link className="reader-discussion-jump" to={{ pathname, search, hash: "#comments" }} state={state}>{t("comments")}</Link>
    {post.excerpt && <p className="lede">{post.excerpt}</p>}<ContentCover item={post} /><ArticleOutline html={post.body_html} /><div id="content-body"><SafeHtml html={post.body_html} imageWidths={post.body_image_widths} /></div><BodyPagination content={post} />
    {(post.categories.length > 0 || post.tags.length > 0) && <nav className="article-taxonomy" aria-label="Article categories and tags">
      {post.categories.map((term) => <Link key={term.id} to={`/categories/${encodeURIComponent(term.slug)}`}><Badge>{term.name}</Badge></Link>)}
      {post.tags.map((term) => <Link key={term.id} to={`/tags/${encodeURIComponent(term.slug)}`}><Badge>#{term.name}</Badge></Link>)}
    </nav>}
    <PostComments key={post.slug} slug={post.slug} />
  </article>;
}

function PagePage() {
  const { slug = "" } = useParams();
  return <StaticPage slug={slug} />;
}

function StaticPage({ slug, homepage = false }: { slug: string; homepage?: boolean }) {
  const [params] = useSearchParams();
  const bodyPages = params.getAll("body_page");
  const siteTitle = useSiteTitle(); const resource = useResource(() => getPage(slug, bodyPages), JSON.stringify(["page", slug, bodyPages])); useDocumentTitle(resource.data?.page.title ? `${resource.data.page.title} · ${siteTitle}` : `Page · ${siteTitle}`);
  useBodyPageScroll(slug, resource.loading ? undefined : resource.data?.page.body_page);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading page…" busy /></section>;
  if (isMissingBodyPage(resource.error)) return <NotFoundPage />;
  if (resource.error && isNotFound(resource.error)) return homepage ? <ArticleIndex /> : <FormerContentAddress collection="pages" slug={slug} />;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load the page." retry={resource.retry} /></section>;
  if (!resource.data) return <NotFoundPage />;
  const page = resource.data.page;
  return <article className="content-column post-detail">{homepage ? <Link to="/posts">← All posts</Link> : <PublicContentBackLink />}{!homepage && <p className="eyebrow">Page</p>}<h1>{page.title}</h1><p className="lede">{page.excerpt}</p><ContentCover item={page} /><div id="content-body"><SafeHtml html={page.body_html} imageWidths={page.body_image_widths} /></div><BodyPagination content={page} /></article>;
}

function SearchPage() {
  const siteTitle = useSiteTitle();
  const [params] = useSearchParams();
  const query = (params.get("q") ?? "").trim();
  const requestedKind = params.get("kind");
  const kind = requestedKind === "post" || requestedKind === "page" ? requestedKind : "";
  const page = requestedPublicPage(params);
  const resource = useResource(() => searchPosts(query, page, kind), JSON.stringify(["search", query, page, kind]), !!query);
  useDocumentTitle(query ? `Search: ${query} · ${siteTitle}` : `Search · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  return <section className="content-column"><p className="eyebrow">Search</p><h1>Search the site</h1><SearchForm key={JSON.stringify([query, kind])} initialQuery={query} kind={kind} />{!query && <StatusPanel label="Enter a search term." detail="Search covers public article and page titles, excerpts, and content." />}{query && resource.loading && <StatusPanel label="Searching…" busy />}{query && !resource.loading && resource.error !== null && <ErrorState error={resource.error} fallback="Unable to search the site." retry={resource.retry} />}{query && !resource.loading && !resource.error && resource.data?.items.length === 0 && <StatusPanel label="No matching content." detail={`No public articles or pages matched “${query}”.`} />}{query && !resource.loading && !resource.error && resource.data && resource.data.items.length > 0 && <><p className="result-count">Results for “{resource.data.query}”</p><div className="post-list">{resource.data.items.map((post) => <PostCard key={`${post.kind}:${post.id}`} post={post} collection={post.kind === "page" ? "pages" : "posts"} />)}</div><Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={pageHref} /></>}</section>;
}
function SearchForm({ initialQuery, kind }: { initialQuery: string; kind: "" | "post" | "page" }) {
  const navigate = useNavigate();
  return <form className="search-form" onSubmit={(event) => {
    event.preventDefault();
    const fields = new FormData(event.currentTarget);
    const query = String(fields.get("q") ?? "").trim();
    const contentKind = String(fields.get("kind") ?? "");
    const next = new URLSearchParams();
    if (query) next.set("q", query);
    if (contentKind) next.set("kind", contentKind);
    navigate(next.size ? `/search?${next}` : "/search");
  }}>
    <Label htmlFor="search-query">Search articles and pages</Label>
    <div className="search-controls">
      <Input id="search-query" name="q" type="search" defaultValue={initialQuery} placeholder="Try a title or topic" />
      <Label>Content type <NativeSelect name="kind" defaultValue={kind}>
        <NativeSelectOption value="">All content</NativeSelectOption>
        <NativeSelectOption value="post">Articles</NativeSelectOption>
        <NativeSelectOption value="page">Pages</NativeSelectOption>
      </NativeSelect></Label>
      <ShadcnButton type="submit">Search</ShadcnButton>
    </div>
  </form>;
}

function TaxonomyPage({ kind }: { kind: "categories" | "tags" }) {
  const { search } = useLocation();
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
        <h2><Link to={`/${kind}/${encodeURIComponent(item.slug)}`} state={{ directorySearch: search }}>{item.name}</Link></h2>
        {item.description && <p>{item.description}</p>}
        {item.public_post_count !== undefined && <span>{item.public_post_count} public posts</span>}
      </article>)}</div>
      <Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)}
        createHref={pageHref} />
    </>}
  </section>;
}

function TaxonomyTermPage({ kind }: { kind: "categories" | "tags" }) {
  const { state } = useLocation();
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
    <Link to={{ pathname: `/${kind}`, search: state?.directorySearch ?? "" }}>← {kind === "categories" ? "Categories" : "Tags"}</Link>
    {resource.loading && <StatusPanel label="Loading articles…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load articles." retry={resource.retry} />}
    {resource.data && <>
      <h1>{resource.data.term.name}</h1>
      {resource.data.term.description && <p className="lede">{resource.data.term.description}</p>}
      <div className="post-list">{resource.data.items.map((post) => <PostCard key={post.id} post={post} />)}</div>
      <Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)}
        createHref={pageHref} />
    </>}
  </section>;
}

function ArchiveIndexPage() {
  const { search } = useLocation();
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
        <Link to={`/archive/${period.year}/${period.month}`} state={{ directorySearch: search }}><strong>{period.label}</strong><span>{period.post_count} posts</span></Link>
      </article>)}</div>
      <Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)}
        createHref={pageHref} />
    </>}
  </section>;
}

function ArchivePeriodPage() {
  const { state } = useLocation();
  const { year = "", month } = useParams(); const siteTitle = useSiteTitle(); const [params] = useSearchParams(); const page = requestedPublicPage(params); const resource = useResource<ArchivePayload>(() => month ? getArchiveMonth(year, month, page) : getArchiveYear(year, page), `archive:${year}:${month ?? "year"}:${page}`); useDocumentTitle(`${month ? `${year}-${month}` : year} archive · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading archive posts…" busy /></section>;
  if (resource.error && isNotFound(resource.error)) return <NotFoundPage />;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load archive posts." retry={resource.retry} /></section>;
  if (!resource.data) return <NotFoundPage />;
  return <section className="content-column"><Link to={{ pathname: "/archive", search: state?.directorySearch ?? "" }}>← Full archive</Link><p className="eyebrow">Archive</p><h1>{month ? `${year}-${month}` : year}</h1>{resource.data.items.length === 0 ? <StatusPanel label="No posts in this period." /> : <div className="post-list">{resource.data.items.map((post) => <PostCard key={post.id} post={post} />)}</div>}<Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={pageHref} /></section>;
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
        <Label htmlFor="admin-username">Username</Label>
        <Input id="admin-username" value={username} onChange={(event) => setUsername(event.target.value)} autoComplete="username" required />
        <Label htmlFor="admin-password">Password</Label>
        <Input id="admin-password" type="password" value={password} onChange={(event) => setPassword(event.target.value)} autoComplete="current-password" required />
        {error && <StatusPanel label={error} tone="error" />}
        <ShadcnButton type="submit" data-testid="admin-sign-in" disabled={busy}>{busy ? "Signing in…" : "Sign in"}</ShadcnButton>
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

type AdminCollection = Parameters<typeof listAdminCollection>[0];
type ListFilter = { name: string; label: string; options: readonly (readonly [string, string])[] };

const publicationStatuses = [
  ["", "All statuses"], ["draft", "Draft"], ["published", "Published"],
] as const;
const visibilityFilter = { name: "visibility", label: "Visibility", options: [
  ["", "All visibility"], ["public", "Public"], ["private", "Private"],
] } as const;
const postStatuses = [...publicationStatuses, ["scheduled", "Scheduled"], ["archived", "Archived"], ["trash", "Trash"]] as const;

function useResolvedAdminPage(resolvedPage: string | undefined) {
  const [params, setParams] = useSearchParams();
  const { state } = useLocation();
  useEffect(() => {
    if (!resolvedPage) return;
    const supplied = params.getAll("page");
    if (supplied.length === 0 && resolvedPage === "1") return;
    if (supplied.length === 1 && supplied[0] === resolvedPage) return;
    const next = new URLSearchParams(params);
    next.set("page", resolvedPage);
    setParams(next, { replace: true, state });
  }, [params, resolvedPage, setParams, state]);
}

function useAdminList<K extends AdminCollection>(collection: K, showReferences = false) {
  const [params, setParams] = useSearchParams();
  const unsavedPageSize = useRef<string | null>(null);
  const { pathname, state } = useLocation();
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
  useResolvedAdminPage(resource.data?.page);

  function pageHref(page: number) {
    const next = new URLSearchParams(query);
    next.set("page", String(page));
    return `${pathname}?${next}`;
  }

  async function applyFilters(form: HTMLFormElement) {
    const next = applyAdminListFilters(params, new FormData(form));
    const newSize = adminPageSizes.find((size) => size === next.get("page_size"));
    setParams(next, { state });
    if (newSize && (newSize !== query.get("page_size") || unsavedPageSize.current === newSize)) {
      unsavedPageSize.current = newSize;
      await saveAdminListPreference(collection, newSize);
      unsavedPageSize.current = null;
    }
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
  const filterId = useId();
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
      .catch(() => setApplyError("The selected page size applies to this view. The account default could not be saved."))
      .finally(() => setApplying(false));
  }}>
    <Label>Search <Input type="search" name="q" defaultValue={query.get("q") ?? ""} /></Label>
    {filters.map(({ name, label, options }) =>
      <Label key={name}><span id={`${filterId}-${name}`}>{label}</span>
        <NativeSelect name={name} aria-labelledby={`${filterId}-${name}`} defaultValue={query.get(name) ?? ""}>
        {options.map(([value, text]) => <NativeSelectOption key={value} value={value}>{text}</NativeSelectOption>)}
      </NativeSelect></Label>,
    )}
    {postFilter && <Label>Post ID <Input name="post_id" inputMode="numeric" pattern="[0-9]+" defaultValue={query.get("post_id") ?? ""} /></Label>}
    {dateField && <>
      <Label>{dateLabel} from (UTC) <Input type="date" name={`${dateField}_from`} defaultValue={query.get(`${dateField}_from`) ?? ""} /></Label>
      <Label>{dateLabel} through (UTC) <Input type="date" name={`${dateField}_through`} defaultValue={query.get(`${dateField}_through`) ?? ""} /></Label>
    </>}
    {taxonomy && <>
      <AdminTermFilter collection="categories" field="category_id" value={query.get("category_id")} />
      <AdminTermFilter collection="tags" field="tag_id" value={query.get("tag_id")} />
      <AdminAuthorFilter value={query.get("author_id")} />
    </>}
    <Label><span id={`${filterId}-page-size`}>Items per page</span>
      <NativeSelect name="page_size" aria-labelledby={`${filterId}-page-size`} defaultValue={query.get("page_size") ?? "20"}>
      {adminPageSizes.map((size) => <NativeSelectOption key={size} value={size}>{size}</NativeSelectOption>)}
    </NativeSelect></Label>
    <ShadcnButton type="submit" disabled={applying}>Filter</ShadcnButton>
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

  return <FieldSet>
    <FieldLegend>Author</FieldLegend>
    <Input type="hidden" name="author_id" value={authorId} />
    {authorId && <p>
      {authorId === "unassigned" ? "Unassigned" : author ? author.display_name || author.username : `#${authorId}`}
      {" "}<ShadcnButton type="button" className="secondary-button" onClick={() => setAuthorId("")}>Clear author filter</ShadcnButton>
    </p>}
    <ShadcnButton type="button" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>Find author</ShadcnButton>
    {open && <div>
      <Label>Search authors <Input type="search" value={input} onChange={(event) => setInput(event.target.value)}
        onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            applySearch();
          }
        }} /></Label>
      <ShadcnButton type="button" onClick={applySearch}>Search authors</ShadcnButton>
      <ShadcnButton type="button" className="secondary-button" onClick={() => { setAuthorId("unassigned"); setOpen(false); }}>Unassigned</ShadcnButton>
      {results.loading && <StatusPanel label="Loading authors…" busy />}
      {results.error !== null && <ErrorState error={results.error} retry={results.retry} fallback="Unable to load authors." />}
      {data?.items.length === 0 && <p>No authors found.</p>}
      {data?.items.map((item) => <ShadcnButton type="button" key={item.id} className="secondary-button" onClick={() => {
        setAuthorId(item.id);
        setOpen(false);
      }}>{item.display_name ? `${item.display_name} (@${item.username})` : item.username}</ShadcnButton>)}
      {totalPages > 1 && <nav aria-label="Author result pages" className="pagination">
        <ShadcnButton type="button" disabled={page <= 1} onClick={() => setSearch({ ...search, page: page - 1 })}>Previous</ShadcnButton>
        <span>Page {page} of {totalPages}</span>
        <ShadcnButton type="button" disabled={page >= totalPages} onClick={() => setSearch({ ...search, page: page + 1 })}>Next</ShadcnButton>
      </nav>}
    </div>}
  </FieldSet>;
}

function AdminTermFilter({ collection, field, value }: {
  collection: "categories" | "tags";
  field: string;
  value: string | null;
}) {
  const [selected, setSelected] = useState(value ? [value] : []);
  return <>
    <Input type="hidden" name={field} value={selected[0] ?? ""} />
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
  const { state } = useLocation();
  const page = Number(data.page);
  const totalPages = Number(data.total_pages);
  return <nav className="pagination admin-list-pager" aria-label="List pagination">
    <span>{data.total_items} results</span>
    {totalPages > 1 && <>
      {page > 1 ? <>
        <Link to={createHref(1)} state={state}>First</Link>
        <Link to={createHref(page - 1)} state={state}>Previous</Link>
      </> : <>
        <span aria-disabled="true">First</span>
        <span aria-disabled="true">Previous</span>
      </>}
      <form key={page} onSubmit={(event) => {
        event.preventDefault();
        const target = Number(new FormData(event.currentTarget).get("page"));
        if (Number.isInteger(target) && target >= 1 && target <= totalPages) navigate(createHref(target), { state });
      }}>
        <Label>Page <Input type="number" name="page" min={1} max={totalPages} defaultValue={page} required /></Label>
        <span> of {totalPages}</span>
        <ShadcnButton type="submit">Go</ShadcnButton>
      </form>
      {page < totalPages ? <>
        <Link to={createHref(page + 1)} state={state}>Next</Link>
        <Link to={createHref(totalPages)} state={state}>Last</Link>
      </> : <>
        <span aria-disabled="true">Next</span>
        <span aria-disabled="true">Last</span>
      </>}
    </>}
  </nav>;
}

const contentColumns = ["Status", "Updated"] as const;
const mediaColumns = ["Type", "Size", "Storage", "Uploaded (UTC)", "Content reference"] as const;

function useAdminColumns<T extends string>(screen: "posts" | "pages" | "media", columns: readonly T[]) {
  const { user } = useAuth();
  const key = `${user?.id ?? ""}:${screen}`;
  const preference = useResource(() => adminColumnPreference(screen), key);
  const [selection, setSelection] = useState<{ key: string; hidden: string[] }>();
  const [saving, setSaving] = useState(false);
  const [saveError, setSaveError] = useState("");
  const hidden = selection?.key === key ? selection.hidden : preference.data?.hidden_columns.split(",") ?? [];

  async function toggle(column: T) {
    if (!preference.data || saving) return;
    const next = columns.filter((item) => item === column ? !hidden.includes(item) : hidden.includes(item));
    setSelection({ key, hidden: next });
    setSaving(true);
    setSaveError("");
    try {
      await adminColumnPreference(screen, next.join(","));
    } catch {
      setSelection({ key, hidden });
      setSaveError("Column preferences could not be saved.");
    } finally {
      setSaving(false);
    }
  }

  return {
    visible: (column: T) => !hidden.includes(column),
    controls: <Collapsible className="admin-columns">
      <CollapsibleTrigger>Table columns</CollapsibleTrigger><CollapsibleContent forceMount>
      {(saveError || Boolean(preference.error)) && <StatusPanel label={saveError || "Column preferences could not be loaded."} tone="error" />}
      <div role="group" aria-label="Optional columns">
        {columns.map((column) => <Label key={column}>
          <Checkbox checked={!hidden.includes(column)} disabled={!preference.data || preference.loading || saving} onCheckedChange={() => void toggle(column)} /> {column}
        </Label>)}
      </div>
    </CollapsibleContent></Collapsible>,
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
    <Label>Change status <NativeSelect value={status} disabled={disabled} onChange={(event) => setStatus(event.target.value)}>
      <NativeSelectOption value="">Choose status</NativeSelectOption>
      <NativeSelectOption value="draft">Draft</NativeSelectOption>
      <NativeSelectOption value="published">Published</NativeSelectOption>
      {collection === "posts" && <NativeSelectOption value="archived">Archived</NativeSelectOption>}
    </NativeSelect></Label>
    <ShadcnButton type="button" disabled={disabled || !status} onClick={() => apply(status)}>Apply status</ShadcnButton>
  </>;
}

function BatchTaxonomyAction({ disabled, apply }: {
  disabled: boolean;
  apply: (kind: "category" | "tag", operation: "add" | "remove", termId: string) => void;
}) {
  const [kind, setKind] = useState<"category" | "tag">("category");
  const [operation, setOperation] = useState<"add" | "remove">("add");
  const [selected, setSelected] = useState<string[]>([]);
  return <Collapsible>
    <CollapsibleTrigger>Change categories or tags</CollapsibleTrigger><CollapsibleContent forceMount>
    <FieldSet disabled={disabled}>
      <FieldLegend>Batch taxonomy</FieldLegend>
      <Label>Term type <NativeSelect value={kind} onChange={(event) => {
        setKind(event.target.value === "tag" ? "tag" : "category");
        setSelected([]);
      }}>
        <NativeSelectOption value="category">Category</NativeSelectOption><NativeSelectOption value="tag">Tag</NativeSelectOption>
      </NativeSelect></Label>
      <Label>Operation <NativeSelect value={operation} onChange={(event) => setOperation(event.target.value === "remove" ? "remove" : "add")}>
        <NativeSelectOption value="add">Add</NativeSelectOption><NativeSelectOption value="remove">Remove</NativeSelectOption>
      </NativeSelect></Label>
      <TaxonomyPicker key={kind} collection={kind === "category" ? "categories" : "tags"} selected={selected} onChange={setSelected} single />
      <ShadcnButton type="button" disabled={!selected.length} onClick={() => apply(kind, operation, selected[0])}>Apply taxonomy</ShadcnButton>
    </FieldSet>
  </CollapsibleContent></Collapsible>;
}

function retryableContentRows<T extends { id: string }>(rows: T[], results: { id: string; retryable?: boolean }[]) {
  const ids = new Set(results.filter(({ retryable }) => retryable).map(({ id }) => id));
  return rows.filter(({ id }) => ids.has(id));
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

  return <TableRow><TableCell colSpan={colSpan}>
    <form className="cms-filters" aria-label={`Quick edit ${item.title}`} onSubmit={(event) => {
      event.preventDefault();
      if (!busy && !conflict) void submit(event.currentTarget);
    }}>
      <Label>Title <Input name="title" defaultValue={item.title} required /></Label>
      <Label>Slug <Input name="slug" defaultValue={item.slug} required /></Label>
      <Label>Status <NativeSelect name="status" defaultValue={item.status}>{statuses.map(([state, label]) =>
        <NativeSelectOption value={state} key={state}>{label}</NativeSelectOption>
      )}</NativeSelect></Label>
      <ShadcnButton type="submit" disabled={busy || conflict}>Save changes</ShadcnButton>
      <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={close}>Cancel</ShadcnButton>
      {conflict && <ShadcnButton type="button" className="secondary-button" onClick={saved}>Reload list</ShadcnButton>}
      {error && <StatusPanel label={error} tone="error" />}
    </form>
  </TableCell></TableRow>;
}

function AdminPostsRoute() {
  const { user } = useAuth();
  return user?.role === "author" ? <AuthorDraftsPage /> : <AdminPostsPage />;
}

function AuthorDraftsPage() {
  const { search } = useLocation();
  const editorState = { listSearch: search };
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
    <div className="admin-heading"><h1>My drafts</h1><Link className="button-link" to="/admin/posts/new" state={editorState}>New draft</Link></div>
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
            ? <Link to={`/admin/posts/${post.id}`} state={editorState}>{post.title || post.slug}</Link> : post.title || post.slug}</h2>
          <p>{post.status === "trash" ? "In Trash" : post.review_state ? `Review: ${post.review_state}` : "Draft"}</p>
          {post.status === "draft" && <Link to={`/admin/posts/${post.id}/review-history`} state={editorState}>Review history</Link>}
          {post.status === "draft" && <Link to={`/admin/posts/${post.id}/revisions`} state={editorState}>Revisions</Link>}
          {post.status === "draft" && !post.review_state &&
            <ShadcnButton type="button" disabled={busy} onClick={() => void submit(post)}>Submit for review</ShadcnButton>}
          {(post.status === "trash" || (post.status === "draft" && post.review_state !== "submitted" && post.review_state !== "approved")) &&
            <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={() => void changeTrash(post)}>
              {post.status === "trash" ? "Recover" : "Move to Trash"}
            </ShadcnButton>}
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
      setSelection((current) => current.scope === scope ? { scope, rows: retryableContentRows(current.rows, results) } : current);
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
      const results = await changeContentStatuses("posts", selected, status);
      setBatchResults(results);
      setSelection((current) => current.scope === scope ? { scope, rows: retryableContentRows(current.rows, results) } : current);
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
      setSelection((current) => current.scope === scope ? { scope, rows: retryableContentRows(current.rows, results) } : current);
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
        <ShadcnButton type="button" disabled={deleting !== null} onClick={() => void changeSelectedTrash()}>
          {query.get("status") === "trash" ? "Recover selected" : "Move selected to Trash"}
        </ShadcnButton>
        <ShadcnButton type="button" className="secondary-button" disabled={deleting !== null} onClick={() => setSelection({ scope, rows: [] })}>Clear selection</ShadcnButton>
        {query.get("status") !== "trash" && <BatchStatusAction collection="posts" disabled={deleting !== null} apply={(status) => void changeSelectedStatus(status)} />}
        {query.get("status") !== "trash" && <BatchTaxonomyAction disabled={deleting !== null} apply={(kind, operation, termId) => void changeSelectedTaxonomy(kind, operation, termId)} />}
      </div>}
      {batchResults.length > 0 && <StatusPanel label={`${batchResults.filter(({ outcome }) => !outcome).length} of ${batchResults.length} posts updated.`}>
        <Collapsible><CollapsibleTrigger>Results by post</CollapsibleTrigger><CollapsibleContent forceMount><ul>{batchResults.map(({ id, title, outcome }) =>
          <li key={id}>{title} · {outcome || "Completed"}</li>
        )}</ul></CollapsibleContent></Collapsible>
      </StatusPanel>}
      {error && <StatusPanel label={error} tone="error" />}
      {resource.loading && <StatusPanel label="Loading posts…" busy />}
      {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load posts." retry={resource.retry} />}
      {resource.data?.items.length === 0 && <StatusPanel label="No posts found." />}
      {!!resource.data?.items.length && <>
        <div className="admin-table-wrap">
          <Table className="admin-table">
            <TableCaption className="sr-only">Admin posts</TableCaption>
            <TableHeader><TableRow><TableHead scope="col">Select</TableHead><TableHead scope="col">Title</TableHead>{columns.visible("Status") && <TableHead scope="col">Status</TableHead>}{columns.visible("Updated") && <TableHead scope="col">Updated</TableHead>}<TableHead scope="col">Actions</TableHead></TableRow></TableHeader>
            <TableBody>
              {resource.data.items.map((post) => (
                <Fragment key={post.id}><TableRow>
                  <TableCell><Checkbox aria-label={`Select ${post.title || post.slug}`}
                    checked={selected.some((row) => row.id === post.id)} disabled={deleting !== null}
                    onCheckedChange={(checked) => togglePost(post, (checked === true))} /></TableCell>
                  <TableCell>{post.status === "trash" ? post.title || post.slug : <Link to={`/admin/posts/${post.id}`} state={editorState}>{post.title || post.slug}</Link>}<small>{post.slug}</small><small>{post.author_name || "Unassigned"}</small>{post.is_private === "1" && <small>Private</small>}</TableCell>
                  {columns.visible("Status") && <TableCell><span className={`status-badge status-${post.status}`}>{post.status}</span></TableCell>}
                  {columns.visible("Updated") && <TableCell>{post.updated_at}</TableCell>}
                  <TableCell><div className="cms-row-actions">{post.status !== "trash" && <>
                    <Link to={`/admin/posts/${post.id}/revisions`} state={editorState}>Revisions</Link>
                    <Link to={`/admin/posts/${post.id}/review-history`} state={editorState}>Review history</Link>
                    {post.status === "draft" && (post.review_state
                      ? <Link to={`/admin/reviews?status=${encodeURIComponent(post.review_state)}`}>Review: {post.review_state}</Link>
                      : <ShadcnButton type="button" className="secondary-button" disabled={deleting !== null}
                          onClick={() => void submitReview(post.id, post.updated_at)}>Submit for review</ShadcnButton>)}
                    <ShadcnButton type="button" className="secondary-button" disabled={deleting !== null}
                      onClick={() => void changeDiscussion(post.id, post.accepting_comments !== "1", post.updated_at)}>
                      {post.accepting_comments === "1" ? "Close comments" : "Open comments"}
                    </ShadcnButton>
                    <ShadcnButton type="button" className="secondary-button" disabled={deleting !== null} onClick={() => { setAssigning(null); setEdit(post); }}>Quick Edit</ShadcnButton>
                    <ShadcnButton type="button" className="secondary-button" disabled={deleting !== null}
                      onClick={() => { setEdit(null); setAssigning(post.id); }}>Change author</ShadcnButton>
                  </>}
                    <ShadcnButton type="button" className="secondary-button" disabled={deleting !== null} onClick={() => void changeTrash(post)}>{post.status === "trash" ? "Recover" : "Move to Trash"}</ShadcnButton>
                    {post.status === "trash" && <ShadcnButton type="button" className="danger-button" disabled={deleting !== null}
                      onClick={() => void changeTrash(post, true)}>Delete permanently</ShadcnButton>}
                  </div></TableCell>
                </TableRow>
                {post.status !== "trash" && assigning === post.id && <TableRow><TableCell colSpan={colSpan}>
                  <form aria-label={`Change author for ${post.title || post.slug}`} onSubmit={(event) => {
                    event.preventDefault();
                    if (deleting === null) void assignAuthor(post, event.currentTarget);
                  }}>
                    <FieldSet disabled={deleting !== null}>
                      <AdminAuthorFilter value={post.author_id || "unassigned"} assignable />
                      <ShadcnButton type="submit">Save author</ShadcnButton>
                      <ShadcnButton type="button" className="secondary-button" onClick={() => setAssigning(null)}>Cancel</ShadcnButton>
                    </FieldSet>
                  </form>
                </TableCell></TableRow>}
                {post.status !== "trash" && edit?.id === post.id && <QuickEditRow item={edit} collection="posts" colSpan={colSpan}
                  close={() => setEdit(null)} saved={() => {
                    setEdit(null);
                    setSelection((current) => ({ ...current, rows: current.rows.filter((row) => row.id !== post.id) }));
                    resource.retry();
                  }} />}
                </Fragment>
              ))}
            </TableBody>
          </Table>
        </div>
      </>}
      {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
    </section>
  );
}

function AdminRevisionsPage({ collection }: { collection: "posts" | "pages" }) {
  const { id = "" } = useParams();
  const navigate = useNavigate();
  const { state } = useLocation();
  const [params] = useSearchParams();
  const page = positivePage(params.get("page"));
  const selected = params.get("revision") ?? "";
  const [restoring, setRestoring] = useState(false);
  const [restored, setRestored] = useState(false);
  const [error, setError] = useState("");
  const [restoreConflict, setRestoreConflict] = useState(false);
  const documentUrl = `/admin/${collection}/${id}`;
  const resource = useResource(() => listAdminRevisions(collection, id, page), `revisions:${collection}:${id}:${page}`);
  const current = useResource<AdminPost | AdminPage>(
    () => collection === "posts" ? getAdminPost(id).then(({ post }) => post) : getAdminPage(id).then(({ page }) => page),
    `revision-current:${collection}:${id}`,
  );
  const detail = useResource(() => getAdminRevision(collection, id, selected), `revision-detail:${collection}:${id}:${selected}`, !!selected);
  const revision = detail.data?.item;
  useResolvedAdminPage(resource.data?.page);
  const fields = [
    ["title", "Title"], ["slug", "Slug"], ["excerpt", "Excerpt"], ["status", "Status"],
  ] as const;
  const changedFields = current.data && revision
    ? fields.filter(([key]) => current.data?.[key] !== revision[key])
    : [];
  useDocumentTitle("Revision history");

  async function restore() {
    if (restoreConflict || !revision || !current.data || !window.confirm("Restore this revision as the current content?")) return;
    setRestoring(true);
    setRestored(false);
    setError("");
    try {
      await restoreAdminRevision(collection, id, revision.id, current.data.updated_at);
      const next = new URLSearchParams(params);
      next.delete("revision");
      navigate({ search: next.toString() }, { replace: true, state });
      resource.retry();
      current.retry();
      setRestored(true);
    } catch (reason) {
      setRestoreConflict(reason instanceof ApiError && reason.code === "content_conflict");
      setError(errorMessage(reason, "Unable to restore the revision."));
    } finally {
      setRestoring(false);
    }
  }
  return (
    <section className="content-column admin-page">
      <Link to={documentUrl} state={state}>← Back to editor</Link>
      <MediaReferenceBackLink />
      <h1>Revision history</h1>
      {restored && <p role="status">Revision restored.</p>}
      {resource.loading && <StatusPanel label="Loading revisions…" busy />}
      {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load revisions." retry={resource.retry} />}
      {error && <StatusPanel label={error} tone="error" />}
      {restoreConflict && <ShadcnButton type="button" className="secondary-button" onClick={() => {
        setRestoreConflict(false);
        setError("");
        current.retry();
        resource.retry();
      }}>Load current content</ShadcnButton>}
      {resource.data && (resource.data.items.length === 0 ? <StatusPanel label="No revisions yet." /> : <>
        <div className="cms-revision-select">
          <Label htmlFor="revision-picker">Revision</Label>
          <NativeSelect id="revision-picker" value={selected} onChange={(event) => {
            const next = new URLSearchParams(params);
            if (event.target.value) next.set("revision", event.target.value);
            else next.delete("revision");
            navigate(`?${next}`, { state });
          }}>
            <NativeSelectOption value="">Choose a revision</NativeSelectOption>
            {revision && revision.id === selected && !resource.data.items.some((item) => item.id === selected) &&
              <NativeSelectOption value={selected}>{revision.created_at} · {revision.title} (another page)</NativeSelectOption>}
            {resource.data.items.map((item) => <NativeSelectOption key={item.id} value={item.id}>{item.created_at} · {item.title} · {item.editor_display_name || "Editor"}</NativeSelectOption>)}
          </NativeSelect>
        </div>
        {current.error !== null && <ErrorState error={current.error} fallback="Unable to load current content." retry={current.retry} />}
        {detail.error !== null && <ErrorState error={detail.error} fallback="Unable to load revision details." retry={detail.retry} />}
        {detail.loading && <StatusPanel label="Loading revision…" busy />}
        {revision && current.data && <>
          {changedFields.length > 0 && <div className="admin-table-wrap">
            <Table className="admin-table">
              <TableCaption>Changed metadata</TableCaption>
              <TableHeader><TableRow><TableHead scope="col">Field</TableHead><TableHead scope="col">Current</TableHead><TableHead scope="col">Revision</TableHead></TableRow></TableHeader>
              <TableBody>{changedFields.map(([key, label]) => <TableRow key={key}>
                <TableHead scope="row">{label}</TableHead><TableCell>{current.data?.[key] || "—"}</TableCell><TableCell>{revision[key] || "—"}</TableCell>
              </TableRow>)}</TableBody>
            </Table>
          </div>}
          <div className="cms-revision-compare">
            <article><h2>Current · {current.data.status}</h2><pre>{current.data.body_source}</pre></article>
            <article><h2>Revision · {revision.status}</h2><pre>{revision.body_source}</pre></article>
          </div>
          <ShadcnButton type="button" disabled={restoring || restoreConflict} onClick={() => void restore()}>{restoring ? "Restoring…" : "Restore revision"}</ShadcnButton>
        </>}
      </>)}
      {resource.data && <AdminListPager data={resource.data} createHref={(target) => {
        const next = new URLSearchParams(params);
        next.set("page", String(target));
        return `${documentUrl}/revisions?${next}`;
      }} />}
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
  const overview = useResource(getAdminOverview, "admin-overview");
  const stats = overview.data;
  return (
    <section className="content-column admin-page">
      <h1>Overview</h1>
      {overview.loading && <StatusPanel label="Loading overview…" busy />}
      {overview.error !== null && <ErrorState error={overview.error} fallback="Unable to load overview." retry={overview.retry} />}
      {stats && <div className="cms-shortcuts" aria-label="Publishing and media status">
        <Link to="/admin/posts?status=draft"><strong>{stats.draft_posts}</strong><span>Draft articles</span></Link>
        <Link to="/admin/posts?status=scheduled"><strong>{stats.scheduled_posts}</strong><span>Scheduled articles</span></Link>
        <Link to="/admin/reviews?status=submitted"><strong>{stats.submitted_reviews}</strong><span>Articles awaiting review</span></Link>
        <Link to="/admin/reviews?status=approved"><strong>{stats.approved_reviews}</strong><span>Approved articles awaiting publication</span></Link>
        <Link to="/admin/comments?status=pending"><strong>{stats.pending_comments}</strong><span>Comments pending moderation</span></Link>
        <Link to="/admin/media/upload-history?status=storage_failed"><strong>{stats.failed_uploads}</strong><span>Storage failures in upload history</span></Link>
        <Link to="/admin/media/upload-history?status=needs_review"><strong>{stats.uploads_needing_review}</strong><span>Uploads needing review</span></Link>
        <Link to="/admin/publication-runs?status=error"><strong>{stats.failed_publication_runs}</strong><span>Failures in publication history</span></Link>
        <Link to="/admin/wordpress-imports/attachments?status=failed"><strong>{stats.failed_attachment_transfers}</strong><span>Failed WordPress attachment transfers</span></Link>
      </div>}
      <div className="cms-shortcuts">
        <Link to="/admin/posts/new"><strong>Write a post</strong><span>Create a draft or publish an article</span></Link>
        <Link to="/admin/posts?status=draft"><strong>Continue writing</strong><span>Open the draft list</span></Link>
        <Link to="/admin/media"><strong>Media library</strong><span>Upload and manage files</span></Link>
      </div>
    </section>
  );
}

function NavigationParentPicker({ value, onChange, exclude, name }: {
  value: string;
  onChange: (slug: string) => void;
  exclude?: string;
  name?: string;
}) {
  const [open, setOpen] = useState(false);
  const [input, setInput] = useState("");
  const [search, setSearch] = useState({ q: "", page: 1 });
  const query = new URLSearchParams({ navigation: "top-level", sort: "navigation", q: search.q,
    page: String(search.page), page_size: "20" });
  const resource = useResource(() => listAdminCollection("pages", query), String(query), open);
  const options = resource.data?.items.filter(({ slug }) => slug !== exclude) ?? [];
  const page = Number(resource.data?.page ?? 1);
  const total = Number(resource.data?.total_pages ?? 1);

  function find() { setSearch({ q: input.trim(), page: 1 }); }

  return <Collapsible open={open} onOpenChange={setOpen}>
    <CollapsibleTrigger>Parent menu · {value || "Top level"}</CollapsibleTrigger><CollapsibleContent forceMount>
    <div className="editor-fields">
      <Label>Search parent menus <Input type="search" value={input} onChange={(event) => setInput(event.target.value)}
        onKeyDown={(event) => { if (event.key === "Enter") { event.preventDefault(); find(); } }} /></Label>
      <ShadcnButton type="button" className="secondary-button" onClick={find}>Find parent menus</ShadcnButton>
      <Label>Parent menu <NativeSelect name={name} value={value} onChange={(event) => onChange(event.target.value)}>
        <NativeSelectOption value="">Top level</NativeSelectOption>
        {value && !options.some(({ slug }) => slug === value) && <NativeSelectOption value={value}>{value} (current selection)</NativeSelectOption>}
        {options.map(({ slug, nav_label, title }) => <NativeSelectOption key={slug} value={slug}>{nav_label.trim() || title}</NativeSelectOption>)}
      </NativeSelect></Label>
      {resource.loading && <StatusPanel label="Loading parent menus…" busy />}
      {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load parent menus." retry={resource.retry} />}
      {resource.data && options.length === 0 && <p>No matching parent menus.</p>}
      {resource.data && total > 1 && <nav className="pagination" aria-label="Parent menu results">
        <ShadcnButton type="button" disabled={page <= 1} onClick={() => setSearch({ ...search, page: page - 1 })}>Previous parent menus</ShadcnButton>
        <span>Page {page} of {total}</span>
        <ShadcnButton type="button" disabled={page >= total} onClick={() => setSearch({ ...search, page: page + 1 })}>Next parent menus</ShadcnButton>
      </nav>}
    </div>
  </CollapsibleContent></Collapsible>;
}

function PageNavigationRow({ item, colSpan, close, saved }: {
  item: QuickEditItem & { show_in_nav: string; nav_order: string; nav_label: string; nav_parent_slug: string };
  colSpan: number;
  close: () => void;
  saved: () => void;
}) {
  const [parent, setParent] = useState(item.nav_parent_slug);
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
  return <TableRow><TableCell colSpan={colSpan}>
    <form className="cms-filters" aria-label={`Navigation for ${item.title}`} onSubmit={(event) => {
      event.preventDefault();
      if (!busy && !conflict) void submit(event.currentTarget);
    }}>
      <Label><Checkbox name="show_in_nav" defaultChecked={item.show_in_nav === "1"} /> Show in navigation</Label>
      <Label>Navigation label <Input name="nav_label" defaultValue={item.nav_label} placeholder={item.title} /></Label>
      <Label>Position <Input name="nav_order" type="number" min="0" step="1" required defaultValue={item.nav_order} /></Label>
      <NavigationParentPicker name="nav_parent_slug" value={parent} onChange={setParent} exclude={item.slug} />
      <ShadcnButton type="submit" disabled={busy || conflict}>Save navigation</ShadcnButton>
      <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={close}>Cancel</ShadcnButton>
      {conflict && <ShadcnButton type="button" className="secondary-button" onClick={saved}>Reload pages</ShadcnButton>}
      {error && <StatusPanel label={error} tone="error" />}
    </form>
  </TableCell></TableRow>;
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
      setSelection((current) => current.scope === scope ? { scope, rows: retryableContentRows(current.rows, outcomes) } : current);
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
      setSelection((current) => current.scope === scope ? { scope, rows: retryableContentRows(current.rows, results) } : current);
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
      <ShadcnButton type="button" disabled={busy} onClick={() => void changeSelectedTrash()}>
        {query.get("status") === "trash" ? "Recover selected" : "Move selected to Trash"}
      </ShadcnButton>
      {query.get("status") !== "trash" && <BatchStatusAction collection="pages" disabled={busy} apply={(status) => void changeSelectedStatus(status)} />}
      <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={() => setSelection({ scope, rows: [] })}>Clear selection</ShadcnButton>
    </div>}
    {scope === feedbackScope && batchError && <StatusPanel label={batchError} tone="error" />}
    {scope === feedbackScope && results.length > 0 && <StatusPanel label={`${results.filter(({ outcome }) => !outcome).length} of ${results.length} pages updated.`}>
      <Collapsible><CollapsibleTrigger>Results by page</CollapsibleTrigger><CollapsibleContent forceMount><ul>{results.map(({ id, title, outcome }) =>
        <li key={id}>{title} · {outcome || "Completed"}</li>
      )}</ul></CollapsibleContent></Collapsible>
    </StatusPanel>}
    {resource.loading && <StatusPanel label="Loading pages…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load pages." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No pages found." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap">
      <Table className="admin-table">
        <TableCaption className="sr-only">Admin pages</TableCaption>
        <TableHeader><TableRow><TableHead scope="col">Select</TableHead><TableHead scope="col">Title</TableHead>{columns.visible("Status") && <TableHead scope="col">Status</TableHead>}{columns.visible("Updated") && <TableHead scope="col">Updated</TableHead>}<TableHead>Actions</TableHead></TableRow></TableHeader>
        <TableBody>{resource.data.items.map((page) => <Fragment key={page.id}><TableRow>
          <TableCell><Checkbox aria-label={`Select ${page.title || page.slug}`}
            checked={selected.some((row) => row.id === page.id)} disabled={busy} onCheckedChange={(checked) => {
              if ((checked === true) && selected.length >= 100) {
                setFeedbackScope(scope);
                setBatchError("You can select up to 100 pages at a time.");
                return;
              }
              setBatchError("");
              setSelection({ scope, rows: (checked === true) ? [...selected, page] : selected.filter((row) => row.id !== page.id) });
            }} /></TableCell>
          <TableCell>{page.status === "trash" ? page.title || page.slug : <Link to={`/admin/pages/${page.id}`} state={editorState}>{page.title || page.slug}</Link>}<small>{page.slug}</small>{page.is_private === "1" && <small>Private</small>}</TableCell>
          {columns.visible("Status") && <TableCell><span className={`status-badge status-${page.status}`}>{page.status}</span></TableCell>}
          {columns.visible("Updated") && <TableCell>{page.updated_at}</TableCell>}<TableCell><div className="cms-row-actions">
          {page.status !== "trash" && <><Link to={`/admin/pages/${page.id}/revisions`} state={editorState}>Revisions</Link>
          <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={() => { setNavigationEdit(null); setEdit(page); }}>Quick Edit</ShadcnButton></>}
          {page.status === "published" && <ShadcnButton type="button" className="secondary-button" disabled={busy}
            onClick={() => { setEdit(null); setNavigationEdit(page); }}>Edit navigation</ShadcnButton>}
          <ShadcnButton type="button" className="secondary-button" disabled={busy}
            onClick={() => void changeTrash(page)}>{page.status === "trash" ? "Recover" : "Move to Trash"}</ShadcnButton>
          {page.status === "trash" && <ShadcnButton type="button" className="danger-button" disabled={busy}
            onClick={() => void changeTrash(page, true)}>Delete permanently</ShadcnButton>}
          </div></TableCell>
        </TableRow>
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
        </Fragment>)}</TableBody>
      </Table>
    </div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminTaxonomyPage({ kind }: { kind: "categories" | "tags" }) {
  const { resource, query, pageHref, applyFilters } = useAdminList(kind);
  const title = kind === "categories" ? "Categories" : "Tags";
  const term = kind === "categories" ? "category" : "tag";
  const nameInput = useRef<HTMLInputElement>(null);
  const [form, setForm] = useState({ name: "", slug: "", description: "" });
  const [editing, setEditing] = useState<AdminTaxonomy | null>(null);
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);
  useDocumentTitle(title);
  const update = (key: keyof typeof form, value: string) => setForm((current) => ({ ...current, [key]: value }));
  const submit = async () => { setBusy(true); setError(""); try { if (editing) await updateAdminTaxonomy(kind, editing.id, form); else await createAdminTaxonomy(kind, form); setForm({ name: "", slug: "", description: "" }); setEditing(null); resource.retry(); } catch (reason) { setError(errorMessage(reason, `Unable to save the ${term}.`)); } finally { setBusy(false); } };
  const remove = async (id: string) => { setBusy(true); setError(""); try { await deleteAdminTaxonomy(kind, id); if (editing?.id === id) { setEditing(null); setForm({ name: "", slug: "", description: "" }); } resource.retry(); } catch (reason) { setError(errorMessage(reason, `Unable to delete the ${term}.`)); } finally { setBusy(false); } };
  return <section className="content-column admin-page"><h1>{title}</h1><form className="admin-form" onSubmit={(event) => { event.preventDefault(); void submit(); }}><Label htmlFor="taxonomy-name">Name</Label><Input id="taxonomy-name" ref={nameInput} value={form.name} onChange={(event) => update("name", event.target.value)} required /><Label htmlFor="taxonomy-slug">Slug</Label><Input id="taxonomy-slug" value={form.slug} onChange={(event) => update("slug", event.target.value)} placeholder="Generated from name when empty" /><Label htmlFor="taxonomy-description">Description</Label><Textarea id="taxonomy-description" value={form.description} onChange={(event) => update("description", event.target.value)} rows={3} />{error && <StatusPanel label={error} tone="error" />}<ShadcnButton type="submit" disabled={busy}>{busy ? "Saving…" : editing ? `Update ${term}` : `Create ${term}`}</ShadcnButton>{editing && <ShadcnButton type="button" className="secondary-button" onClick={() => { setEditing(null); setForm({ name: "", slug: "", description: "" }); }}>Cancel edit</ShadcnButton>}</form><AdminListFilters query={query} apply={applyFilters} filters={[
    { name: "sort", label: "Sort", options: [["", "Name A–Z"], ["name_desc", "Name Z–A"]] },
  ]} />
  {resource.loading && <StatusPanel label={`Loading ${title.toLowerCase()}…`} busy />}
  {resource.error !== null && <ErrorState error={resource.error} fallback={`Unable to load ${title.toLowerCase()}.`} retry={resource.retry} />}
  {resource.data?.items.length === 0 && <StatusPanel label={`No ${title.toLowerCase()} found.`} />}
  {!!resource.data?.items.length && <div className="taxonomy-list">{resource.data.items.map((item) => <article className="taxonomy-card" key={item.id}><h2>{item.name}</h2><p>{item.slug}</p><span>{item.description}</span><div className="admin-actions"><ShadcnButton type="button" className="secondary-button" disabled={busy} aria-label={`Edit ${item.name}`} onClick={() => { setEditing(item); setForm({ name: item.name, slug: item.slug, description: item.description }); nameInput.current?.focus(); }}>Edit</ShadcnButton><ShadcnButton type="button" className="danger-button" disabled={busy} aria-label={`Delete ${item.name}`} onClick={() => void remove(item.id)}>Delete</ShadcnButton></div></article>)}</div>}{resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}</section>;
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
        <ShadcnButton type="button" onClick={reload} disabled={resource.loading}>Refresh status</ShadcnButton>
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
  const [passwordTarget, setPasswordTarget] = useState<{ id: string; username: string } | null>(null);
  useDocumentTitle("Users");

  function validPassword(password: string) {
    if (isValidAccountPassword(password)) return true;
    setError("Use at least 12 characters and at most 72 UTF-8 bytes for the password.");
    return false;
  }

  async function createAccount(form: HTMLFormElement) {
    const fields = new FormData(form);
    const password = String(fields.get("password"));
    if (!validPassword(password)) return;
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

  async function resetPassword(form: HTMLFormElement) {
    if (!passwordTarget || busy) return;
    const password = String(new FormData(form).get("password") ?? "");
    if (!validPassword(password)) return;
    setBusy(true);
    setError("");
    setNotice("");
    try {
      const { hash } = await import("bcryptjs");
      await resetAdminUserPassword(passwordTarget.id, await hash(password, 12));
      form.reset();
      setPasswordTarget(null);
      if (passwordTarget.id === user?.id) window.location.assign("/admin/login");
      else setNotice("Password reset. Existing sessions were revoked.");
    } catch (reason) {
      setError(errorMessage(reason, "Unable to reset the password."));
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
    <Collapsible>
      <CollapsibleTrigger>Create account</CollapsibleTrigger><CollapsibleContent forceMount>
      <form className="admin-form" aria-label="Create account" onSubmit={(event) => {
        event.preventDefault();
        if (!busy) void createAccount(event.currentTarget);
      }}>
        <FieldSet className="editor-fields" disabled={busy}>
          <Label>Username <Input name="username" autoComplete="off" maxLength={40} required /></Label>
          <Label>Display name <Input name="display_name" maxLength={80} /></Label>
          <Label>Role <NativeSelect name="role"><NativeSelectOption value="editor">Editor</NativeSelectOption><NativeSelectOption value="author">Author</NativeSelectOption><NativeSelectOption value="admin">Administrator</NativeSelectOption></NativeSelect></Label>
          <Label>Initial password <Input name="password" type="password" autoComplete="new-password" minLength={12} required /></Label>
          <ShadcnButton type="submit">Create account</ShadcnButton>
        </FieldSet>
      </form>
    </CollapsibleContent></Collapsible>
    {passwordTarget && <form key={passwordTarget.id} className="admin-form" aria-label="Reset account password" onSubmit={(event) => {
      event.preventDefault();
      void resetPassword(event.currentTarget);
    }}>
      <FieldSet className="editor-fields" disabled={busy}>
        <FieldLegend>Reset password for {passwordTarget.username}</FieldLegend>
        <p>Resetting the password signs this account out on all devices.</p>
        <Label>New password <Input name="password" type="password" autoComplete="new-password" minLength={12} required /></Label>
        <ShadcnButton type="submit">Reset password</ShadcnButton>
        <ShadcnButton type="button" className="secondary-button" onClick={() => setPasswordTarget(null)}>Cancel</ShadcnButton>
      </FieldSet>
    </form>}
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
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table">
      <TableCaption className="sr-only">User accounts</TableCaption>
      <TableHeader><TableRow><TableHead scope="col">Account</TableHead><TableHead scope="col">Role</TableHead><TableHead scope="col">Status</TableHead><TableHead scope="col">Created (UTC)</TableHead><TableHead scope="col">Actions</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={item.id}>
        <TableCell><strong>{item.username}</strong><small>{item.display_name}</small></TableCell>
        <TableCell>{item.id === user?.id ? item.role : <form key={item.role} onSubmit={(event) => {
          event.preventDefault();
          const role = String(new FormData(event.currentTarget).get("role") ?? "");
          void changeRole(item.id, item.username, item.role, role);
        }}>
          <NativeSelect name="role" aria-label={`Role for ${item.username}`} defaultValue={item.role} disabled={busy}>
            <NativeSelectOption value="admin">Administrator</NativeSelectOption><NativeSelectOption value="editor">Editor</NativeSelectOption><NativeSelectOption value="author">Author</NativeSelectOption>
          </NativeSelect>
          <ShadcnButton type="submit" disabled={busy}>Save role</ShadcnButton>
        </form>}</TableCell><TableCell>{item.is_active === "1" ? "Active" : "Inactive"}</TableCell>
        <TableCell>{item.created_at}</TableCell>
        <TableCell>{item.id !== user?.id && <ShadcnButton type="button" className="secondary-button" disabled={busy}
          onClick={() => void changeActive(item.id, item.username, item.is_active !== "1")}>
          {item.is_active === "1" ? "Deactivate" : "Reactivate"}
        </ShadcnButton>}
          <ShadcnButton type="button" className="secondary-button" disabled={busy}
            onClick={() => setPasswordTarget({ id: item.id, username: item.username })}>Reset password</ShadcnButton>
        </TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminReviewsPage() {
  useDocumentTitle("Post reviews");
  const { search } = useLocation();
  const reviewState = { reviewQueueSearch: search };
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
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table">
      <TableCaption className="sr-only">Post review queue</TableCaption>
      <TableHeader><TableRow><TableHead scope="col">Post</TableHead><TableHead scope="col">Review status</TableHead><TableHead scope="col">Last action (UTC)</TableHead><TableHead scope="col">Actions</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={item.id}>
        <TableCell><Link to={`/admin/posts/${item.id}`} state={reviewState}>{item.title}</Link>
          <small><Link to={`/admin/posts/${item.id}/review-history`} state={reviewState}>Review history</Link></small>
        </TableCell>
        <TableCell>{item.state === "changed" ? "Draft changed" : item.state}
          {item.return_note && <p>{item.return_note}</p>}
        </TableCell>
        <TableCell>{item.actor}<small>{item.changed_at}</small></TableCell>
        <TableCell><div className="cms-row-actions">
          {item.state === "submitted" && <>
            <ShadcnButton type="button" disabled={busy} onClick={() => void transition(item.id, item.updated_at, "approve")}>Approve</ShadcnButton>
            <ShadcnButton type="button" className="secondary-button" disabled={busy}
              onClick={() => { setReturnTarget({ id: item.id, version: item.updated_at }); setReturnNote(""); }}>Return for changes</ShadcnButton>
          </>}
          {item.state === "changed" && <ShadcnButton type="button" disabled={busy}
            onClick={() => void transition(item.id, item.updated_at, "submit")}>Submit new version</ShadcnButton>}
          {item.state === "approved" && <ShadcnButton type="button" disabled={busy}
            onClick={() => void transition(item.id, item.updated_at, "publish")}>Publish approved draft</ShadcnButton>}
        </div>
        {item.state === "submitted" && returnTarget?.id === item.id && returnTarget.version === item.updated_at && <form className="admin-form" onSubmit={(event) => {
          event.preventDefault();
          if (!busy) void transition(item.id, item.updated_at, "return", returnNote.trim());
        }}>
          <Label>Review notes <Textarea rows={3} maxLength={1000} value={returnNote} disabled={busy}
            onChange={(event) => setReturnNote(event.target.value)} /></Label>
          <div className="admin-actions">
            <ShadcnButton type="submit" disabled={busy}>Confirm return</ShadcnButton>
            <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={() => setReturnTarget(null)}>Cancel</ShadcnButton>
          </div>
        </form>}
        </TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminReviewHistoryPage() {
  const { user } = useAuth();
  const { state } = useLocation();
  const { id = "" } = useParams();
  const [params] = useSearchParams();
  const page = positivePage(params.get("page"));
  const resource = useResource(() => getPostReviewHistory(id, page), `${id}:${page}`);
  useResolvedAdminPage(resource.data?.page);
  useDocumentTitle("Review history");
  return <section className="content-column admin-page">
    {typeof state?.reviewQueueSearch === "string" && user?.role !== "author" &&
      <Link to={{ pathname: "/admin/reviews", search: state.reviewQueueSearch }}>Back to review queue</Link>}
    <Link to={user?.role === "author" ? { pathname: "/admin/posts", search: state?.listSearch ?? "" } : `/admin/posts/${id}`}
      state={state}>{user?.role === "author" ? "Back to my drafts" : "Back to post"}</Link>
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

function WordPressImporterDisabledNotice() {
  const { user } = useAuth();
  return <StatusPanel label="WordPress importer is disabled.">
    {user?.role === "admin"
      ? <Link to="/admin/plugins">Manage WordPress importer in Plugins</Link>
      : <p>Ask an administrator to enable the importer.</p>}
  </StatusPanel>;
}

function AdminWordPressImportsPage() {
  const { resource, query, pageHref, applyFilters } = useAdminList("wordpress-imports");
  const importer = useResource(getWordPressImporter, "wordpress-importer");
  useDocumentTitle("WordPress imports");
  return <section className="content-column admin-page">
    <h1>WordPress imports</h1>
    {importer.data?.enabled === false && <WordPressImporterDisabledNotice />}
    <Link to="/admin/wordpress-imports/attachments">Attachment transfers</Link>
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "kind", label: "Content type", options: [["", "All types"], ["post", "Posts"], ["page", "Pages"]] },
      { name: "status", label: "Source status", options: [["", "All statuses"], ["publish", "Published"], ["draft", "Draft"], ["pending", "Pending"], ["private", "Private"], ["future", "Scheduled"]] },
    ]} />
    {resource.loading && <StatusPanel label="Loading WordPress imports…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load WordPress imports." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No WordPress imports found." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table">
      <TableHeader><TableRow><TableHead scope="col">Source</TableHead><TableHead scope="col">Content</TableHead><TableHead scope="col">Source status</TableHead><TableHead scope="col">Current status</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={JSON.stringify([item.source, item.source_id])}>
        <TableCell>{item.source}<small>#{item.source_id} · {item.kind}</small></TableCell>
        <TableCell>{item.current_status === "trash" || item.current_status === "removed"
          ? item.title || "Removed content"
          : <Link to={`/admin/${item.kind === "post" ? "posts" : "pages"}/${item.content_id}`}>{item.title}</Link>}</TableCell>
        <TableCell>{item.source_status}<small>{item.source_published_at}</small></TableCell>
        <TableCell>{item.current_status}</TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminWordPressAttachmentsPage() {
  const { resource, query, pageHref, applyFilters } = useAdminList("wordpress-attachment-transfers");
  const importer = useResource(getWordPressImporter, "wordpress-importer");
  const importerEnabled = importer.data?.enabled === true;
  const uploadLimit = importer.data?.max_upload_bytes ?? 10 * 1024 * 1024;
  const uploadLimitMiB = uploadLimit / (1024 * 1024);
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
    const extension = wordpressAttachmentExtension(file.name);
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
        stage = "local_file";
        if (file.size > uploadLimit) {
          throw new Error(`This file is ${file.size.toLocaleString()} bytes. Choose a file of ${uploadLimitMiB} MiB or less.`);
        }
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
    {importer.data?.enabled === false && <WordPressImporterDisabledNotice />}
    {importer.error !== null && <ErrorState error={importer.error} fallback="Unable to check the WordPress importer." retry={importer.retry} />}
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "status", label: "Result", options: [["", "All results"], ["failed", "Failed"], ["uploaded", "Uploaded"], ["already_imported", "Already imported"]] },
      { name: "failure_stage", label: "Failure stage", options: [["", "All stages"], ...Object.entries(stages)] },
    ]} />
    {notice && <StatusPanel label={notice} />}
    {error && <StatusPanel label={error} tone="error" />}
    {resource.loading && <StatusPanel label="Loading attachment transfers…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load attachment transfers." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No matching attachment transfers." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table">
      <TableHeader><TableRow><TableHead scope="col">Source</TableHead><TableHead scope="col">Attachment ID</TableHead><TableHead scope="col">Latest result</TableHead><TableHead scope="col">Failure stage</TableHead><TableHead scope="col">Updated (UTC)</TableHead><TableHead scope="col">Actions</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={JSON.stringify([item.source, item.source_id])}>
        <TableCell>{item.source}</TableCell><TableCell>{item.source_id}</TableCell><TableCell>{statuses[item.status]}</TableCell>
        <TableCell>{stages[item.failure_stage] ?? "—"}</TableCell><TableCell>{item.updated_at}</TableCell>
        <TableCell>{canRetryWordPressAttachment(importerEnabled, item.status, item.failure_stage) &&
          <Collapsible><CollapsibleTrigger>Retry with file</CollapsibleTrigger><CollapsibleContent forceMount>
            <form aria-label={`Retry attachment ${item.source_id}`} onSubmit={(event) => {
              event.preventDefault();
              if (!busy) void retry(item.source, item.source_id, event.currentTarget);
            }}>
              <FieldSet className="editor-fields" disabled={busy}>
                <Label>Reviewed file (up to {uploadLimitMiB} MiB) <Input type="file" name="file" required /></Label>
                <Label>Alt text <Input name="alt_text" /></Label>
                <Label>Caption <Textarea name="caption" maxLength={500} rows={2} /></Label>
                <ShadcnButton type="submit">Retry attachment</ShadcnButton>
              </FieldSet>
            </form>
          </CollapsibleContent></Collapsible>}
        </TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminOssCleanupRoute() {
  const { user } = useAuth();
  return user?.role === "admin" ? <AdminOssCleanupPage /> :
    <StatusPanel tone="error" label="Only administrators can view the OSS cleanup queue." />;
}

function AdminOssCleanupPage() {
  const { resource, query, pageHref, applyFilters } = useAdminList("oss-cleanup");
  useDocumentTitle("OSS cleanup");
  const [running, setRunning] = useState(false);
  const [notice, setNotice] = useState("");
  const [failure, setFailure] = useState("");
  async function runCleanup(objectKey?: string) {
    setRunning(true);
    setFailure("");
    setNotice("");
    try {
      if (objectKey) {
        await retryAdminOssCleanup(objectKey);
        setNotice(`Cleanup finished for ${objectKey}.`);
      } else {
        const result = await runAdminOssCleanup();
        setNotice(`Cleanup pass finished. Remaining in the full queue: ${result.queue_remaining}. With a recorded failure: ${result.queue_failed}.`);
      }
    } catch (reason) {
      if (objectKey && reason instanceof ApiError && reason.code === "not_found") {
        setNotice("This object is no longer awaiting cleanup.");
      } else {
        setFailure(errorMessage(reason, "Unable to run OSS cleanup."));
      }
    } finally {
      setRunning(false);
      resource.retry();
    }
  }
  return <section className="content-column admin-page">
    <Link to="/admin/plugins">← Plugins</Link>
    <h1>OSS cleanup</h1>
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "status", label: "Status", options: [["", "All objects"], ["queued", "Queued for deletion"], ["expired", "Expired upload reservation"], ["failed", "Has recorded failure"]] },
      { name: "sort", label: "Sort", options: [["", "Object key"], ["recent_failure", "Most recent failure"]] },
    ]} />
    <p>Run cleanup now processes one batch from the full queue.</p>
    <div className="admin-actions">
      <ShadcnButton type="button" onClick={resource.retry} disabled={resource.loading || running}>Refresh queue</ShadcnButton>
      <ShadcnButton type="button" onClick={() => void runCleanup()} disabled={resource.loading || running || !resource.data}>
        {running ? "Running cleanup…" : "Run cleanup now"}
      </ShadcnButton>
    </div>
    {notice && <StatusPanel label={notice} />}
    {failure && <StatusPanel label={failure} tone="error" />}
    {resource.loading && <StatusPanel label="Loading cleanup queue…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load the cleanup queue." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No objects awaiting cleanup." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table">
      <TableHeader><TableRow><TableHead scope="col">Object key</TableHead><TableHead scope="col">Status</TableHead><TableHead scope="col">Reservation expired (UTC)</TableHead><TableHead scope="col">Last failure (UTC)</TableHead><TableHead scope="col">Actions</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={item.object_key}>
        <TableCell>{item.object_key}</TableCell><TableCell>{item.state === "queued" ? "Queued for deletion" : "Expired upload reservation"}</TableCell>
        <TableCell>{item.expired_at || "—"}</TableCell><TableCell>{item.failed_at || "—"}</TableCell>
        <TableCell><ShadcnButton type="button" disabled={running} aria-label={`${item.failed_at ? "Retry cleanup for" : "Clean up"} ${item.object_key}`}
          onClick={() => void runCleanup(item.object_key)}>{item.failed_at ? "Retry" : "Clean up"}</ShadcnButton></TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminMediaUploadHistoryPage() {
  const { user } = useAuth();
  const { state, search } = useLocation();
  const mediaListSearch = typeof state?.mediaListSearch === "string" ? state.mediaListSearch : "";
  const { resource, query, pageHref, applyFilters } = useAdminList("media-upload-history");
  useDocumentTitle("Media upload history");
  const outcomes = [["uploaded", "Uploaded"], ["storage_failed", "Storage write failed"],
    ["metadata_failed", "Metadata write failed"], ["confirmation_failed", "Upload could not be confirmed"]] as const;
  const labels = new Map<string, string>(outcomes);
  return <section className="content-column admin-page">
    <Link to={{ pathname: "/admin/media", search: mediaListSearch }}>← Media library</Link>
    <h1>Media upload history</h1>
    <AdminListFilters query={query} apply={applyFilters} dateField="recorded" filters={[
      { name: "status", label: "Outcome", options: [["", "All outcomes"], ["needs_review", "Needs review"], ...outcomes] },
      { name: "provider", label: "Storage", options: [["", "All storage"], ["oss", "Alibaba Cloud OSS"], ["local", "Local filesystem"]] },
    ]} />
    {query.get("status") === "needs_review" &&
      <p>Check whether each file already exists in the media library before uploading it again.</p>}
    {resource.loading && <StatusPanel label="Loading upload history…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load upload history." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No matching upload attempts." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table">
      <TableHeader><TableRow><TableHead scope="col">File</TableHead><TableHead scope="col">Provider</TableHead><TableHead scope="col">Outcome</TableHead><TableHead scope="col">Media ID</TableHead><TableHead scope="col">Time (UTC)</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={item.id}>
        <TableCell>{item.original_name}</TableCell><TableCell>{item.provider === "oss" ? "Alibaba Cloud OSS" : "Local filesystem"}</TableCell>
        <TableCell>{labels.get(item.outcome)}
          {user?.role === "admin" && item.outcome === "storage_failed" && <small><Link to="/admin/plugins">Storage settings</Link></small>}
          {item.media_id === "0" && (item.outcome === "metadata_failed" || item.outcome === "confirmation_failed") &&
            <small><Link to={{ pathname: "/admin/media", search: new URLSearchParams({ q: item.original_name }).toString() }}
              state={{ uploadHistorySearch: search, mediaListSearch }}>Find file in media library</Link></small>}
        </TableCell><TableCell>{item.media_id === "0" ? "—" : <Link to={{ pathname: "/admin/media", search: mediaListSearch, hash: `#media-${item.media_id}` }}>{item.media_id}</Link>}</TableCell><TableCell>{item.created_at}</TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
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
      <ShadcnButton type="button" disabled={busy} onClick={() => void retryPublication()}>{busy ? "Checking…" : "Run due publication"}</ShadcnButton>
    </div>
    <AdminListFilters query={query} apply={applyFilters} dateField="recorded" filters={[
      { name: "status", label: "Result", options: [["", "All results"], ["ok", "Succeeded"], ["error", "Failed"]] },
      { name: "sort", label: "Sort", options: [["", "Newest first"], ["oldest", "Oldest first"]] },
    ]} />
    {notice && <StatusPanel label={notice} />}
    {error && <StatusPanel label={error} tone="error" />}
    {resource.loading && <StatusPanel label="Loading publication runs…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load publication runs." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No publication runs found." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table">
      <TableHeader><TableRow><TableHead scope="col">Time (UTC)</TableHead><TableHead scope="col">Result</TableHead><TableHead scope="col">Published</TableHead><TableHead scope="col">Details</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((run) => <TableRow key={run.id}>
        <TableCell>{run.created_at}</TableCell><TableCell>{run.status === "ok" ? "Succeeded" : "Failed"}</TableCell><TableCell>{run.published_count}</TableCell><TableCell>{run.message}</TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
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
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table">
      <TableCaption className="sr-only">Recorded publication status changes</TableCaption>
      <TableHeader><TableRow><TableHead scope="col">Content</TableHead><TableHead scope="col">Previous status</TableHead><TableHead scope="col">Status</TableHead><TableHead scope="col">Account</TableHead><TableHead scope="col">Time (UTC)</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={`${item.kind}:${item.revision_id}`}>
        <TableCell><strong>{item.title}</strong><small>{item.kind} #{item.content_id}</small></TableCell>
        <TableCell>{item.previous_status || "—"}</TableCell><TableCell>{item.status}</TableCell>
        <TableCell>{item.actor}</TableCell><TableCell>{item.created_at}</TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminSettingsRoute() {
  const auth = useAuth();
  return auth.user?.role === "admin"
    ? <AdminSettingsPage key={auth.user.id} />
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
  return <FieldSet>
    <FieldLegend>Homepage</FieldLegend>
    <p>{value === "0" ? "Latest articles" : selected?.title ?? (current.loading ? "Loading selected page…" : "Selected page unavailable")}</p>
    {selected?.status === "published" && selected.is_private !== "1" && <Link to={`/pages/${encodeURIComponent(selected.slug)}`} target="_blank" rel="noreferrer">Preview selected page</Link>}
    <div className="admin-actions">
      <ShadcnButton type="button" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>Choose published page</ShadcnButton>
      {value !== "0" && <ShadcnButton type="button" className="secondary-button" onClick={() => { onChange("0"); setOpen(false); }}>Use latest articles</ShadcnButton>}
    </div>
    {open && <section aria-label="Published pages">
      <div className="cms-filters">
        <Label>Find page <Input type="search" value={input} onChange={(event) => setInput(event.target.value)} onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            setSearch({ q: input.trim(), page: 1 });
          }
        }} /></Label>
        <ShadcnButton type="button" onClick={() => setSearch({ q: input.trim(), page: 1 })}>Search pages</ShadcnButton>
      </div>
      {list.loading && <StatusPanel label="Loading published pages…" busy />}
      {list.error !== null && <ErrorState error={list.error} fallback="Unable to load published pages." retry={list.retry} />}
      {list.data?.items.length === 0 && <p>No matching published pages.</p>}
      {list.data && <>
        <ul>{list.data.items.map((page) => <li key={page.id}>
          <ShadcnButton type="button" className="secondary-button" onClick={() => { onChange(page.id); setOpen(false); }}>{page.title}</ShadcnButton>
        </li>)}</ul>
        {Number(list.data.total_pages) > 1 && <div className="admin-actions">
          <ShadcnButton type="button" disabled={Number(list.data.page) <= 1} onClick={() => setSearch({ ...search, page: Number(list.data?.page) - 1 })}>Previous pages</ShadcnButton>
          <ShadcnButton type="button" disabled={Number(list.data.page) >= Number(list.data.total_pages)} onClick={() => setSearch({ ...search, page: Number(list.data?.page) + 1 })}>Next pages</ShadcnButton>
        </div>}
      </>}
    </section>}
  </FieldSet>;
}

function SettingsArticlePreview({ limit, tagline }: { limit: number; tagline: string }) {
  const [requestedPage, setRequestedPage] = useState(1);
  const posts = useResource(() => listPosts(requestedPage, limit), String(requestedPage));
  const currentPage = Number(posts.data?.page ?? requestedPage);
  const [lastTotalPages, setLastTotalPages] = useState(1);
  const totalPages = Number(posts.data?.total_pages ?? lastTotalPages);
  useEffect(() => {
    if (posts.data) setLastTotalPages(Number(posts.data.total_pages));
  }, [posts.data]);
  return <div className="blog-index">
    <h2>Latest articles</h2>
    {tagline && <p className="lede">{tagline}</p>}
    {posts.loading && <StatusPanel label="Loading posts…" busy />}
    {posts.error !== null && <ErrorState error={posts.error} retry={posts.retry} fallback="Unable to load preview posts." />}
    {posts.data?.items.length === 0 && <p>No posts yet.</p>}
    <div className="post-list">{posts.data?.items.map((post) => <PostCard key={post.id} post={post} preview />)}</div>
    {totalPages > 1 && <nav className="pagination" aria-label="Homepage preview pagination">
      <ShadcnButton type="button" disabled={posts.loading || currentPage <= 1} onClick={() => setRequestedPage(currentPage - 1)}>Previous preview page</ShadcnButton>
      <span>Page {currentPage} of {totalPages}</span>
      <ShadcnButton type="button" disabled={posts.loading || currentPage >= totalPages} onClick={() => setRequestedPage(currentPage + 1)}>Next preview page</ShadcnButton>
    </nav>}
  </div>;
}

function SettingsPreview({ settings }: { settings: Record<string, string> }) {
  const homeId = settings.home_page_id || "0";
  const logoId = settings.site_logo_media_id || "0";
  const iconId = settings.site_favicon_media_id || "0";
  const requestedLimit = Number(settings.public_article_page_size);
  const limit = Number.isInteger(requestedLimit) && requestedLimit >= 1 && requestedLimit <= 50 ? requestedLimit : 10;
  const page = useResource(() => getAdminPage(homeId), homeId, homeId !== "0");
  const logo = useResource(() => getAdminMedia(logoId), logoId, logoId !== "0");
  const icon = useResource(() => getAdminMedia(iconId), iconId, iconId !== "0");
  const home = page.data?.page;
  const navigation = useResource(getNavigation, "settings-preview-navigation");
  const links: NavigationLink[] = JSON.parse(settings.navigation_links || "[]");
  const topLevelPages = new Set(navigation.data?.items.filter((item) => !item.parent_slug).map((item) => item.slug));
  const enabledLinks = links.filter(({ disabled }) => disabled !== "1");
  const activeLinks = enabledLinks.filter(({ parent_slug }) => !parent_slug || topLevelPages.has(parent_slug));
  const contentPaths = [...new Set(activeLinks.map(({ href }) => href.trim())
    .filter((href) => /^\/(posts|pages|categories|tags)\/[^/]+$/.test(href)))].sort();
  const destinations = useResource(async () => {
    const checked = await Promise.all(contentPaths.map(async (href) => {
      const [, collection, encodedSlug] = href.split("/");
      let slug: string;
      try {
        slug = decodeURIComponent(encodedSlug);
      } catch {
        return [href, false] as const;
      }
      try {
        if (collection === "categories" || collection === "tags") await getTermArticles(collection, slug, 1);
        else await (collection === "posts" ? getPost(slug) : getPage(slug));
        return [href, true] as const;
      } catch (reason) {
        if (reason instanceof ApiError && reason.status === 404) return [href, false] as const;
        throw reason;
      }
    }));
    return new Map(checked);
  }, JSON.stringify(contentPaths), contentPaths.length > 0);
  const previewLinks = activeLinks.filter(({ href }) =>
    !contentPaths.includes(href.trim()) || destinations.data?.get(href.trim()) === true);
  const hiddenLinks = enabledLinks.flatMap(({ label, href, parent_slug }) => {
    if (navigation.data && parent_slug && !topLevelPages.has(parent_slug)) {
      return [{ label, href, reason: `Parent menu “${parent_slug}” is unavailable. Choose a public parent or move this link to the top level.` }];
    }
    if (destinations.data?.get(href.trim()) === false) {
      return [{ label, href, reason: "Destination is unavailable. Update the link or restore the destination." }];
    }
    return [];
  });

  function brandImage(media: AdminMedia | undefined, size: number) {
    if (!media?.mime_type.startsWith("image/") || !isUploadedMediaPath(media.storage_path)) return null;
    return <img src={styledMediaImage(media.storage_path, "thumb")} alt={media.alt_text} width={size} height={size} />;
  }

  return <section className={`settings-preview${settings.public_theme === "classic" ? " classic-theme" : ""}`} aria-label="Unpublished homepage preview">
    <header className="site-header">
      <strong className="brand">{brandImage(logo.data?.media, 32)} {settings.site_title || "VJ Blog"}</strong>
      {icon.data && <span>Site icon {brandImage(icon.data.media, 20)}</span>}
      <SiteNavigation showArticles={homeId !== "0"} pages={navigation.data?.items} links={previewLinks} preview />
    </header>
    {navigation.loading && <StatusPanel label="Loading published navigation…" busy />}
    {navigation.error !== null && <ErrorState error={navigation.error} retry={navigation.retry} fallback="Unable to load published navigation." />}
    {destinations.loading && <StatusPanel label="Checking navigation destinations…" busy />}
    {destinations.error !== null && <ErrorState error={destinations.error} retry={destinations.retry} fallback="Unable to check navigation destinations." />}
    {hiddenLinks.length > 0 && <div>
      <p>These links have a destination or parent unavailable to public readers.</p>
      <ul>{hiddenLinks.map(({ label, href, reason }, index) => <li key={index}>
        <strong>{label || href}</strong>{label && <> · <code>{href}</code></>} {reason}
      </li>)}</ul>
    </div>}
    {[logo, icon].some(({ error }) => error !== null) && <StatusPanel label="A selected brand image could not be loaded." tone="error" />}
    {homeId === "0" ? <SettingsArticlePreview key={limit} limit={limit} tagline={settings.site_tagline} /> : <article className="post-detail">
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

function NavigationDestinationPicker({ select }: { select: (href: string, label: string) => void }) {
  const [open, setOpen] = useState(false);
  const [collection, setCollection] = useState<"categories" | "tags" | "posts" | "pages">("categories");
  const [input, setInput] = useState("");
  const [search, setSearch] = useState({ q: "", page: 1 });
  const query = new URLSearchParams({ q: search.q, page: String(search.page), page_size: "20" });
  if (collection === "posts" || collection === "pages") {
    query.set("status", "published");
    query.set("visibility", "public");
  }
  const resource = useResource(() => listAdminCollection(collection, query), `${collection}:${query}`, open);
  const page = Number(resource.data?.page ?? 1);
  const total = Number(resource.data?.total_pages ?? 1);

  function find() { setSearch({ q: input.trim(), page: 1 }); }

  return <Collapsible open={open} onOpenChange={setOpen}>
    <CollapsibleTrigger>Choose site content</CollapsibleTrigger><CollapsibleContent forceMount>
    <div className="editor-fields">
      <Label>Destination type <NativeSelect value={collection} onChange={(event) => {
        setCollection(event.target.value as typeof collection);
        setSearch({ q: input.trim(), page: 1 });
      }}><NativeSelectOption value="categories">Categories</NativeSelectOption><NativeSelectOption value="tags">Tags</NativeSelectOption><NativeSelectOption value="posts">Articles</NativeSelectOption><NativeSelectOption value="pages">Pages</NativeSelectOption></NativeSelect></Label>
      <Label>Search destinations <Input type="search" value={input} onChange={(event) => setInput(event.target.value)}
        onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) { event.preventDefault(); find(); }
        }} /></Label>
      <ShadcnButton type="button" className="secondary-button" onClick={find}>Find destinations</ShadcnButton>
      {resource.loading && <StatusPanel label="Loading destinations…" busy />}
      {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load destinations." retry={resource.retry} />}
      {resource.data?.items.length === 0 && <p>No matching destinations.</p>}
      {resource.data && <ul>{resource.data.items.map((item) => {
        const name = "name" in item ? item.name : item.title;
        return <li key={item.id}><ShadcnButton type="button" className="secondary-button" disabled={!/^(?:[a-zA-Z0-9_-]|[^\x00-\x7F])+$/.test(item.slug)}
          onClick={() => { select(`/${collection}/${encodeURIComponent(item.slug)}`, name); setOpen(false); }}>{name}</ShadcnButton></li>;
      })}</ul>}
      {resource.data && total > 1 && <nav className="pagination" aria-label="Destination term results">
        <ShadcnButton type="button" disabled={page <= 1} onClick={() => setSearch({ ...search, page: page - 1 })}>Previous terms</ShadcnButton>
        <span>Page {page} of {total}</span>
        <ShadcnButton type="button" disabled={page >= total} onClick={() => setSearch({ ...search, page: page + 1 })}>Next terms</ShadcnButton>
      </nav>}
    </div>
  </CollapsibleContent></Collapsible>;
}

type WordPressMenuLink = { menus: string[]; sourceId: string; parentId: string; link: NavigationLink };
type WordPressMenuReview = { menus: string[]; label: string; reason: string };

function WordPressMenuDraft({ links, append }: { links: NavigationLink[]; append: (links: NavigationLink[]) => void }) {
  const [candidates, setCandidates] = useState<WordPressMenuLink[]>([]);
  const [unavailable, setUnavailable] = useState<WordPressMenuReview[]>([]);
  const [menu, setMenu] = useState("");
  const [notice, setNotice] = useState("");
  const [excluded, setExcluded] = useState<string[]>([]);
  const menus = [...new Set([...candidates, ...unavailable].flatMap((item) => item.menus))];
  const reviewOnly = unavailable.filter((item) => item.menus.includes(menu));
  const menuItems = candidates.filter((item) => item.menus.includes(menu));
  const needsParents = menuItems.some(({ parentId, link }) => parentId || link.href.startsWith("/pages/"));
  const navigation = useResource(getNavigation, "wordpress-menu-parents", needsParents);
  const publicParents = new Map(navigation.data?.items.filter(({ parent_slug }) => !parent_slug)
    .map(({ slug }) => [`/pages/${encodeURIComponent(slug)}`, slug]));
  const parents = new Map(menuItems.filter(({ parentId }) => !parentId).map(({ sourceId, link }) => [sourceId, link.href]));
  const existing = new Set(links.map(({ href, parent_slug }) => JSON.stringify([href, parent_slug || ""])));
  const available: NavigationLink[] = [];
  const needsReview: WordPressMenuLink[] = [];
  for (const item of menuItems) {
    const { parentId, link } = item;
    const parentSlug = parentId ? publicParents.get(parents.get(parentId) ?? "") : "";
    if (parentSlug === undefined) {
      if (navigation.data) needsReview.push(item);
      continue;
    }
    if (!parentId && publicParents.has(link.href)) continue;
    const key = JSON.stringify([link.href, parentSlug]);
    if (existing.has(key)) continue;
    existing.add(key);
    available.push({ ...link, parent_slug: parentSlug || undefined });
  }
  const linkKey = ({ href, parent_slug }: NavigationLink) => JSON.stringify([href, parent_slug || ""]);
  const additions = available.filter((link) => !excluded.includes(linkKey(link)));

  async function readReport(file: File) {
    setMenu("");
    setCandidates([]);
    setUnavailable([]);
    setExcluded([]);
    try {
      const report = JSON.parse(await file.text());
      if (!Array.isArray(report?.menu_review)) throw new Error("Invalid menu report");
      const entries: WordPressMenuLink[] = [];
      const review: WordPressMenuReview[] = [];
      const reasons: Record<string, string> = {
        group_placeholder: "Menu group placeholder",
        draft: "Destination is a draft",
        private: "Destination is private",
        trash: "Destination is in Trash",
        not_imported: "Destination has not been imported",
      };
      for (const item of report.menu_review) {
        if (!item || !Array.isArray(item.menus)) continue;
        const itemMenus = item.menus.filter((name: unknown) => typeof name === "string" && name !== "");
        const href = typeof item.target_href === "string" ? item.target_href : "";
        const external = item.target_state === "external_link" &&
          /^https:\/\/[a-zA-Z0-9.-]+(?:[/?#][a-zA-Z0-9:/._~%?#\[\]!$&'()*+,;=\-]*)?$/.test(href);
        const internal = (item.target_state === "published" ||
          (["category", "tag"].includes(item.target_kind) && Number(item.target_term_id) > 0)) &&
          /^\/(posts|pages|categories|tags)\/[a-zA-Z0-9_%\-]+$/.test(href);
        const label = typeof item.label === "string" ? item.label.trim() : "";
        if (!(external || internal) || href.length > 512 || !label || [...label].length > 80) {
          const reason = typeof item.target_state === "string" && Object.hasOwn(reasons, item.target_state)
            ? reasons[item.target_state] : "Destination or label needs review";
          review.push({ menus: itemMenus, label: label || "Unnamed menu item", reason });
          continue;
        }
        const order = typeof item.order === "string" && /^\d{1,7}$/.test(item.order) && Number(item.order) <= 1000000
          ? String(Number(item.order)) : undefined;
        entries.push({
          menus: itemMenus,
          sourceId: typeof item.source_id === "string" ? item.source_id : "",
          parentId: typeof item.parent_menu_item_id === "string" ? item.parent_menu_item_id : "",
          link: { label, href, order },
        });
      }
      setCandidates(entries);
      setUnavailable(review);
      setNotice(entries.length
        ? "Review the links before adding them. Nested links require a top-level page in the public navigation."
        : "The report has no eligible links.");
    } catch {
      setNotice("Choose a valid WordPress migration report.");
    }
  }

  return <Collapsible>
    <CollapsibleTrigger>Import links from a WordPress migration report</CollapsibleTrigger><CollapsibleContent forceMount>
    <Label>Migration report <Input type="file" accept=".json,application/json" onChange={(event) => {
      const file = event.currentTarget.files?.[0];
      if (file) void readReport(file);
    }} /></Label>
    {notice && <StatusPanel label={notice} />}
    {menus.length > 0 && <Label>WordPress menu <NativeSelect value={menu} onChange={(event) => {
      setMenu(event.target.value);
      setExcluded([]);
    }}>
      <NativeSelectOption value="">Choose a menu</NativeSelectOption>
      {menus.map((name) => <NativeSelectOption key={name}>{name}</NativeSelectOption>)}
    </NativeSelect></Label>}
    {menu && <>
      {navigation.loading && <StatusPanel label="Checking published parent pages…" busy />}
      {navigation.error !== null && <ErrorState error={navigation.error} retry={navigation.retry} fallback="Unable to check published parent pages." />}
      {needsReview.length > 0 && <Collapsible>
        <CollapsibleTrigger>{needsReview.length} nested links need review</CollapsibleTrigger><CollapsibleContent forceMount>
        <p>These links need a parent page in the top level of the public navigation.</p>
        <ul>{needsReview.map(({ sourceId, link }, index) => <li key={`${sourceId}:${index}`}>{link.label} · {link.href}</li>)}</ul>
      </CollapsibleContent></Collapsible>}
      {reviewOnly.length > 0 && <Collapsible>
        <CollapsibleTrigger>{reviewOnly.length} other items need review</CollapsibleTrigger><CollapsibleContent forceMount>
        <ul>{reviewOnly.map(({ label, reason }, index) => <li key={index}>{label} · {reason}</li>)}</ul>
      </CollapsibleContent></Collapsible>}
      {available.length > 0 && <FieldSet>
        <FieldLegend>Links to review</FieldLegend>
        {available.map((link) => {
          const key = linkKey(link);
          return <Label key={key}>
            <Checkbox checked={!excluded.includes(key)} onCheckedChange={(checked) => {
              setExcluded((current) => (checked === true) ? current.filter((item) => item !== key) : [...current, key]);
            }} /> {link.label} · {link.href}{link.parent_slug && ` · under ${link.parent_slug}`}
          </Label>;
        })}
      </FieldSet>}
      <p>{additions.length} links selected. {20 - links.length} spaces available.</p>
      <ShadcnButton type="button" disabled={navigation.loading || navigation.error !== null || !additions.length || links.length + additions.length > 20}
        onClick={() => append([...links, ...additions])}>Add links to draft</ShadcnButton>
    </>}
  </CollapsibleContent></Collapsible>;
}

function NavigationLinkFields({ value, onChange }: { value: string; onChange: (value: string) => void }) {
  const links: NavigationLink[] = JSON.parse(value || "[]");
  const orderedLinks = links.map((link, index) => ({ link, index }))
    .sort((left, right) => compareNavigationOrder(left.link, right.link));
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
  return <FieldSet>
    <FieldLegend>Navigation links</FieldLegend>
    <WordPressMenuDraft links={links} append={setLinks} />
    <p>Lower order numbers appear first. Leave the order blank to place a link after page links.</p>
    {orderedLinks.map(({ link: { label, href, order, parent_slug, disabled }, index }) => {
      const siblings = orderedLinks.filter(({ link }) => (link.parent_slug || "") === (parent_slug || ""));
      const position = siblings.findIndex((sibling) => sibling.index === index);
      const previous = siblings[position - 1];
      const next = siblings[position + 1];
      return <FieldSet key={index} className="editor-fields">
          <FieldLegend>{label || "New navigation link"}</FieldLegend>
          <Label>Label <Input required maxLength={80} value={label} onChange={(event) => update(index, "label", event.target.value)} /></Label>
          <Label>Destination <Input type="text" required maxLength={512} placeholder="https://example.com or /categories/updates" value={href} onChange={(event) => update(index, "href", event.target.value)} /></Label>
          <NavigationDestinationPicker select={(destination, termName) => setLinks(links.map((link, position) =>
            position === index ? { ...link, href: destination, label: link.label || termName.slice(0, 80) } : link))} />
          <Label><Checkbox checked={disabled === "1"}
            onCheckedChange={(checked) => update(index, "disabled", (checked === true) ? "1" : "0")} /> Hide from public navigation</Label>
          <Label>Navigation order <Input type="number" min="0" max="1000000" value={order ?? ""} onChange={(event) => update(index, "order", event.target.value)} /></Label>
          <NavigationParentPicker value={parent_slug ?? ""} onChange={(slug) => update(index, "parent_slug", slug)} />
          <div className="admin-actions">
            <ShadcnButton type="button" className="secondary-button" disabled={!previous} onClick={() => move(index, previous.index)}>Move up</ShadcnButton>
            <ShadcnButton type="button" className="secondary-button" disabled={!next} onClick={() => move(index, next.index)}>Move down</ShadcnButton>
            <ShadcnButton type="button" className="secondary-button" onClick={() => setLinks(links.filter((_, position) => position !== index))}>Remove</ShadcnButton>
          </div>
      </FieldSet>;
    })}
    <ShadcnButton type="button" className="secondary-button" disabled={links.length >= 20}
      onClick={() => setLinks([...links, { label: "", href: "" }])}>Add navigation link</ShadcnButton>
  </FieldSet>;
}

function AdminSettingsPage() {
  const auth = useAuth();
  const resource = useResource(getAdminSettings, "admin-settings", auth.status === "signedIn");
  const draftKey = `vjblog.settings-draft.${auth.user?.id ?? ""}`;
  const [form, setForm] = useState<Record<string, string>>({});
  const [published, setPublished] = useState<Record<string, string>>({});
  const [error, setError] = useState("");
  const [conflict, setConflict] = useState(false);
  const [recoveryNotice, setRecoveryNotice] = useState("");
  const [saved, setSaved] = useState(false);
  const [busy, setBusy] = useState(false);
  const [preview, setPreview] = useState(false);
  useDocumentTitle("Admin settings");
  useEffect(() => {
    if (!resource.data) return;
    const latest = resource.data.settings;
    try {
      const source = sessionStorage.getItem(draftKey);
      const draft = source ? JSON.parse(source) as { form: Record<string, string>; published: Record<string, string> } : null;
      if (draft?.published?.settings_revision !== undefined && draft.form) {
        setForm(draft.form);
        setPublished(draft.published);
        if (draft.published.settings_revision !== latest.settings_revision) {
          setConflict(true);
          setError("Settings were published elsewhere. Load the latest settings before publishing.");
        }
        return;
      }
    } catch { /* An unavailable draft does not prevent editing published settings. */ }
    setForm(latest);
    setPublished(latest);
  }, [draftKey, resource.data]);

  const hasChanges = Object.keys(form).some((field) => form[field] !== published[field]);
  useEffect(() => {
    if (published.settings_revision === undefined) return;
    try {
      if (hasChanges) sessionStorage.setItem(draftKey, JSON.stringify({ form, published }));
      else sessionStorage.removeItem(draftKey);
    } catch { /* Editing still works when tab storage is unavailable. */ }
  }, [draftKey, form, published, hasChanges]);

  function update(field: string, value: string) {
    setForm((current) => ({ ...current, [field]: value }));
    setSaved(false);
  }

  async function save() {
    if (busy || conflict) return;
    setBusy(true);
    setError("");
    setRecoveryNotice("");
    setSaved(false);
    try {
      const result = await updateAdminSettings({ ...form, expected_settings_revision: published.settings_revision });
      setForm(result.settings);
      setPublished(result.settings);
      setSaved(true);
    } catch (reason) {
      setConflict(reason instanceof ApiError && reason.code === "settings_conflict");
      setError(errorMessage(reason, "Unable to save settings."));
    } finally {
      setBusy(false);
    }
  }

  async function recoverSettings(keepEdits: boolean) {
    if (busy) return;
    setBusy(true);
    setError("");
    try {
      const latest = (await getAdminSettings()).settings;
      const edits = keepEdits ? Object.entries(form).filter(([key, value]) => value !== published[key]) : [];
      const labels = new Map([...fields, ...assets, ["home_page_id", "Homepage"], ["navigation_links", "Navigation links"]]);
      const overlap = edits.filter(([key, value]) => latest[key] !== published[key] && latest[key] !== value)
        .map(([key]) => labels.get(key) ?? key);
      setPublished(latest);
      setForm({ ...latest, ...Object.fromEntries(edits) });
      setConflict(false);
      if (keepEdits) {
        setPreview(true);
        setRecoveryNotice(overlap.length
          ? `Review fields edited in both sessions before publishing: ${overlap.join(", ")}.`
          : "Your edits were applied to the latest published settings. Review the preview before publishing.");
      }
    } catch (reason) {
      setError(errorMessage(reason, "Unable to load the latest published settings."));
    } finally {
      setBusy(false);
    }
  }

  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading admin settings…" busy /></section>;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load admin settings." retry={resource.retry} /></section>;

  const fields: [string, string][] = [
    ["site_title", "Site title"], ["site_tagline", "Tagline"], ["site_description", "Description"],
    ["site_footer_text", "Footer"], ["site_about_url", "About URL"], ["site_github_url", "GitHub URL"],
    ["site_x_url", "X URL"], ["public_theme", "Public theme"], ["public_article_page_size", "Articles per page"],
    ["public_comment_page_size", "Comment threads per page"],
    ["default_accepting_comments", "Comments on new posts"],
    ["author_display_name", "Author name"], ["author_bio", "Author bio"], ["author_website_url", "Author website"],
    ["author_github_url", "Author GitHub URL"], ["author_x_url", "Author X URL"],
  ];
  const assets: [string, string][] = [["site_logo_media_id", "Site logo"], ["site_favicon_media_id", "Site icon"], ["author_avatar_media_id", "Author avatar"]];
  return <section className="content-column admin-page">
    <h1>Settings</h1>
    <form className="admin-form" onSubmit={(event) => { event.preventDefault(); void save(); }}>
      <FieldSet disabled={busy} className="editor-fields">
        {fields.map(([field, label]) => {
          const pageSize = field === "public_article_page_size" || field === "public_comment_page_size";
          return <Label key={field} htmlFor={`setting-${field}`}>{label}
          {field === "public_theme"
            ? <NativeSelect id={`setting-${field}`} value={form[field] ?? "default"} onChange={(event) => update(field, event.target.value)}>
                <NativeSelectOption value="default">Default</NativeSelectOption><NativeSelectOption value="classic">Classic</NativeSelectOption>
              </NativeSelect>
            : field === "default_accepting_comments"
              ? <NativeSelect id={`setting-${field}`} value={form[field] ?? "0"} onChange={(event) => update(field, event.target.value)}>
                  <NativeSelectOption value="0">Closed</NativeSelectOption><NativeSelectOption value="1">Open</NativeSelectOption>
                </NativeSelect>
              : <Input id={`setting-${field}`} type={pageSize ? "number" : "text"}
                min={1} max={50} value={form[field] ?? ""} onChange={(event) => update(field, event.target.value)}
                required={field === "site_title" || pageSize} />}
        </Label>;
        })}
      </FieldSet>
      <FieldSet disabled={busy}><HomePagePicker value={form.home_page_id || "0"} onChange={(id) => update("home_page_id", id)} /></FieldSet>
      <FieldSet disabled={busy}><NavigationLinkFields value={form.navigation_links ?? "[]"} onChange={(value) => update("navigation_links", value)} /></FieldSet>
      <FieldSet disabled={busy}>
        <FieldLegend>Site and author images</FieldLegend>
        {assets.map(([field, label]) => <div key={field}>
          <Label htmlFor={`setting-${field}`}>{label}</Label>
          <CoverImageSelect id={`setting-${field}`} label={label.toLowerCase()} version={0}
            value={form[field] === "0" ? "" : form[field] ?? ""} onChange={(id) => update(field, id)} />
        </div>)}
      </FieldSet>
      {error && <StatusPanel label={error} tone="error" />}
      {conflict && <div className="admin-actions">
        <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={() => void recoverSettings(true)}>Load latest settings and keep my edits</ShadcnButton>
        <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={() => void recoverSettings(false)}>Discard edits and load published settings</ShadcnButton>
      </div>}
      {recoveryNotice && <StatusPanel label={recoveryNotice} />}
      {saved && <StatusPanel label="Settings saved." />}
      {hasChanges && <p role="status">Unpublished changes</p>}
      <div className="admin-actions">
        <ShadcnButton type="button" className="secondary-button" aria-expanded={preview} onClick={() => setPreview(!preview)}>
          {preview ? "Hide preview" : "Preview homepage"}
        </ShadcnButton>
        {hasChanges && <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={() => {
          setForm(published);
          setRecoveryNotice("");
          setError("");
        }}>Discard unpublished changes</ShadcnButton>}
        <ShadcnButton type="submit" disabled={busy || conflict}>{busy ? "Publishing…" : "Publish settings"}</ShadcnButton>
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
  const currentScope = useRef(scope);
  useEffect(() => {
    currentScope.current = scope;
    setSelected([]);
    setOutcomes([]);
    setError("");
  }, [scope]);
  useDocumentTitle("Comments");

  async function applyStatus(action: ModerationAction | "erase", targets: AdminComment[]) {
    if (busy || targets.length === 0) return;
    const erase = action === "erase";
    if (erase && !window.confirm(`Permanently remove the author details and text from ${targets.length} selected comments? Replies will be kept.`)) return;
    setBusy(true);
    setError("");
    try {
      const items = moderationTargets(targets);
      const { results } = action === "erase" ? await eraseAdminComments(items) : await moderateAdminComments(action, items);
      if (currentScope.current === scope) {
        setOutcomes(results);
        const affected = new Set(targets.map(({ id }) => id));
        setSelected((rows) => [...rows.filter(({ id }) => !affected.has(id)),
          ...retryableContentRows(targets.filter(({ id }) => rows.some((row) => row.id === id)), results)]);
      }
      resource.retry();
    } catch (reason) {
      if (currentScope.current === scope) {
        setError(errorMessage(reason, erase ? "Unable to erase comment data." : "Unable to moderate comments."));
      }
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
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={exporting}
        onClick={() => void downloadComments()}>{exporting ? "Exporting…" : `Export all comments for post #${exportPostId}`}</ShadcnButton>}
    {selected.length > 0 && <div className="admin-actions" aria-label="Selected comment actions">
      <span role="status">{selected.length} comments selected</span>
      <Label>Moderation action <NativeSelect value={status} disabled={busy} onChange={(event) => setStatus(event.target.value)}>
        <NativeSelectOption value="">Choose action</NativeSelectOption>
        {moderationActions.map(([value, label]) => <NativeSelectOption key={value} value={value}>{label}</NativeSelectOption>)}
      </NativeSelect></Label>
      <ShadcnButton type="button" disabled={busy || !moderationAction(status)} onClick={() => {
        const action = moderationAction(status);
        if (action) void applyStatus(action, selected);
      }}>Apply moderation</ShadcnButton>
      <ShadcnButton type="button" disabled={busy || selected.every((item) => item.status === "approved")}
        onClick={() => void applyStatus("approved", selected.filter((item) => item.status !== "approved"))}>Approve selected</ShadcnButton>
      {user?.role === "admin" && <ShadcnButton type="button" variant="destructive" className="danger-button" disabled={busy}
        onClick={() => void applyStatus("erase", selected)}>Erase selected comment data</ShadcnButton>}
      <ShadcnButton type="button" disabled={busy} variant="outline" className="secondary-button" onClick={() => setSelected([])}>Clear selection</ShadcnButton>
    </div>}
    {error && <StatusPanel label={error} tone="error" />}
    {replyNotice && <StatusPanel label={replyNotice} />}
    {replyTarget && <form className="admin-form" aria-label="Moderator reply" onSubmit={(event) => {
      event.preventDefault();
      void publishReply();
    }}>
      <Label htmlFor="moderator-reply">Reply to {replyTarget.author_name} (#{replyTarget.id})</Label>
      <Textarea id="moderator-reply" rows={4} required maxLength={4000} value={replyBody} disabled={busy}
        onChange={(event) => setReplyBody(event.target.value)} />
      <div className="admin-actions">
        <ShadcnButton type="submit" disabled={busy}>Publish reply</ShadcnButton>
        <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={() => { setReplyTarget(null); setReplyBody(""); }}>Cancel reply</ShadcnButton>
      </div>
    </form>}
    {outcomes.length > 0 && <StatusPanel label={moderationSummary(outcomes)} tone={outcomes.some(({ outcome }) => outcome) ? "error" : undefined}>
      <Collapsible><CollapsibleTrigger>Results by comment ID</CollapsibleTrigger><CollapsibleContent forceMount><ul>{outcomes.map(({ id, outcome }) => <li key={id}>#{id} · {outcome || "Completed"}</li>)}</ul></CollapsibleContent></Collapsible>
    </StatusPanel>}
    {resource.loading && <StatusPanel label="Loading comments…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load comments." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No matching comments." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table">
      <TableCaption className="sr-only">Comment moderation queue</TableCaption>
      <TableHeader><TableRow><TableHead scope="col">Select</TableHead><TableHead scope="col">Comment</TableHead><TableHead scope="col">Post</TableHead><TableHead scope="col">Status</TableHead><TableHead scope="col">Submitted (UTC)</TableHead><TableHead scope="col">Actions</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={item.id}>
        <TableCell><Checkbox aria-label={`Select comment ${item.id}`} checked={selected.some(({ id }) => id === item.id)} disabled={busy}
          onCheckedChange={(checked) => {
            if (checked === true && selected.length >= 100) { setError("You can select up to 100 comments."); return; }
            setError("");
            setSelected(checked === true ? [...selected, item] : selected.filter(({ id }) => id !== item.id));
          }} /></TableCell>
        <TableCell><strong>{item.author_name}</strong><small>#{item.id}{item.parent_comment_id !== "0" && ` · Reply to #${item.parent_comment_id}`}</small><p>{item.body}</p></TableCell>
        <TableCell><Link to={`/admin/comments?post_id=${item.post_id}`}>{item.post_title}</Link><small>#{item.post_id}</small></TableCell>
        <TableCell>{item.status}</TableCell><TableCell>{item.created_at}</TableCell>
        <TableCell>{item.status !== "approved" && <ShadcnButton type="button" variant="outline" className="secondary-button"
          aria-label={`Approve comment ${item.id}`} disabled={busy}
          onClick={() => void applyStatus("approved", [item])}>Approve</ShadcnButton>}
          {item.status === "approved" && item.parent_comment_id === "0" && item.post_is_public === "1" &&
          <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy || !!replyTarget} onClick={() => {
            setReplyNotice("");
            setReplyTarget(item);
          }}>Reply</ShadcnButton>}</TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function MediaReferenceBackLink() {
  const { state } = useLocation();
  const source = state?.mediaReferenceReturn;
  if (typeof source?.id !== "string" || !/^[1-9][0-9]*$/.test(source.id)) return null;
  return <Link to={{ pathname: "/admin/media", search: source.search, hash: `#media-${source.id}` }}
    state={{ mediaReferencePage: source }}>← Back to media references</Link>;
}

function MediaReferences({ id }: { id: string }) {
  const { user } = useAuth();
  const { search, state: locationState } = useLocation();
  const previous = locationState?.mediaReferencePage;
  const [page, setPage] = useState(() => previous?.id === id ? positivePage(String(previous.page)) : 1);
  const resource = useResource(() => listAdminMediaReferences(id, page), `${id}:${page}`);
  return <section aria-label="Media references">
    <h2>Where this file is used</h2>
    {resource.loading && <StatusPanel label="Checking media references…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load media references." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <p>No references found.</p>}
    {!!resource.data?.items.length && <ul>{resource.data.items.map(({ kind, id: ownerId, label, state }) => {
      const isContent = kind === "post" || kind === "page";
      const target = isContent ? (state === "trash"
        ? `/admin/${kind}s?status=trash&q=${encodeURIComponent(label)}`
        : `/admin/${kind}s/${ownerId}`)
        : kind === "post_history" || kind === "page_history" ? `/admin/${kind === "post_history" ? "posts" : "pages"}/${ownerId}/revisions`
          : user?.role === "admin" && kind === "profile" ? `/admin/users?q=${encodeURIComponent(label)}`
          : user?.role === "admin" && kind === "setting" ? "/admin/settings" : "";
      return <li key={`${kind}:${ownerId}`}>
        {target ? <Link to={target} state={kind === "post_history" || kind === "page_history" || (isContent && state !== "trash")
          ? { mediaReferenceReturn: { id, search, page: Number(resource.data?.page ?? page) } } : undefined}>{label}</Link> : label}
        {" · "}{kind.replace("_", " ")}{state && ` · ${state}`}
      </li>;
    })}</ul>}
    {resource.data && Number(resource.data.total_pages) > 1 && <nav className="pagination" aria-label="Media reference pages">
      <ShadcnButton type="button" disabled={Number(resource.data.page) <= 1} onClick={() => setPage(Number(resource.data?.page) - 1)}>Previous references</ShadcnButton>
      <span>Page {resource.data.page} of {resource.data.total_pages}</span>
      <ShadcnButton type="button" disabled={resource.data.page === resource.data.total_pages} onClick={() => setPage(Number(resource.data?.page) + 1)}>Next references</ShadcnButton>
    </nav>}
  </section>;
}

function MediaPublicLink({ path }: { path: string }) {
  const url = new URL(path, window.location.origin).href;
  const [copyStatus, setCopyStatus] = useState<"idle" | "copied" | "manual">("idle");

  async function copy() {
    try {
      await navigator.clipboard.writeText(url);
      setCopyStatus("copied");
    } catch {
      setCopyStatus("manual");
    }
  }

  return <>
    <div className="admin-actions">
      <a href={path}>Open original file</a>
      <ShadcnButton type="button" className="secondary-button" onClick={() => void copy()}>Copy file URL</ShadcnButton>
    </div>
    {copyStatus === "copied" && <StatusPanel label="File URL copied." />}
    {copyStatus === "manual" && <Label>Copy this file URL
      <Input readOnly value={url} onFocus={(event) => event.currentTarget.select()} />
    </Label>}
  </>;
}

function AdminMediaPage() {
  const columns = useAdminColumns("media", mediaColumns);
  const { user } = useAuth();
  const location = useLocation();
  const navigate = useNavigate();
  const linkedMediaId = /^#media-([1-9][0-9]*)$/.exec(location.hash)?.[1] ?? "";
  const linkedMedia = useResource(() => getAdminMedia(linkedMediaId), linkedMediaId, !!linkedMediaId);
  const storage = useResource(listAdminPlugins, "media-upload-storage", user?.role === "admin");
  const viewKey = user?.id ?? "";
  const viewPreference = useResource(() => adminMediaView(), viewKey);
  const [chosenView, setChosenView] = useState<{ key: string; view: "grid" | "list" }>();
  const [savingView, setSavingView] = useState(false);
  const [viewError, setViewError] = useState("");
  const view = chosenView?.key === viewKey ? chosenView.view : viewPreference.data?.media_view ?? "grid";
  const { resource, query, pageHref, applyFilters } = useAdminList("media", view === "list" && columns.visible("Content reference"));

  async function changeView(next: "grid" | "list") {
    if (viewPreference.loading || savingView || next === view) return;
    setChosenView({ key: viewKey, view: next });
    setSavingView(true);
    setViewError("");
    try {
      await adminMediaView(next);
    } catch {
      setChosenView({ key: viewKey, view });
      setViewError("Media view could not be saved.");
    } finally {
      setSavingView(false);
    }
  }
  type PendingUpload = { id: number; file: File; altText: string; caption: string };
  const [files, setFiles] = useState<PendingUpload[]>([]);
  const [replacement, setReplacement] = useState<File | null>(null);
  const replacementInput = useRef<HTMLInputElement>(null);
  const [replacementNotice, setReplacementNotice] = useState("");
  const [selectedAltText, setSelectedAltText] = useState("");
  const [selectedMedia, setMediaDetails] = useState<AdminMedia | null>(null);
  const mediaDetails = selectedMedia ?? linkedMedia.data?.media;
  const [detailsError, setDetailsError] = useState("");
  const mediaHeading = useRef<HTMLHeadingElement>(null);
  const mediaDetailsTrigger = useRef<HTMLButtonElement | null>(null);
  const mediaDetailsAlt = useRef<HTMLInputElement | null>(null);
  useEffect(() => {
    if (mediaDetails) mediaDetailsAlt.current?.focus();
  }, [mediaDetails?.id]);
  function openMediaDetails(item: AdminMedia, trigger: HTMLButtonElement) {
    mediaDetailsTrigger.current = trigger;
    setDetailsError("");
    setMediaDetails(item);
  }
  function closeMediaDetails() {
    const trigger = mediaDetailsTrigger.current;
    mediaDetailsTrigger.current = null;
    setMediaDetails(null);
    if (linkedMediaId) navigate({ pathname: location.pathname, search: location.search }, { replace: true, state: location.state });
    requestAnimationFrame(() => {
      if (trigger?.isConnected) trigger.focus();
      else mediaHeading.current?.focus();
    });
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
  const basePage = resource.data;
  const [gridLoad, setGridLoad] = useState<{
    base: typeof basePage; page: number; totalPages: number; items: AdminMedia[]; pending: boolean; error: string;
    keyboardFocusId?: string;
  } | null>(null);
  const extra = gridLoad?.base === basePage ? gridLoad : null;
  const gridPage = extra?.page ?? Number(basePage?.page ?? 1);
  const gridLastPage = extra?.totalPages ?? Number(basePage?.total_pages ?? 1);
  const nextMediaPageButton = useRef<HTMLButtonElement>(null);
  useEffect(() => {
    if (view !== "grid" || extra?.keyboardFocusId === undefined) return;
    if (extra.keyboardFocusId) {
      document.getElementById(`media-grid-select-${extra.keyboardFocusId}`)?.focus();
    } else {
      nextMediaPageButton.current?.focus();
    }
  }, [extra, view]);
  const [savedDetails, setSavedDetails] = useState<{ base: typeof basePage; items: Map<string, AdminMedia> } | null>(null);
  const gridItems = [...items, ...(extra?.items ?? [])].map((item) => {
    const updated = savedDetails?.base === basePage ? savedDetails?.items.get(item.id) : undefined;
    return updated ? { ...item, ...updated } : item;
  });

  function applySavedMedia(changes: AdminMedia[], unseenUpdate = false) {
    const fold = (value: string) => value.replace(/[A-Z]/g, (letter) => letter.toLowerCase());
    const search = fold(query.get("q") ?? "");
    const staysInResults = changes.every((media) =>
      [media.original_name, media.alt_text, media.caption].some((value) => fold(value).includes(search)));
    if (view !== "grid" || !extra?.items.length || !staysInResults || (search && unseenUpdate)) {
      resource.retry();
      return;
    }
    setSavedDetails((current) => {
      const updated = new Map(current?.base === basePage ? current.items : []);
      for (const item of changes) updated.set(item.id, item);
      return { base: basePage, items: updated };
    });
  }

  async function loadMoreMedia(keyboard: boolean) {
    if (!basePage || extra?.pending || gridPage >= gridLastPage) return;
    const prior = extra?.items ?? [];
    const next = gridPage + 1;
    const pending = { base: basePage, page: gridPage, totalPages: gridLastPage, items: prior, pending: true, error: "" };
    setGridLoad(pending);
    const params = new URLSearchParams(query);
    params.set("page", String(next));
    try {
      const batch = await listAdminCollection("media", params);
      const existing = new Set([...items, ...prior].map((item) => item.id));
      const added = Number(batch.page) === next ? batch.items.filter((item) => !existing.has(item.id)) : [];
      setGridLoad((current) => current === pending ? {
        ...pending, page: Number(batch.page), totalPages: Number(batch.total_pages), items: [...prior, ...added], pending: false,
        keyboardFocusId: keyboard ? added[0]?.id : undefined,
      } : current);
    } catch (reason) {
      setGridLoad((current) => current === pending ? {
        ...pending, pending: false, error: errorMessage(reason, "Unable to load the next media page."),
        keyboardFocusId: keyboard ? "" : undefined,
      } : current);
    }
  }

  const pageIds = items.map((item) => item.id);
  const gridIds = gridItems.map((item) => item.id);
  const selectedOnPage = pageIds.filter((id) => selected.includes(id)).length;
  const selectedInGrid = gridIds.filter((id) => selected.includes(id)).length;
  const maxMediaSelection = 100;
  function selectItem(id: string, checked: boolean) {
    if (checked && selected.length >= maxMediaSelection) {
      setError("You can select up to 100 files at a time.");
      return;
    }
    setSelected(checked ? [...selected, id] : selected.filter((item) => item !== id));
  }
  function toggleSelection(ids: string[], selectedCount: number) {
    const next = selectedCount === ids.length
      ? selected.filter((id) => !ids.includes(id))
      : [...new Set([...selected, ...ids])];
    if (next.length > maxMediaSelection) {
      setError("This selection would exceed the 100-file limit.");
      return;
    }
    setError("");
    setSelected(next);
  }
  useDocumentTitle("Media");
  const [uploadErrors, setUploadErrors] = useState<Record<number, string>>({});
  const [uploadedProviders, setUploadedProviders] = useState<Map<string, number>>(new Map());

  function changeUploadMetadata(id: number, field: "altText" | "caption", value: string) {
    setFiles((current) => current.map((entry) => entry.id === id ? { ...entry, [field]: value } : entry));
  }
  async function upload(uploadForm: HTMLFormElement) {
    if (!files.length) { setError("Choose at least one file."); return; }
    setBusy(true);
    setError("");
    const failedFiles: PendingUpload[] = [];
    const failures: Record<number, string> = {};
    setUploadErrors({});
    setUploadedProviders(new Map());
    try {
      const providers = new Map<string, number>();
      for (const entry of files) {
        const { file, altText, caption } = entry;
        const form = new FormData();
        form.set("file", file);
        form.set("alt_text", altText);
        form.set("caption", caption);
        try {
          const result = await uploadAdminMedia(form);
          for (const item of result.media) {
            providers.set(item.storage_provider, (providers.get(item.storage_provider) ?? 0) + 1);
          }
        } catch (reason) {
          failedFiles.push(entry);
          failures[entry.id] = errorMessage(reason, "Upload failed.");
        }
      }
      uploadForm.reset();
      setFiles(failedFiles);
      setUploadErrors(failures);
      const completed = files.length - failedFiles.length;
      setUploadedProviders(providers);
      if (completed > 0) resource.retry();
    } finally {
      setBusy(false);
    }
  }
  async function updateSelected() {
    const altText = selectedAltText.trim();
    if (!selected.length || !altText) { setError("Select media and provide alt text first."); return; }
    setBusy(true);
    setError("");
    setBulkResult(null);
    try {
      const result = await bulkUpdateAdminMedia(selected, altText);
      setBulkResult(result);
      if (!result.ok) {
        const retryIds = result.results.filter(({ status }) => status === "failed").map(({ id }) => id);
        setSelection((current) => current.scope === scope ? { scope, ids: retryIds } : current);
      }
      const updatedIds = new Set(result.results.filter((item) => item.status === "updated").map((item) => item.id));
      const updated = gridItems.filter(({ id }) => updatedIds.has(id)).map((item) => ({ ...item, alt_text: altText }));
      if (result.results.some((item) => item.status === "not_found")) resource.retry();
      else applySavedMedia(updated, updated.length !== updatedIds.size);
    } catch (reason) {
      setError(errorMessage(reason, "Unable to update selected media."));
    } finally {
      setBusy(false);
    }
  }
  const deleteSelected = async () => { if (!selected.length) { setError("Select media first."); return; } if (!window.confirm(`Delete ${selected.length} selected media items?`)) return; setBusy(true); setError(""); setBulkResult(null); try { const result = await bulkDeleteAdminMedia(selected); setBulkResult(result);
    const failedIds = result.results.filter((item) => item.status === "failed" || item.status === "referenced").map((item) => item.id);
    setSelection((current) => current.scope === scope ? { scope, ids: failedIds } : current);
    resource.retry(); } catch (reason) { setError(errorMessage(reason, "Unable to delete selected media.")); } finally { setBusy(false); } };
  async function replaceFirstSelected() {
    const altText = selectedAltText.trim();
    if (selected.length !== 1 || !replacement || !altText) {
      setError("Select one media item, a replacement file, and alt text first.");
      return;
    }
    setBusy(true);
    setError("");
    setReplacementNotice("");
    try {
      const form = new FormData();
      form.set("replacement_file", replacement);
      form.set("alt_text", altText);
      const { media } = await updateAdminMedia(selected[0], form);
      setReplacement(null);
      if (replacementInput.current) replacementInput.current.value = "";
      setReplacementNotice(media.storage_path.startsWith("/media/oss/") && media.mime_type.startsWith("image/")
        ? "Image replaced. Cached copies may take up to a minute to refresh."
        : "File replaced.");
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, "Unable to replace media."));
    } finally {
      setBusy(false);
    }
  }
  return <section className="content-column admin-page"><h1 ref={mediaHeading} tabIndex={-1}>Media</h1>
  {typeof location.state?.uploadHistorySearch === "string" &&
    <Link to={{ pathname: "/admin/media/upload-history", search: location.state.uploadHistorySearch }}
      state={{ mediaListSearch: location.state.mediaListSearch }}>← Back to upload history</Link>}
  <Link to="/admin/media/upload-history" state={{ mediaListSearch: location.search }}>Upload history</Link>
  <form className="admin-form" onSubmit={(event) => { event.preventDefault(); if (!busy) void upload(event.currentTarget); }}>
    {storage.data && <p>
      Default for new uploads: {storage.data.items.find((plugin) =>
        plugin.id === storage.data?.default_media_storage)?.name ?? storage.data.default_media_storage}.{" "}
      <Link to="/admin/plugins">Storage settings</Link>
    </p>}
    <FieldSet className="editor-fields" disabled={busy}>
      <Label>Upload files <Input id="media-file" type="file" multiple onChange={(event) => {
        setFiles(Array.from(event.target.files ?? [], (file, id) => ({ id, file, altText: "", caption: "" })));
        setUploadErrors({});
        setUploadedProviders(new Map());
      }} /></Label>
      {uploadedProviders.size > 0 && <p role="status">
        {[...uploadedProviders].map(([provider, count]) => {
          const destination = provider === "oss" ? " to Alibaba Cloud OSS" : provider === "local" ? " to the local filesystem" : "";
          return `${count} ${count === 1 ? "file uploaded" : "files uploaded"}${destination}`;
        }).join(" · ")}
      </p>}
      {files.length > 0 && <p role="status">{files.length} {files.length === 1 ? "file" : "files"} ready to upload</p>}
      {files.map(({ id, file, altText, caption }, index) => <FieldSet key={id} className="editor-fields">
        <FieldLegend>{file.name}</FieldLegend>
        {uploadErrors[id] && <p role="alert">{uploadErrors[id]}</p>}
        <Label>Alt text <Input id={index === 0 ? "media-alt" : undefined} value={altText} onChange={(event) => changeUploadMetadata(id, "altText", event.target.value)} required /></Label>
        <Label>Caption <Textarea rows={2} value={caption} onChange={(event) => changeUploadMetadata(id, "caption", event.target.value)} /></Label>
      </FieldSet>)}
      <ShadcnButton type="submit" disabled={!files.length}>{busy ? "Uploading…" : Object.keys(uploadErrors).length ? "Retry remaining uploads" : "Upload media"}</ShadcnButton>
    </FieldSet>
    {error && <StatusPanel label={error} tone="error" />}
  </form>
  <div className="admin-form"><Label htmlFor="media-replacement">Replacement file for selected item</Label><Input id="media-replacement" ref={replacementInput} type="file" disabled={busy} onChange={(event) => {
    setReplacement(event.target.files?.[0] ?? null);
    setReplacementNotice("");
  }} /><Label>Alt text for selected media <Input value={selectedAltText} disabled={busy} onChange={(event) => setSelectedAltText(event.target.value)} /></Label><p role="status">{selected.length} selected across pages</p>
  {replacementNotice && <StatusPanel label={replacementNotice} />}
  {selected.length > 0 && <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={() => setSelected([])}>Clear selection</ShadcnButton>}
  <div className="admin-actions"><ShadcnButton type="button" disabled={busy} onClick={() => void updateSelected()}>Update selected alt text</ShadcnButton><ShadcnButton type="button" className="secondary-button" disabled={busy || selected.length !== 1} onClick={() => void replaceFirstSelected()}>Replace selected file</ShadcnButton><ShadcnButton type="button" className="danger-button" disabled={busy} onClick={() => void deleteSelected()}>Delete selected</ShadcnButton></div></div><AdminListFilters dateField="uploaded" query={query} apply={applyFilters} filters={[
    { name: "reference", label: "CMS references", options: [["", "Any reference status"], ["referenced", "Currently referenced"], ["revision_only", "Revision history only"], ["no_current_reference", "No CMS references"]] },
    { name: "provider", label: "Storage", options: [["", "All storage"], ["oss", "Alibaba Cloud OSS"], ["local", "Local filesystem"]] },
    { name: "mime", label: "File type", options: [
      ["", "All file types"], ["image", "Images"], ["audio", "Audio"], ["video", "Video"],
      ["application/pdf", "PDF"], ["text", "Text and CSV"], ["application/json", "JSON"], ["application/zip", "ZIP"],
    ] },
    { name: "sort", label: "Sort", options: [["", "Most recent"], ["oldest", "Oldest"], ["name", "File name"]] },
  ]} />
  {query.get("reference") === "no_current_reference" &&
    <p>External sites may still link to these files. Check those links before deleting media.</p>}
  {bulkResult && <StatusPanel label={bulkResult.ok ? "Media operation completed." : "Some media operations did not complete."}>
    <Collapsible><CollapsibleTrigger>Results by media ID</CollapsibleTrigger><CollapsibleContent forceMount><ul>
      {bulkResult.results.map(({ id, status }) => <li key={id}>#{id} · {status.replaceAll("_", " ")}</li>)}
    </ul></CollapsibleContent></Collapsible>
  </StatusPanel>}
  {!selectedMedia && linkedMedia.loading && <StatusPanel label="Loading media details…" busy />}
  {!selectedMedia && linkedMedia.error !== null && <div>
    <ErrorState error={linkedMedia.error} fallback="Unable to load media details." retry={linkedMedia.retry} />
    <ShadcnButton type="button" className="secondary-button" onClick={closeMediaDetails}>Close details</ShadcnButton>
  </div>}
  {mediaDetails && <form key={mediaDetails.id} className="admin-form" aria-label="Media details" onSubmit={(event) => {
    event.preventDefault();
    if (busy) return;
    const fields = new FormData(event.currentTarget);
    setBusy(true);
    setDetailsError("");
    void updateAdminMedia(mediaDetails.id, { alt_text: fields.get("alt_text"), caption: fields.get("caption") })
      .then(({ media }) => {
        applySavedMedia([media]);
        closeMediaDetails();
      })
      .catch((reason: unknown) => setDetailsError(errorMessage(reason, "Unable to save media details.")))
      .finally(() => setBusy(false));
  }}>
    <p>{mediaDetails.original_name}</p>
    {isUploadedMediaPath(mediaDetails.storage_path) && <>
      {mediaDetails.mime_type.startsWith("image/") &&
        <img src={styledMediaImage(mediaDetails.storage_path, "card")} alt={mediaDetails.alt_text} width={320}
          onError={(event) => restoreOriginalMediaImage(event.currentTarget, mediaDetails.storage_path)} />}
      <MediaPublicLink path={mediaDetails.storage_path} />
    </>}
    <Label>Alt text <Input name="alt_text" ref={mediaDetailsAlt} defaultValue={mediaDetails.alt_text} disabled={busy} /></Label>
    <Label>Caption <Textarea name="caption" defaultValue={mediaDetails.caption} rows={2} disabled={busy} /></Label>
    <MediaReferences id={mediaDetails.id} />
    {detailsError && <StatusPanel label={detailsError} tone="error" />}
    <div className="admin-actions">
      <ShadcnButton type="submit" disabled={busy}>Save details</ShadcnButton>
      <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={closeMediaDetails}>Cancel</ShadcnButton>
    </div>
  </form>}
  {resource.loading && <StatusPanel label="Loading media…" busy />}
  {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load media." retry={resource.retry} />}
  {resource.data?.items.length === 0 && <StatusPanel label="No media found." />}
  <div className="admin-actions" role="group" aria-label="Media view">
    <ShadcnButton type="button" className="secondary-button" aria-pressed={view === "grid"} disabled={viewPreference.loading || savingView} onClick={() => void changeView("grid")}>Grid view</ShadcnButton>
    <ShadcnButton type="button" className="secondary-button" aria-pressed={view === "list"} disabled={viewPreference.loading || savingView} onClick={() => void changeView("list")}>List view</ShadcnButton>
  </div>
  {(viewError || Boolean(viewPreference.error)) && <StatusPanel label={viewError || "Media view could not be loaded."} tone="error" />}
  {view === "list" && columns.controls}
  {items.length > 0 && <div className="admin-actions">
    <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={() => toggleSelection(pageIds, selectedOnPage)}>
      {selectedOnPage === pageIds.length ? "Deselect current page" : "Select current page"}
    </ShadcnButton>
    <span>{selectedOnPage} of {pageIds.length} selected on this page</span>
    {view === "grid" && gridIds.length > pageIds.length && <>
      <ShadcnButton type="button" className="secondary-button" disabled={busy}
        onClick={() => toggleSelection(gridIds, selectedInGrid)}>
        {selectedInGrid === gridIds.length ? "Deselect loaded files" : "Select loaded files"}
      </ShadcnButton>
      <span>{selectedInGrid} of {gridIds.length} loaded files selected</span>
    </>}
  </div>}
  {items.length > 0 && (view === "grid" ? <div className="cms-media-grid">{gridItems.map((item) => <article className="taxonomy-card" key={item.id}>
    <Label><Checkbox id={`media-grid-select-${item.id}`} aria-label={`Select ${item.original_name}`} checked={selected.includes(item.id)} disabled={busy} onCheckedChange={(checked) => selectItem(item.id, (checked === true))} /> Select</Label>
    {item.mime_type.startsWith("image/") && isUploadedMediaPath(item.storage_path) && <img loading="lazy" src={styledMediaImage(item.storage_path, "thumb")} alt={item.alt_text}
      onError={(event) => restoreOriginalMediaImage(event.currentTarget, item.storage_path)} />}
    <h2><a href={isUploadedMediaPath(item.storage_path) ? item.storage_path : undefined}>{item.original_name}</a></h2>
    <p>{item.mime_type} · {item.size_bytes} bytes</p><span>{item.alt_text}</span>
    {item.caption && <p>{item.caption}</p>}
    <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={(event) => openMediaDetails(item, event.currentTarget)}>Edit details</ShadcnButton>
  </article>)}</div> : <div className="admin-table-wrap"><Table className="admin-table">
    <TableCaption className="sr-only">Media library</TableCaption>
    <TableHeader><TableRow><TableHead scope="col">Select</TableHead><TableHead scope="col">File</TableHead>{columns.visible("Type") && <TableHead scope="col">Type</TableHead>}{columns.visible("Size") && <TableHead scope="col">Size</TableHead>}{columns.visible("Storage") && <TableHead scope="col">Storage</TableHead>}{columns.visible("Uploaded (UTC)") && <TableHead scope="col">Uploaded (UTC)</TableHead>}{columns.visible("Content reference") && <TableHead scope="col">Content reference</TableHead>}</TableRow></TableHeader>
    <TableBody>{items.map((item) => <TableRow key={item.id}>
      <TableCell><Checkbox aria-label={`Select ${item.original_name}`} checked={selected.includes(item.id)} disabled={busy} onCheckedChange={(checked) => selectItem(item.id, (checked === true))} /></TableCell>
      <TableCell><a href={isUploadedMediaPath(item.storage_path) ? item.storage_path : undefined}>{item.original_name}</a><small>{item.alt_text}</small>
        {item.caption && <small>{item.caption}</small>}
        <ShadcnButton type="button" className="secondary-button" disabled={busy} onClick={(event) => openMediaDetails(item, event.currentTarget)}>Edit details</ShadcnButton>
      </TableCell>
      {columns.visible("Type") && <TableCell>{item.mime_type}</TableCell>}{columns.visible("Size") && <TableCell>{item.size_bytes} bytes</TableCell>}
      {columns.visible("Storage") && <TableCell>{item.storage_provider === "oss" ? "Alibaba Cloud OSS" : "Local filesystem"}</TableCell>}{columns.visible("Uploaded (UTC)") && <TableCell>{item.created_at}</TableCell>}
      {columns.visible("Content reference") && <TableCell>{item.reference_status === "referenced" ? "Currently referenced" : item.reference_status === "revision_only" ? "Revision history only" : item.reference_status === "no_current_reference" ? "No CMS references" : "—"}</TableCell>}
    </TableRow>)}</TableBody>
  </Table></div>)}
  {view === "grid" && basePage && Number(basePage.total_pages) > Number(basePage.page) && <div className="admin-actions">
    <ShadcnButton ref={nextMediaPageButton} type="button" className="secondary-button"
      disabled={busy || !!extra?.pending || gridPage >= gridLastPage}
      onClick={(event) => void loadMoreMedia(event.detail === 0)}>
      {extra?.pending ? "Loading media…" : extra?.error ? "Retry loading next page" : "Load next media page"}
    </ShadcnButton>
    {extra?.error && <p role="alert">{extra.error}</p>}
    {!!extra?.items.length && <p role="status">{gridItems.length} files shown</p>}
  </div>}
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
    <PrivateHtml html={item.body_html} />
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
  const reviewQueueSearch = isPost && !author && typeof state?.reviewQueueSearch === "string" ? state.reviewQueueSearch : null;
  const listDestination = reviewQueueSearch === null ? { pathname: base, search: listSearch }
    : { pathname: "/admin/reviews", search: reviewQueueSearch };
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
    if ((!dirty && !needsDraftCleanup) || (dirty && backedUp) || busy || uploading || draftSaving || draftError || recovery) return;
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
  }, [backedUp, baseUpdatedAt, busy, collection, dirty, draftError, draftSaving, draftVersion, form, id, needsDraftCleanup, recovery, snapshot, uploading]);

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
    <Link to={listDestination}>← {reviewQueueSearch !== null ? "Review queue" : author ? "My drafts" : isPost ? "Posts" : "Pages"}</Link>
    <MediaReferenceBackLink />
    <h1>{id ? `Edit ${kind}` : `New ${kind}`}</h1>
    {!author && !!id && savedForm.is_private === "1" && savedForm.status === "published" &&
      <Link to={`${base}/${id}/read`}>Read private content</Link>}
    {oldDraftVersion && <StatusPanel label="Content saved. The working copy from the new editor still exists.">
      <ShadcnButton type="button" onClick={async () => {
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
      }}>Clear original working copy</ShadcnButton>
    </StatusPanel>}
    {recovery && <StatusPanel label="A working copy is available." detail={recovery.content.base_updated_at !== baseUpdatedAt ? "The saved article changed after this working copy was created. Review the recovered content before publishing." : "Resume your autosaved changes or discard the working copy."}>
      <div className="editor-save">
        <ShadcnButton type="button" onClick={restoreDraft}>Restore working copy</ShadcnButton>
        <ShadcnButton type="button" className="secondary-button" onClick={() => void discardDraft()}>Discard working copy</ShadcnButton>
      </div>
    </StatusPanel>}
    {draftError && <StatusPanel label={draftError} tone="error"><ShadcnButton type="button" onClick={() => void refreshDraft()}>Reload working copy</ShadcnButton></StatusPanel>}
    <form className="admin-form editor-form" data-testid={`admin-${kind}-editor`} onSubmit={(event) => {
      event.preventDefault();
      if (!busy && !uploading && !draftSaving && !recovery && !draftError) {
        const submitter = (event.nativeEvent as SubmitEvent).submitter;
        void save(submitter?.getAttribute("value") === "return");
      }
    }}>
      <FieldSet className="editor-fields" disabled={busy || !!recovery}>
        <Label htmlFor={`${kind}-title`}>Title</Label>
        <Input id={`${kind}-title`} value={form.title} onChange={(event) => update("title", event.target.value)} required />
        <Label htmlFor={`${kind}-body`}>Body (Markdown)</Label>
        <Suspense fallback={<StatusPanel label="Loading Markdown editor…" busy />}>
          <MarkdownEditor id={`${kind}-body`} value={form.body_source} onChange={(value) => update("body_source", value)}
            privateDocument={form.is_private === "1" || savedForm.is_private === "1"
              ? { kind, id: form.is_private === "1" && savedForm.is_private === "1" ? id : "" }
              : undefined}
            onBusyChange={setUploading} author={author} onUploaded={() => setMediaVersion((version) => version + 1)} />
        </Suspense>
        <Label htmlFor={`${kind}-slug`}>Slug</Label>
        <Input id={`${kind}-slug`} value={form.slug} onChange={(event) => update("slug", event.target.value)} required={!isPost} />
        <Label htmlFor={`${kind}-excerpt`}>Excerpt</Label>
        <Textarea id={`${kind}-excerpt`} value={form.excerpt} onChange={(event) => update("excerpt", event.target.value)} rows={3} />
        {!author && <>
        <Label htmlFor={`${kind}-status`}>Status</Label>
        <NativeSelect id={`${kind}-status`} data-testid={`${kind}-status`} value={form.status} onChange={(event) => update("status", event.target.value)}>
          <NativeSelectOption value="draft">Draft</NativeSelectOption><NativeSelectOption value="published">Published</NativeSelectOption>
          {isPost && <><NativeSelectOption value="scheduled">Scheduled</NativeSelectOption><NativeSelectOption value="archived">Archived</NativeSelectOption></>}
        </NativeSelect>
        <Label htmlFor={`${kind}-visibility`}>Visibility</Label>
        <NativeSelect id={`${kind}-visibility`} value={form.is_private} disabled={uploading}
          aria-describedby={form.is_private === "1" ? `${kind}-private-media-help` : undefined}
          onChange={(event) => update("is_private", event.target.value)}>
          <NativeSelectOption value="0">Public</NativeSelectOption><NativeSelectOption value="1">Private</NativeSelectOption>
        </NativeSelect>
        {form.is_private === "1" && <small id={`${kind}-private-media-help`}>
          Only authorized staff can read this content. Files uploaded in the private editor are restricted. Shared media from the library keeps its existing public URL.
        </small>}
        </>}
        {isPost && form.status === "scheduled" && <>
          <Label htmlFor="post-publish-time">Publish time ({Intl.DateTimeFormat().resolvedOptions().timeZone})</Label>
          <Input id="post-publish-time" type="datetime-local" step="1" required value={form.published_at} onChange={(event) => update("published_at", event.target.value)} />
        </>}
        {isPost && <>
          <Label htmlFor="post-comments">Comments</Label>
          <NativeSelect id="post-comments" value={form.accepting_comments} onChange={(event) => update("accepting_comments", event.target.value)}>
            {!id && <NativeSelectOption value="">Use site default</NativeSelectOption>}
            <NativeSelectOption value="0">Closed</NativeSelectOption><NativeSelectOption value="1">Open</NativeSelectOption>
          </NativeSelect>
          <TaxonomyPicker collection="categories" selected={form.category_ids} onChange={(ids) => update("category_ids", ids)} />
          <TaxonomyPicker collection="tags" selected={form.tag_ids} onChange={(ids) => update("tag_ids", ids)} />
        </>}
        {!isPost && <div className="editor-page-navigation">
          <Label><Checkbox checked={form.show_in_nav === "1"} onCheckedChange={(checked) => update("show_in_nav", (checked === true) ? "1" : "0")} /> Show in navigation</Label>
          {form.show_in_nav === "1" && <>
            <Label htmlFor="page-nav-label">Navigation label</Label>
            <Input id="page-nav-label" value={form.nav_label} onChange={(event) => update("nav_label", event.target.value)} />
            <Label htmlFor="page-nav-order">Navigation order</Label>
            <Input id="page-nav-order" type="number" min="0" value={form.nav_order} onChange={(event) => update("nav_order", event.target.value)} />
          </>}
        </div>}
        <Label htmlFor={`${kind}-cover`}>Cover image</Label>
        <CoverImageSelect id={`${kind}-cover`} value={form.cover_media_id} version={mediaVersion} onChange={(value) => update("cover_media_id", value)} />
        <Collapsible>
          <CollapsibleTrigger>Search metadata</CollapsibleTrigger><CollapsibleContent forceMount>
          <Label htmlFor={`${kind}-seo-title`}>Search title</Label>
          <Input id={`${kind}-seo-title`} value={form.seo_title} onChange={(event) => update("seo_title", event.target.value)} />
          <Label htmlFor={`${kind}-seo-description`}>Search description</Label>
          <Textarea id={`${kind}-seo-description`} value={form.seo_description} onChange={(event) => update("seo_description", event.target.value)} rows={3} />
        </CollapsibleContent></Collapsible>
      </FieldSet>
      {error && <StatusPanel label={error} tone="error" />}
      <div className="editor-save">
        <ShadcnButton type="submit" data-testid={`admin-save-${kind}`} disabled={busy || uploading || draftSaving || !!recovery || !!draftError}>{busy ? "Saving…" : saveLabel}</ShadcnButton>
        <ShadcnButton type="submit" value="return" className="secondary-button" disabled={busy || uploading || draftSaving || !!recovery || !!draftError}>Save and return to {author ? "drafts" : collection}</ShadcnButton>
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
      <ShadcnButton id={id} type="button" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>
        {value ? `Change ${label}` : `Choose ${label}`}
      </ShadcnButton>
      {value && <ShadcnButton type="button" className="secondary-button" onClick={() => { onChange(""); setOpen(false); }}>Remove {label}</ShadcnButton>}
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
    <Route path="/admin/plugins/oss-cleanup" element={<AdminRoute><AdminOssCleanupRoute /></AdminRoute>} />
    <Route path="/admin/users" element={<AdminRoute><AdminUsersRoute /></AdminRoute>} />
    <Route path="/admin/wordpress-imports/attachments" element={<AdminRoute><AdminWordPressAttachmentsPage /></AdminRoute>} />
    <Route path="/admin/wordpress-imports" element={<AdminRoute><AdminWordPressImportsPage /></AdminRoute>} />
    <Route path="/admin/media/upload-history" element={<AdminRoute><AdminMediaUploadHistoryPage /></AdminRoute>} />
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
