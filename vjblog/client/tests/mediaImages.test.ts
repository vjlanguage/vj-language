import { expect, test } from "vitest";
import { narrowMediaImage, responsiveMediaWidths, styledMediaImage } from "../src/mediaImages";

const image = "/media/oss/2026/cover.webp";

test("selects the OSS style for the requested placement", () => {
  expect(styledMediaImage(image, "article")).toBe(image + "?style=vjblog-article-1600");
  expect(narrowMediaImage(image)).toBe(image + "?style=vjblog-card-640");
});

test.each(["/media/uploads/cover.webp", "https://example.com/cover.png", "/media/oss/art.svg"])(
  "preserves the original URL for %s",
  (src) => {
    expect(styledMediaImage(src, "cover")).toBe(src);
    expect(responsiveMediaWidths(src, 1000)).toBeUndefined();
  },
);

test("caps responsive candidates at the source width and removes duplicate descriptors", () => {
  expect(responsiveMediaWidths(image, 500)).toBe(
    image + "?style=vjblog-thumb-320 320w, " + image + "?style=vjblog-card-640 500w",
  );
  expect(responsiveMediaWidths(image, 0)).toBeUndefined();
});
