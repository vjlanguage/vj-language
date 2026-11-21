import { expect, test } from "vitest";
import { siteNavigation } from "../src/siteNavigation";

test("merges page and custom navigation links in configured order", () => {
  const navigation = siteNavigation(
    [{ slug: "about us", label: "About", order: "2" }, { slug: "team", label: "Team", order: "10", parent_slug: "about us" }],
    [
      { label: "Docs", href: "https://example.org", order: "1" },
      { label: "Contact", href: "/pages/contact", order: "2", parent_slug: "about us" },
      { label: "Hidden", href: "/hidden", disabled: "1", parent_slug: "about us" },
      { label: "Unordered", href: "/last" },
    ],
  );

  expect(navigation.map(({ entry }) => entry.label)).toEqual(["Docs", "About", "Unordered"]);
  expect(navigation[1].entry.href).toBe("/pages/about%20us");
  expect(navigation[1].children.map(({ label }) => label)).toEqual(["Contact", "Team"]);
});

test("keeps custom links and pages separate when their order ties", () => {
  const navigation = siteNavigation([{ slug: "about", label: "About", order: "1" }], [
    { label: "Custom about", href: "/pages/about", order: "1" },
    { label: "Orphan", href: "/orphan", parent_slug: "missing" },
  ]);
  expect(navigation.map(({ entry }) => entry.label)).toEqual(["About", "Custom about"]);
});
