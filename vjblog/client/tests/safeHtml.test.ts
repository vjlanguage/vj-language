// @vitest-environment jsdom
import { cleanup, fireEvent, render, screen, waitFor } from "@testing-library/react";
import { createElement } from "react";
import { afterEach, expect, test, vi } from "vitest";

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  vi.doUnmock("../src/api");
});

async function loadSafeHtml() {
  vi.stubGlobal("Worker", class extends EventTarget {});
  return import("../src/safeHtml");
}

async function loadSafeHtmlWithAttachmentReader(getPrivateAttachment: (path: string) => Promise<Blob>) {
  vi.doMock("../src/api", () => ({ getPrivateAttachment }));
  return import("../src/safeHtml");
}

test("removes executable markup and unsafe attributes while retaining safe links", async () => {
  const { sanitizeTrustedHtml } = await loadSafeHtml();
  const html = sanitizeTrustedHtml(`
    <script>window.compromised = true</script>
    <iframe src="https://example.test/embed"></iframe>
    <p onclick="window.compromised = true">
      <a href="javascript:alert(1)" target="_blank">unsafe</a>
      <a href="https://example.test/article" target="_blank">safe</a>
    </p>
  `);
  const fragment = document.createElement("template");
  fragment.innerHTML = html;

  expect(fragment.content.querySelector("script, iframe, [onclick]")).toBeNull();
  expect(fragment.content.querySelector('a[href="javascript:alert(1)"]')).toBeNull();
  expect(fragment.content.querySelector('a[href="https://example.test/article"]')?.getAttribute("rel"))
    .toBe("noreferrer noopener");
});

test("rejects unsupported URL schemes and labels authored page breaks", async () => {
  const { sanitizeTrustedHtml } = await loadSafeHtml();
  const html = sanitizeTrustedHtml('<a href="ftp://example.test/file">file</a><img src="relative/image.png"><hr data-page-break="true">');
  const fragment = document.createElement("template");
  fragment.innerHTML = html;

  expect(fragment.content.querySelector("a")?.hasAttribute("href")).toBe(false);
  expect(fragment.content.querySelector("img")?.hasAttribute("src")).toBe(false);
  expect(fragment.content.querySelector("hr")?.getAttribute("aria-label")).toBe("Page break");
});

test("returns no sanitized markup when rendering without a browser document", async () => {
  const { sanitizeTrustedHtml } = await loadSafeHtml();
  const browserDocument = document;
  vi.stubGlobal("document", undefined);

  expect(sanitizeTrustedHtml("<p>Server render</p>")).toBe("");
  vi.stubGlobal("document", browserDocument);
});

test("keeps private image references out of public image URLs", async () => {
  const { sanitizeTrustedHtml } = await loadSafeHtml();
  const html = sanitizeTrustedHtml(
    '<img src="/media/private/42" alt="private"><img src="/media/private/01" alt="invalid">',
    false,
    true,
  );
  const fragment = document.createElement("template");
  fragment.innerHTML = html;
  const [privateImage, invalidImage] = fragment.content.querySelectorAll("img");

  expect(privateImage.getAttribute("src")).toBeNull();
  expect(privateImage.dataset.privateImage).toBe("/media/private/42");
  expect(invalidImage.getAttribute("src")).toBeNull();
  expect(invalidImage.dataset.privateImage).toBeUndefined();
});

test("recognizes only VJ Blog media routes as uploaded media", async () => {
  const { isUploadedMediaPath } = await loadSafeHtml();

  expect(isUploadedMediaPath("/media/uploads/cover.webp")).toBe(true);
  expect(isUploadedMediaPath("/media/oss/2026/cover.webp")).toBe(true);
  expect(isUploadedMediaPath("https://oss.example.test/cover.webp")).toBe(false);
  expect(isUploadedMediaPath("/media/private/42")).toBe(false);
});

test("opens safe external links in a new tab while leaving in-page anchors alone", async () => {
  const { sanitizeTrustedHtml } = await loadSafeHtml();
  const html = sanitizeTrustedHtml(
    '<a href="https://example.test/post">external</a><a href="#comments">comments</a><a href="javascript:alert(1)">unsafe</a>',
    true,
  );
  const fragment = document.createElement("template");
  fragment.innerHTML = html;
  const [external, anchor, unsafe] = fragment.content.querySelectorAll("a");

  expect(external.getAttribute("target")).toBe("_blank");
  expect(external.getAttribute("rel")).toBe("noopener noreferrer");
  expect(anchor.getAttribute("target")).toBeNull();
  expect(anchor.getAttribute("href")).toBe("#comments");
  expect(unsafe.hasAttribute("href")).toBe(false);
});

