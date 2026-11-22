import { expect, test } from "vitest";
import { changedRevisionFields } from "../src/revisionComparison";

test("compares metadata independently of Markdown content", () => {
  const current = { title: "Current", slug: "article", excerpt: "", status: "published" };
  expect(changedRevisionFields(current, { ...current })).toEqual([]);
  expect(changedRevisionFields(current, { ...current, title: "Original", excerpt: "Old summary", status: "draft" }))
    .toEqual(["title", "excerpt", "status"]);
});
