import { expect, test } from "vitest";
// @vitest-environment jsdom
import { narrowMediaImage, restoreOriginalMediaImage, responsiveMediaWidths, styledMediaImage } from "../src/mediaImages";

const image = "/media/oss/2026/cover.webp";

test("selects the OSS style for the requested placement", () => {
  expect(styledMediaImage(image, "article")).toBe(image + "?style=vjblog-article-1600");
  expect(narrowMediaImage(image)).toBe(image + "?style=vjblog-card-640");
  expect(styledMediaImage(window.location.origin + image, "article")).toBe(
    window.location.origin + image + "?style=vjblog-article-1600",
  );
});

test.each(["/media/uploads/cover.webp", "https://example.com/cover.png", "/media/oss/art.svg"])(
  "preserves the original URL for %s",
  (src) => {
    expect(styledMediaImage(src, "cover")).toBe(src);
    expect(responsiveMediaWidths(src, 1000)).toBeUndefined();
  },
);

test("restores an original source when a responsive OSS image fails", () => {
  const picture = document.createElement("picture");
  const source = document.createElement("source");
  source.setAttribute("srcset", image + "?style=vjblog-article-1600 1600w");
  const img = document.createElement("img");
  img.setAttribute("src", image + "?style=vjblog-article-1600");
  img.setAttribute("srcset", image + "?style=vjblog-card-640 640w");
  picture.append(source, img);

  restoreOriginalMediaImage(img, image);

  expect(source.hasAttribute("srcset")).toBe(false);
  expect(img.hasAttribute("srcset")).toBe(false);
  expect(img.getAttribute("src")).toBe(image);
});

test("leaves an unstyled or already-original image unchanged", () => {
  const imageElement = document.createElement("img");
  imageElement.setAttribute("src", "/media/uploads/original.png");
  imageElement.setAttribute("srcset", "/media/uploads/large.png 1200w");
  restoreOriginalMediaImage(imageElement, "/media/uploads/original.png");
  expect(imageElement.getAttribute("srcset")).toBe("/media/uploads/large.png 1200w");

  Object.defineProperty(imageElement, "currentSrc", { configurable: true, value: new URL(image, document.baseURI).href });
  imageElement.setAttribute("src", image + "?style=vjblog-article-1600");
  restoreOriginalMediaImage(imageElement, image);
  expect(imageElement.getAttribute("src")).toBe(image + "?style=vjblog-article-1600");
});

test("caps responsive candidates at the source width and removes duplicate descriptors", () => {
  expect(responsiveMediaWidths(image, 500)).toBe(
    image + "?style=vjblog-thumb-320 320w, " + image + "?style=vjblog-card-640 500w",
  );
  expect(responsiveMediaWidths(image, 0)).toBeUndefined();
});