test("adds responsive OSS styles and preserves an unstyled source for recovery", async () => {
  const { sanitizeTrustedHtml } = await loadSafeHtml();
  const original = "/media/oss/2026/cover.webp";
  const responsive = sanitizeTrustedHtml(`<img src="${original}" alt="Cover">`, false, false, { [original]: 500 });
  const responsiveFragment = document.createElement("template");
  responsiveFragment.innerHTML = responsive;
  const image = responsiveFragment.content.querySelector("img")!;

  expect(image.getAttribute("src")).toBe(`${original}?style=vjblog-article-1600`);
  expect(image.dataset.ossOriginal).toBe(original);
  expect(image.getAttribute("loading")).toBe("lazy");
  expect(image.getAttribute("decoding")).toBe("async");
  expect(image.getAttribute("srcset")).toBe(
    `${original}?style=vjblog-thumb-320 320w, ${original}?style=vjblog-card-640 500w`,
  );

  const pictureMarkup = sanitizeTrustedHtml(`<img src="${original}" alt="Cover">`);
  const pictureFragment = document.createElement("template");
  pictureFragment.innerHTML = pictureMarkup;
  const picture = pictureFragment.content.querySelector("picture")!;
  expect(picture.querySelectorAll("source")).toHaveLength(3);
  expect(picture.querySelector('source[srcset*="vjblog-thumb-320"]')).toBeTruthy();
  expect(picture.querySelector('source[srcset*="vjblog-cover-1280"]')).toBeTruthy();
});

test("restores the original OSS image when its optimized article style fails", async () => {
  const { SafeHtml } = await loadSafeHtml();
  const original = "/media/oss/2026/cover.webp";
  render(createElement(SafeHtml, { html: `<img src="${original}" alt="Article cover">` }));
  const image = screen.getByRole("img", { name: "Article cover" });

  expect(image.getAttribute("src")).toBe(`${original}?style=vjblog-article-1600`);
  fireEvent.error(image);

  expect(image.getAttribute("src")).toBe(original);
  expect(image.dataset.ossOriginal).toBe(original);
  expect(image.closest("picture")?.querySelector("source")?.getAttribute("srcset")).toBeNull();
});

test("loads each private image once and revokes its object URL when the article unmounts", async () => {
  const getPrivateAttachment = vi.fn(async () => new Blob(["image"], { type: "image/png" }));
  const createObjectURL = vi.fn(() => "blob:private-image");
  const revokeObjectURL = vi.fn();
  class TestURL extends URL {
    static createObjectURL = createObjectURL;
    static revokeObjectURL = revokeObjectURL;
  }
  vi.stubGlobal("URL", TestURL);
  const { PrivateHtml } = await loadSafeHtmlWithAttachmentReader(getPrivateAttachment);
  const view = render(createElement(PrivateHtml, {
    html: '<img src="/media/private/42" alt="First view"><img src="/media/private/42" alt="Second view">',
  }));

  await waitFor(() => expect(screen.getByRole("img", { name: "First view" }).getAttribute("src"))
    .toBe("blob:private-image"));
  expect(screen.getByRole("img", { name: "Second view" }).getAttribute("src")).toBe("blob:private-image");
  expect(getPrivateAttachment).toHaveBeenCalledExactlyOnceWith("/media/private/42");
  expect(createObjectURL).toHaveBeenCalledExactlyOnceWith(expect.any(Blob));

  view.unmount();

  expect(revokeObjectURL).toHaveBeenCalledExactlyOnceWith("blob:private-image");
});

