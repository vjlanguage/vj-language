import { slugify } from "transliteration";
import type { TranslationKey } from "./i18n";
import { Direction } from "radix-ui";
import { Sheet, SheetClose, SheetContent, SheetHeader, SheetTitle, SheetTrigger } from "./components/ui/sheet";
import { AlertDialog, AlertDialogAction, AlertDialogCancel, AlertDialogContent, AlertDialogDescription, AlertDialogFooter, AlertDialogHeader, AlertDialogTitle, AlertDialogTrigger } from "./components/ui/alert-dialog";
import { mediaReferenceTarget } from "./mediaReferenceTarget";
import { localPublishTime, sqlitePublishTime } from "./publishTime";
import { contentFormFromItem, restoreContentDraft } from "./contentDraft";
import { DropdownMenu, DropdownMenuContent, DropdownMenuItem, DropdownMenuSeparator, DropdownMenuTrigger } from "./components/ui/dropdown-menu";
import { changedRevisionFields } from "./revisionComparison";
import { canRetryWordPressAttachment, wordpressAttachmentAccept, wordpressAttachmentExtension } from "./wordpressAttachment";
import { isValidAccountPassword } from "./accountPassword";
import { Collapsible, CollapsibleContent, CollapsibleTrigger } from "./components/ui/collapsible";
import { Field, FieldLabel, FieldLegend, FieldSet } from "./components/ui/field";
import { Label } from "./components/ui/label";
import { Table, TableCaption, TableHeader, TableBody, TableRow, TableHead, TableCell } from "./components/ui/table";
import { adminPageSizes, applyAdminListFilters, positivePage } from "./adminListQuery";
import { compareNavigationOrder, siteNavigation, type NavigationLink, type NavigationPage } from "./siteNavigation";
import { mergeSettingsDraft } from "./settingsDraft";
import { publicPageQuery, requestedPublicPage } from "./publicPagination";
import { Checkbox } from "./components/ui/checkbox";
import { NativeSelect, NativeSelectOption } from "./components/ui/native-select";
import { Textarea } from "./components/ui/textarea";
import { Button as ShadcnButton } from "./components/ui/button";
import { executeCommentModeration, moderationAction, moderationActions, moderationSelectionAfterResults, moderationSummary, type ModerationAction } from "./commentModeration";
import { ArrowDown, ArrowRight, Archive, BookOpen, Ellipsis, Eye, Hash, Heart, Layers, Menu, Rss, Share2, X } from "lucide-react";
import { Badge } from "./components/ui/badge";
import { Card } from "./components/ui/card";
import { Input } from "./components/ui/input";
import { DatePicker, DateTimePicker } from "./components/ui/date-picker";
import { useTranslation } from "react-i18next";
import type { TFunction } from "i18next";
import { ReaderLanguageMenu } from "./ReaderLanguageMenu";
import { ReaderSearch } from "./ReaderSearch";
import { shareArticle } from "./shareArticle";
import Landscape from "./Landscape";
import { AdminPluginControls } from "./AdminPluginControls";
import { errorMessage, StatusPanel } from "./StatusPanel";
import { Fragment, createContext, useCallback, useContext, useEffect, useId, useLayoutEffect, useMemo, useRef, useState, useSyncExternalStore, lazy, Suspense, type ReactNode } from "react";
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
  getPostEngagement,
  recordPostView,
  setPostLiked,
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
  type ContentBatchOutcome,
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
import { articleContent, type ArticleHeading, isUploadedMediaPath, PrivateHtml, SafeHtml } from "./safeHtml";
import "./styles.css";
import "./reader.css";

const MarkdownEditor = lazy(() => import("./MarkdownEditor"));

const SiteContext = createContext({ title: "VJ Blog", tagline: "", homeSlug: "", loading: false });
function useSiteTitle() { return useContext(SiteContext).title; }
function useDocumentTitle(title: string) { useEffect(() => { document.title = title; }, [title]); }
function isNotFound(reason: unknown) { return reason instanceof ApiError && reason.status === 404; }

