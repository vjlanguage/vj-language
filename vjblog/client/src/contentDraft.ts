import type { AdminPage, AdminPost, AdminWorkingCopy } from "./api";
import { localPublishTime } from "./publishTime";

export type ContentForm = {
  title: string;
  slug: string;
  excerpt: string;
  body_source: string;
  status: string;
  is_private: string;
  published_at: string;
  cover_media_id: string;
  seo_title: string;
  seo_description: string;
  show_in_nav: string;
  nav_order: string;
  nav_label: string;
  category_ids: string[];
  tag_ids: string[];
  accepting_comments: string;
};

export function contentFormFromItem(item: AdminPost | AdminPage | null): ContentForm {
  const post = item && "published_at" in item ? item : null;
  const page = item && "nav_order" in item ? item : null;
  return {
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
  };
}

export function restoreContentDraft(saved: ContentForm, draft: AdminWorkingCopy): ContentForm {
  const restored = { ...saved };
  for (const key of Object.keys(restored) as (keyof ContentForm)[]) {
    const value = draft.content[key];
    if (key === "category_ids" || key === "tag_ids") {
      if (Array.isArray(value) && value.every((id) => typeof id === "string")) restored[key] = value;
    } else if (typeof value === "string") {
      restored[key] = value;
    }
  }
  return restored;
}