test("marks private attachment images unavailable when the endpoint returns a non-image", async () => {
  const getPrivateAttachment = vi.fn(async () => new Blob(["document"], { type: "application/pdf" }));
  const createObjectURL = vi.fn();
  class TestURL extends URL {
    static createObjectURL = createObjectURL;
    static revokeObjectURL = vi.fn();
  }
  vi.stubGlobal("URL", TestURL);
  const { PrivateHtml } = await loadSafeHtmlWithAttachmentReader(getPrivateAttachment);
  render(createElement(PrivateHtml, {
    html: '<img src="/media/private/42" alt="Private image">',
  }));

  await waitFor(() => expect(screen.getByRole("img", { name: "Private image" }).getAttribute("title"))
    .toBe("Private image unavailable"));
  expect(createObjectURL).not.toHaveBeenCalled();
});

test("downloads a private attachment with its original filename and revokes the temporary URL", async () => {
  const getPrivateAttachment = vi.fn(async () => new Blob(["document"], { type: "application/pdf" }));
  const createObjectURL = vi.fn(() => "blob:private-document");
  const revokeObjectURL = vi.fn();
  class TestURL extends URL {
    static createObjectURL = createObjectURL;
    static revokeObjectURL = revokeObjectURL;
  }
  vi.stubGlobal("URL", TestURL);
  const click = vi.spyOn(HTMLAnchorElement.prototype, "click").mockImplementation(() => {});
  const { PrivateHtml } = await loadSafeHtmlWithAttachmentReader(getPrivateAttachment);
  render(createElement(PrivateHtml, { html: '<a href="/media/private/42">report.pdf</a>' }));

  fireEvent.click(screen.getByRole("link", { name: "report.pdf" }));

  await waitFor(() => expect(click).toHaveBeenCalledOnce());
  const download = click.mock.instances[0] as HTMLAnchorElement;
  expect(getPrivateAttachment).toHaveBeenCalledExactlyOnceWith("/media/private/42");
  expect(download.href).toBe("blob:private-document");
  expect(download.download).toBe("report.pdf");
  await waitFor(() => expect(revokeObjectURL).toHaveBeenCalledExactlyOnceWith("blob:private-document"), { timeout: 2_000 });
});

test("shows a useful title when a private attachment download fails", async () => {
  const getPrivateAttachment = vi.fn(async () => { throw new Error("Request failed."); });
  vi.stubGlobal("URL", class TestURL extends URL {
    static createObjectURL = vi.fn();
    static revokeObjectURL = vi.fn();
  });
  const { PrivateHtml } = await loadSafeHtmlWithAttachmentReader(getPrivateAttachment);
  render(createElement(PrivateHtml, { html: '<a href="/media/private/42">report.pdf</a>' }));

  fireEvent.click(screen.getByRole("link", { name: "report.pdf" }));

  await waitFor(() => expect(screen.getByRole("link", { name: "report.pdf" }).getAttribute("title"))
    .toBe("Private attachment unavailable"));
  expect(getPrivateAttachment).toHaveBeenCalledExactlyOnceWith("/media/private/42");
});

test("does not attempt to download a private path with an invalid attachment id", async () => {
  const getPrivateAttachment = vi.fn();
  const { PrivateHtml } = await loadSafeHtmlWithAttachmentReader(getPrivateAttachment);
  render(createElement(PrivateHtml, { html: '<a href="/media/private/01">invalid.pdf</a>' }));

  const link = screen.getByRole("link", { name: "invalid.pdf" });
  link.addEventListener("click", (event) => event.preventDefault());
  fireEvent.click(link);

  expect(getPrivateAttachment).not.toHaveBeenCalled();
  expect(link.getAttribute("title")).toBeNull();
});

test("does not allocate a private image URL when the article unmounts during loading", async () => {
  let finishLoading!: (value: Blob) => void;
  const getPrivateAttachment = vi.fn(() => new Promise<Blob>((resolve) => { finishLoading = resolve; }));
  const createObjectURL = vi.fn(() => "blob:late-image");
  vi.stubGlobal("URL", class TestURL extends URL {
    static createObjectURL = createObjectURL;
    static revokeObjectURL = vi.fn();
  });
  const { PrivateHtml } = await loadSafeHtmlWithAttachmentReader(getPrivateAttachment);
  const view = render(createElement(PrivateHtml, { html: '<img src="/media/private/42" alt="Late image">' }));
  view.unmount();
  finishLoading(new Blob(["image"], { type: "image/png" }));
  await Promise.resolve();
  await Promise.resolve();

  expect(createObjectURL).not.toHaveBeenCalled();
});