function ErrorState({ error, fallback, retry }: { error: unknown; fallback: string; retry: () => void }) {
  const { t } = useTranslation();
  return <StatusPanel label={errorMessage(error, fallback)} tone="error"><ShadcnButton type="button" onClick={retry}>{t("retry")}</ShadcnButton></StatusPanel>;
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

function Pagination({ page, totalPages, createHref, label }: {
  page: number; totalPages: number; createHref: (page: number) => string; label?: string;
}) {
  const { t } = useTranslation();
  const { state } = useLocation();
  if (totalPages <= 1) return null;
  const firstNearby = Math.max(1, Math.min(page - 2, totalPages - 4));
  const nearby = Array.from({ length: Math.min(5, totalPages) }, (_, index) => firstNearby + index);
  const pages = [...new Set([1, ...nearby, totalPages])];
  return <nav className="pagination public-pagination" aria-label={label ?? t("pagination")}>
    {page > 1 ? <Link to={createHref(page - 1)} state={state}>{t("previousPage")}</Link> : <span aria-disabled="true">{t("previousPage")}</span>}
    <ul>
      {pages.map((target, index) => <li key={target}>
        {index > 0 && target - pages[index - 1] > 1 && <span aria-hidden="true">…</span>}
        {target === page
          ? <span aria-current="page" aria-label={t("pageOf", { page: target, total: totalPages })}>{target}</span>
          : <Link to={createHref(target)} state={state} aria-label={t("pageNumber", { page: target })}>{target}</Link>}
      </li>)}
    </ul>
    {page < totalPages ? <Link to={createHref(page + 1)} state={state}>{t("nextPage")}</Link> : <span aria-disabled="true">{t("nextPage")}</span>}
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
  "cover_storage_path" | "cover_alt_text" | "cover_mime_type" | "cover_intrinsic_width"> & Partial<Pick<PostSummary, "views" | "likes">>;

function ReaderTime({ value, language, className, includeTime = false }: {
  value: string; language?: string; className?: string; includeTime?: boolean;
}) {
  const normalized = value.replace(/ UTC$/, "Z").replace(" ", "T");
  const iso = normalized.length > 10 && !/(?:Z|[+-]\d{2}:?\d{2})$/.test(normalized)
    ? `${normalized}Z` : normalized;
  const date = new Date(iso);
  if (Number.isNaN(date.getTime())) return <time className={className}>{value}</time>;
  return <time className={className} dateTime={includeTime ? date.toISOString() : date.toISOString().slice(0, 10)}>
    {new Intl.DateTimeFormat(language, {
      dateStyle: "medium", timeZone: "UTC", ...(includeTime && { timeStyle: "long" }),
    }).format(date)}
  </time>;
}

function archivePeriodLabel(language: string | undefined, year: string, month?: string) {
  const date = new Date(`${year}-${month?.padStart(2, "0") ?? "01"}-01T00:00:00Z`);
  if (Number.isNaN(date.getTime())) return month ? `${year}-${month}` : year;
  return new Intl.DateTimeFormat(language, {
    year: "numeric", month: month ? "long" : undefined, timeZone: "UTC",
  }).format(date);
}

function PostCard({ post, preview = false, collection = "posts", priority = false }: { post: PostCardSummary; preview?: boolean; collection?: "posts" | "pages"; priority?: boolean }) {
  const { t, i18n } = useTranslation();
  const { pathname, search, state } = useLocation();
  const href = `/${collection}/${encodeURIComponent(post.slug)}`;
  const returnList = { pathname, search, directorySearch: state?.directorySearch, resultHref: href };
  const resultLink = useRef<HTMLAnchorElement>(null);
  const restored = state?.restoredResult;
  useEffect(() => {
    if (restored?.pathname === pathname && restored.search === search && restored.href === href) {
      resultLink.current?.focus({ preventScroll: true });
      resultLink.current?.scrollIntoView({ block: "center" });
    }
  }, [restored, pathname, search, href]);
  return <article><Card className="post-card reader-post-card">
    <ContentCover item={post} card priority={priority} />
    {post.published_at && <ReaderTime className="date" value={post.published_at} language={i18n.resolvedLanguage} />}
    <h2><Link ref={resultLink} to={href} state={preview ? undefined : { returnList }} target={preview ? "_blank" : undefined}
      rel={preview ? "noreferrer" : undefined}>{post.title}</Link></h2>
    {post.excerpt && <p>{post.excerpt}</p>}
    {collection === "posts" && <p className="reader-post-engagement">
      <span><Eye aria-hidden="true" />{t("viewCount", { number: post.views ?? "0" })}</span>
      <span><Heart aria-hidden="true" />{t("likeCount", { number: post.likes ?? "0" })}</span>
    </p>}
    {post.author_display_name && <p className="post-byline">{post.author_display_name}</p>}
  </Card></article>;
}

function PublicContentBackLink() {
  const { t } = useTranslation();
  const { state } = useLocation();
  const list = state?.returnList;
  if (!list || typeof list.pathname !== "string" || typeof list.search !== "string") {
    return <Link to="/posts">{t("allPosts")}</Link>;
  }
  return <Link to={{ pathname: list.pathname, search: list.search }}
    state={{ directorySearch: list.directorySearch, restoredResult: {
      pathname: list.pathname, search: list.search, href: list.resultHref,
    } }}>{t("backToResults")}</Link>;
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

function DisclosureButton({ children }: { children: ReactNode }) {
  return <CollapsibleTrigger asChild><ShadcnButton type="button" variant="outline">{children}</ShadcnButton></CollapsibleTrigger>;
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
    <CollapsibleTrigger asChild><ShadcnButton ref={trigger} variant="ghost">{label}</ShadcnButton></CollapsibleTrigger>
    <CollapsibleContent forceMount>{children}</CollapsibleContent>
  </Collapsible>;
}

const narrowHeaderQuery = "(max-width: 850px)";
function subscribeToHeaderWidth(onChange: () => void) {
  const media = window.matchMedia(narrowHeaderQuery);
  media.addEventListener("change", onChange);
  return () => media.removeEventListener("change", onChange);
}
function isNarrowHeader() { return window.matchMedia(narrowHeaderQuery).matches; }

function AppShell({ children }: { children: ReactNode }) {
  const narrowHeader = useSyncExternalStore(subscribeToHeaderWidth, isNarrowHeader);
  const { t, i18n } = useTranslation();
  const { pathname } = useLocation();
  const [adminMenuOpen, setAdminMenuOpen] = useState(false);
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
  useEffect(() => {
    setAdminMenuOpen(false);
  }, [pathname, narrowHeader, auth.status]);
  if (isAdmin) {
    const mobileMenu = narrowHeader && auth.status === "signedIn";
    const account = <>
      <Link to="/">{t("viewSite")}</Link>
      {!mobileMenu && <ReaderLanguageMenu />}
      {auth.user && <>
        <span>{auth.user.display_name || auth.user.username}</span>
        <ShadcnButton type="button" data-testid="admin-sign-out" onClick={() => void auth.signOut()}>{t("signOut")}</ShadcnButton>
      </>}
    </>;
    return (
      <SiteContext.Provider value={site}>
        <div className={auth.status === "signedIn" ? "cms-shell" : "cms-shell cms-signed-out"}>
          <aside className="cms-sidebar">
            <Link className="cms-brand" to="/admin">{site.title}</Link>
            {mobileMenu ? <div className="cms-mobile-actions">
              <ReaderLanguageMenu />
              <Sheet open={adminMenuOpen} onOpenChange={setAdminMenuOpen}>
                <SheetTrigger asChild>
                  <ShadcnButton type="button" variant="outline" size="icon-lg" className="cms-menu-trigger" aria-label={t("adminSections")}>
                    <Menu aria-hidden="true" />
                  </ShadcnButton>
                </SheetTrigger>
                <SheetContent side={i18n.dir() === "rtl" ? "left" : "right"} showCloseButton={false} aria-describedby={undefined} className="cms-mobile-menu">
                  <SheetHeader>
                    <SheetTitle>{t("adminSections")}</SheetTitle>
                    <SheetClose asChild>
                      <ShadcnButton type="button" variant="ghost" size="icon-lg" aria-label={t("closeAdminSections")}>
                        <X aria-hidden="true" />
                      </ShadcnButton>
                    </SheetClose>
                  </SheetHeader>
                  <AdminNavigation onNavigate={() => setAdminMenuOpen(false)} />
                  <div className="cms-mobile-account">{account}</div>
                </SheetContent>
              </Sheet>
            </div> : <>
              {auth.status === "signedIn" && <AdminNavigation />}
              <div className="cms-account">{account}</div>
            </>}
          </aside>
          <main id="main-content" className="cms-main">{children}</main>
        </div>
      </SiteContext.Provider>
    );
  }
  const headerNavigation = <SiteNavigation key="navigation" showArticles pages={navigation.data?.items} links={navigation.data?.links} />;
  const headerActions = <div key="actions" className="reader-header-actions">
    <ReaderSearch />
    <ReaderLanguageMenu />
  </div>;
  return <SiteContext.Provider value={site}>
    <div className={identity?.public_theme === "classic" ? "app-shell public-reader classic-theme" : "app-shell public-reader"}>
      <a href="#main-content" className="reader-skip">{t("skip")}</a>
      <header className="site-header">
        <Link className="brand" to="/">
          {isUploadedMediaPath(logo) && <img src={styledMediaImage(logo, "thumb")} alt={identity?.site_logo_alt_text ?? ""} width="32" height="32" style={{ objectFit: "contain", verticalAlign: "middle", marginInlineEnd: "0.5rem" }} />}
          {!isUploadedMediaPath(logo) && <BookOpen className="reader-brand-mark" size={32} aria-hidden="true" />}
          {site.title}
        </Link>
        {narrowHeader ? [headerActions, headerNavigation] : [headerNavigation, headerActions]}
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
  const { t } = useTranslation();
  const { homeSlug, loading } = useContext(SiteContext);
  if (loading) return <section className="content-column"><StatusPanel label={t("loading")} busy /></section>;
  return homeSlug ? <StaticPage slug={homeSlug} homepage /> : <ArticleIndex />;
}

function ArticleGrid({ posts, showHero }: { posts: PostSummary[]; showHero: boolean }) {
  const grid = useRef<HTMLDivElement>(null);
  useLayoutEffect(() => {
    const list = grid.current;
    if (!list || typeof ResizeObserver === "undefined") return;
    // Measure natural card heights so font and image changes also repack the columns.
    const observer = new ResizeObserver(entries => {
      for (const entry of entries) {
        const item = entry.target as HTMLElement;
        item.style.gridRowEnd = `span ${Math.ceil(entry.borderBoxSize[0].blockSize / 4)}`;
      }
      list.style.gridAutoRows = "4px";
    });
    for (const item of list.children) observer.observe(item, { box: "border-box" });
    return () => observer.disconnect();
  }, [posts]);
  return <div ref={grid} className="post-list reader-grid">
    {posts.map((post, index) => <PostCard key={post.slug} post={post} priority={!showHero && index === 0} />)}
  </div>;
}

function ArticleIndex() {
  const { t } = useTranslation();
  const { title: siteTitle, tagline } = useContext(SiteContext);
  const { pathname } = useLocation();
  const [params] = useSearchParams();
  const page = requestedPublicPage(params);
  const resource = useResource(() => listPosts(page), `posts:${page}`);
  const explore = useRef<HTMLElement>(null);
  useLayoutEffect(() => {
    const bar = explore.current;
    const shell = bar?.closest<HTMLElement>(".public-reader");
    const header = shell?.querySelector<HTMLElement>(".site-header");
    if (!bar || !shell || !header || typeof ResizeObserver === "undefined") return;
    const measure = () => {
      shell.style.setProperty("--header-height", `${header.offsetHeight}px`);
      shell.style.setProperty("--explore-height", `${bar.offsetHeight}px`);
    };
    measure();
    const observer = new ResizeObserver(measure);
    observer.observe(header, { box: "border-box" });
    observer.observe(bar, { box: "border-box" });
    return () => {
      observer.disconnect();
      shell.style.removeProperty("--header-height");
      shell.style.removeProperty("--explore-height");
    };
  }, []);
  const showHero = pathname === "/" && page === 1;
  useDocumentTitle(pathname === "/" ? siteTitle : `${t("articles")} · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  return <section className="content-column blog-index reader-index">
    {showHero ? <div className="reader-hero">
      <Landscape />
      <div className="reader-hero-copy">
        <h1>{siteTitle}</h1>
        {tagline && <p>{tagline}</p>}
        <ShadcnButton asChild><a href="#latest-articles">{t("readLatest")} <ArrowDown size={17} aria-hidden="true" /></a></ShadcnButton>
      </div>
    </div> : <h1>{t("articles")}</h1>}
    <nav ref={explore} className="reader-explore" aria-label={t("exploreBlog")}>
      {([{ name: t("archive"), target: "/archive", icon: Archive },
        { name: t("categories"), target: "/categories", icon: Layers },
        { name: t("tags"), target: "/tags", icon: Hash }]).map(({ name, target, icon: Icon }) =>
        <ShadcnButton asChild variant="outline" key={target}><Link to={target}><Icon size={17} aria-hidden="true" />{name}<ArrowRight size={15} aria-hidden="true" /></Link></ShadcnButton>)}
    </nav>
    <div className="reader-section-heading"><h2 id="latest-articles">{t("latest")}</h2>
      {resource.data && Number(resource.data.total_pages) > 1 && <span>{t("pageOf", { page: resource.data.page, total: resource.data.total_pages })}</span>}
    </div>
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {!resource.loading && resource.error !== null && <ReaderLoadError retry={resource.retry} />}
    {!resource.loading && !resource.error && resource.data?.items.length === 0 && <StatusPanel label={t("noPublishedArticles")} />}
    {!resource.loading && !resource.error && resource.data && resource.data.items.length > 0 && <>
      <ArticleGrid posts={resource.data.items} showHero={showHero} />
      <Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={pageHref} />
    </>}
  </section>;
}

function CommentBody({ comment }: { comment: PublicComment }) {
  const { t, i18n } = useTranslation();
  const { pathname, search, state } = useLocation();
  return <div id={`comment-${comment.id}`} className="comment-body" tabIndex={-1}>
    <strong>{comment.author_name}</strong>{" "}
    <Link to={{ pathname, search, hash: `#comment-${comment.id}` }} state={state}
      aria-label={t("commentLink", { name: comment.author_name })}>
      <ReaderTime value={comment.created_at} language={i18n.resolvedLanguage} includeTime />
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
  const section = useRef<HTMLElement>(null);
  const [name, setName] = useState("");
  const [body, setBody] = useState("");
  const [replyTo, setReplyTo] = useState<PublicComment | null>(null);
  const [submitting, setSubmitting] = useState(false);
  const [submitError, setSubmitError] = useState<"" | "discussionUnavailable" | "commentRateLimited" | "commentSubmitFailed">("");
  const [submitted, setSubmitted] = useState(false);
  const accepting = data?.accepting_comments === "1";
  const pageHref = usePublicPageLinks(data?.page, "comments_page", "#comments");
  useEffect(() => {
    if (!data || !/^#comment(?:s|-\d+)$/.test(hash)) return;
    const target = hash === "#comments" ? section.current : section.current?.querySelector<HTMLElement>(hash);
    target?.focus({ preventScroll: true });
    target?.scrollIntoView();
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
      const code = reason instanceof ApiError ? reason.code : "";
      if (code === "discussion_unavailable") setSubmitError("discussionUnavailable");
      else if (code === "rate_limited") setSubmitError("commentRateLimited");
      else setSubmitError("commentSubmitFailed");
    } finally {
      setSubmitting(false);
    }
  }
  return <section id="comments" ref={section} tabIndex={-1} aria-label={t("comments")} className="post-comments">
    <h2>{t("comments")}</h2>
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <StatusPanel label={t("commentsLoadFailed")} tone="error">
      <ShadcnButton type="button" onClick={resource.retry}>{t("retry")}</ShadcnButton>
    </StatusPanel>}
    {data && !accepting && <p className="reader-discussion-note">{t("closed")}</p>}
    {data && accepting && data.items.length === 0 && <p className="reader-discussion-note">{t("empty")}</p>}
    <ol>{data?.items.map((thread) => <li key={thread.id}>
      <CommentBody comment={thread} />
      {accepting && <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={submitting} onClick={() => {
        setReplyTo(thread);
        document.getElementById("comment-name")?.focus();
      }}>{t("reply")}</ShadcnButton>}
      {thread.replies.length > 0 && <ol>{thread.replies.map((reply) => <li key={reply.id}><CommentBody comment={reply} /></li>)}</ol>}
    </li>)}</ol>
    {data && <Pagination page={Number(data.page)} totalPages={Number(data.total_pages)} createHref={pageHref} label={t("commentPages")} />}
    {accepting && <form className="admin-form reader-comment-form" aria-label={t("leaveComment")} onSubmit={(event) => {
      event.preventDefault();
      if (!submitting) void submit(event.currentTarget);
    }}>
      <h3>{replyTo ? t("replyTo", { name: replyTo.author_name }) : t("leaveComment")}</h3>
      {replyTo && <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={submitting} onClick={() => setReplyTo(null)}>{t("cancelReply")}</ShadcnButton>}
      <p>{t("moderation")}</p>
      <div hidden><Label htmlFor="comment-website">Leave blank</Label>
        <Input id="comment-website" name="website" tabIndex={-1} autoComplete="off" />
      </div>
      <Label htmlFor="comment-name">{t("name")}</Label><Input id="comment-name" name="author_name" value={name} onChange={(event) => setName(event.target.value)} maxLength={80} required disabled={submitting} />
      <Label htmlFor="comment-text">{t("comment")}</Label><Textarea id="comment-text" name="body" value={body} onChange={(event) => setBody(event.target.value)} maxLength={4000} rows={4} required disabled={submitting} />
      {submitError && <StatusPanel label={t(submitError)} tone="error" />}
      {submitted && <StatusPanel label={t("pending")} />}
      <ShadcnButton type="submit" disabled={submitting}>{submitting ? t("submitting") : t("submit")}</ShadcnButton>
    </form>}
  </section>;
}

function FormerContentAddress({ collection, slug }: { collection: "posts" | "pages"; slug: string }) {
  const { t } = useTranslation();
  const { search, hash, state } = useLocation();
  const redirect = useResource(() => getContentRedirect(collection, slug), `${collection}:${slug}`);
  if (redirect.loading) return <StatusPanel label={t("loading")} busy />;
  if (redirect.error !== null && !isNotFound(redirect.error)) {
    return <ReaderLoadError retry={redirect.retry} />;
  }
  if (!redirect.data?.slug || `${redirect.data.kind}s` !== collection || redirect.data.slug === slug) return <NotFoundPage />;
  return <Navigate replace to={{ pathname: `/${collection}/${encodeURIComponent(redirect.data.slug)}`, search, hash }} state={state} />;
}

function BodyPagination({ content }: { content: { body_page?: string; body_total_pages?: string } }) {
  const { t } = useTranslation();
  const { pathname } = useLocation();
  const [params] = useSearchParams();
  return <Pagination page={Number(content.body_page ?? 1)} totalPages={Number(content.body_total_pages ?? 1)}
    label={t("contentPages")} createHref={(page) => {
      const query = new URLSearchParams(params);
      query.delete("body_page");
      if (page > 1) query.set("body_page", String(page));
      const search = query.toString();
      return `${pathname}${search ? `?${search}` : ""}`;
    }} />;
}

function isMissingBodyPage(error: unknown) {
  return error instanceof ApiError && error.code === "body_page_not_found";
}

function useBodyPageScroll(slug: string, page: string | undefined) {
  const previous = useRef<{ slug: string; page: string }>(undefined);
  const { hash } = useLocation();
  useLayoutEffect(() => {
    if (page === undefined) return;
    const prior = previous.current;
    previous.current = { slug, page };
    const body = document.getElementById("content-body");
    if (hash) {
      let id: string;
      try {
        id = decodeURIComponent(hash.slice(1));
      } catch {
        return;
      }
      const target = document.getElementById(id);
      if (target && body?.contains(target)) {
        target.scrollIntoView();
        if (document.fonts?.status === "loading") {
          // Late font metrics can reflow paragraphs above the selected heading.
          let active = true;
          const position = window.scrollY;
          void document.fonts.ready.then(() => {
            if (active && Math.abs(window.scrollY - position) < 24) target.scrollIntoView();
          });
          return () => { active = false; };
        }
      }
    } else if (prior?.slug === slug && prior.page !== page) {
      body?.scrollIntoView();
    }
  }, [slug, page, hash]);
}

function ArticleOutline({ headings }: { headings: ArticleHeading[] }) {
  const { t } = useTranslation();
  const { pathname, search, state } = useLocation();
  if (headings.length < 2) return null;
  return <nav className="reader-outline" aria-label={t("articleOutline")}>
    <h2>{t("inThisArticle")}</h2>
    <ul>{headings.map(({ id, title, nested }) =>
      <li key={id} className={nested ? "reader-outline-nested" : undefined}><Link to={{ pathname, search, hash: `#${encodeURIComponent(id)}` }} state={state}
        onClick={() => document.getElementById(id)?.scrollIntoView({ block: "start" })}>{title}</Link></li>)}</ul>
  </nav>;
}

function PostPage() {
  const { t, i18n } = useTranslation();
  const { pathname, search, state } = useLocation();
  const { slug = "" } = useParams();
  const [params] = useSearchParams();
  const bodyPages = params.getAll("body_page");
  const siteTitle = useSiteTitle(); const resource = useResource(() => getPost(slug, bodyPages), JSON.stringify(["post", slug, bodyPages])); useDocumentTitle(resource.data?.post.title ? `${resource.data.post.title} · ${siteTitle}` : `${t("articles")} · ${siteTitle}`);
  const post = resource.data?.post;
  const content = useMemo(() => post && articleContent(post.body_html, post.body_image_widths), [post]);
  useBodyPageScroll(slug, resource.loading ? undefined : String(resource.data?.post.body_page ?? 1));
  if (resource.loading) return <section className="content-column"><StatusPanel label={t("loading")} busy /></section>;
  if (isMissingBodyPage(resource.error)) return <NotFoundPage />;
  if (resource.error && isNotFound(resource.error)) return <FormerContentAddress collection="posts" slug={slug} />;
  if (resource.error) return <section className="content-column"><ReaderLoadError retry={resource.retry} /><Link to="/posts">{t("backToPosts")}</Link></section>;
  if (!post || !content) return <NotFoundPage />;
  const { headings, body } = content;
  return <article className="content-column post-detail"><PublicContentBackLink />{post.published_at && <p className="date"><ReaderTime value={post.published_at} language={i18n.resolvedLanguage} /></p>}<h1>{post.title}</h1>
    {post.author_display_name && <p className="post-byline">{t("byAuthor", { name: post.author_display_name })}</p>}
    <PostEngagementActions slug={post.slug} title={post.title} views={post.views} likes={post.likes} />
    <Link className="reader-discussion-jump" to={{ pathname, search, hash: "#comments" }} state={state}>{t("comments")}</Link>
    {post.excerpt && <p className="lede">{post.excerpt}</p>}<ContentCover item={post} /><ArticleOutline headings={headings} /><div id="content-body">{body}</div><BodyPagination content={post} />
    {(post.categories.length > 0 || post.tags.length > 0) && <nav className="article-taxonomy" aria-label={t("articleTaxonomy")}>
      {post.categories.map((term) => <Link key={term.id} to={`/categories/${encodeURIComponent(term.slug)}`}><Badge>{term.name}</Badge></Link>)}
      {post.tags.map((term) => <Link key={term.id} to={`/tags/${encodeURIComponent(term.slug)}`}><Badge>#{term.name}</Badge></Link>)}
    </nav>}
    <PostComments key={post.slug} slug={post.slug} />
  </article>;
}

function PostEngagementActions({ slug, title, views, likes }: { slug: string; title: string; views: string; likes: string }) {
  const { t } = useTranslation();
  const [engagement, setEngagement] = useState({ views, likes, liked_by_visitor: false });
  const [pending, setPending] = useState(false);
  const [copied, setCopied] = useState(false);
  const [error, setError] = useState(false);
  useEffect(() => {
    let current = true;
    void recordPostView(slug).then((value) => { if (current) setEngagement(value); })
      .catch(() => getPostEngagement(slug).then((value) => { if (current) setEngagement(value); }).catch(() => undefined));
    return () => { current = false; };
  }, [slug]);
  const toggleLike = async () => {
    if (pending) return;
    setPending(true);
    setError(false);
    try { setEngagement(await setPostLiked(slug, !engagement.liked_by_visitor)); }
    catch { setError(true); }
    finally { setPending(false); }
  };
  const share = async () => {
    setError(false);
    try {
      setCopied(await shareArticle(title, window.location.href) === "copied");
    } catch { setError(true); }
  };
  return <div className="reader-engagement" aria-label={t("articleEngagement")}>
    <span className="reader-engagement-count"><Eye aria-hidden="true" />{t("viewCount", { number: engagement.views })}</span>
    <ShadcnButton variant="outline" type="button" className="reader-engagement-action" aria-pressed={engagement.liked_by_visitor} disabled={pending}
      onClick={() => void toggleLike()}><Heart aria-hidden="true" fill={engagement.liked_by_visitor ? "currentColor" : "none"} />{t("likeCount", { number: engagement.likes })}</ShadcnButton>
    <ShadcnButton variant="outline" type="button" className="reader-engagement-action" onClick={() => void share()}><Share2 aria-hidden="true" />{copied ? t("linkCopied") : t("shareArticle")}</ShadcnButton>
    {error && <span role="status">{t("engagementError")}</span>}
  </div>;
}

function PagePage() {
  const { slug = "" } = useParams();
  return <StaticPage slug={slug} />;
}

function StaticPage({ slug, homepage = false }: { slug: string; homepage?: boolean }) {
  const { t } = useTranslation();
  const [params] = useSearchParams();
  const bodyPages = params.getAll("body_page");
  const siteTitle = useSiteTitle(); const resource = useResource(() => getPage(slug, bodyPages), JSON.stringify(["page", slug, bodyPages])); useDocumentTitle(resource.data?.page.title ? `${resource.data.page.title} · ${siteTitle}` : `${t("page")} · ${siteTitle}`);
  useBodyPageScroll(slug, resource.loading ? undefined : resource.data?.page.body_page);
  if (resource.loading) return <section className="content-column"><StatusPanel label={t("loading")} busy /></section>;
  if (isMissingBodyPage(resource.error)) return <NotFoundPage />;
  if (resource.error && isNotFound(resource.error)) return homepage ? <ArticleIndex /> : <FormerContentAddress collection="pages" slug={slug} />;
  if (resource.error) return <section className="content-column"><ReaderLoadError retry={resource.retry} /></section>;
  if (!resource.data) return <NotFoundPage />;
  const page = resource.data.page;
  return <article className="content-column post-detail">{homepage ? <Link to="/posts">{t("allPosts")}</Link> : <PublicContentBackLink />}{!homepage && <p className="eyebrow">{t("page")}</p>}<h1>{page.title}</h1><p className="lede">{page.excerpt}</p><ContentCover item={page} /><div id="content-body"><SafeHtml html={page.body_html} imageWidths={page.body_image_widths} /></div><BodyPagination content={page} /></article>;
}

function SearchPage() {
  const { t } = useTranslation();
  const siteTitle = useSiteTitle();
  const [params] = useSearchParams();
  const query = (params.get("q") ?? "").trim();
  const requestedKind = params.get("kind");
  const kind = requestedKind === "post" || requestedKind === "page" ? requestedKind : "";
  const page = requestedPublicPage(params);
  const resource = useResource(() => searchPosts(query, page, kind), JSON.stringify(["search", query, page, kind]), !!query);
  useDocumentTitle(query ? `${t("search")}: ${query} · ${siteTitle}` : `${t("search")} · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  return <section className="content-column"><p className="eyebrow">{t("search")}</p><h1>{t("searchTitle")}</h1><SearchForm key={JSON.stringify([query, kind])} initialQuery={query} kind={kind} />{!query && <StatusPanel label={t("searchPrompt")} detail={t("searchScope")} />}{query && resource.loading && <StatusPanel label={t("searching")} busy />}{query && !resource.loading && resource.error !== null && <StatusPanel label={t("searchFailed")} tone="error"><ShadcnButton type="button" onClick={resource.retry}>{t("retry")}</ShadcnButton></StatusPanel>}{query && !resource.loading && !resource.error && resource.data?.items.length === 0 && <StatusPanel label={t("noSearchMatches")} detail={t("noSearchMatchesFor", { query })} />}{query && !resource.loading && !resource.error && resource.data && resource.data.items.length > 0 && <><p className="result-count">{t("searchResultsFor", { query: resource.data.query })}</p><div className="post-list">{resource.data.items.map((post) => <PostCard key={`${post.kind}:${post.id}`} post={post} collection={post.kind === "page" ? "pages" : "posts"} />)}</div><Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={pageHref} /></>}</section>;
}
function SearchForm({ initialQuery, kind }: { initialQuery: string; kind: "" | "post" | "page" }) {
  const { t } = useTranslation();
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
    <Label htmlFor="search-query">{t("searchLabel")}</Label>
    <div className="search-controls">
      <Input id="search-query" name="q" type="search" defaultValue={initialQuery} placeholder={t("searchPlaceholder")} />
      <Label>{t("contentType")} <NativeSelect name="kind" defaultValue={kind}>
        <NativeSelectOption value="">{t("allContent")}</NativeSelectOption>
        <NativeSelectOption value="post">{t("articles")}</NativeSelectOption>
        <NativeSelectOption value="page">{t("pages")}</NativeSelectOption>
      </NativeSelect></Label>
      <ShadcnButton type="submit">{t("search")}</ShadcnButton>
    </div>
  </form>;
}

function ReaderLoadError({ retry }: { retry: () => void }) {
  const { t } = useTranslation();
  return <StatusPanel label={t("readerLoadFailed")} tone="error">
    <ShadcnButton type="button" onClick={retry}>{t("retry")}</ShadcnButton>
  </StatusPanel>;
}

function TaxonomyPage({ kind }: { kind: "categories" | "tags" }) {
  const { t } = useTranslation();
  const { search } = useLocation();
  const title = t(kind);
  const siteTitle = useSiteTitle();
  const [params] = useSearchParams();
  const page = requestedPublicPage(params);
  const resource = useResource(() => getTaxonomyDirectory(kind, page), `${kind}:${page}`);
  useDocumentTitle(`${title} · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  return <section className="content-column">
    <h1>{title}</h1>
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ReaderLoadError retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={t(kind === "categories" ? "noCategories" : "noTags")} />}
    {resource.data && <>
      <div className="taxonomy-list">{resource.data.items.map((item) => <article className="taxonomy-card" key={item.slug}>
        <h2><Link to={`/${kind}/${encodeURIComponent(item.slug)}`} state={{ directorySearch: search }}>{item.name}</Link></h2>
        {item.description && <p>{item.description}</p>}
        {item.public_post_count !== undefined && <span>{t("publicPostCount", { number: item.public_post_count })}</span>}
      </article>)}</div>
      <Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)}
        createHref={pageHref} />
    </>}
  </section>;
}

function TaxonomyTermPage({ kind }: { kind: "categories" | "tags" }) {
  const { t } = useTranslation();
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
    <Link to={{ pathname: `/${kind}`, search: state?.directorySearch ?? "" }}>{t(kind)}</Link>
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ReaderLoadError retry={resource.retry} />}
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
  const { t, i18n } = useTranslation();
  const { search } = useLocation();
  const siteTitle = useSiteTitle();
  const [params] = useSearchParams();
  const page = requestedPublicPage(params);
  const resource = useResource(() => getArchive(page), `archive:${page}`);
  useDocumentTitle(`${t("archive")} · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  return <section className="content-column">
    <h1>{t("browseByDate")}</h1>
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ReaderLoadError retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={t("emptyArchive")} />}
    {resource.data && <>
      <div className="archive-list">{resource.data.items.map((period) => <article className="archive-card" key={`${period.year}-${period.month}`}>
        <Link to={`/archive/${period.year}/${period.month}`} state={{ directorySearch: search }}><strong>{archivePeriodLabel(i18n.resolvedLanguage, period.year, period.month)}</strong><span>{t("publicPostCount", { number: period.post_count })}</span></Link>
      </article>)}</div>
      <Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)}
        createHref={pageHref} />
    </>}
  </section>;
}

function ArchivePeriodPage() {
  const { t, i18n } = useTranslation();
  const { state } = useLocation();
  const { year = "", month } = useParams(); const siteTitle = useSiteTitle(); const [params] = useSearchParams(); const page = requestedPublicPage(params); const resource = useResource<ArchivePayload>(() => month ? getArchiveMonth(year, month, page) : getArchiveYear(year, page), `archive:${year}:${month ?? "year"}:${page}`);
  const periodLabel = archivePeriodLabel(i18n.resolvedLanguage, year, month);
  useDocumentTitle(`${periodLabel} · ${t("archive")} · ${siteTitle}`);
  const pageHref = usePublicPageLinks(resource.data?.page);
  if (resource.loading) return <section className="content-column"><StatusPanel label={t("loading")} busy /></section>;
  if (resource.error && isNotFound(resource.error)) return <NotFoundPage />;
  if (resource.error) return <section className="content-column"><ReaderLoadError retry={resource.retry} /></section>;
  if (!resource.data) return <NotFoundPage />;
  return <section className="content-column"><Link to={{ pathname: "/archive", search: state?.directorySearch ?? "" }}>{t("fullArchive")}</Link><p className="eyebrow">{t("archive")}</p><h1>{periodLabel}</h1>{resource.data.items.length === 0 ? <StatusPanel label={t("emptyArchivePeriod")} /> : <div className="post-list">{resource.data.items.map((post) => <PostCard key={post.id} post={post} />)}</div>}<Pagination page={Number(resource.data.page)} totalPages={Number(resource.data.total_pages)} createHref={pageHref} /></section>;
}

function NotFoundPage() {
  const { t } = useTranslation();
  const siteTitle = useSiteTitle();
  useDocumentTitle(`${t("notFoundTitle")} · ${siteTitle}`);
  return <section className="content-column status-page">
    <p className="eyebrow">404</p>
    <h1>{t("notFoundHeading")}</h1>
    <p className="lede">{t("notFoundDetail")}</p>
    <ShadcnButton asChild><Link to="/posts">{t("backToPosts")}</Link></ShadcnButton>
  </section>;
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
  const { t } = useTranslation();
  const auth = useAuth();
  const { state } = useLocation();
  const navigate = useNavigate();
  const destination = typeof state?.returnTo === "string" && /^\/admin(?:[/?#]|$)/.test(state.returnTo)
    ? state.returnTo : "/admin/posts";
  const [username, setUsername] = useState("");
  const [password, setPassword] = useState("");
  const [error, setError] = useState<"" | "invalidCredentials" | "signInFailed" | "signInIpBlocked">("");
  const [busy, setBusy] = useState(false);
  useDocumentTitle(t("adminLogin"));

  if (auth.status === "loading") return <StatusPanel label={t("checkingSession")} busy />;
  if (auth.status === "signedIn") return <Navigate to={destination} replace />;
  if (auth.status === "unavailable") return <ErrorState error={auth.error} fallback="Unable to check the admin session." retry={() => void auth.refresh()} />;
  return (
    <section className="content-column admin-page">
      <h1>{t("signInHeading")}</h1>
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
          const code = reason instanceof ApiError ? reason.code : "";
          setError(code === "login_ip_blocked" ? "signInIpBlocked" : code === "invalid_credentials" ? "invalidCredentials" : "signInFailed");
        } finally {
          setBusy(false);
        }
      }}>
        <Label htmlFor="admin-username">{t("username")}</Label>
        <Input id="admin-username" value={username} onChange={(event) => setUsername(event.target.value)} autoComplete="username" required />
        <Label htmlFor="admin-password">{t("password")}</Label>
        <Input id="admin-password" type="password" value={password} onChange={(event) => setPassword(event.target.value)} autoComplete="current-password" required />
        {error && <StatusPanel label={t(error)} tone="error" />}
        <ShadcnButton type="submit" data-testid="admin-sign-in" disabled={busy}>{busy ? t("signingIn") : t("signIn")}</ShadcnButton>
      </form>
    </section>
  );
}

function AdminRoute({ children }: { children: ReactNode }) {
  const auth = useAuth();
  const { pathname, search, hash } = useLocation();
  if (auth.status === "loading") return <StatusPanel label="Checking admin session…" busy />;
  if (auth.status === "unavailable") return <ErrorState error={auth.error} fallback="Unable to check the admin session." retry={() => void auth.refresh()} />;
  if (auth.status === "signedOut") return <Navigate to="/admin/login" replace state={{ returnTo: `${pathname}${search}${hash}` }} />;
  if (auth.user?.role === "author" && !/^\/admin\/posts(?:\/(?:new|[0-9]+(?:\/(?:review-history|revisions))?))?$/.test(pathname)) return <Navigate to="/admin/posts" replace />;
  return <>{auth.error !== null && <ErrorState error={auth.error} fallback="Unable to complete the session request." retry={() => void auth.refresh()} />}{children}</>;
}

type AdminCollection = Parameters<typeof listAdminCollection>[0];
type ListFilter = { name: string; label: string; options: readonly (readonly [string, string])[] };

const publicationStatuses = [
  ["", "allPublicationStatuses"], ["draft", "draftStatus"], ["published", "publishedStatus"],
] as const;
function visibilityFilter(t: TFunction): ListFilter {
  return { name: "visibility", label: t("visibility"), options: [
    ["", t("allVisibility")], ["public", t("publicVisibility")], ["private", t("privateVisibility")],
  ] };
}
const postStatuses = [...publicationStatuses, ["scheduled", "scheduledStatus"], ["archived", "archivedStatus"], ["trash", "trashStatus"]] as const;
const publicationStatusLabels = new Map<string, string>(postStatuses);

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

const filterDateLabels = {
  published: ["publishedDateFrom", "publishedDateThrough"],
  uploaded: ["uploadedDateFrom", "uploadedDateThrough"],
  recorded: ["recordedDateFrom", "recordedDateThrough"],
} as const;

function AdminListFilters({ query, apply, filters, dateField, taxonomy = false, postFilter = false }: {
  query: URLSearchParams;
  apply: (form: HTMLFormElement) => Promise<void>;
  filters: readonly ListFilter[];
  dateField?: keyof typeof filterDateLabels;
  taxonomy?: boolean;
  postFilter?: boolean;
}) {
  const { t } = useTranslation();
  const filterId = useId();
  const [applying, setApplying] = useState(false);
  const [applyError, setApplyError] = useState(false);
  const [dateFrom, setDateFrom] = useState(query.get(`${dateField}_from`) ?? "");
  const [dateThrough, setDateThrough] = useState(query.get(`${dateField}_through`) ?? "");
  const key = JSON.stringify(["q", "page_size", "category_id", "tag_id", "author_id", "post_id", `${dateField}_from`, `${dateField}_through`, ...filters.map(({ name }) => name)].map((name) => query.get(name)));
  useEffect(() => {
    setDateFrom(query.get(`${dateField}_from`) ?? "");
    setDateThrough(query.get(`${dateField}_through`) ?? "");
  }, [key]);
  return <form className="cms-filters" key={key} onSubmit={(event) => {
    event.preventDefault();
    if (applying) return;
    setApplying(true);
    setApplyError(false);
    void apply(event.currentTarget)
      .catch(() => setApplyError(true))
      .finally(() => setApplying(false));
  }}>
    <Field className="cms-filter-field"><FieldLabel htmlFor={`${filterId}-search`}>{t("search")}</FieldLabel>
      <Input id={`${filterId}-search`} type="search" name="q" defaultValue={query.get("q") ?? ""} />
    </Field>
    {filters.map(({ name, label, options }) =>
      <Field key={name} className="cms-filter-field"><FieldLabel htmlFor={`${filterId}-${name}`}>{label}</FieldLabel>
        <NativeSelect id={`${filterId}-${name}`} name={name} defaultValue={query.get(name) ?? ""}>
        {options.map(([value, text]) => <NativeSelectOption key={value} value={value}>{text}</NativeSelectOption>)}
      </NativeSelect></Field>,
    )}
    {postFilter && <Field className="cms-filter-field"><FieldLabel htmlFor={`${filterId}-post-id`}>{t("postId")}</FieldLabel>
      <Input id={`${filterId}-post-id`} name="post_id" inputMode="numeric" pattern="[0-9]+" defaultValue={query.get("post_id") ?? ""} />
    </Field>}
    {dateField && <>
      <Field className="cms-filter-field"><FieldLabel htmlFor={`${filterId}-${dateField}-from`}>{t(filterDateLabels[dateField][0])}</FieldLabel>
        <DatePicker id={`${filterId}-${dateField}-from`} name={`${dateField}_from`} label={t(filterDateLabels[dateField][0])} value={dateFrom} onChange={setDateFrom} />
      </Field>
      <Field className="cms-filter-field"><FieldLabel htmlFor={`${filterId}-${dateField}-through`}>{t(filterDateLabels[dateField][1])}</FieldLabel>
        <DatePicker id={`${filterId}-${dateField}-through`} name={`${dateField}_through`} label={t(filterDateLabels[dateField][1])} value={dateThrough} onChange={setDateThrough} />
      </Field>
    </>}
    {taxonomy && <>
      <AdminTermFilter collection="categories" field="category_id" value={query.get("category_id")} />
      <AdminTermFilter collection="tags" field="tag_id" value={query.get("tag_id")} />
      <AdminAuthorFilter value={query.get("author_id")} />
    </>}
    <Field className="cms-filter-field"><FieldLabel htmlFor={`${filterId}-page-size`}>{t("itemsPerPage")}</FieldLabel>
      <NativeSelect id={`${filterId}-page-size`} name="page_size" defaultValue={query.get("page_size") ?? "20"}>
      {adminPageSizes.map((size) => <NativeSelectOption key={size} value={size}>{size}</NativeSelectOption>)}
    </NativeSelect></Field>
    <ShadcnButton type="submit" disabled={applying}>{t("filter")}</ShadcnButton>
    {applyError && <StatusPanel label={t("pageSizeSaveFailed")} tone="error" />}
  </form>;
}

function AdminAuthorFilter({ value, assignable = false }: { value: string | null; assignable?: boolean }) {
  const { t } = useTranslation();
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
    <FieldLegend>{t("author")}</FieldLegend>
    <Input type="hidden" name="author_id" value={authorId} />
    {authorId && <p>
      {authorId === "unassigned" ? t("unassigned") : author ? author.display_name || author.username : `#${authorId}`}
      {" "}<ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => setAuthorId("")}>{t("clearAuthor")}</ShadcnButton>
    </p>}
    <ShadcnButton type="button" variant="outline" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>{t("findAuthor")}</ShadcnButton>
    {open && <div>
      <Label>{t("searchAuthors")} <Input type="search" value={input} onChange={(event) => setInput(event.target.value)}
        onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            applySearch();
          }
        }} /></Label>
      <ShadcnButton type="button" onClick={applySearch}>{t("searchAuthors")}</ShadcnButton>
      <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => { setAuthorId("unassigned"); setOpen(false); }}>{t("unassigned")}</ShadcnButton>
      {results.loading && <StatusPanel label={t("loading")} busy />}
      {results.error !== null && <ReaderLoadError retry={results.retry} />}
      {data?.items.length === 0 && <p>{t("noAuthors")}</p>}
      {data?.items.map((item) => <ShadcnButton type="button" key={item.id} variant="outline" className="secondary-button" onClick={() => {
        setAuthorId(item.id);
        setOpen(false);
      }}>{item.display_name ? `${item.display_name} (@${item.username})` : item.username}</ShadcnButton>)}
      {totalPages > 1 && <nav aria-label={t("pickerPages", { label: t("author") })} className="pagination">
        <ShadcnButton type="button" disabled={page <= 1} onClick={() => setSearch({ ...search, page: page - 1 })}>{t("previousPage")}</ShadcnButton>
        <span>{t("pageOf", { page, total: totalPages })}</span>
        <ShadcnButton type="button" disabled={page >= totalPages} onClick={() => setSearch({ ...search, page: page + 1 })}>{t("nextPage")}</ShadcnButton>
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
  const { t } = useTranslation();
  const active = query.get("status") ?? "";
  const all = Object.entries(counts ?? {}).reduce((total, [status, count]) =>
    status === "trash" ? total : total + Number(count), 0);
  return <nav className="admin-status-views" aria-label={t("publicationStatus")}>
    {statuses.map(([status, label]) => {
      const next = new URLSearchParams(query);
      next.delete("page");
      if (status) next.set("status", status);
      else next.delete("status");
      const count = status ? counts?.[status] ?? "0" : all;
      return <Link key={status} to={`?${next}`} aria-current={active === status ? "page" : undefined}
        >{t(label)}{counts && ` (${count})`}</Link>;
    })}
  </nav>;
}

