import { expect, test } from "vitest";
import type { AdminPage, AdminPost, AdminWorkingCopy } from "../src/api";
import { contentFormFromItem, restoreContentDraft } from "../src/contentDraft";
import { localPublishTime } from "../src/publishTime";

const post: AdminPost = {
  id: "post-4", title: "A post", slug: "a-post", excerpt: "Summary", body_source: "# Body", status: "published",
  is_private: "1", updated_at: "2026-11-01 10:00:00", published_at: "2026-11-01 10:00:00",
  cover_media_id: "0", seo_title: "SEO", seo_description: "Description", category_ids: ["2"], tag_ids: ["8"], accepting_comments: "1",
};

const page: AdminPage = {
  id: "page-3", title: "A page", slug: "a-page", excerpt: "", body_source: "Page", status: "draft", is_private: "0",
  updated_at: "2026-11-01 10:00:00", show_in_nav: "1", nav_order: "4", nav_label: "About", cover_media_id: "9",
  seo_title: "", seo_description: "",
};

function draft(content: Record<string, unknown>): AdminWorkingCopy {
  return { content, version: "2", updated_at: "2026-11-02 10:00:00" };
}

test("maps a post to the editor form and converts its publication time", () => {
  expect(contentFormFromItem(post)).toMatchObject({
    title: "A post", published_at: localPublishTime(post.published_at), cover_media_id: "", category_ids: ["2"],
    tag_ids: ["8"], accepting_comments: "1", show_in_nav: "0", nav_order: "0",
  });
});

test("maps page navigation fields without inventing post metadata", () => {
  expect(contentFormFromItem(page)).toMatchObject({
    title: "A page", show_in_nav: "1", nav_order: "4", nav_label: "About", published_at: "", category_ids: [], tag_ids: [],
  });
});

test("creates the defaults for a new content item", () => {
  expect(contentFormFromItem(null)).toEqual({
    title: "", slug: "", excerpt: "", body_source: "", status: "draft", is_private: "0", published_at: "",
    cover_media_id: "", seo_title: "", seo_description: "", show_in_nav: "0", nav_order: "0", nav_label: "",
    category_ids: [], tag_ids: [], accepting_comments: "",
  });
});

test("restores only string fields and string identifier arrays from a working copy", () => {
  const saved = contentFormFromItem(post);
  const recovered = restoreContentDraft(saved, draft({
    title: "Recovered title", body_source: "Recovered markdown", category_ids: ["3", "5"], tag_ids: ["9"],
    status: 2, is_private: null, slug: undefined,
  }));

  expect(recovered).toMatchObject({
    title: "Recovered title", body_source: "Recovered markdown", category_ids: ["3", "5"], tag_ids: ["9"],
    status: "published", is_private: "1", slug: "a-post",
  });
});

test("ignores malformed taxonomy arrays and unknown working copy fields", () => {
  const saved = contentFormFromItem(post);
  const recovered = restoreContentDraft(saved, draft({ category_ids: ["3", 4], tag_ids: "9", unknown_field: "ignored" }));

  expect(recovered.category_ids).toEqual(["2"]);
  expect(recovered.tag_ids).toEqual(["8"]);
  expect(recovered).not.toHaveProperty("unknown_field");
});
