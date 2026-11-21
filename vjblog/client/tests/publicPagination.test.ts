import { expect, test } from "vitest";
import { publicPageQuery, requestedPublicPage } from "../src/publicPagination";

test.each([
  ["", 1], ["page=0", 1], ["page=9", 9], ["page=2&page=3", 1],
  ["page=-2", 1], ["page=1e2", 1], ["page=9999999999", 1],
])("normalizes the published page query %s", (query, expected) => {
  expect(requestedPublicPage(new URLSearchParams(query))).toBe(expected);
});

test("moves comment pages independently of body pages and preserves active filters", () => {
  const params = new URLSearchParams("page=3&comments_page=2&sort=recent");
  expect(requestedPublicPage(params, "comments_page")).toBe(2);
  expect(publicPageQuery(params, 1, "comments_page").toString()).toBe("page=3&sort=recent");
  expect(publicPageQuery(params, 4, "comments_page").toString()).toBe("page=3&comments_page=4&sort=recent");
  expect(params.get("comments_page")).toBe("2");
});