function AdminListPager({ data, createHref }: {
  data: ListPage<unknown>;
  createHref: (page: number) => string;
}) {
  const { t } = useTranslation();
  const navigate = useNavigate();
  const { state } = useLocation();
  const page = Number(data.page);
  const totalPages = Number(data.total_pages);
  return <nav className="pagination admin-list-pager" aria-label={t("listPagination")}>
    <span>{t("resultsCount", { number: data.total_items })}</span>
    {totalPages > 1 && <>
      {page > 1 ? <>
        <Link to={createHref(1)} state={state}>{t("firstPage")}</Link>
        <Link to={createHref(page - 1)} state={state}>{t("previousPage")}</Link>
      </> : <>
        <span aria-disabled="true">{t("firstPage")}</span>
        <span aria-disabled="true">{t("previousPage")}</span>
      </>}
      <form key={page} onSubmit={(event) => {
        event.preventDefault();
        const target = Number(new FormData(event.currentTarget).get("page"));
        if (Number.isInteger(target) && target >= 1 && target <= totalPages) navigate(createHref(target), { state });
      }}>
        <Label>{t("page")} <Input type="number" name="page" min={1} max={totalPages} defaultValue={page} required /></Label>
        <span> {t("totalPages", { total: totalPages })}</span>
        <ShadcnButton type="submit">{t("goToPage")}</ShadcnButton>
      </form>
      {page < totalPages ? <>
        <Link to={createHref(page + 1)} state={state}>{t("nextPage")}</Link>
        <Link to={createHref(totalPages)} state={state}>{t("lastPage")}</Link>
      </> : <>
        <span aria-disabled="true">{t("nextPage")}</span>
        <span aria-disabled="true">{t("lastPage")}</span>
      </>}
    </>}
  </nav>;
}

const contentColumns = ["Status", "Updated"] as const;
const mediaColumns = ["Type", "Size", "Storage", "Uploaded (UTC)", "Content reference"] as const;

function useAdminColumns<T extends string>(screen: "posts" | "pages" | "media", columns: readonly T[]) {
  const { t } = useTranslation();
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
      <DisclosureButton>{t("tableColumns")}</DisclosureButton><CollapsibleContent forceMount>
      {(saveError || Boolean(preference.error)) && <StatusPanel label={saveError || "Column preferences could not be loaded."} tone="error" />}
      <div role="group" aria-label={t("optionalColumns")}>
        {columns.map((column) => <Label key={column}>
          <Checkbox checked={!hidden.includes(column)} disabled={!preference.data || preference.loading || saving} onCheckedChange={() => void toggle(column)} /> {column === "Status" ? t("status") : column === "Updated" ? t("updated") : column}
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
  const { t } = useTranslation();
  const [status, setStatus] = useState("");
  return <>
    <Label>{t("changeStatusAction")} <NativeSelect aria-label={t("changeStatusAction")} value={status} disabled={disabled} onChange={(event) => setStatus(event.target.value)}>
      <NativeSelectOption value="">{t("chooseStatusAction")}</NativeSelectOption>
      <NativeSelectOption value="draft">{t("draftStatus")}</NativeSelectOption>
      <NativeSelectOption value="published">{t("publishedStatus")}</NativeSelectOption>
      {collection === "posts" && <NativeSelectOption value="archived">{t("archivedStatus")}</NativeSelectOption>}
    </NativeSelect></Label>
    <ShadcnButton type="button" disabled={disabled || !status} onClick={() => apply(status)}>{t("applyStatusAction")}</ShadcnButton>
  </>;
}

function BatchTaxonomyAction({ disabled, apply }: {
  disabled: boolean;
  apply: (kind: "category" | "tag", operation: "add" | "remove", termId: string) => void;
}) {
  const { t } = useTranslation();
  const [kind, setKind] = useState<"category" | "tag">("category");
  const [operation, setOperation] = useState<"add" | "remove">("add");
  const [selected, setSelected] = useState<string[]>([]);
  return <Collapsible>
    <DisclosureButton>{t("changeTaxonomy")}</DisclosureButton><CollapsibleContent forceMount>
    <FieldSet disabled={disabled}>
      <FieldLegend>{t("batchTaxonomy")}</FieldLegend>
      <Label>{t("termType")} <NativeSelect value={kind} onChange={(event) => {
        setKind(event.target.value === "tag" ? "tag" : "category");
        setSelected([]);
      }}>
        <NativeSelectOption value="category">{t("category")}</NativeSelectOption><NativeSelectOption value="tag">{t("tag")}</NativeSelectOption>
      </NativeSelect></Label>
      <Label>{t("batchOperation")} <NativeSelect value={operation} onChange={(event) => setOperation(event.target.value === "remove" ? "remove" : "add")}>
        <NativeSelectOption value="add">{t("addTerm")}</NativeSelectOption><NativeSelectOption value="remove">{t("removeTerm")}</NativeSelectOption>
      </NativeSelect></Label>
      <TaxonomyPicker key={kind} collection={kind === "category" ? "categories" : "tags"} selected={selected} onChange={setSelected} single />
      <ShadcnButton type="button" disabled={!selected.length} onClick={() => apply(kind, operation, selected[0])}>{t("applyTaxonomy")}</ShadcnButton>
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
  const { t } = useTranslation();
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
    <form className="cms-filters" aria-label={t("quickEditItem", { title: item.title || item.slug })} onSubmit={(event) => {
      event.preventDefault();
      if (!busy && !conflict) void submit(event.currentTarget);
    }}>
      <Label>{t("contentTitle")} <Input name="title" defaultValue={item.title} required /></Label>
      <Label>{t("contentSlug")} <Input name="slug" defaultValue={item.slug} required /></Label>
      <Label>{t("status")} <NativeSelect name="status" defaultValue={item.status}>{statuses.map(([state, label]) =>
        <NativeSelectOption value={state} key={state}>{t(label)}</NativeSelectOption>
      )}</NativeSelect></Label>
      <ShadcnButton type="submit" disabled={busy || conflict}>{t("saveChanges")}</ShadcnButton>
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={close}>{t("cancelAction")}</ShadcnButton>
      {conflict && <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={saved}>{t("reloadList")}</ShadcnButton>}
      {error && <StatusPanel label={error} tone="error" />}
    </form>
  </TableCell></TableRow>;
}

function AdminPostsRoute() {
  const { user } = useAuth();
  return user?.role === "author" ? <AuthorDraftsPage /> : <AdminPostsPage />;
}

function AuthorDraftsPage() {
  const { t } = useTranslation();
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
    <div className="admin-heading"><h1>My drafts</h1><Link className="button-link" to="/admin/posts/new" state={editorState}>{t("newDraft")}</Link></div>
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
          {post.status === "draft" && <Link to={`/admin/posts/${post.id}/review-history`} state={editorState}>{t("reviewHistory")}</Link>}
          {post.status === "draft" && <Link to={`/admin/posts/${post.id}/revisions`} state={editorState}>{t("revisions")}</Link>}
          {post.status === "draft" && !post.review_state &&
            <ShadcnButton type="button" disabled={busy} onClick={() => void submit(post)}>{t("submitForReview")}</ShadcnButton>}
          {(post.status === "trash" || (post.status === "draft" && post.review_state !== "submitted" && post.review_state !== "approved")) &&
            <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={() => void changeTrash(post)}>
              {t(post.status === "trash" ? "recoverContent" : "moveToTrash")}
            </ShadcnButton>}
        </article>)}
      </div>
      <AdminListPager data={resource.data} createHref={pageHref} />
    </>}
  </section>;
}

const reviewStateLabels: Record<string, TranslationKey> = {
  submitted: "reviewSubmitted", approved: "reviewApproved", returned: "reviewReturned", changed: "reviewChanged",
};

type ContentConfirmation = {
  title: string;
  description: string;
  action: TranslationKey;
  apply: () => void;
  destructive?: boolean;
  returnFocus?: HTMLElement | null;
};

function ContentConfirmationDialog({ confirmation, dismiss }: {
  confirmation: ContentConfirmation | null;
  dismiss: () => void;
}) {
  const { t } = useTranslation();
  const returnFocus = useRef<HTMLElement | null>(null);
  return <AlertDialog open={confirmation !== null} onOpenChange={(open) => { if (!open) dismiss(); }}>
    {confirmation && <AlertDialogContent onOpenAutoFocus={() => {
      const active = document.activeElement;
      returnFocus.current = confirmation.returnFocus ?? (active instanceof HTMLElement ? active : null);
    }} onCloseAutoFocus={(event) => {
      const target = returnFocus.current;
      returnFocus.current = null;
      if (target?.isConnected && !target.matches(":disabled")) {
        event.preventDefault();
        target.focus();
      }
    }}>
      <AlertDialogHeader>
        <AlertDialogTitle>{confirmation.title}</AlertDialogTitle>
        <AlertDialogDescription>{confirmation.description}</AlertDialogDescription>
      </AlertDialogHeader>
      <AlertDialogFooter>
        <AlertDialogCancel>{t("cancelAction")}</AlertDialogCancel>
        <AlertDialogAction variant={confirmation.destructive === false ? "default" : "destructive"} onClick={confirmation.apply}>{t(confirmation.action)}</AlertDialogAction>
      </AlertDialogFooter>
    </AlertDialogContent>}
  </AlertDialog>;
}

