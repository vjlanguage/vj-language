export type NavigationLink = { label: string; href: string; order?: string; parent_slug?: string; disabled?: string };
export type NavigationPage = { slug: string; label: string; order: string; parent_slug?: string };

export function compareNavigationOrder(left: NavigationLink, right: NavigationLink) {
  return Number(left.order || Infinity) - Number(right.order || Infinity);
}

export function siteNavigation(pages: NavigationPage[], links: NavigationLink[]) {
  const pageEntries = pages.map((page) => ({
    ...page, href: `/pages/${encodeURIComponent(page.slug)}`,
  }));
  const activeLinks = links.filter(({ disabled }) => disabled !== "1").map((link) => ({ ...link, slug: "" }));
  const entries = [...pageEntries, ...activeLinks];
  return entries.filter(({ parent_slug }) => !parent_slug).sort(compareNavigationOrder).map((entry) => ({
    entry,
    children: entry.slug ? entries.filter(({ parent_slug }) => parent_slug === entry.slug).sort(compareNavigationOrder) : [],
  }));
}
