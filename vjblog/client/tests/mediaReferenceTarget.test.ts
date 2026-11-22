import { expect, test } from "vitest";
import { mediaReferenceTarget } from "../src/mediaReferenceTarget";

const reference = { kind: "post", id: "42", label: "Draft & image", state: "published" };

test("links live, trashed, and historical content to their respective views", () => {
  expect(mediaReferenceTarget(reference)).toBe("/admin/posts/42");
  expect(mediaReferenceTarget({ ...reference, state: "trash" })).toBe("/admin/posts?status=trash&q=Draft%20%26%20image");
  expect(mediaReferenceTarget({ ...reference, kind: "page_history" })).toBe("/admin/pages/42/revisions");
});

test("links profiles and settings only for administrators", () => {
  expect(mediaReferenceTarget({ ...reference, kind: "profile" }, "editor")).toBe("");
  expect(mediaReferenceTarget({ ...reference, kind: "profile" }, "admin")).toBe("/admin/users?q=Draft%20%26%20image");
  expect(mediaReferenceTarget({ ...reference, kind: "setting" }, "admin")).toBe("/admin/settings");
});