function AdminPostsPage() {
  const { t } = useTranslation();
  const [confirmation, setConfirmation] = useState<ContentConfirmation | null>(null);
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
  useDocumentTitle(t("adminPosts"));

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
    if (deleting !== null || !selected.length) return;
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
    if (deleting !== null || !selected.length) return;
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
    if (deleting !== null) return;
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

  function confirmTrash(item: QuickEditItem, permanently = false) {
    setConfirmation({
      title: t(permanently ? "deletePostTitle" : "movePostToTrashTitle"),
      description: t(permanently ? "permanentDeleteDescription" : "moveToTrashDescription", { title: item.title || item.slug }),
      action: permanently ? "deletePermanently" : "moveToTrash",
      returnFocus: document.querySelector<HTMLElement>(`[data-content-actions="post-${item.id}"]`),
      apply: () => void changeTrash(item, permanently),
    });
  }

  function requestSelectedTrash() {
    if (query.get("status") === "trash") {
      void changeSelectedTrash();
      return;
    }
    setConfirmation({
      title: t("moveSelectedPostsTitle"),
      description: t("moveSelectedContentDescription", { number: selected.length }),
      action: "moveToTrash",
      apply: () => void changeSelectedTrash(),
    });
  }

  return (
    <section className="content-column admin-page">
      <ContentConfirmationDialog confirmation={confirmation} dismiss={() => setConfirmation(null)} />
      <div className="admin-heading">
        <h1>{t("adminPosts")}</h1>
        <ShadcnButton asChild><Link data-testid="admin-new-post" to="/admin/posts/new" state={editorState}>{t("newPost")}</Link></ShadcnButton>
      </div>
      <AdminStatusViews query={query} counts={resource.data?.status_counts} statuses={postStatuses} />
      <AdminListFilters query={query} apply={applyFilters} dateField="published" taxonomy filters={[
        visibilityFilter(t),
        { name: "sort", label: t("sortBy"), options: [["", t("recentlyUpdated")], ["oldest", t("oldestUpdate")], ["title", t("contentTitle")]] },
      ]} />
      {columns.controls}
      {selected.length > 0 && <div className="admin-actions">
        <span role="status">{t("selectedPosts", { number: selected.length })}</span>
        <ShadcnButton type="button" disabled={deleting !== null} onClick={requestSelectedTrash}>
          {query.get("status") === "trash" ? t("recoverSelectedContent") : t("moveSelectedContent")}
        </ShadcnButton>
        <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={deleting !== null} onClick={() => setSelection({ scope, rows: [] })}>{t("clearSelection")}</ShadcnButton>
        {query.get("status") !== "trash" && <BatchStatusAction collection="posts" disabled={deleting !== null} apply={(status) => setConfirmation({
          title: t("changePublicationStatus"),
          description: t("statusChangeDescription", {
            number: selected.length,
            status: t(publicationStatusLabels.get(status) ?? status, { defaultValue: status }),
          }),
          action: "changeStatusAction", destructive: false, apply: () => void changeSelectedStatus(status),
        })} />}
        {query.get("status") !== "trash" && <BatchTaxonomyAction disabled={deleting !== null} apply={(kind, operation, termId) => setConfirmation({
          title: t("confirmTaxonomy"),
          description: t("taxonomyChangeSummary", {
            operation: t(operation === "add" ? "addTerm" : "removeTerm"),
            term: t(kind),
            number: selected.length,
          }),
          action: "applyTaxonomy", destructive: false,
          apply: () => void changeSelectedTaxonomy(kind, operation, termId),
        })} />}
      </div>}
      {batchResults.length > 0 && <StatusPanel label={t("postsUpdated", { updated: batchResults.filter(({ outcome }) => !outcome).length, total: batchResults.length })}>
        <Collapsible><DisclosureButton>{t("resultsByPost")}</DisclosureButton><CollapsibleContent forceMount><ul>{batchResults.map(({ id, title, outcome }) =>
          <li key={id}>{title} · {outcome || t("completed")}</li>
        )}</ul></CollapsibleContent></Collapsible>
      </StatusPanel>}
      {error && <StatusPanel label={error} tone="error" />}
      {resource.loading && <StatusPanel label={t("loading")} busy />}
      {resource.error !== null && <ReaderLoadError retry={resource.retry} />}
      {resource.data?.items.length === 0 && <StatusPanel label={t("noPostsFound")} />}
      {!!resource.data?.items.length && <>
        <div className="admin-table-wrap">
          <Table className="admin-table compact-admin-table">
            <TableCaption className="sr-only">{t("adminPostsTable")}</TableCaption>
            <TableHeader><TableRow><TableHead scope="col"><span className="compact-admin-select-label">{t("select")}</span></TableHead><TableHead scope="col">{t("contentTitle")}</TableHead>{columns.visible("Status") && <TableHead className="compact-admin-metadata-column" scope="col">{t("status")}</TableHead>}{columns.visible("Updated") && <TableHead className="compact-admin-metadata-column" scope="col">{t("updated")}</TableHead>}<TableHead scope="col">{t("actions")}</TableHead></TableRow></TableHeader>
            <TableBody>
              {resource.data.items.map((post) => (
                <Fragment key={post.id}><TableRow>
                  <TableCell><Checkbox aria-label={t("selectNamedContent", { name: post.title || post.slug })}
                    checked={selected.some((row) => row.id === post.id)} disabled={deleting !== null}
                    onCheckedChange={(checked) => togglePost(post, (checked === true))} /></TableCell>
                  <TableCell>{post.status === "trash" ? post.title || post.slug : <Link to={`/admin/posts/${post.id}`} state={editorState}>{post.title || post.slug}</Link>}<small>{post.slug}</small><small>{post.author_name || "Unassigned"}</small>{post.is_private === "1" && <small>Private</small>}
                    <div className="compact-admin-inline-metadata">
                      {columns.visible("Status") && <span className={`status-badge status-${post.status}`}>{t(publicationStatusLabels.get(post.status) ?? post.status, { defaultValue: post.status })}</span>}
                      {columns.visible("Updated") && <small>{post.updated_at}</small>}
                    </div>
                  </TableCell>
                  {columns.visible("Status") && <TableCell className="compact-admin-metadata-column"><span className={`status-badge status-${post.status}`}>{t(publicationStatusLabels.get(post.status) ?? post.status, { defaultValue: post.status })}</span></TableCell>}
                  {columns.visible("Updated") && <TableCell className="compact-admin-metadata-column">{post.updated_at}</TableCell>}
                  <TableCell><div className="cms-row-actions">
                    {post.status === "trash"
                      ? <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={deleting !== null}
                          onClick={() => void changeTrash(post)}>{t("recoverContent")}</ShadcnButton>
                      : <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={deleting !== null}
                          onClick={() => { setAssigning(null); setEdit(post); }}>{t("quickEdit")}</ShadcnButton>}
                    <DropdownMenu>
                      <DropdownMenuTrigger asChild>
                        <ShadcnButton type="button" size="icon" variant="outline" className="secondary-button cms-row-menu-trigger" data-content-actions={`post-${post.id}`}
                          disabled={deleting !== null} aria-label={t("moreContentActions", { title: post.title || post.slug })}>
                          <Ellipsis aria-hidden="true" />
                        </ShadcnButton>
                      </DropdownMenuTrigger>
                      <DropdownMenuContent align="end">
                        {post.status === "trash"
                          ? <DropdownMenuItem variant="destructive" onSelect={() => confirmTrash(post, true)}>{t("deletePermanently")}</DropdownMenuItem>
                          : <>
                            <DropdownMenuItem asChild><Link to={`/admin/posts/${post.id}/revisions`} state={editorState}>{t("revisions")}</Link></DropdownMenuItem>
                            <DropdownMenuItem asChild><Link to={`/admin/posts/${post.id}/review-history`} state={editorState}>{t("reviewHistory")}</Link></DropdownMenuItem>
                            {post.status === "draft" && (post.review_state
                              ? <DropdownMenuItem asChild><Link to={`/admin/reviews?status=${encodeURIComponent(post.review_state)}`}>{t("reviewStatusAction", { status: t(reviewStateLabels[post.review_state] ?? "reviewChanged") })}</Link></DropdownMenuItem>
                              : <DropdownMenuItem onSelect={() => void submitReview(post.id, post.updated_at)}>{t("submitForReview")}</DropdownMenuItem>)}
                            <DropdownMenuItem onSelect={() => void changeDiscussion(post.id, post.accepting_comments !== "1", post.updated_at)}>
                              {t(post.accepting_comments === "1" ? "closeComments" : "openComments")}
                            </DropdownMenuItem>
                            <DropdownMenuItem onSelect={() => { setEdit(null); setAssigning(post.id); }}>{t("changeAuthor")}</DropdownMenuItem>
                            <DropdownMenuSeparator />
                            <DropdownMenuItem variant="destructive" onSelect={() => confirmTrash(post)}>{t("moveToTrash")}</DropdownMenuItem>
                          </>}
                      </DropdownMenuContent>
                    </DropdownMenu>
                  </div></TableCell>
                </TableRow>
                {post.status !== "trash" && assigning === post.id && <TableRow><TableCell colSpan={colSpan}>
                  <form aria-label={`Change author for ${post.title || post.slug}`} onSubmit={(event) => {
                    event.preventDefault();
                    if (deleting === null) void assignAuthor(post, event.currentTarget);
                  }}>
                    <FieldSet disabled={deleting !== null}>
                      <AdminAuthorFilter value={post.author_id || "unassigned"} assignable />
                      <ShadcnButton type="submit">{t("saveAuthor")}</ShadcnButton>
                      <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => setAssigning(null)}>{t("cancelAction")}</ShadcnButton>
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

const revisionFieldLabels = {
  title: "contentTitle", slug: "contentSlug", excerpt: "contentExcerpt", status: "status",
} as const;

function AdminRevisionsPage({ collection }: { collection: "posts" | "pages" }) {
  const { t } = useTranslation();
  const [confirmation, setConfirmation] = useState<ContentConfirmation | null>(null);
  const { id = "" } = useParams();
  const navigate = useNavigate();
  const { state } = useLocation();
  const [params] = useSearchParams();
  const page = positivePage(params.get("page"));
  const selected = params.get("revision") ?? "";
  const [restoring, setRestoring] = useState(false);
  const [restored, setRestored] = useState(false);
  const [restoreFailed, setRestoreFailed] = useState(false);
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
  const changedFields = current.data && revision ? changedRevisionFields(current.data, revision) : [];
  useDocumentTitle(t("revisionHistory"));

  async function restore() {
    if (restoreConflict || !revision || !current.data) return;
    setRestoring(true);
    setRestored(false);
    setRestoreFailed(false);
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
      setRestoreFailed(true);
    } finally {
      setRestoring(false);
    }
  }
  return (
    <section className="content-column admin-page">
    <ContentConfirmationDialog confirmation={confirmation} dismiss={() => setConfirmation(null)} />
      <div className="admin-back-actions">
        <ShadcnButton asChild variant="ghost"><Link to={documentUrl} state={state}>{t("backToEditor")}</Link></ShadcnButton>
        <MediaReferenceBackLink />
      </div>
      <h1>{t("revisionHistory")}</h1>
      {restored && <p role="status">{t("revisionRestored")}</p>}
      {resource.loading && <StatusPanel label={t("loading")} busy />}
      {resource.error !== null && <ReaderLoadError retry={resource.retry} />}
      {restoreFailed && <StatusPanel label={t(restoreConflict ? "restoreRevisionConflict" : "restoreRevisionFailed")} tone="error" />}
      {restoreConflict && <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => {
        setRestoreConflict(false);
        setRestoreFailed(false);
        current.retry();
        resource.retry();
      }}>{t("loadCurrentContent")}</ShadcnButton>}
      {resource.data && (resource.data.items.length === 0 ? <StatusPanel label={t("noRevisions")} /> : <>
        <div className="cms-revision-select">
          <Label htmlFor="revision-picker">{t("revision")}</Label>
          <NativeSelect id="revision-picker" value={selected} onChange={(event) => {
            const next = new URLSearchParams(params);
            if (event.target.value) next.set("revision", event.target.value);
            else next.delete("revision");
            navigate(`?${next}`, { state });
          }}>
            <NativeSelectOption value="">{t("chooseRevision")}</NativeSelectOption>
            {revision && revision.id === selected && !resource.data.items.some((item) => item.id === selected) &&
              <NativeSelectOption value={selected}>{t("revisionOnAnotherPage", { date: revision.created_at, title: revision.title })}</NativeSelectOption>}
            {resource.data.items.map((item) => <NativeSelectOption key={item.id} value={item.id}>{item.created_at} · {item.title} · {item.editor_display_name || t("editorUser")}</NativeSelectOption>)}
          </NativeSelect>
        </div>
        {current.error !== null && <ReaderLoadError retry={current.retry} />}
        {detail.error !== null && <ReaderLoadError retry={detail.retry} />}
        {detail.loading && <StatusPanel label={t("loading")} busy />}
        {revision && current.data && <>
          {changedFields.length > 0 && <div className="admin-table-wrap">
            <Table className="admin-table revision-metadata-table">
              <TableCaption>{t("changedMetadata")}</TableCaption>
              <TableHeader><TableRow><TableHead scope="col">{t("metadataField")}</TableHead><TableHead scope="col">{t("currentRevision")}</TableHead><TableHead scope="col">{t("revision")}</TableHead></TableRow></TableHeader>
              <TableBody>{changedFields.map((key) => <TableRow key={key}>
                <TableHead scope="row">{t(revisionFieldLabels[key])}</TableHead><TableCell>{current.data?.[key] || "—"}</TableCell><TableCell>{revision[key] || "—"}</TableCell>
              </TableRow>)}</TableBody>
            </Table>
          </div>}
          <div className="cms-revision-compare">
            <article><h2>{t("currentRevision")} · {t(publicationStatusLabels.get(current.data.status) ?? current.data.status, { defaultValue: current.data.status })}</h2><pre>{current.data.body_source}</pre></article>
            <article><h2>{t("revision")} · {t(publicationStatusLabels.get(revision.status) ?? revision.status, { defaultValue: revision.status })}</h2><pre>{revision.body_source}</pre></article>
          </div>
          <ShadcnButton type="button" disabled={restoring || restoreConflict} onClick={() => setConfirmation({
            title: t("restoreRevisionTitle"), description: t("restoreRevisionDescription"),
            action: "restoreRevision", destructive: false, apply: () => void restore(),
          })}>{t(restoring ? "restoringRevision" : "restoreRevision")}</ShadcnButton>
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

function AdminNavigation({ onNavigate }: { onNavigate?: () => void }) {
  const { t } = useTranslation();
  const auth = useAuth();
  const sections = auth.user?.role === "author" ? [["/posts", t("myDrafts")]] : [
    ["", t("overview")], ["/posts", t("adminPosts")], ["/pages", t("pages")], ["/reviews", t("reviews")], ["/activity", t("activity")], ["/publication-runs", t("publicationRuns")], ["/wordpress-imports", t("wordpressImports")],
    ["/media", t("media")], ["/comments", t("comments")], ["/categories", t("categories")], ["/tags", t("tags")],
    ...(auth.user?.role === "admin" ? [["/plugins", t("plugins")], ["/settings", t("settings")], ["/users", t("users")]] : []),
  ];
  return (
    <nav className="cms-nav" aria-label={t("adminSections")}>
      {sections.map(([path, label]) => <NavLink key={path} end={path === ""} to={`/admin${path}`} onClick={(event) => {
        if (!event.defaultPrevented && !event.metaKey && !event.ctrlKey && !event.altKey && !event.shiftKey) onNavigate?.();
      }}>{label}</NavLink>)}
    </nav>
  );
}

function AdminOverview() {
  const { t } = useTranslation();
  useDocumentTitle(t("overview"));
  const overview = useResource(getAdminOverview, "admin-overview");
  const stats = overview.data;
  return (
    <section className="content-column admin-page">
      <div className="overview-heading">
        <h1>{t("overview")}</h1>
        <ShadcnButton asChild><Link to="/admin/posts/new">{t("writePost")}</Link></ShadcnButton>
      </div>
      <div className="overview-quick-links">
        <ShadcnButton asChild variant="outline"><Link to="/admin/posts?status=draft">{t("continueWriting")}</Link></ShadcnButton>
        <ShadcnButton asChild variant="outline"><Link to="/admin/media">{t("mediaLibrary")}</Link></ShadcnButton>
      </div>
      {overview.loading && <StatusPanel label={t("loading")} busy />}
      {overview.error !== null && <ReaderLoadError retry={overview.retry} />}
      {stats && <div className="cms-shortcuts" aria-label={t("overviewStatus")}>
        <Link to="/admin/posts?status=draft"><strong>{stats.draft_posts}</strong><span>{t("draftArticles")}</span></Link>
        <Link to="/admin/posts?status=scheduled"><strong>{stats.scheduled_posts}</strong><span>{t("scheduledArticles")}</span></Link>
        <Link to="/admin/reviews?status=submitted"><strong>{stats.submitted_reviews}</strong><span>{t("articlesInReview")}</span></Link>
        <Link to="/admin/reviews?status=approved"><strong>{stats.approved_reviews}</strong><span>{t("approvedAwaitingPublication")}</span></Link>
        <Link to="/admin/comments?status=pending"><strong>{stats.pending_comments}</strong><span>{t("pendingComments")}</span></Link>
        <Link to="/admin/media/upload-history?status=storage_failed"><strong>{stats.failed_uploads}</strong><span>{t("storageFailures")}</span></Link>
        <Link to="/admin/media/upload-history?status=needs_review"><strong>{stats.uploads_needing_review}</strong><span>{t("uploadsNeedingReview")}</span></Link>
        <Link to="/admin/publication-runs?status=error"><strong>{stats.failed_publication_runs}</strong><span>{t("publicationFailures")}</span></Link>
        <Link to="/admin/wordpress-imports/attachments?status=failed"><strong>{stats.failed_attachment_transfers}</strong><span>{t("failedWordpressTransfers")}</span></Link>
      </div>}
    </section>
  );
}

function NavigationParentPicker({ value, onChange, exclude, name }: {
  value: string;
  onChange: (slug: string) => void;
  exclude?: string;
  name?: string;
}) {
  const { t } = useTranslation();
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
    <DisclosureButton>{t("parentMenuAction", { menu: value || t("topLevelMenu") })}</DisclosureButton><CollapsibleContent forceMount>
    <div className="editor-fields">
      <Label>Search parent menus <Input type="search" value={input} onChange={(event) => setInput(event.target.value)}
        onKeyDown={(event) => { if (event.key === "Enter") { event.preventDefault(); find(); } }} /></Label>
      <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={find}>{t("findParentMenus")}</ShadcnButton>
      <Label>Parent menu <NativeSelect name={name} value={value} onChange={(event) => onChange(event.target.value)}>
        <NativeSelectOption value="">Top level</NativeSelectOption>
        {value && !options.some(({ slug }) => slug === value) && <NativeSelectOption value={value}>{value} (current selection)</NativeSelectOption>}
        {options.map(({ slug, nav_label, title }) => <NativeSelectOption key={slug} value={slug}>{nav_label.trim() || title}</NativeSelectOption>)}
      </NativeSelect></Label>
      {resource.loading && <StatusPanel label="Loading parent menus…" busy />}
      {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load parent menus." retry={resource.retry} />}
      {resource.data && options.length === 0 && <p>No matching parent menus.</p>}
      {resource.data && total > 1 && <nav className="pagination" aria-label="Parent menu results">
        <ShadcnButton type="button" disabled={page <= 1} onClick={() => setSearch({ ...search, page: page - 1 })}>{t("previousPage")}</ShadcnButton>
        <span>Page {page} of {total}</span>
        <ShadcnButton type="button" disabled={page >= total} onClick={() => setSearch({ ...search, page: page + 1 })}>{t("nextPage")}</ShadcnButton>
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
  const { t } = useTranslation();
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
      <ShadcnButton type="submit" disabled={busy || conflict}>{t("saveNavigation")}</ShadcnButton>
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={close}>{t("cancelAction")}</ShadcnButton>
      {conflict && <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={saved}>{t("reloadPages")}</ShadcnButton>}
      {error && <StatusPanel label={error} tone="error" />}
    </form>
  </TableCell></TableRow>;
}

function AdminPagesPage() {
  const { t } = useTranslation();
  const [confirmation, setConfirmation] = useState<ContentConfirmation | null>(null);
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
  useDocumentTitle(t("pages"));
  useEffect(() => {
    currentScope.current = scope;
    setSelection((current) => current.scope === scope ? current : { scope, rows: [] });
    setEdit(null);
    setNavigationEdit(null);
    setResults([]);
    setBatchError("");
  }, [scope]);
  async function changeSelectedStatus(status: string) {
    if (busy || !selected.length) return;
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
    if (busy) return;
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
    if (busy || !selected.length) return;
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

  function confirmTrash(item: QuickEditItem, permanently = false) {
    setConfirmation({
      title: t(permanently ? "deletePageTitle" : "movePageToTrashTitle"),
      description: t(permanently ? "permanentDeleteDescription" : "moveToTrashDescription", { title: item.title || item.slug }),
      action: permanently ? "deletePermanently" : "moveToTrash",
      returnFocus: document.querySelector<HTMLElement>(`[data-content-actions="page-${item.id}"]`),
      apply: () => void changeTrash(item, permanently),
    });
  }

  function requestSelectedTrash() {
    if (query.get("status") === "trash") {
      void changeSelectedTrash();
      return;
    }
    setConfirmation({
      title: t("moveSelectedPagesTitle"),
      description: t("moveSelectedContentDescription", { number: selected.length }),
      action: "moveToTrash",
      apply: () => void changeSelectedTrash(),
    });
  }

  return <section className="content-column admin-page">
      <ContentConfirmationDialog confirmation={confirmation} dismiss={() => setConfirmation(null)} />
    <div className="admin-heading">
      <h1>{t("pages")}</h1><ShadcnButton asChild><Link to="/admin/pages/new" state={editorState}>{t("newPage")}</Link></ShadcnButton>
    </div>
    <AdminStatusViews query={query} counts={resource.data?.status_counts} statuses={[...publicationStatuses, ["trash", "trashStatus"]]} />
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "sort", label: t("sortBy"), options: [["", t("navigationOrder")], ["navigation", t("publicNavigationOrder")], ["title", t("contentTitle")], ["oldest", t("oldestUpdate")]] },
      visibilityFilter(t),
      { name: "navigation", label: t("navigationFilter"), options: [["", t("allPages")], ["visible", t("shownInNavigation")]] },
    ]} />
    {columns.controls}
    {selected.length > 0 && <div className="admin-actions">
      <span role="status">{t("selectedPages", { number: selected.length })}</span>
      <ShadcnButton type="button" disabled={busy} onClick={requestSelectedTrash}>
        {query.get("status") === "trash" ? t("recoverSelectedContent") : t("moveSelectedContent")}
      </ShadcnButton>
      {query.get("status") !== "trash" && <BatchStatusAction collection="pages" disabled={busy} apply={(status) => setConfirmation({
          title: t("changePublicationStatus"),
          description: t("statusChangeDescription", {
            number: selected.length,
            status: t(publicationStatusLabels.get(status) ?? status, { defaultValue: status }),
          }),
          action: "changeStatusAction", destructive: false, apply: () => void changeSelectedStatus(status),
        })} />}
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={() => setSelection({ scope, rows: [] })}>{t("clearSelection")}</ShadcnButton>
    </div>}
    {scope === feedbackScope && batchError && <StatusPanel label={batchError} tone="error" />}
    {scope === feedbackScope && results.length > 0 && <StatusPanel label={t("pagesUpdated", { updated: results.filter(({ outcome }) => !outcome).length, total: results.length })}>
      <Collapsible><DisclosureButton>{t("resultsByPage")}</DisclosureButton><CollapsibleContent forceMount><ul>{results.map(({ id, title, outcome }) =>
        <li key={id}>{title} · {outcome || t("completed")}</li>
      )}</ul></CollapsibleContent></Collapsible>
    </StatusPanel>}
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ReaderLoadError retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={t("noPagesFound")} />}
    {!!resource.data?.items.length && <div className="admin-table-wrap">
      <Table className="admin-table compact-admin-table">
        <TableCaption className="sr-only">{t("adminPagesTable")}</TableCaption>
        <TableHeader><TableRow><TableHead scope="col"><span className="compact-admin-select-label">{t("select")}</span></TableHead><TableHead scope="col">{t("contentTitle")}</TableHead>{columns.visible("Status") && <TableHead className="compact-admin-metadata-column" scope="col">{t("status")}</TableHead>}{columns.visible("Updated") && <TableHead className="compact-admin-metadata-column" scope="col">{t("updated")}</TableHead>}<TableHead scope="col">{t("actions")}</TableHead></TableRow></TableHeader>
        <TableBody>{resource.data.items.map((page) => <Fragment key={page.id}><TableRow>
          <TableCell><Checkbox aria-label={t("selectNamedContent", { name: page.title || page.slug })}
            checked={selected.some((row) => row.id === page.id)} disabled={busy} onCheckedChange={(checked) => {
              if ((checked === true) && selected.length >= 100) {
                setFeedbackScope(scope);
                setBatchError("You can select up to 100 pages at a time.");
                return;
              }
              setBatchError("");
              setSelection({ scope, rows: (checked === true) ? [...selected, page] : selected.filter((row) => row.id !== page.id) });
            }} /></TableCell>
          <TableCell>{page.status === "trash" ? page.title || page.slug : <Link to={`/admin/pages/${page.id}`} state={editorState}>{page.title || page.slug}</Link>}<small>{page.slug}</small>{page.is_private === "1" && <small>Private</small>}
            <div className="compact-admin-inline-metadata">
              {columns.visible("Status") && <span className={`status-badge status-${page.status}`}>{t(publicationStatusLabels.get(page.status) ?? page.status, { defaultValue: page.status })}</span>}
              {columns.visible("Updated") && <small>{page.updated_at}</small>}
            </div>
          </TableCell>
          {columns.visible("Status") && <TableCell className="compact-admin-metadata-column"><span className={`status-badge status-${page.status}`}>{t(publicationStatusLabels.get(page.status) ?? page.status, { defaultValue: page.status })}</span></TableCell>}
          {columns.visible("Updated") && <TableCell className="compact-admin-metadata-column">{page.updated_at}</TableCell>}<TableCell><div className="cms-row-actions">
            {page.status === "trash"
              ? <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy}
                  onClick={() => void changeTrash(page)}>{t("recoverContent")}</ShadcnButton>
              : <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy}
                  onClick={() => { setNavigationEdit(null); setEdit(page); }}>{t("quickEdit")}</ShadcnButton>}
            <DropdownMenu>
              <DropdownMenuTrigger asChild>
                <ShadcnButton type="button" size="icon" variant="outline" className="secondary-button cms-row-menu-trigger" data-content-actions={`page-${page.id}`}
                  disabled={busy} aria-label={t("moreContentActions", { title: page.title || page.slug })}>
                  <Ellipsis aria-hidden="true" />
                </ShadcnButton>
              </DropdownMenuTrigger>
              <DropdownMenuContent align="end">
                {page.status === "trash"
                  ? <DropdownMenuItem variant="destructive" onSelect={() => confirmTrash(page, true)}>{t("deletePermanently")}</DropdownMenuItem>
                  : <>
                      <DropdownMenuItem asChild><Link to={`/admin/pages/${page.id}/revisions`} state={editorState}>{t("revisions")}</Link></DropdownMenuItem>
                      {page.status === "published" && <DropdownMenuItem onSelect={() => { setEdit(null); setNavigationEdit(page); }}>
                        {t("editNavigation")}
                      </DropdownMenuItem>}
                      <DropdownMenuSeparator />
                      <DropdownMenuItem variant="destructive" onSelect={() => confirmTrash(page)}>{t("moveToTrash")}</DropdownMenuItem>
                    </>}
              </DropdownMenuContent>
            </DropdownMenu>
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
  const { t } = useTranslation();
  const { resource, query, pageHref, applyFilters } = useAdminList(kind);
  const title = kind === "categories" ? "Categories" : "Tags";
  const term = kind === "categories" ? "category" : "tag";
  const blank = { name: "", slug: "", description: "" };
  const formHeading = useRef<HTMLHeadingElement>(null);
  const editTrigger = useRef<HTMLButtonElement>(null);
  const [form, setForm] = useState(blank);
  const [editing, setEditing] = useState<AdminTaxonomy | null>(null);
  const [error, setError] = useState("");
  const [notice, setNotice] = useState("");
  const [busy, setBusy] = useState(false);
  useDocumentTitle(title);

  useEffect(() => {
    if (editing) formHeading.current?.focus();
  }, [editing]);

  const update = (key: keyof typeof form, value: string) => setForm((current) => ({ ...current, [key]: value }));
  function resetForm() {
    setEditing(null);
    setForm(blank);
  }
  async function submit() {
    if (busy) return;
    setBusy(true);
    setError("");
    setNotice("");
    try {
      if (editing) await updateAdminTaxonomy(kind, editing.id, form);
      else await createAdminTaxonomy(kind, form);
      setNotice(editing ? `Updated ${form.name}.` : `Created ${form.name}.`);
      resetForm();
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, `Unable to save the ${term}.`));
    } finally {
      setBusy(false);
    }
  }

  async function remove(item: AdminTaxonomy) {
    if (busy) return;
    setBusy(true);
    setError("");
    setNotice("");
    try {
      await deleteAdminTaxonomy(kind, item.id);
      if (editing?.id === item.id) resetForm();
      setNotice(`Deleted ${item.name}.`);
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, `Unable to delete the ${term}.`));
    } finally {
      setBusy(false);
    }
  }

  return <section className="content-column admin-page admin-taxonomy">
    <h1>{title}</h1>
    <form className="admin-form" aria-labelledby="taxonomy-form-title" onSubmit={(event) => { event.preventDefault(); void submit(); }}>
      <h2 id="taxonomy-form-title" ref={formHeading} tabIndex={-1}>{editing ? `Edit ${term}` : `New ${term}`}</h2>
      <Label htmlFor="taxonomy-name">Name</Label>
      <Input id="taxonomy-name" value={form.name} onChange={(event) => update("name", event.target.value)} required disabled={busy} />
      <Label htmlFor="taxonomy-slug">Slug</Label>
      <Input id="taxonomy-slug" value={form.slug} onChange={(event) => update("slug", event.target.value)} placeholder="Generated from name when empty" disabled={busy} />
      {kind === "categories" && <>
        <Label htmlFor="taxonomy-description">Description</Label>
        <Textarea id="taxonomy-description" value={form.description} onChange={(event) => update("description", event.target.value)} rows={3} disabled={busy} />
      </>}
      {error && <StatusPanel label={error} tone="error" />}
      {notice && <StatusPanel label={notice} />}
      <div className="admin-actions">
        <ShadcnButton type="submit" disabled={busy}>{t(busy ? "savingContent" : editing ? (kind === "categories" ? "updateCategory" : "updateTag") : (kind === "categories" ? "createCategory" : "createTag"))}</ShadcnButton>
        {editing && <ShadcnButton type="button" variant="outline" disabled={busy} onClick={() => {
          resetForm();
          setError("");
          editTrigger.current?.focus();
        }}>{t("cancelEdit")}</ShadcnButton>}
      </div>
    </form>
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "sort", label: "Sort", options: [["", "Name A–Z"], ["name_desc", "Name Z–A"]] },
    ]} />
    {resource.loading && <StatusPanel label={`Loading ${title.toLowerCase()}…`} busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback={`Unable to load ${title.toLowerCase()}.`} retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={`No ${title.toLowerCase()} found.`} />}
    {!!resource.data?.items.length && <div className="taxonomy-list">{resource.data.items.map((item) =>
      <Card className="taxonomy-card" key={item.id}>
        <h2>{item.name}</h2>
        <p>{item.slug}</p>
        {item.description && <span>{item.description}</span>}
        <div className="admin-actions">
          <ShadcnButton type="button" variant="outline" disabled={busy} aria-label={t("editNamedItem", { name: item.name })} onClick={(event) => {
            editTrigger.current = event.currentTarget;
            setError("");
            setNotice("");
            setEditing(item);
            setForm({ name: item.name, slug: item.slug, description: item.description });
          }}>{t("editAction")}</ShadcnButton>
          <AlertDialog>
            <AlertDialogTrigger asChild><ShadcnButton type="button" variant="outline" disabled={busy} aria-label={t("deleteNamedItem", { name: item.name })}>{t("deleteAction")}</ShadcnButton></AlertDialogTrigger>
            <AlertDialogContent className="taxonomy-delete-dialog">
              <AlertDialogHeader>
                <AlertDialogTitle>Delete {term}?</AlertDialogTitle>
                <AlertDialogDescription>{item.name} will be removed from the blog and from any posts using it.</AlertDialogDescription>
              </AlertDialogHeader>
              <AlertDialogFooter>
                <AlertDialogCancel>{t("cancelAction")}</AlertDialogCancel>
                <AlertDialogAction variant="destructive" onClick={() => void remove(item)}>{t(kind === "categories" ? "deleteCategory" : "deleteTag")}</AlertDialogAction>
              </AlertDialogFooter>
            </AlertDialogContent>
          </AlertDialog>
        </div>
      </Card>
    )}</div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminPluginsRoute() {
  const auth = useAuth();
  return auth.user?.role === "admin"
    ? <AdminPluginsPage />
    : <StatusPanel tone="error" label="Only administrators can manage plugins." />;
}

function AdminPluginsPage() {
  const { t } = useTranslation();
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
        <ShadcnButton type="button" onClick={reload} disabled={resource.loading}>{t("refreshStatus")}</ShadcnButton>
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
  const { t } = useTranslation();
  const { user } = useAuth();
  return user?.role === "admin" ? <AdminUsersPage /> : <StatusPanel label={t("manageUsersDenied")} tone="error" />;
}

function AdminUsersPage() {
  const { t } = useTranslation();
  const roles = [
    ["admin", t("accountAdministrator")], ["editor", t("accountEditor")], ["author", t("accountAuthor")],
  ] as const;
  const roleLabel = (role: string) => roles.find(([value]) => value === role)?.[1] ?? role;
  const [confirmation, setConfirmation] = useState<ContentConfirmation | null>(null);
  const { user } = useAuth();
  const { resource, query, pageHref, applyFilters } = useAdminList("users");
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [notice, setNotice] = useState("");
  const [passwordTarget, setPasswordTarget] = useState<{ id: string; username: string } | null>(null);
  const passwordHeading = useRef<HTMLLegendElement>(null);
  const passwordTrigger = useRef<HTMLButtonElement>(null);
  function closePasswordForm() {
    setPasswordTarget(null);
    passwordTrigger.current?.focus();
  }
  useEffect(() => {
    if (passwordTarget) passwordHeading.current?.focus();
  }, [passwordTarget]);
  useDocumentTitle(t("users"));

  function validPassword(password: string) {
    if (isValidAccountPassword(password)) return true;
    setError(t("accountPasswordRule"));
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
      setNotice(t("accountCreated"));
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, t("accountCreateFailed")));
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
      closePasswordForm();
      if (passwordTarget.id === user?.id) window.location.assign("/admin/login");
      else setNotice(t("accountPasswordReset"));
    } catch (reason) {
      setError(errorMessage(reason, t("accountPasswordResetFailed")));
    } finally {
      setBusy(false);
    }
  }

  async function changeActive(id: string, active: boolean) {
    if (busy) return;
    setBusy(true);
    setError("");
    try { await setAdminUserActive(id, active); resource.retry(); }
    catch (reason) { setError(errorMessage(reason, t("accountStatusChangeFailed"))); }
    finally { setBusy(false); }
  }

  async function changeRole(id: string, currentRole: string, role: string) {
    if (busy || role === currentRole) return;
    setBusy(true);
    setError("");
    setNotice("");
    try {
      await setAdminUserRole(id, role, currentRole);
      setNotice(t("accountRoleSaved"));
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, t("accountRoleFailed")));
    } finally {
      setBusy(false);
    }
  }

  return <section className="content-column admin-page">
    <ContentConfirmationDialog confirmation={confirmation} dismiss={() => setConfirmation(null)} />
    <h1>{t("users")}</h1>
    <Collapsible>
      <CollapsibleTrigger asChild><ShadcnButton type="button">{t("createAccount")}</ShadcnButton></CollapsibleTrigger><CollapsibleContent forceMount>
      <form className="admin-form" aria-label={t("createAccount")} onSubmit={(event) => {
        event.preventDefault();
        if (!busy) void createAccount(event.currentTarget);
      }}>
        <FieldSet className="editor-fields" disabled={busy}>
          <Label>{t("username")} <Input name="username" autoComplete="off" maxLength={40} required /></Label>
          <Label>{t("accountDisplayName")} <Input name="display_name" maxLength={80} /></Label>
          <Label className="grid min-w-0 gap-1.5">
            <span>{t("accountRole")}</span>
            <NativeSelect className="w-full" name="role" defaultValue="editor">
              {roles.map(([value, label]) => <NativeSelectOption key={value} value={value}>{label}</NativeSelectOption>)}
            </NativeSelect>
          </Label>
          <Label>{t("accountInitialPassword")} <Input name="password" type="password" autoComplete="new-password" minLength={12} required /></Label>
          <ShadcnButton type="submit">{t("createAccount")}</ShadcnButton>
        </FieldSet>
      </form>
    </CollapsibleContent></Collapsible>
    {passwordTarget && <form key={passwordTarget.id} className="admin-form" aria-label={t("resetAccountPassword")} onSubmit={(event) => {
      event.preventDefault();
      void resetPassword(event.currentTarget);
    }}>
      <FieldSet className="editor-fields" disabled={busy}>
        <FieldLegend ref={passwordHeading} tabIndex={-1}>{t("resetPasswordFor", { name: passwordTarget.username })}</FieldLegend>
        <p>{t("resetPasswordWarning")}</p>
        <Label>{t("accountNewPassword")} <Input name="password" type="password" autoComplete="new-password" minLength={12} required /></Label>
        <ShadcnButton type="submit">{t("resetPassword")}</ShadcnButton>
        <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={closePasswordForm}>{t("cancelAction")}</ShadcnButton>
      </FieldSet>
    </form>}
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "status", label: t("status"), options: [["", t("allAccounts")], ["active", t("accountActive")], ["inactive", t("accountInactive")]] },
      { name: "role", label: t("accountRole"), options: [["", t("accountRolesAll")], ...roles] },
      { name: "sort", label: t("sortBy"), options: [["", t("username")], ["newest", t("newestAccounts")], ["oldest", t("oldestAccounts")]] },
    ]} />
    {error && <StatusPanel label={error} tone="error" />}
    {notice && <StatusPanel label={notice} />}
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback={t("usersLoadFailed")} retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={t("noMatchingUsers")} />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table compact-admin-table user-accounts-table">
      <TableCaption className="sr-only">{t("userAccounts")}</TableCaption>
      <TableHeader><TableRow>
        <TableHead scope="col">{t("account")}</TableHead>
        <TableHead className="compact-admin-metadata-column" scope="col">{t("accountRole")}</TableHead>
        <TableHead className="compact-admin-metadata-column" scope="col">{t("status")}</TableHead>
        <TableHead className="compact-admin-metadata-column" scope="col">{t("accountCreatedAt")}</TableHead>
        <TableHead scope="col">{t("actions")}</TableHead>
      </TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={item.id}>
        <TableCell><strong>{item.username}</strong><small>{item.display_name}</small>
          <div className="compact-admin-inline-metadata">
            <small>{roleLabel(item.role)} · {item.is_active === "1" ? t("accountActive") : t("accountInactive")}</small>
            <small>{item.created_at} UTC</small>
          </div>
        </TableCell>
        <TableCell className="compact-admin-metadata-column">{roleLabel(item.role)}</TableCell>
        <TableCell className="compact-admin-metadata-column">{item.is_active === "1" ? t("accountActive") : t("accountInactive")}</TableCell>
        <TableCell className="compact-admin-metadata-column">{item.created_at}</TableCell>
        <TableCell>
          {item.id !== user?.id && <form className="cms-row-actions user-role-form" key={item.role} onSubmit={(event) => {
            event.preventDefault();
            const role = String(new FormData(event.currentTarget).get("role") ?? "");
            if (busy || role === item.role) return;
            setConfirmation({
              title: t("accountRoleTitle"),
              description: t("accountRoleDescription", { name: item.username, role: roleLabel(role) }),
              action: "changeAccountRole", destructive: false,
              apply: () => void changeRole(item.id, item.role, role),
            });
          }}>
            <NativeSelect name="role" aria-label={t("accountRoleFor", { name: item.username })} defaultValue={item.role} disabled={busy}>
              <NativeSelectOption value="admin">{t("accountAdministrator")}</NativeSelectOption><NativeSelectOption value="editor">{t("accountEditor")}</NativeSelectOption><NativeSelectOption value="author">{t("accountAuthor")}</NativeSelectOption>
            </NativeSelect>
            <ShadcnButton type="submit" disabled={busy}>{t("saveAccountRole")}</ShadcnButton>
          </form>}
          <div className="cms-row-actions">{item.id !== user?.id && <ShadcnButton type="button" variant="outline" disabled={busy}
            onClick={() => {
              if (item.is_active !== "1") {
                void changeActive(item.id, true);
                return;
              }
              setConfirmation({
                title: t("deactivateAccountTitle"),
                description: t("deactivateAccountDescription", { name: item.username }),
                action: "deactivateAccount", apply: () => void changeActive(item.id, false),
              });
            }}>
            {item.is_active === "1" ? t("deactivateAccount") : t("reactivateAccount")}
          </ShadcnButton>}
            <ShadcnButton type="button" variant="outline" disabled={busy}
              onClick={(event) => {
                passwordTrigger.current = event.currentTarget;
                setPasswordTarget({ id: item.id, username: item.username });
              }}>{t("resetPassword")}</ShadcnButton>
          </div>
        </TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminReviewsPage() {
  const { t } = useTranslation();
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
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table compact-admin-table review-queue-table">
      <TableCaption className="sr-only">Post review queue</TableCaption>
      <TableHeader><TableRow><TableHead scope="col">Post</TableHead><TableHead className="compact-admin-metadata-column" scope="col">Review status</TableHead><TableHead className="compact-admin-metadata-column" scope="col">Last action (UTC)</TableHead><TableHead scope="col">Actions</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={item.id}>
        <TableCell><Link to={`/admin/posts/${item.id}`} state={reviewState}>{item.title}</Link>
          <small><Link to={`/admin/posts/${item.id}/review-history`} state={reviewState}>{t("reviewHistory")}</Link></small>
          <div className="compact-admin-inline-metadata">
            <small>{item.state === "changed" ? "Draft changed" : item.state}</small>
            <small>{item.actor} · {item.changed_at}</small>
          </div>
          {item.return_note && <p>{item.return_note}</p>}
        </TableCell>
        <TableCell className="compact-admin-metadata-column">{item.state === "changed" ? "Draft changed" : item.state}</TableCell>
        <TableCell className="compact-admin-metadata-column">{item.actor}<small>{item.changed_at}</small></TableCell>
        <TableCell><div className="cms-row-actions">
          {item.state === "submitted" && <>
            <ShadcnButton type="button" disabled={busy} onClick={() => void transition(item.id, item.updated_at, "approve")}>{t("approveReview")}</ShadcnButton>
            <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy}
              onClick={() => { setReturnTarget({ id: item.id, version: item.updated_at }); setReturnNote(""); }}>{t("returnForChanges")}</ShadcnButton>
          </>}
          {item.state === "changed" && <ShadcnButton type="button" disabled={busy}
            onClick={() => void transition(item.id, item.updated_at, "submit")}>{t("submitNewVersion")}</ShadcnButton>}
          {item.state === "approved" && <ShadcnButton type="button" disabled={busy}
            aria-label={t("publishApprovedDraft")}
            onClick={() => void transition(item.id, item.updated_at, "publish")}>{t("publishContent")}</ShadcnButton>}
        </div>
        {item.state === "submitted" && returnTarget?.id === item.id && returnTarget.version === item.updated_at && <form className="admin-form" onSubmit={(event) => {
          event.preventDefault();
          if (!busy) void transition(item.id, item.updated_at, "return", returnNote.trim());
        }}>
          <Label>Review notes <Textarea rows={3} maxLength={1000} value={returnNote} disabled={busy}
            onChange={(event) => setReturnNote(event.target.value)} /></Label>
          <div className="admin-actions">
            <ShadcnButton type="submit" disabled={busy}>{t("confirmReturn")}</ShadcnButton>
            <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={() => setReturnTarget(null)}>{t("cancelAction")}</ShadcnButton>
          </div>
        </form>}
        </TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminReviewHistoryPage() {
  const { t } = useTranslation();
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
      <Link to={{ pathname: "/admin/reviews", search: state.reviewQueueSearch }}>{t("backToReviewQueue")}</Link>}
    <Link to={user?.role === "author" ? { pathname: "/admin/posts", search: state?.listSearch ?? "" } : `/admin/posts/${id}`}
      state={state}>{t(user?.role === "author" ? "backToMyDrafts" : "backToPost")}</Link>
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
  const { t } = useTranslation();
  const { user } = useAuth();
  return <StatusPanel label={t("wordpressImporterDisabled")}>
    {user?.role === "admin"
      ? <Link to="/admin/plugins">{t("wordpressManageImporter")}</Link>
      : <p>{t("wordpressAskAdmin")}</p>}
  </StatusPanel>;
}

