import { expect, test } from "vitest";
import { applyAdminListFilters, positivePage } from "../src/adminListQuery";

test.each([[null, 1], ["0", 1], ["-2", 1], ["2.5", 1], ["7", 7], ["invalid", 1]])(
  "normalizes the administrative page number %s",
  (value, expected) => expect(positivePage(value)).toBe(expected),
);

test("clears the old page and empty filters while retaining the status view", () => {
  const original = new URLSearchParams("status=published&page=4&category_id=3");
  const form = new FormData();
  form.set("q", "  fixture  ");
  form.set("category_id", " ");
  form.set("page_size", "50");
  expect(applyAdminListFilters(original, form).toString()).toBe("status=published&q=fixture&page_size=50");
  expect(original.get("page")).toBe("4");
});