function AdminWordPressImportsPage() {
  const { t } = useTranslation();
  const { resource, query, pageHref, applyFilters } = useAdminList("wordpress-imports");
  const importer = useResource(getWordPressImporter, "wordpress-importer");
  useDocumentTitle(t("wordpressImports"));
  const sourceStatuses = {
    publish: t("publishedStatus"), draft: t("draftStatus"), pending: t("wordpressStatusPending"),
    private: t("privateVisibility"), future: t("scheduledStatus"),
  };
  return <section className="content-column admin-page">
    <h1>{t("wordpressImports")}</h1>
    {importer.data?.enabled === false && <WordPressImporterDisabledNotice />}
    <ShadcnButton asChild variant="outline"><Link to="/admin/wordpress-imports/attachments">{t("attachmentTransfers")}</Link></ShadcnButton>
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "kind", label: t("contentType"), options: [["", t("allContent")], ["post", t("articles")], ["page", t("pages")]] },
      { name: "status", label: t("wordpressSourceStatus"), options: [["", t("allStatuses")], ...Object.entries(sourceStatuses)] },
    ]} />
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback={t("wordpressImportsFailed")} retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={t("wordpressNoImports")} />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table compact-admin-table">
      <TableHeader><TableRow><TableHead className="compact-admin-metadata-column" scope="col">{t("wordpressSource")}</TableHead><TableHead scope="col">{t("activityContent")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("wordpressSourceStatus")}</TableHead><TableHead scope="col">{t("wordpressCurrentStatus")}</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => {
        const statusKey = postStatuses.find(([status]) => status === item.current_status)?.[1];
        const sourceStatus = sourceStatuses[item.source_status as keyof typeof sourceStatuses] ?? item.source_status;
        return <TableRow key={JSON.stringify([item.source, item.source_id])}>
          <TableCell className="compact-admin-metadata-column">{item.source}<small>#{item.source_id} · {t(item.kind === "post" ? "articles" : "pages")}</small></TableCell>
          <TableCell>{item.current_status === "trash" || item.current_status === "removed"
            ? item.title || t("wordpressRemovedContent")
            : <Link to={`/admin/${item.kind === "post" ? "posts" : "pages"}/${item.content_id}`}>{item.title}</Link>}
            <div className="compact-admin-inline-metadata">
              <small>{item.source} #{item.source_id} · {t(item.kind === "post" ? "articles" : "pages")}</small>
              <small>{t("wordpressSourceStatus")}: {sourceStatus}</small>
              {item.source_published_at && <small>{item.source_published_at}</small>}
            </div>
          </TableCell>
          <TableCell className="compact-admin-metadata-column">{sourceStatus}<small>{item.source_published_at}</small></TableCell>
          <TableCell>{statusKey ? t(statusKey) : t("wordpressRemovedContent")}</TableCell>
        </TableRow>;
      })}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminWordPressAttachmentsPage() {
  const { t } = useTranslation();
  const { resource, query, pageHref, applyFilters } = useAdminList("wordpress-attachment-transfers");
  const importer = useResource(getWordPressImporter, "wordpress-importer");
  const importerEnabled = importer.data?.enabled === true;
  const uploadLimit = importer.data?.max_upload_bytes ?? 10 * 1024 * 1024;
  const uploadLimitMiB = uploadLimit / (1024 * 1024);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [notice, setNotice] = useState("");
  useDocumentTitle(t("attachmentTransfers"));
  const stages: Record<string, string> = {
    preflight: t("attachmentPreflight"), lookup: t("attachmentLookup"), local_file: t("attachmentLocalCheck"), upload: t("attachmentUpload"),
  };
  const statuses = { uploaded: t("attachmentUploaded"), already_imported: t("attachmentReused"), failed: t("publicationFailure") };
  async function retry(source: string, sourceId: string, form: HTMLFormElement) {
    const fields = new FormData(form);
    const file = fields.get("file");
    if (!(file instanceof File) || file.size === 0) { setError(t("chooseReviewedAttachment")); return; }
    const extension = wordpressAttachmentExtension(file.name);
    if (!extension) { setError(t("missingAttachmentExtension")); return; }
    const prefix = `wxr-${source}-${sourceId}.`;
    setBusy(true);
    setError("");
    setNotice("");
    let outcome: "uploaded" | "already_imported" | "failed" = "failed";
    let stage = "lookup";
    try {
      const result = await listAdminCollection("media", new URLSearchParams({ q: prefix, page_size: "100" }));
      const matches = result.items.filter(({ original_name }) => original_name.startsWith(prefix));
      if (Number(result.total_pages) > 1 || matches.length > 1) throw new Error(t("attachmentMatchesAmbiguous"));
      if (matches.length === 0) {
        stage = "local_file";
        if (file.size > uploadLimit) {
          throw new Error(t("attachmentTooLarge", { size: file.size.toLocaleString(), limit: uploadLimitMiB }));
        }
        stage = "upload";
        const upload = new FormData();
        upload.set("wordpress_transfer", "1");
        upload.set("file", file, `${prefix}${extension}`);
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
      setError(errorMessage(reason, t("attachmentRetryFailed")));
    }

    try {
      await recordWordPressAttachmentTransfer({
        source, source_id: sourceId, status: outcome, failure_stage: outcome === "failed" ? stage : "",
      });
      if (outcome !== "failed") {
        form.reset();
        setNotice(outcome === "uploaded" ? t("attachmentUploadComplete") : t("attachmentReuseComplete"));
      }
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, t("attachmentResultSaveFailed")));
    } finally {
      setBusy(false);
    }
  }

  return <section className="content-column admin-page">
    <ShadcnButton asChild variant="ghost"><Link to="/admin/wordpress-imports">{t("wordpressImports")}</Link></ShadcnButton>
    <h1>{t("attachmentTransfers")}</h1>
    {importer.data?.enabled === false && <WordPressImporterDisabledNotice />}
    {importer.error !== null && <ErrorState error={importer.error} fallback={t("wordpressImporterCheckFailed")} retry={importer.retry} />}
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "status", label: t("publicationResult"), options: [["", t("allPublicationResults")], ["failed", t("publicationFailure")], ["uploaded", t("attachmentUploaded")], ["already_imported", t("attachmentReused")]] },
      { name: "failure_stage", label: t("attachmentStage"), options: [["", t("allAttachmentStages")], ...Object.entries(stages)] },
    ]} />
    {notice && <StatusPanel label={notice} />}
    {error && <StatusPanel label={error} tone="error" />}
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback={t("attachmentTransfersLoadFailed")} retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={t("noAttachmentTransfers")} />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table compact-admin-table wordpress-transfers-table">
      <TableCaption className="sr-only">{t("attachmentTransfers")}</TableCaption>
      <TableHeader><TableRow><TableHead className="compact-admin-metadata-column" scope="col">Source</TableHead><TableHead scope="col">{t("attachmentId")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("attachmentLatestResult")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("attachmentStage")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("activityTime")}</TableHead><TableHead scope="col">{t("actions")}</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={JSON.stringify([item.source, item.source_id])}>
        <TableCell className="compact-admin-metadata-column">{item.source}</TableCell>
        <TableCell><span>{item.source_id}</span>
          <div className="compact-admin-inline-metadata">
            <small>{item.source}</small><small>{statuses[item.status]}</small>
            {stages[item.failure_stage] && <small>{stages[item.failure_stage]}</small>}
            <small>{item.updated_at} UTC</small>
          </div>
        </TableCell>
        <TableCell className="compact-admin-metadata-column">{statuses[item.status]}</TableCell>
        <TableCell className="compact-admin-metadata-column">{stages[item.failure_stage] ?? "—"}</TableCell>
        <TableCell className="compact-admin-metadata-column">{item.updated_at}</TableCell>
        <TableCell>{canRetryWordPressAttachment(importerEnabled, item.status, item.failure_stage) &&
          <Collapsible><CollapsibleTrigger asChild>
            <ShadcnButton type="button" variant="outline" disabled={busy}>{t("retryWithFile")}</ShadcnButton>
          </CollapsibleTrigger><CollapsibleContent forceMount>
            <form aria-label={t("retryAttachmentId", { id: item.source_id })} onSubmit={(event) => {
              event.preventDefault();
              if (!busy) void retry(item.source, item.source_id, event.currentTarget);
            }}>
              <FieldSet className="editor-fields" disabled={busy}>
                <Label>{t("reviewedAttachmentFile", { limit: uploadLimitMiB })} <Input type="file" name="file" accept={wordpressAttachmentAccept} required /></Label>
                <Label>{t("mediaAltText")} <Input name="alt_text" /></Label>
                <Label>{t("mediaCaption")} <Textarea name="caption" maxLength={500} rows={2} /></Label>
                <ShadcnButton type="submit">{t("retryAttachment")}</ShadcnButton>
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
  const { t } = useTranslation();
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
    <ShadcnButton asChild variant="ghost"><Link to="/admin/plugins">← {t("plugins")}</Link></ShadcnButton>
    <h1>OSS cleanup</h1>
    <AdminListFilters query={query} apply={applyFilters} filters={[
      { name: "status", label: "Status", options: [["", "All objects"], ["queued", "Queued for deletion"], ["expired", "Expired upload reservation"], ["failed", "Has recorded failure"]] },
      { name: "sort", label: "Sort", options: [["", "Object key"], ["recent_failure", "Most recent failure"]] },
    ]} />
    <p>Run cleanup now processes one batch from the full queue.</p>
    <div className="admin-actions">
      <ShadcnButton type="button" onClick={() => void runCleanup()} disabled={resource.loading || running || !resource.data}>
        {t(running ? "runningCleanup" : "runCleanup")}
      </ShadcnButton>
      <ShadcnButton type="button" variant="outline" onClick={resource.retry} disabled={resource.loading || running}>{t("refreshQueue")}</ShadcnButton>
    </div>
    {notice && <StatusPanel label={notice} />}
    {failure && <StatusPanel label={failure} tone="error" />}
    {resource.loading && <StatusPanel label="Loading cleanup queue…" busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load the cleanup queue." retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label="No objects awaiting cleanup." />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table compact-admin-table">
      <TableCaption className="sr-only">OSS cleanup queue</TableCaption>
      <TableHeader><TableRow><TableHead scope="col">Object key</TableHead><TableHead scope="col">Status</TableHead><TableHead className="compact-admin-metadata-column" scope="col">Reservation expired (UTC)</TableHead><TableHead className="compact-admin-metadata-column" scope="col">Last failure (UTC)</TableHead><TableHead scope="col">Actions</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={item.object_key}>
        <TableCell>{item.object_key}
          <div className="compact-admin-inline-metadata">
            {item.expired_at && <small>Expired {item.expired_at} UTC</small>}
            {item.failed_at && <small>Failed {item.failed_at} UTC</small>}
          </div>
        </TableCell>
        <TableCell>{item.state === "queued" ? "Queued for deletion" : "Expired upload reservation"}</TableCell>
        <TableCell className="compact-admin-metadata-column">{item.expired_at || "—"}</TableCell>
        <TableCell className="compact-admin-metadata-column">{item.failed_at || "—"}</TableCell>
        <TableCell><ShadcnButton type="button" disabled={running} aria-label={t(item.failed_at ? "retryCleanupObject" : "cleanUpObject", { name: item.object_key })}
          onClick={() => void runCleanup(item.object_key)}>{t(item.failed_at ? "retryAction" : "cleanUp")}</ShadcnButton></TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminMediaUploadHistoryPage() {
  const { t } = useTranslation();
  const { user } = useAuth();
  const { state, search } = useLocation();
  const mediaListSearch = typeof state?.mediaListSearch === "string" ? state.mediaListSearch : "";
  const { resource, query, pageHref, applyFilters } = useAdminList("media-upload-history");
  useDocumentTitle("Media upload history");
  const outcomes = [["uploaded", "Uploaded"], ["storage_failed", "Storage write failed"],
    ["metadata_failed", "Metadata write failed"], ["confirmation_failed", "Upload could not be confirmed"]] as const;
  const labels = new Map<string, string>(outcomes);
  return <section className="content-column admin-page">
    <Link to={{ pathname: "/admin/media", search: mediaListSearch }}>← {t("mediaLibrary")}</Link>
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
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table compact-admin-table">
      <TableCaption className="sr-only">Recorded media uploads</TableCaption>
      <TableHeader><TableRow><TableHead scope="col">File</TableHead><TableHead className="compact-admin-metadata-column" scope="col">Provider</TableHead><TableHead scope="col">Outcome</TableHead><TableHead scope="col">Media ID</TableHead><TableHead className="compact-admin-metadata-column" scope="col">Time (UTC)</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={item.id}>
        <TableCell>
          <strong>{item.original_name}</strong>
          <div className="compact-admin-inline-metadata">
            <small>{item.provider === "oss" ? "Alibaba Cloud OSS" : "Local filesystem"}</small>
            <small>{item.created_at} UTC</small>
          </div>
        </TableCell>
        <TableCell className="compact-admin-metadata-column">{item.provider === "oss" ? "Alibaba Cloud OSS" : "Local filesystem"}</TableCell>
        <TableCell>{labels.get(item.outcome)}
          {user?.role === "admin" && item.outcome === "storage_failed" && <small><Link to="/admin/plugins">{t("storageSettings")}</Link></small>}
          {item.media_id === "0" && (item.outcome === "metadata_failed" || item.outcome === "confirmation_failed") &&
            <small><Link to={{ pathname: "/admin/media", search: new URLSearchParams({ q: item.original_name }).toString() }}
              state={{ uploadHistorySearch: search, mediaListSearch }}>{t("findMediaFile")}</Link></small>}
        </TableCell><TableCell>{item.media_id === "0" ? "—" : <Link to={{ pathname: "/admin/media", search: mediaListSearch, hash: `#media-${item.media_id}` }}>{item.media_id}</Link>}</TableCell><TableCell className="compact-admin-metadata-column">{item.created_at}</TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminPublicationRunsPage() {
  const { t } = useTranslation();
  const { resource, query, pageHref, applyFilters } = useAdminList("publication-runs");
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [publishedCount, setPublishedCount] = useState<number | null>(null);
  useDocumentTitle(t("publicationRuns"));

  async function retryPublication() {
    setBusy(true);
    setError("");
    setPublishedCount(null);
    try {
      const result = await retryAdminPublication();
      if (result.status === "error") setError(result.message);
      else setPublishedCount(result.published_count);
      resource.retry();
    } catch (reason) {
      setError(errorMessage(reason, t("runPublicationFailed")));
    } finally {
      setBusy(false);
    }
  }

  return <section className="content-column admin-page">
    <div className="admin-heading publication-runs-heading">
      <h1>{t("publicationRuns")}</h1>
      <ShadcnButton type="button" disabled={busy} onClick={() => void retryPublication()}>{busy ? t("checkingPublication") : t("runDuePublication")}</ShadcnButton>
    </div>
    <AdminListFilters query={query} apply={applyFilters} dateField="recorded" filters={[
      { name: "status", label: t("publicationResult"), options: [["", t("allPublicationResults")], ["ok", t("publicationSuccess")], ["error", t("publicationFailure")]] },
      { name: "sort", label: t("sortBy"), options: [["", t("newestRun")], ["oldest", t("oldestRun")]] },
    ]} />
    {publishedCount !== null && <StatusPanel label={publishedCount === 0 ? t("noDuePublication") : t("publishedScheduledCount", { number: publishedCount })} />}
    {error && <StatusPanel label={error} tone="error" />}
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback={t("loadPublicationRunsFailed")} retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={t("noPublicationRuns")} />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table compact-admin-table">
      <TableCaption className="sr-only">{t("recordedPublicationRuns")}</TableCaption>
      <TableHeader><TableRow><TableHead className="compact-admin-metadata-column" scope="col">{t("activityTime")}</TableHead><TableHead scope="col">{t("publicationResult")}</TableHead><TableHead scope="col">{t("publishedPostColumn")}</TableHead><TableHead scope="col">{t("publicationRunDetails")}</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((run) => <TableRow key={run.id}>
        <TableCell className="compact-admin-metadata-column">{run.created_at}</TableCell>
        <TableCell>{run.status === "ok" ? t("publicationSuccess") : t("publicationFailure")}
          <div className="compact-admin-inline-metadata"><small>{run.created_at} UTC</small></div>
        </TableCell><TableCell>{run.published_count}</TableCell><TableCell>{run.status === "ok" && Number(run.published_count) === 0 ? t("noDuePublication") : run.message}</TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function AdminActivityPage() {
  const { t } = useTranslation();
  useDocumentTitle(t("publicationActivity"));
  const { resource, query, pageHref, applyFilters } = useAdminList("activity");
  const statusLabel = (value: string) => {
    const key = postStatuses.find(([status]) => status === value)?.[1];
    return key ? t(key) : value;
  };
  return <section className="content-column admin-page">
    <h1>{t("publicationActivity")}</h1>
    <AdminListFilters query={query} apply={applyFilters} dateField="recorded" filters={[
      { name: "kind", label: t("contentType"), options: [["", t("allContent")], ["post", t("articles")], ["page", t("pages")]] },
      { name: "status", label: t("resultingStatus"), options: [["", t("allStatuses")], ...postStatuses.filter(([value]) => value !== "" && value !== "trash").map(([value, key]) => [value, t(key)] as const)] },
    ]} />
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback={t("activityLoadFailed")} retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={t("noMatchingActivity")} />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table compact-admin-table">
      <TableCaption className="sr-only">{t("publicationStatusChanges")}</TableCaption>
      <TableHeader><TableRow><TableHead scope="col">{t("activityContent")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("previousStatus")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("status")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("activityAccount")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("activityTime")}</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={`${item.kind}:${item.revision_id}`}>
        <TableCell><strong>{item.title}</strong><small>{t(item.kind === "page" ? "pages" : "articles")} #{item.content_id}</small>
          <div className="compact-admin-inline-metadata">
            <small>{item.previous_status ? `${statusLabel(item.previous_status)} → ${statusLabel(item.status)}` : statusLabel(item.status)}</small>
            <small>{item.actor}</small><small>{item.created_at} UTC</small>
          </div>
        </TableCell>
        <TableCell className="compact-admin-metadata-column">{statusLabel(item.previous_status) || "—"}</TableCell>
        <TableCell className="compact-admin-metadata-column">{statusLabel(item.status)}</TableCell>
        <TableCell className="compact-admin-metadata-column">{item.actor}</TableCell><TableCell className="compact-admin-metadata-column">{item.created_at}</TableCell>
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
  const { t } = useTranslation();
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
    {selected?.status === "published" && selected.is_private !== "1" && <Link to={`/pages/${encodeURIComponent(selected.slug)}`} target="_blank" rel="noreferrer">{t("previewSelectedPage")}</Link>}
    <div className="admin-actions">
      <ShadcnButton type="button" variant="outline" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>{t("choosePublishedPage")}</ShadcnButton>
      {value !== "0" && <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => { onChange("0"); setOpen(false); }}>{t("useLatestArticles")}</ShadcnButton>}
    </div>
    {open && <section aria-label="Published pages">
      <div className="cms-filters">
        <Label>Find page <Input type="search" value={input} onChange={(event) => setInput(event.target.value)} onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            setSearch({ q: input.trim(), page: 1 });
          }
        }} /></Label>
        <ShadcnButton type="button" onClick={() => setSearch({ q: input.trim(), page: 1 })}>{t("searchPages")}</ShadcnButton>
      </div>
      {list.loading && <StatusPanel label="Loading published pages…" busy />}
      {list.error !== null && <ErrorState error={list.error} fallback="Unable to load published pages." retry={list.retry} />}
      {list.data?.items.length === 0 && <p>No matching published pages.</p>}
      {list.data && <>
        <ul>{list.data.items.map((page) => <li key={page.id}>
          <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => { onChange(page.id); setOpen(false); }}>{page.title}</ShadcnButton>
        </li>)}</ul>
        {Number(list.data.total_pages) > 1 && <div className="admin-actions">
          <ShadcnButton type="button" disabled={Number(list.data.page) <= 1} onClick={() => setSearch({ ...search, page: Number(list.data?.page) - 1 })}>{t("previousPublishedPages")}</ShadcnButton>
          <ShadcnButton type="button" disabled={Number(list.data.page) >= Number(list.data.total_pages)} onClick={() => setSearch({ ...search, page: Number(list.data?.page) + 1 })}>{t("nextPublishedPages")}</ShadcnButton>
        </div>}
      </>}
    </section>}
  </FieldSet>;
}

function SettingsArticlePreview({ limit, tagline }: { limit: number; tagline: string }) {
  const { t } = useTranslation();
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
      <ShadcnButton type="button" disabled={posts.loading || currentPage <= 1} onClick={() => setRequestedPage(currentPage - 1)}>{t("previousPage")}</ShadcnButton>
      <span>Page {currentPage} of {totalPages}</span>
      <ShadcnButton type="button" disabled={posts.loading || currentPage >= totalPages} onClick={() => setRequestedPage(currentPage + 1)}>{t("nextPage")}</ShadcnButton>
    </nav>}
  </div>;
}

function SettingsPreview({ settings }: { settings: Record<string, string> }) {
  const { t } = useTranslation();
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

  return <section className={`settings-preview${settings.public_theme === "classic" ? " classic-theme" : ""}`} aria-label={t("settingsPreview")}>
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
  const { t } = useTranslation();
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
    <DisclosureButton>{t("chooseSiteContent")}</DisclosureButton><CollapsibleContent forceMount>
    <div className="editor-fields">
      <Label>Destination type <NativeSelect value={collection} onChange={(event) => {
        setCollection(event.target.value as typeof collection);
        setSearch({ q: input.trim(), page: 1 });
      }}><NativeSelectOption value="categories">Categories</NativeSelectOption><NativeSelectOption value="tags">Tags</NativeSelectOption><NativeSelectOption value="posts">Articles</NativeSelectOption><NativeSelectOption value="pages">Pages</NativeSelectOption></NativeSelect></Label>
      <Label>Search destinations <Input type="search" value={input} onChange={(event) => setInput(event.target.value)}
        onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) { event.preventDefault(); find(); }
        }} /></Label>
      <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={find}>{t("findDestinations")}</ShadcnButton>
      {resource.loading && <StatusPanel label="Loading destinations…" busy />}
      {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load destinations." retry={resource.retry} />}
      {resource.data?.items.length === 0 && <p>No matching destinations.</p>}
      {resource.data && <ul>{resource.data.items.map((item) => {
        const name = "name" in item ? item.name : item.title;
        return <li key={item.id}><ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!/^(?:[a-zA-Z0-9_-]|[^\x00-\x7F])+$/.test(item.slug)}
          onClick={() => { select(`/${collection}/${encodeURIComponent(item.slug)}`, name); setOpen(false); }}>{name}</ShadcnButton></li>;
      })}</ul>}
      {resource.data && total > 1 && <nav className="pagination" aria-label="Destination term results">
        <ShadcnButton type="button" disabled={page <= 1} onClick={() => setSearch({ ...search, page: page - 1 })}>{t("previousPage")}</ShadcnButton>
        <span>Page {page} of {total}</span>
        <ShadcnButton type="button" disabled={page >= total} onClick={() => setSearch({ ...search, page: page + 1 })}>{t("nextPage")}</ShadcnButton>
      </nav>}
    </div>
  </CollapsibleContent></Collapsible>;
}

type WordPressMenuLink = { menus: string[]; sourceId: string; parentId: string; link: NavigationLink };
type WordPressMenuReview = { menus: string[]; label: string; reason: string };

function WordPressMenuDraft({ links, append }: { links: NavigationLink[]; append: (links: NavigationLink[]) => void }) {
  const { t } = useTranslation();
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
    <DisclosureButton>{t("importWordPressMenu")}</DisclosureButton><CollapsibleContent forceMount>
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
        <DisclosureButton>{t("reviewNestedLinks", { number: needsReview.length })}</DisclosureButton><CollapsibleContent forceMount>
        <p>These links need a parent page in the top level of the public navigation.</p>
        <ul>{needsReview.map(({ sourceId, link }, index) => <li key={`${sourceId}:${index}`}>{link.label} · {link.href}</li>)}</ul>
      </CollapsibleContent></Collapsible>}
      {reviewOnly.length > 0 && <Collapsible>
        <DisclosureButton>{t("reviewOtherLinks", { number: reviewOnly.length })}</DisclosureButton><CollapsibleContent forceMount>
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
        onClick={() => append([...links, ...additions])}>{t("addLinksToDraft")}</ShadcnButton>
    </>}
  </CollapsibleContent></Collapsible>;
}

function NavigationLinkFields({ value, onChange, disabled }: { value: string; onChange: (value: string) => void; disabled: boolean }) {
  const { t } = useTranslation();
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
  return <FieldSet className="settings-navigation-fields" disabled={disabled}>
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
            <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!previous} onClick={() => move(index, previous.index)}>{t("moveUpAction")}</ShadcnButton>
            <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!next} onClick={() => move(index, next.index)}>{t("moveDownAction")}</ShadcnButton>
            <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => setLinks(links.filter((_, position) => position !== index))}>{t("removeTerm")}</ShadcnButton>
          </div>
      </FieldSet>;
    })}
    <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={links.length >= 20}
      onClick={() => setLinks([...links, { label: "", href: "" }])}>{t("addNavigationLink")}</ShadcnButton>
  </FieldSet>;
}

function AdminSettingsPage() {
  const { t, i18n } = useTranslation();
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
  useDocumentTitle(t("settings"));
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
      const hasConflict = reason instanceof ApiError && reason.code === "settings_conflict";
      setConflict(hasConflict);
      if (!hasConflict) setError(errorMessage(reason, t("settingsSaveFailed")));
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
      setPublished(latest);
      setConflict(false);
      if (keepEdits) {
        const merged = mergeSettingsDraft(published, form, latest);
        const labels = new Map([...fields, ...assets, ["home_page_id", "Homepage"], ["navigation_links", "Navigation links"]]);
        const overlap = merged.overlappingFields.map((key) => labels.get(key) ?? key);
        setForm(merged.form);
        setPreview(true);
        setRecoveryNotice(overlap.length
          ? t("settingsReviewOverlap", { fields: overlap.join(", ") })
          : t("settingsReviewMerged"));
      } else {
        setForm(latest);
      }
    } catch (reason) {
      setError(errorMessage(reason, t("settingsRecoveryFailed")));
    } finally {
      setBusy(false);
    }
  }

  if (resource.loading) return <section className="content-column"><StatusPanel label="Loading admin settings…" busy /></section>;
  if (resource.error) return <section className="content-column"><ErrorState error={resource.error} fallback="Unable to load admin settings." retry={resource.retry} /></section>;

  const fields: [string, string][] = [
    ["site_title", t("settingSiteTitle")], ["site_tagline", t("settingTagline")], ["site_description", t("settingDescription")],
    ["site_footer_text", t("settingFooter")], ["site_about_url", t("settingAboutUrl")], ["site_github_url", t("settingGithubUrl")],
    ["site_x_url", t("settingXUrl")], ["public_theme", t("settingTheme")], ["public_article_page_size", t("settingArticlePageSize")],
    ["public_comment_page_size", t("settingCommentPageSize")],
    ["default_accepting_comments", t("settingDefaultComments")],
    ["author_display_name", t("settingAuthorName")], ["author_bio", t("settingAuthorBio")], ["author_website_url", t("settingAuthorWebsite")],
    ["author_github_url", t("settingAuthorGithub")], ["author_x_url", t("settingAuthorX")],
  ];
  const assets = [["site_logo_media_id", "mediaReferenceSiteLogo"], ["site_favicon_media_id", "mediaReferenceSiteIcon"], ["author_avatar_media_id", "authorAvatar"]] as const;
  return <section className="content-column admin-page">
    <h1>{t("settings")}</h1>
    <form className="admin-form" onSubmit={(event) => { event.preventDefault(); void save(); }}>
      <FieldSet disabled={busy} className="editor-fields">
        {fields.map(([field, label]) => {
          const pageSize = field === "public_article_page_size" || field === "public_comment_page_size";
          return <Label key={field} htmlFor={`setting-${field}`} className="grid min-w-0 gap-1.5">
          <span>{label}</span>
          {field === "public_theme"
            ? <NativeSelect id={`setting-${field}`} value={form[field] ?? "default"} onChange={(event) => update(field, event.target.value)}>
                <NativeSelectOption value="default">{t("settingThemeDefault")}</NativeSelectOption><NativeSelectOption value="classic">{t("settingThemeClassic")}</NativeSelectOption>
              </NativeSelect>
            : field === "default_accepting_comments"
              ? <NativeSelect id={`setting-${field}`} value={form[field] ?? "0"} onChange={(event) => update(field, event.target.value)}>
                  <NativeSelectOption value="0">{t("settingCommentsClosed")}</NativeSelectOption><NativeSelectOption value="1">{t("settingCommentsOpen")}</NativeSelectOption>
                </NativeSelect>
              : <Input id={`setting-${field}`} type={pageSize ? "number" : "text"}
                min={1} max={50} value={form[field] ?? ""} onChange={(event) => update(field, event.target.value)}
                required={field === "site_title" || pageSize} />}
        </Label>;
        })}
      </FieldSet>
      <FieldSet disabled={busy}><HomePagePicker value={form.home_page_id || "0"} onChange={(id) => update("home_page_id", id)} /></FieldSet>
      <NavigationLinkFields disabled={busy} value={form.navigation_links ?? "[]"} onChange={(value) => update("navigation_links", value)} />
      <FieldSet disabled={busy}>
        <FieldLegend>Site and author images</FieldLegend>
        {assets.map(([field, label]) => <div key={field}>
          <Label htmlFor={`setting-${field}`}>{t(label)}</Label>
          <CoverImageSelect id={`setting-${field}`} label={t(label).toLocaleLowerCase(i18n.resolvedLanguage)} version={0}
            value={form[field] === "0" ? "" : form[field] ?? ""} onChange={(id) => update(field, id)} />
        </div>)}
      </FieldSet>
      {error && <StatusPanel label={error} tone="error" />}
      {conflict && <StatusPanel label={t("settingsConflict")} tone="error" />}
      {conflict && <div className="admin-actions">
        <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={() => void recoverSettings(true)}>{t("settingsKeepEdits")}</ShadcnButton>
        <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={() => void recoverSettings(false)}>{t("settingsDiscardConflict")}</ShadcnButton>
      </div>}
      {recoveryNotice && <StatusPanel label={recoveryNotice} />}
      {saved && <StatusPanel label={t("settingsSaved")} />}
      {hasChanges && <p role="status">{t("settingsUnsaved")}</p>}
      <div className="admin-actions">
        <ShadcnButton type="button" variant="outline" className="secondary-button" aria-expanded={preview} onClick={() => setPreview(!preview)}>
          {preview ? t("hideHomepagePreview") : t("previewHomepage")}
        </ShadcnButton>
        {hasChanges && <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={() => {
          setForm(published);
          setRecoveryNotice("");
          setError("");
        }}>{t("discardSettings")}</ShadcnButton>}
        <ShadcnButton type="submit" disabled={busy || conflict}>{busy ? t("publishingSettings") : t("publishSettings")}</ShadcnButton>
      </div>
    </form>
    {preview && <SettingsPreview settings={form} />}
  </section>;
}

const commentStatuses = {
  pending: "statusPending", approved: "statusApproved", spam: "statusSpam", trash: "statusTrash",
} as const;

function AdminCommentsPage() {
  const { t } = useTranslation();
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
  const [outcomes, setOutcomes] = useState<ContentBatchOutcome[]>([]);
  const scopeQuery = new URLSearchParams(query);
  scopeQuery.delete("page");
  const scope = scopeQuery.toString();
  const currentScope = useRef(scope);
  useEffect(() => {
    currentScope.current = scope;
    setSelected([]);
    setStatus("");
    setOutcomes([]);
    setError("");
  }, [scope]);
  useEffect(() => {
    if (selected.length === 0) setStatus("");
  }, [selected.length]);
  useDocumentTitle(t("comments"));
  const summary = moderationSummary(outcomes);

  async function applyStatus(action: ModerationAction | "erase", targets: AdminComment[]) {
    if (busy || targets.length === 0) return;
    const erase = action === "erase";
    setBusy(true);
    setError("");
    try {
      const { results } = await executeCommentModeration(action, targets, {
        moderate: moderateAdminComments,
        erase: eraseAdminComments,
      });
      if (currentScope.current === scope) {
        setOutcomes(results);
        setSelected((rows) => moderationSelectionAfterResults(rows, targets, results));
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
      setReplyNotice(t("replyPublished"));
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
    <h1>{t("comments")}</h1>
    <AdminListFilters query={query} apply={applyFilters} postFilter filters={[
      { name: "status", label: t("status"), options: [["", t("allStatuses")], ...Object.entries(commentStatuses).map(([value, label]) => [value, t(label)] as const)] },
    ]} />
    {user?.role === "admin" && /^[1-9]\d*$/.test(exportPostId) &&
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={exporting}
        onClick={() => void downloadComments()}>{exporting ? t("exportingComments") : t("exportPostComments", { id: exportPostId })}</ShadcnButton>}
    {selected.length > 0 && <div className="admin-actions comment-selection-actions" role="group" aria-label={t("selectedCommentActions")}>
      <span role="status">{t("selectedComments", { number: selected.length })}</span>
      <div className="cms-row-actions">
        <ShadcnButton type="button" disabled={busy || selected.every((item) => item.status === "approved")}
          onClick={() => void applyStatus("approved", selected.filter((item) => item.status !== "approved"))}>{t("approveSelected")}</ShadcnButton>
        <ShadcnButton type="button" disabled={busy} variant="outline" className="secondary-button" onClick={() => setSelected([])}>{t("clearSelection")}</ShadcnButton>
      </div>
      <div className="cms-row-actions">
        <NativeSelect aria-label={t("moderationAction")} value={status} disabled={busy} onChange={(event) => setStatus(event.target.value)}>
          <NativeSelectOption value="">{t("chooseAction")}</NativeSelectOption>
          {moderationActions.map(([value, label]) => <NativeSelectOption key={value} value={value}>{t(label)}</NativeSelectOption>)}
        </NativeSelect>
        <ShadcnButton type="button" variant="outline" disabled={busy || !moderationAction(status)} onClick={() => {
          const action = moderationAction(status);
          if (action) void applyStatus(action, selected);
        }}>{t("applyModeration")}</ShadcnButton>
      </div>
      {user?.role === "admin" && <AlertDialog>
        <AlertDialogTrigger asChild>
          <ShadcnButton type="button" variant="outline" className="text-destructive" disabled={busy}>{t("eraseCommentData")}</ShadcnButton>
        </AlertDialogTrigger>
        <AlertDialogContent>
          <AlertDialogHeader>
            <AlertDialogTitle>{t("eraseCommentTitle")}</AlertDialogTitle>
            <AlertDialogDescription>{t("eraseCommentDescription", { number: selected.length })}</AlertDialogDescription>
          </AlertDialogHeader>
          <AlertDialogFooter>
            <AlertDialogCancel>{t("cancelAction")}</AlertDialogCancel>
            <AlertDialogAction variant="destructive" disabled={busy} onClick={() => void applyStatus("erase", selected)}>
              {t("confirmErase")}
            </AlertDialogAction>
          </AlertDialogFooter>
        </AlertDialogContent>
      </AlertDialog>}
    </div>}
    {error && <StatusPanel label={error} tone="error" />}
    {replyNotice && <StatusPanel label={replyNotice} />}
    {replyTarget && <form className="admin-form" aria-label={t("moderatorReply")} onSubmit={(event) => {
      event.preventDefault();
      void publishReply();
    }}>
      <Label htmlFor="moderator-reply">{t("replyTo", { name: `${replyTarget.author_name} (#${replyTarget.id})` })}</Label>
      <Textarea id="moderator-reply" rows={4} required maxLength={4000} value={replyBody} disabled={busy}
        onChange={(event) => setReplyBody(event.target.value)} />
      <div className="admin-actions">
        <ShadcnButton type="submit" disabled={busy}>{t("publishReply")}</ShadcnButton>
        <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={() => { setReplyTarget(null); setReplyBody(""); }}>{t("cancelReply")}</ShadcnButton>
      </div>
    </form>}
    {outcomes.length > 0 && <StatusPanel label={t(summary.key, { updated: summary.updated, total: summary.total })} tone={outcomes.some(({ outcome }) => outcome) ? "error" : undefined}>
      {outcomes.some(({ outcome }) => outcome) && <ul>
        {outcomes.filter(({ outcome }) => outcome).map(({ id, outcome, error }) => <li key={id}>#{id} · {error === "comment_conflict" ? t("commentConflict") : outcome}</li>)}
      </ul>}
      {outcomes.some(({ outcome }) => !outcome) && <Collapsible>
        <CollapsibleTrigger asChild><ShadcnButton type="button" variant="outline">{t("updatedCommentIds")}</ShadcnButton></CollapsibleTrigger>
        <CollapsibleContent forceMount><ul>{outcomes.filter(({ outcome }) => !outcome).map(({ id }) => <li key={id}>#{id}</li>)}</ul></CollapsibleContent>
      </Collapsible>}
    </StatusPanel>}
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ReaderLoadError retry={resource.retry} />}
    {resource.data?.items.length === 0 && <StatusPanel label={t("noMatchingComments")} />}
    {!!resource.data?.items.length && <div className="admin-table-wrap"><Table className="admin-table compact-admin-table comment-moderation-table">
      <TableCaption className="sr-only">{t("moderationQueue")}</TableCaption>
      <TableHeader><TableRow><TableHead scope="col"><span className="compact-admin-select-label">{t("select")}</span></TableHead><TableHead scope="col">{t("comment")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("post")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("status")}</TableHead><TableHead className="compact-admin-metadata-column" scope="col">{t("submittedUtc")}</TableHead><TableHead scope="col">{t("actions")}</TableHead></TableRow></TableHeader>
      <TableBody>{resource.data.items.map((item) => <TableRow key={item.id}>
        <TableCell><Checkbox aria-label={t("selectComment", { id: item.id })} checked={selected.some(({ id }) => id === item.id)} disabled={busy}
          onCheckedChange={(checked) => {
            if (checked === true && selected.length >= 100) { setError("You can select up to 100 comments."); return; }
            setError("");
            setSelected(checked === true ? [...selected, item] : selected.filter(({ id }) => id !== item.id));
          }} /></TableCell>
        <TableCell><strong>{item.author_name}</strong><small>#{item.id}{item.parent_comment_id !== "0" && ` · Reply to #${item.parent_comment_id}`}</small><p>{item.body}</p>
          <div className="compact-admin-inline-metadata">
            <Link to={`/admin/comments?post_id=${item.post_id}`}>{item.post_title}</Link>
            <small>{t(commentStatuses[item.status as keyof typeof commentStatuses], { defaultValue: item.status })} · {item.created_at}</small>
          </div>
        </TableCell>
        <TableCell className="compact-admin-metadata-column"><Link to={`/admin/comments?post_id=${item.post_id}`}>{item.post_title}</Link><small>#{item.post_id}</small></TableCell>
        <TableCell className="compact-admin-metadata-column">{t(commentStatuses[item.status as keyof typeof commentStatuses], { defaultValue: item.status })}</TableCell><TableCell className="compact-admin-metadata-column">{item.created_at}</TableCell>
        <TableCell><div className="cms-row-actions">{item.status !== "approved" && <ShadcnButton type="button" variant="outline" className="secondary-button"
          aria-label={t("approveCommentLabel", { id: item.id })} disabled={busy}
          onClick={() => void applyStatus("approved", [item])}>{t("approveComment")}</ShadcnButton>}
          {item.status === "approved" && item.parent_comment_id === "0" && item.post_is_public === "1" &&
          <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy || !!replyTarget} onClick={() => {
            setReplyNotice("");
            setReplyTarget(item);
          }}>{t("reply")}</ShadcnButton>}</div></TableCell>
      </TableRow>)}</TableBody>
    </Table></div>}
    {resource.data && <AdminListPager data={resource.data} createHref={pageHref} />}
  </section>;
}

function MediaReferenceBackLink() {
  const { t } = useTranslation();
  const { state } = useLocation();
  const source = state?.mediaReferenceReturn;
  if (typeof source?.id !== "string" || !/^[1-9][0-9]*$/.test(source.id)) return null;
  return <ShadcnButton asChild variant="outline"><Link
    to={{ pathname: "/admin/media", search: source.search, hash: `#media-${source.id}` }}
    state={{ mediaReferencePage: source }}>← {t("backToMediaReferences")}</Link></ShadcnButton>;
}

const mediaReferenceKindKeys = new Map<string, "articles" | "pages" | "revisions" | "mediaReferenceProfile" | "settings" | "mediaReferenceWorkingCopy" | "markdownTemplates">([
  ["post", "articles"], ["page", "pages"], ["post_history", "revisions"], ["page_history", "revisions"],
  ["profile", "mediaReferenceProfile"], ["setting", "settings"],
  ["working_copy", "mediaReferenceWorkingCopy"], ["template", "markdownTemplates"],
]);

function MediaReferences({ id }: { id: string }) {
  const { t } = useTranslation();
  const { user } = useAuth();
  const { search, state: locationState } = useLocation();
  const previous = locationState?.mediaReferencePage;
  const [page, setPage] = useState(() => previous?.id === id ? positivePage(String(previous.page)) : 1);
  const resource = useResource(() => listAdminMediaReferences(id, page), `${id}:${page}`);
  return <section aria-label={t("mediaReferenceHeading")}>
    <h2>{t("mediaReferenceHeading")}</h2>
    {resource.loading && <StatusPanel label={t("loading")} busy />}
    {resource.error !== null && <ErrorState error={resource.error} fallback={t("mediaReferenceLoadFailed")} retry={resource.retry} />}
    {resource.data?.items.length === 0 && <p>{t("mediaNoReferences")}</p>}
    {!!resource.data?.items.length && <ul>{resource.data.items.map(({ kind, id: ownerId, label, state }) => {
      const isContent = kind === "post" || kind === "page";
      const target = mediaReferenceTarget({ kind, id: ownerId, label, state }, user?.role);
      const kindKey = mediaReferenceKindKeys.get(kind);
      const stateKey = postStatuses.find(([value]) => value === state)?.[1];
      const displayLabel = kind === "setting" ? t(ownerId === "site_logo_media_id" ? "mediaReferenceSiteLogo" : "mediaReferenceSiteIcon")
        : kind === "working_copy" ? t(ownerId.includes(":posts:") ? "articles" : "pages") : label;
      return <li key={`${kind}:${ownerId}`}>
        {target ? <Link to={target} state={kind === "post_history" || kind === "page_history" || (isContent && state !== "trash")
          ? { mediaReferenceReturn: { id, search, page: Number(resource.data?.page ?? page) } } : undefined}>{displayLabel}</Link> : displayLabel}
        {kindKey && ` · ${t(kindKey)}`}{stateKey && ` · ${t(stateKey)}`}
      </li>;
    })}</ul>}
    {resource.data && Number(resource.data.total_pages) > 1 && <nav className="pagination" aria-label={t("pagination")}>
      <ShadcnButton type="button" disabled={Number(resource.data.page) <= 1} onClick={() => setPage(Number(resource.data?.page) - 1)}>{t("previousPage")}</ShadcnButton>
      <span>{t("pageOf", { page: resource.data.page, total: resource.data.total_pages })}</span>
      <ShadcnButton type="button" disabled={resource.data.page === resource.data.total_pages} onClick={() => setPage(Number(resource.data?.page) + 1)}>{t("nextPage")}</ShadcnButton>
    </nav>}
  </section>;
}

function MediaPublicLink({ path }: { path: string }) {
  const { t } = useTranslation();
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
      <a href={path}>{t("openOriginalFile")}</a>
      <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => void copy()}>{t("copyFileUrl")}</ShadcnButton>
    </div>
    {copyStatus === "copied" && <StatusPanel label={t("fileUrlCopied")} />}
    {copyStatus === "manual" && <Label>{t("copyFileUrlManually")}
      <Input readOnly value={url} onFocus={(event) => event.currentTarget.select()} />
    </Label>}
  </>;
}

function mediaReferenceStatus(t: TFunction, status?: string) {
  if (status === "referenced") return t("mediaReferenced");
  if (status === "revision_only") return t("mediaRevisionOnly");
  if (status === "no_current_reference") return t("mediaUnreferenced");
  return "—";
}

function AdminMediaPage() {
  const { t } = useTranslation();
  const [confirmation, setConfirmation] = useState<ContentConfirmation | null>(null);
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
  const [viewError, setViewError] = useState(false);
  const view = chosenView?.key === viewKey ? chosenView.view : viewPreference.data?.media_view ?? "grid";
  const { resource, query, pageHref, applyFilters } = useAdminList("media", view === "list" && columns.visible("Content reference"));

  async function changeView(next: "grid" | "list") {
    if (viewPreference.loading || savingView || next === view) return;
    setChosenView({ key: viewKey, view: next });
    setSavingView(true);
    setViewError(false);
    try {
      await adminMediaView(next);
    } catch {
      setChosenView({ key: viewKey, view });
      setViewError(true);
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
  const mediaDetailsHeading = useRef<HTMLHeadingElement>(null);
  useEffect(() => {
    if (mediaDetails) mediaDetailsHeading.current?.focus();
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
    if (selected.length !== 1) {
      setReplacement(null);
      if (replacementInput.current) replacementInput.current.value = "";
    }
  }, [selected.length]);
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
  useDocumentTitle(t("media"));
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
  const deleteSelected = async () => { if (!selected.length) { setError("Select media first."); return; } setBusy(true); setError(""); setBulkResult(null); try { const result = await bulkDeleteAdminMedia(selected); setBulkResult(result);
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
  return <section className="content-column admin-page">
    <ContentConfirmationDialog confirmation={confirmation} dismiss={() => setConfirmation(null)} />
    <h1 ref={mediaHeading} tabIndex={-1}>{t("media")}</h1>
  {typeof location.state?.uploadHistorySearch === "string" &&
    <Link to={{ pathname: "/admin/media/upload-history", search: location.state.uploadHistorySearch }}
      state={{ mediaListSearch: location.state.mediaListSearch }}>← {t("backToUploadHistory")}</Link>}
  <Link to="/admin/media/upload-history" state={{ mediaListSearch: location.search }}>{t("uploadHistory")}</Link>
  <form className="admin-form" onSubmit={(event) => { event.preventDefault(); if (!busy) void upload(event.currentTarget); }}>
    {storage.data && <p>
      {t("defaultUploadStorage", {
        storage: storage.data.default_media_storage === "local" ? t("localFilesystem") :
          storage.data.items.find((plugin) => plugin.id === storage.data?.default_media_storage)?.name ?? storage.data.default_media_storage,
      })}{" "}
      <Link to="/admin/plugins">{t("storageSettings")}</Link>
    </p>}
    <FieldSet className="editor-fields" disabled={busy}>
      <Label>{t("uploadFiles")} <Input id="media-file" type="file" multiple onChange={(event) => {
        setFiles(Array.from(event.target.files ?? [], (file, id) => ({ id, file, altText: "", caption: "" })));
        setUploadErrors({});
        setUploadedProviders(new Map());
      }} /></Label>
      {uploadedProviders.size > 0 && <p role="status">
        {[...uploadedProviders].map(([provider, count]) => {
          const destination = provider === "oss" ? "Alibaba Cloud OSS" : provider === "local" ? t("localFilesystem") : provider;
          return t("uploadedFileCount", { storage: destination, number: count });
        }).join(" · ")}
      </p>}
      {files.length > 0 && <p role="status">{t("readyToUpload", { number: files.length })}</p>}
      {files.map(({ id, file, altText, caption }, index) => <FieldSet key={id} className="editor-fields">
        <FieldLegend>{file.name}</FieldLegend>
        {uploadErrors[id] && <p role="alert">{uploadErrors[id]}</p>}
        <Label>{t("mediaAltText")} <Input id={index === 0 ? "media-alt" : undefined} value={altText} onChange={(event) => changeUploadMetadata(id, "altText", event.target.value)} required /></Label>
        <Label>{t("mediaCaption")} <Textarea rows={2} value={caption} onChange={(event) => changeUploadMetadata(id, "caption", event.target.value)} /></Label>
      </FieldSet>)}
      <ShadcnButton type="submit" disabled={!files.length}>{t(busy ? "uploadingFiles" : Object.keys(uploadErrors).length ? "retryRemainingUploads" : "uploadMedia")}</ShadcnButton>
    </FieldSet>
    {error && <StatusPanel label={error} tone="error" />}
  </form>
  {selected.length > 0 && <div className="admin-form" role="group" aria-label="Selected media actions">
    <p role="status">{selected.length} selected across pages</p>
    {selected.length === 1 && <>
      <Label htmlFor="media-replacement">Replacement file for selected item</Label>
      <Input id="media-replacement" ref={replacementInput} type="file" disabled={busy} onChange={(event) => {
        setReplacement(event.target.files?.[0] ?? null);
        setReplacementNotice("");
      }} />
    </>}
    <Label>{t("mediaAltText")} for selected media <Input value={selectedAltText} disabled={busy} onChange={(event) => setSelectedAltText(event.target.value)} /></Label>
    <div className="admin-actions">
      <ShadcnButton type="button" disabled={busy || !selectedAltText.trim()} onClick={() => void updateSelected()}>{t("updateSelectedAltText")}</ShadcnButton>
      {selected.length === 1 && <ShadcnButton type="button" variant="outline" disabled={busy || !replacement || !selectedAltText.trim()}
        onClick={() => void replaceFirstSelected()}>{t("replaceSelectedFile")}</ShadcnButton>}
      <ShadcnButton type="button" variant="outline" disabled={busy} onClick={() => setConfirmation({
        title: "Delete selected media?",
        description: `Selected files (${selected.length}) will be deleted if they are unused.`,
        action: "deleteFiles", apply: () => void deleteSelected(),
      })}>{t("deleteSelectedFiles")}</ShadcnButton>
      <ShadcnButton type="button" variant="ghost" disabled={busy} onClick={() => setSelected([])}>{t("clearSelection")}</ShadcnButton>
    </div>
  </div>}
  <AdminListFilters dateField="uploaded" query={query} apply={applyFilters} filters={[
    { name: "reference", label: t("mediaReferences"), options: [["", t("anyReferenceStatus")], ["referenced", t("mediaReferenced")], ["revision_only", t("mediaRevisionOnly")], ["no_current_reference", t("mediaUnreferenced")]] },
    { name: "provider", label: t("mediaStorage"), options: [["", t("allStorage")], ["oss", "Alibaba Cloud OSS"], ["local", t("localFilesystem")]] },
    { name: "mime", label: t("mediaFileType"), options: [
      ["", t("allFileTypes")], ["image", t("imageFiles")], ["audio", t("audioFiles")], ["video", t("videoFiles")],
      ["application/pdf", "PDF"], ["text", t("textCsvFiles")], ["application/json", "JSON"], ["application/zip", "ZIP"],
    ] },
    { name: "sort", label: t("sortBy"), options: [["", t("newestUpload")], ["oldest", t("oldestUpload")], ["name", t("fileName")]] },
  ]} />
  {query.get("reference") === "no_current_reference" &&
    <p>External sites may still link to these files. Check those links before deleting media.</p>}
  {replacementNotice && <StatusPanel label={replacementNotice} />}
  {bulkResult && <StatusPanel label={bulkResult.ok ? "Media operation completed." : "Some media operations did not complete."}>
    <Collapsible><DisclosureButton>{t("mediaResultsById")}</DisclosureButton><CollapsibleContent forceMount><ul>
      {bulkResult.results.map(({ id, status }) => <li key={id}>#{id} · {status.replaceAll("_", " ")}</li>)}
    </ul></CollapsibleContent></Collapsible>
  </StatusPanel>}
  {!selectedMedia && linkedMedia.loading && <StatusPanel label="Loading media details…" busy />}
  {!selectedMedia && linkedMedia.error !== null && <div>
    <ErrorState error={linkedMedia.error} fallback="Unable to load media details." retry={linkedMedia.retry} />
    <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={closeMediaDetails}>{t("closeDetails")}</ShadcnButton>
  </div>}
  {mediaDetails && <form key={mediaDetails.id} className="admin-form" aria-label={t("editMediaDetails")} onSubmit={(event) => {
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
    <h2 ref={mediaDetailsHeading} tabIndex={-1}>{mediaDetails.original_name}</h2>
    {isUploadedMediaPath(mediaDetails.storage_path) && <>
      {mediaDetails.mime_type.startsWith("image/") &&
        <img src={styledMediaImage(mediaDetails.storage_path, "card")} alt={mediaDetails.alt_text} width={320}
          onError={(event) => restoreOriginalMediaImage(event.currentTarget, mediaDetails.storage_path)} />}
      <MediaPublicLink path={mediaDetails.storage_path} />
    </>}
    <Label>{t("mediaAltText")} <Input name="alt_text" defaultValue={mediaDetails.alt_text} disabled={busy} /></Label>
    <Label>{t("mediaCaption")} <Textarea name="caption" defaultValue={mediaDetails.caption} rows={2} disabled={busy} /></Label>
    {detailsError && <StatusPanel label={detailsError} tone="error" />}
    <div className="admin-actions">
      <ShadcnButton type="submit" disabled={busy}>{t("saveChanges")}</ShadcnButton>
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={closeMediaDetails}>{t("cancelAction")}</ShadcnButton>
    </div>
    <MediaReferences id={mediaDetails.id} />
  </form>}
  {resource.loading && <StatusPanel label={t("loading")} busy />}
  {resource.error !== null && <ErrorState error={resource.error} fallback="Unable to load media." retry={resource.retry} />}
  {resource.data?.items.length === 0 && <StatusPanel label={t("noMediaFound")} />}
  <div className="admin-actions" role="group" aria-label={t("mediaView")}>
    <ShadcnButton type="button" variant="outline" className="secondary-button" aria-pressed={view === "grid"} disabled={viewPreference.loading || savingView} onClick={() => void changeView("grid")}>{t("gridView")}</ShadcnButton>
    <ShadcnButton type="button" variant="outline" className="secondary-button" aria-pressed={view === "list"} disabled={viewPreference.loading || savingView} onClick={() => void changeView("list")}>{t("listView")}</ShadcnButton>
  </div>
  {(viewError || Boolean(viewPreference.error)) && <StatusPanel label={t(viewError ? "mediaViewSaveFailed" : "mediaViewLoadFailed")} tone="error" />}
  {view === "list" && columns.controls}
  {items.length > 0 && <div className="admin-actions">
    <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={() => toggleSelection(pageIds, selectedOnPage)}>
      {selectedOnPage === pageIds.length ? t("deselectCurrentPage") : t("selectCurrentPage")}
    </ShadcnButton>
    <span>{t("mediaPageSelection", { selected: selectedOnPage, total: pageIds.length })}</span>
    {view === "grid" && gridIds.length > pageIds.length && <>
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy}
        onClick={() => toggleSelection(gridIds, selectedInGrid)}>
        {selectedInGrid === gridIds.length ? t("deselectLoadedFiles") : t("selectLoadedFiles")}
      </ShadcnButton>
      <span>{t("mediaLoadedSelection", { selected: selectedInGrid, total: gridIds.length })}</span>
    </>}
  </div>}
  {items.length > 0 && (view === "grid" ? <div className="cms-media-grid">{gridItems.map((item) => <article className="taxonomy-card" key={item.id}>
    <Label><Checkbox id={`media-grid-select-${item.id}`} aria-label={t("selectMediaFile", { name: item.original_name })} checked={selected.includes(item.id)} disabled={busy} onCheckedChange={(checked) => selectItem(item.id, (checked === true))} /> {t("select")}</Label>
    {item.mime_type.startsWith("image/") && isUploadedMediaPath(item.storage_path) && <img loading="lazy" src={styledMediaImage(item.storage_path, "thumb")} alt={item.alt_text}
      onError={(event) => restoreOriginalMediaImage(event.currentTarget, item.storage_path)} />}
    <h2><a href={isUploadedMediaPath(item.storage_path) ? item.storage_path : undefined}>{item.original_name}</a></h2>
    <p>{item.mime_type} · {item.size_bytes} bytes</p><span>{item.alt_text}</span>
    {item.caption && <p>{item.caption}</p>}
    <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={(event) => openMediaDetails(item, event.currentTarget)}>{t("editMediaDetails")}</ShadcnButton>
  </article>)}</div> : <div className="admin-table-wrap"><Table className="admin-table compact-admin-table media-library-table">
    <TableCaption className="sr-only">{t("mediaLibrary")}</TableCaption>
    <TableHeader><TableRow><TableHead scope="col"><span className="compact-admin-select-label">{t("select")}</span></TableHead><TableHead scope="col">{t("fileColumn")}</TableHead>{columns.visible("Type") && <TableHead className="compact-admin-metadata-column" scope="col">Type</TableHead>}{columns.visible("Size") && <TableHead className="compact-admin-metadata-column" scope="col">Size</TableHead>}{columns.visible("Storage") && <TableHead className="compact-admin-metadata-column" scope="col">{t("mediaStorage")}</TableHead>}{columns.visible("Uploaded (UTC)") && <TableHead className="compact-admin-metadata-column" scope="col">Uploaded (UTC)</TableHead>}{columns.visible("Content reference") && <TableHead className="compact-admin-metadata-column" scope="col">Content reference</TableHead>}</TableRow></TableHeader>
    <TableBody>{items.map((item) => <TableRow key={item.id}>
      <TableCell><Checkbox aria-label={t("selectMediaFile", { name: item.original_name })} checked={selected.includes(item.id)} disabled={busy} onCheckedChange={(checked) => selectItem(item.id, (checked === true))} /></TableCell>
      <TableCell><a href={isUploadedMediaPath(item.storage_path) ? item.storage_path : undefined}>{item.original_name}</a><small>{item.alt_text}</small>
        {item.caption && <small>{item.caption}</small>}
        <div className="compact-admin-inline-metadata">
          {(columns.visible("Type") || columns.visible("Size")) && <small>{[
            columns.visible("Type") && item.mime_type, columns.visible("Size") && `${item.size_bytes} bytes`,
          ].filter(Boolean).join(" · ")}</small>}
          {columns.visible("Storage") && <small>{item.storage_provider === "oss" ? "Alibaba Cloud OSS" : t("localFilesystem")}</small>}
          {columns.visible("Uploaded (UTC)") && <small>{item.created_at}</small>}
          {columns.visible("Content reference") && <small>{mediaReferenceStatus(t, item.reference_status)}</small>}
        </div>
        <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={busy} onClick={(event) => openMediaDetails(item, event.currentTarget)}>{t("editMediaDetails")}</ShadcnButton>
      </TableCell>
      {columns.visible("Type") && <TableCell className="compact-admin-metadata-column">{item.mime_type}</TableCell>}{columns.visible("Size") && <TableCell className="compact-admin-metadata-column">{item.size_bytes} bytes</TableCell>}
      {columns.visible("Storage") && <TableCell className="compact-admin-metadata-column">{item.storage_provider === "oss" ? "Alibaba Cloud OSS" : t("localFilesystem")}</TableCell>}{columns.visible("Uploaded (UTC)") && <TableCell className="compact-admin-metadata-column">{item.created_at}</TableCell>}
      {columns.visible("Content reference") && <TableCell className="compact-admin-metadata-column">{mediaReferenceStatus(t, item.reference_status)}</TableCell>}
    </TableRow>)}</TableBody>
  </Table></div>)}
  {view === "grid" && basePage && Number(basePage.total_pages) > Number(basePage.page) && <div className="admin-actions">
    <ShadcnButton ref={nextMediaPageButton} type="button" variant="outline" className="secondary-button"
      disabled={busy || !!extra?.pending || gridPage >= gridLastPage}
      onClick={(event) => void loadMoreMedia(event.detail === 0)}>
      {t(extra?.pending ? "loadingMedia" : extra?.error ? "retryNextMediaPage" : "loadNextMediaPage")}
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
  const { t } = useTranslation();
  const { id = "" } = useParams();
  const { user } = useAuth();
  const resource = useResource(
    async () => collection === "posts" ? getAdminPost(id).then(({ post }) => post) : getAdminPage(id).then(({ page }) => page),
    `private:${user?.id ?? ""}:${collection}:${id}`,
  );
  const item = resource.data;
  useDocumentTitle(item?.is_private === "1" ? `${item.title} · ${t("privateVisibility")}` : t("privateContent"));
  if (resource.loading) return <StatusPanel label={t("loading")} busy />;
  if (resource.error !== null) return <ReaderLoadError retry={resource.retry} />;
  if (!item || item.is_private !== "1" || item.status !== "published") return <NotFoundPage />;
  return <article className="content-column post-detail">
    <Link to={`/admin/${collection}/${id}`}>{t("backToEditor")}</Link>
    <p className="eyebrow">{t("privateVisibility")}</p>
    <h1>{item.title}</h1>
    <p className="lede">{item.excerpt}</p>
    <ContentCover item={item} />
    <PrivateHtml html={item.body_html} />
  </article>;
}

function contentEditorTitle(kind: "post" | "page", editing: boolean) {
  return kind === "post" ? (editing ? "editPost" : "newPost") : (editing ? "editPage" : "newPage");
}

function AdminContentLoader({ kind, id }: { kind: "post" | "page"; id: string }) {
  const { t } = useTranslation();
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
  useDocumentTitle(t(contentEditorTitle(kind, !!id)));
  if (resource.loading) return <StatusPanel label={t("loading")} busy />;
  if (resource.error) return <ReaderLoadError retry={resource.retry} />;
  if (!resource.data) return null;
  return <AdminContentForm kind={kind} id={id} item={resource.data.item} recovered={resource.data.draft} author={author} />;
}

function slugFromTitle(title: string) {
  return slugify(title, { allowedChars: "a-zA-Z0-9-" });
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
  const { t } = useTranslation();
  const isPost = kind === "post";
  const collection = isPost ? "posts" : "pages";
  const base = `/admin/${collection}`;
  const listSearch = typeof state?.listSearch === "string" && state.listSearch.startsWith("?") ? state.listSearch : "";
  const reviewQueueSearch = isPost && !author && typeof state?.reviewQueueSearch === "string" ? state.reviewQueueSearch : null;
  const listDestination = reviewQueueSearch === null ? { pathname: base, search: listSearch }
    : { pathname: "/admin/reviews", search: reviewQueueSearch };
  const [savedForm, setSavedForm] = useState(() => contentFormFromItem(item));
  const [form, setForm] = useState(savedForm);
  const autoSlug = useRef(!id);
  const [baseUpdatedAt, setBaseUpdatedAt] = useState(item?.updated_at ?? "");
  const [draftVersion, setDraftVersion] = useState(recovered?.version ?? "0");
  const [recovery, setRecovery] = useState(recovered);
  const [draftSnapshot, setDraftSnapshot] = useState("");
  const [draftSaving, setDraftSaving] = useState(false);
  const [draftError, setDraftError] = useState("");
  const [oldDraftVersion, setOldDraftVersion] = useState<string>(typeof state?.oldDraftVersion === "string" ? state.oldDraftVersion : "");
  const [message, setMessage] = useState<"" | "editorSaved" | "editorSavedNeedsDraft">("");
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
    const restored = restoreContentDraft(savedForm, recovery);
    autoSlug.current = !id && !restored.slug;
    setForm(autoSlug.current ? { ...restored, slug: slugFromTitle(restored.title) } : restored);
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

  function update<Key extends keyof typeof form>(key: Key, value: (typeof form)[Key]) {
    setForm((current) => ({ ...current, [key]: value }));
    setMessage("");
  }

  function updateTitle(title: string) {
    if (!autoSlug.current) {
      update("title", title);
      return;
    }
    const slug = slugFromTitle(title);
    setForm((current) => ({ ...current, title, slug }));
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
          setMessage("editorSavedNeedsDraft");
        }
        return;
      }
      setMessage("editorSaved");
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

  const saveLabel = form.status === "published" ? (item?.status === "published" ? "updatePublished" : "publishContent")
    : form.status === "scheduled" ? "schedulePublication"
    : form.status === "archived" ? "archivePost" : "saveDraft";

  return <section className="content-column admin-page admin-editor-page">
    <AlertDialog open={blocker.state === "blocked"} onOpenChange={(open) => {
      if (!open && blocker.state === "blocked") blocker.reset();
    }}>
      <AlertDialogContent>
        <AlertDialogHeader>
          <AlertDialogTitle>Leave the editor?</AlertDialogTitle>
          <AlertDialogDescription>Recent changes may be lost if you leave before they are saved.</AlertDialogDescription>
        </AlertDialogHeader>
        <AlertDialogFooter>
          <AlertDialogCancel>{t("stayInEditor")}</AlertDialogCancel>
          <AlertDialogAction variant="destructive" onClick={(event) => {
            event.preventDefault();
            if (blocker.state === "blocked") blocker.proceed();
          }}>{t("leaveEditor")}</AlertDialogAction>
        </AlertDialogFooter>
      </AlertDialogContent>
    </AlertDialog>
    <div className="admin-back-actions">
      <ShadcnButton asChild variant="ghost"><Link to={listDestination}>← {t(reviewQueueSearch !== null ? "reviewQueue" : author ? "myDrafts" : isPost ? "adminPosts" : "pages")}</Link></ShadcnButton>
      <MediaReferenceBackLink />
    </div>
    <h1>{t(contentEditorTitle(kind, !!id))}</h1>
    {!author && !!id && savedForm.is_private === "1" && savedForm.status === "published" &&
      <Link to={`${base}/${id}/read`}>{t("readPrivateContent")}</Link>}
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
      }}>{t("clearOriginalWorkingCopy")}</ShadcnButton>
    </StatusPanel>}
    {recovery && <StatusPanel label={t("workingCopyAvailable")} detail={t(recovery.content.base_updated_at !== baseUpdatedAt ? "workingCopyStale" : "workingCopyHelp")}>
      <div className="editor-save">
        <ShadcnButton type="button" onClick={restoreDraft}>{t("restoreWorkingCopy")}</ShadcnButton>
        <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => void discardDraft()}>{t("discardWorkingCopy")}</ShadcnButton>
      </div>
    </StatusPanel>}
    {draftError && <StatusPanel label={draftError} tone="error"><ShadcnButton type="button" onClick={() => void refreshDraft()}>{t("reloadWorkingCopy")}</ShadcnButton></StatusPanel>}
    <form className="admin-form editor-form" data-testid={`admin-${kind}-editor`} onSubmit={(event) => {
      event.preventDefault();
      if (!busy && !uploading && !draftSaving && !recovery && !draftError) {
        const submitter = (event.nativeEvent as SubmitEvent).submitter;
        void save(submitter?.getAttribute("value") === "return");
      }
    }}>
      <FieldSet className="editor-fields" disabled={busy || !!recovery}>
        <Label htmlFor={`${kind}-title`}>{t("contentTitle")}</Label>
        <Input id={`${kind}-title`} value={form.title} onChange={(event) => updateTitle(event.target.value)} required />
        <Label htmlFor={`${kind}-body`}>{t("bodyMarkdown")}</Label>
        <Suspense fallback={<StatusPanel label="Loading Markdown editor…" busy />}>
          <MarkdownEditor id={`${kind}-body`} value={form.body_source} onChange={(value) => update("body_source", value)}
            privateDocument={form.is_private === "1" || savedForm.is_private === "1"
              ? { kind, id: form.is_private === "1" && savedForm.is_private === "1" ? id : "" }
              : undefined}
            onBusyChange={setUploading} author={author} onUploaded={() => setMediaVersion((version) => version + 1)} />
        </Suspense>
        <Label htmlFor={`${kind}-slug`}>{t("contentSlug")}</Label>
        <Input id={`${kind}-slug`} value={form.slug} onChange={(event) => {
          autoSlug.current = false;
          update("slug", event.target.value);
        }} required={!id || !isPost} />
        <Label htmlFor={`${kind}-excerpt`}>{t("contentExcerpt")}</Label>
        <Textarea id={`${kind}-excerpt`} value={form.excerpt} onChange={(event) => update("excerpt", event.target.value)} rows={3} />
        {!author && <>
        <Label htmlFor={`${kind}-status`}>{t("status")}</Label>
        <NativeSelect id={`${kind}-status`} data-testid={`${kind}-status`} value={form.status} onChange={(event) => update("status", event.target.value)}>
          <NativeSelectOption value="draft">{t("draftStatus")}</NativeSelectOption><NativeSelectOption value="published">{t("publishedStatus")}</NativeSelectOption>
          {isPost && <><NativeSelectOption value="scheduled">{t("scheduledStatus")}</NativeSelectOption><NativeSelectOption value="archived">{t("archivedStatus")}</NativeSelectOption></>}
        </NativeSelect>
        <Label htmlFor={`${kind}-visibility`}>{t("visibility")}</Label>
        <NativeSelect id={`${kind}-visibility`} value={form.is_private} disabled={uploading}
          aria-describedby={form.is_private === "1" ? `${kind}-private-media-help` : undefined}
          onChange={(event) => update("is_private", event.target.value)}>
          <NativeSelectOption value="0">{t("publicVisibility")}</NativeSelectOption><NativeSelectOption value="1">{t("privateVisibility")}</NativeSelectOption>
        </NativeSelect>
        {form.is_private === "1" && <small id={`${kind}-private-media-help`}>
          {t("privateEditorHelp")}
        </small>}
        </>}
        {isPost && form.status === "scheduled" && <>
          <DateTimePicker id="post-publish-time" label="Publish time" timezone={Intl.DateTimeFormat().resolvedOptions().timeZone} value={form.published_at} onChange={(value) => update("published_at", value)} />
        </>}
        {isPost && <>
          <Label htmlFor="post-comments">{t("comments")}</Label>
          <NativeSelect id="post-comments" value={form.accepting_comments} onChange={(event) => update("accepting_comments", event.target.value)}>
            {!id && <NativeSelectOption value="">{t("commentSiteDefault")}</NativeSelectOption>}
            <NativeSelectOption value="0">{t("editorCommentsClosed")}</NativeSelectOption><NativeSelectOption value="1">{t("editorCommentsOpen")}</NativeSelectOption>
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
        <FieldSet className="editor-fields">
          <FieldLegend>{t("coverImage")}</FieldLegend>
          <CoverImageSelect id={`${kind}-cover`} value={form.cover_media_id} version={mediaVersion} onChange={(value) => update("cover_media_id", value)} />
        </FieldSet>
        <Collapsible>
          <DisclosureButton>{t("searchMetadata")}</DisclosureButton><CollapsibleContent forceMount>
          <Label htmlFor={`${kind}-seo-title`}>Search title</Label>
          <Input id={`${kind}-seo-title`} value={form.seo_title} onChange={(event) => update("seo_title", event.target.value)} />
          <Label htmlFor={`${kind}-seo-description`}>Search description</Label>
          <Textarea id={`${kind}-seo-description`} value={form.seo_description} onChange={(event) => update("seo_description", event.target.value)} rows={3} />
        </CollapsibleContent></Collapsible>
      </FieldSet>
      {error && <StatusPanel label={error} tone="error" />}
      <div className="editor-save">
        <ShadcnButton type="submit" data-testid={`admin-save-${kind}`} disabled={busy || uploading || draftSaving || !!recovery || !!draftError}>{t(busy ? "savingContent" : saveLabel)}</ShadcnButton>
        <ShadcnButton type="submit" value="return" variant="outline" className="secondary-button" disabled={busy || uploading || draftSaving || !!recovery || !!draftError}>{t(author ? "saveReturnDrafts" : isPost ? "saveReturnPosts" : "saveReturnPages")}</ShadcnButton>
        <span role="status">{draftSaving ? t("autosaving") : dirty ? t(backedUp ? "workingCopySaved" : "unsavedChanges") : message && t(message)}</span>
      </div>
    </form>
  </section>;
}

function CoverImageSelect({ id, value, version, onChange, label }: { id: string; label?: string; value: string; version: number; onChange: (id: string) => void }) {
  const { t } = useTranslation();
  const [open, setOpen] = useState(false);
  const item = useResource(() => getAdminMedia(value), `${value}:${version}`, !!value);
  return <>
    {value && <p>{item.data?.media.original_name ?? (item.loading ? t("loading") : label ? `Current ${label}` : t("currentCoverImage"))}</p>}
    {item.error !== null && <ReaderLoadError retry={item.retry} />}
    <div className="editor-save">
      <ShadcnButton id={id} type="button" variant="outline" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>
        {label ? t(value ? "changeNamedImage" : "chooseNamedImage", { name: label }) : t(value ? "changeCoverImage" : "chooseCoverImage")}
      </ShadcnButton>
      {value && <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => { onChange(""); setOpen(false); }}>{label ? t("removeNamedImage", { name: label }) : t("removeCoverImage")}</ShadcnButton>}
    </div>
    {open && <MediaImagePicker label={label ? t("chooseNamedImageFromLibrary", { name: label }) : t("chooseCoverFromLibrary")} version={version} onSelect={(media) => {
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
  const { i18n } = useTranslation();
  return <Direction.Provider dir={i18n.dir()}><RouterProvider router={router} /></Direction.Provider>;
}
