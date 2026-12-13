import { articleMediumQuery, articleThumbnailQuery, compactArticleImageQuery, mediaPath, narrowMediaImage, restoreOriginalMediaImage, responsiveMediaWidths, styledMediaImage } from "./mediaImages";
import { useEffect, useRef, type ReactElement } from "react";
import { getPrivateAttachment } from "./api";

const allowedTags = new Set([
  "a", "audio", "blockquote", "br", "code", "del", "em", "h1", "h2", "h3", "h4", "h5", "h6",
  "hr", "img", "input", "li", "ol", "p", "pre", "source", "strong", "table", "tbody", "td", "tfoot",
  "th", "thead", "tr", "ul", "video",
]);

const allowedAttributes: Record<string, Set<string>> = {
  a: new Set(["href", "title", "target", "rel"]),
  audio: new Set(["src", "controls", "title"]),
  code: new Set(["class"]),
  h1: new Set(["id"]), h2: new Set(["id"]), h3: new Set(["id"]), h4: new Set(["id"]), h5: new Set(["id"]), h6: new Set(["id"]),
  hr: new Set(["data-page-break"]),
  img: new Set(["src", "alt", "title", "loading", "decoding", "referrerpolicy"]),
  input: new Set(["type", "checked", "disabled"]),
  ol: new Set(["start"]),
  source: new Set(["src", "type"]),
  video: new Set(["src", "controls", "title"]),
};

function safeUrl(value: string, kind: "href" | "src") {
  const normalized = value.trim().toLowerCase();
  if (normalized.startsWith("javascript:") || normalized.startsWith("vbscript:") || normalized.startsWith("data:")) return null;
  if (kind === "href") {
    if (normalized.startsWith("http://") || normalized.startsWith("https://") || normalized.startsWith("mailto:") || normalized.startsWith("/") || normalized.startsWith("#")) return value;
    return null;
  }
  if (normalized.startsWith("http://") || normalized.startsWith("https://") || isUploadedMediaPath(normalized) || normalized.startsWith("#")) return value;
  return null;
}

export function isUploadedMediaPath(path: string): boolean {
  return path.startsWith("/media/uploads/") || path.startsWith("/media/oss/");
}

function sanitizeElement(element: Element, privateImages: boolean, imageWidths?: Readonly<Record<string, number>>) {
  const tagName = element.tagName.toLowerCase();
  if (!allowedTags.has(tagName)) {
    element.remove();
    return;
  }
  const attributes = allowedAttributes[tagName] ?? new Set<string>();
  for (const attribute of Array.from(element.attributes)) {
    const name = attribute.name.toLowerCase();
    if (!attributes.has(name) || name.startsWith("on")) {
      element.removeAttribute(attribute.name);
      continue;
    }
    if (name === "href" || name === "src") {
      const safe = privateImages && tagName === "img" && name === "src" && /^\/media\/private\/[1-9][0-9]*$/.test(attribute.value)
        ? attribute.value : safeUrl(attribute.value, name);
      if (safe === null) element.removeAttribute(attribute.name);
      else element.setAttribute(name, safe);
    }
  }
  if (tagName === "a" && element.getAttribute("target") === "_blank") {
    element.setAttribute("rel", "noreferrer noopener");
  }
  if (tagName === "hr" && element.getAttribute("data-page-break") === "true") {
    element.setAttribute("aria-label", "Page break");
  }
  if (tagName === "img") {
    element.setAttribute("loading", "lazy");
    element.setAttribute("decoding", "async");
    const src = element.getAttribute("src");
    if (privateImages && src && /^\/media\/private\/[1-9][0-9]*$/.test(src)) {
      element.setAttribute("data-private-image", src);
      element.removeAttribute("src");
      return;
    }
    const narrow = src && narrowMediaImage(src);
    if (src && narrow) {
      element.setAttribute("src", styledMediaImage(src, "article"));
      element.setAttribute("data-oss-original", src);
    }
    const widths = src && responsiveMediaWidths(src, imageWidths?.[mediaPath(src)] ?? 0);
    if (widths) {
      element.setAttribute("srcset", widths);
      element.setAttribute("sizes", "(max-width: 56rem) calc(100vw - 3rem), 53rem");
    }
    if (src && narrow && !widths && element.parentElement?.tagName !== "PICTURE") {
      const picture = document.createElement("picture");
      const thumbnail = document.createElement("source");
      thumbnail.media = articleThumbnailQuery;
      thumbnail.srcset = styledMediaImage(src, "thumb");
      const compact = document.createElement("source");
      compact.media = compactArticleImageQuery;
      compact.srcset = narrow;
      const medium = document.createElement("source");
      medium.media = articleMediumQuery;
      medium.srcset = styledMediaImage(src, "cover");
      element.replaceWith(picture);
      picture.append(thumbnail, compact, medium, element);
    }
  }
}

function sanitizedTemplate(html: string, openLinksInNewTab: boolean, privateImages: boolean, imageWidths?: Readonly<Record<string, number>>) {
  const template = document.createElement("template");
  template.innerHTML = html;
  for (const element of Array.from(template.content.querySelectorAll("*"))) sanitizeElement(element, privateImages, imageWidths);
  if (openLinksInNewTab) {
    for (const link of template.content.querySelectorAll("a[href]")) {
      if (link.getAttribute("href")?.startsWith("#")) continue;
      link.setAttribute("target", "_blank");
      link.setAttribute("rel", "noopener noreferrer");
    }
  }
  return template;
}

export function sanitizeTrustedHtml(html: string, openLinksInNewTab = false, privateImages = false, imageWidths?: Readonly<Record<string, number>>) {
  if (typeof document === "undefined") return "";
  return sanitizedTemplate(html, openLinksInNewTab, privateImages, imageWidths).innerHTML;
}

export type ArticleHeading = { id: string; title: string; nested: boolean };

export function articleContent(html: string, imageWidths?: Readonly<Record<string, number>>) {
  const template = sanitizedTemplate(html, false, false, imageWidths);
  const headings: ArticleHeading[] = [];
  const elements = [...template.content.querySelectorAll("h1[id], h2[id], h3[id], h4[id], h5[id], h6[id]")];
  // Older posts can repeat "section" for every non-Latin heading. Reserve existing
  // fragments first so a generated suffix never takes another heading's permalink.
  const reserved = new Set(elements.map(element => element.id));
  const used = new Set<string>();
  const nextSuffix = new Map<string, number>();
  for (const element of elements) {
    const original = element.id;
    if (!original) continue;
    const readerTarget = /^(?:root|main-content|content-body|comments|comment-(?:[0-9]+|name|text|website))$/.test(original);
    const base = readerTarget ? `article-${original}` : original;
    let id = base;
    if (used.has(id) || (readerTarget && reserved.has(id))) {
      let suffix = nextSuffix.get(base) ?? 2;
      do { id = `${base}-${suffix++}`; } while (reserved.has(id) || used.has(id));
      nextSuffix.set(base, suffix);
    }
    used.add(id);
    element.id = id;
    const title = element.textContent?.trim();
    if (title && (element.tagName === "H2" || element.tagName === "H3")) {
      headings.push({ id, title, nested: element.tagName === "H3" });
    }
  }
  const body = <div onErrorCapture={recoverArticleImage} dangerouslySetInnerHTML={{ __html: template.innerHTML }} />;
  return { headings, body };
}

export function SafeHtml({ html, className, openLinksInNewTab, imageWidths }: { html: string; className?: string; openLinksInNewTab?: boolean; imageWidths?: Readonly<Record<string, number>> }): ReactElement {
  return <div className={className} onErrorCapture={recoverArticleImage}
    dangerouslySetInnerHTML={{ __html: sanitizeTrustedHtml(html, openLinksInNewTab, false, imageWidths) }} />;
}

function recoverArticleImage({ target }: { target: EventTarget }) {
  if (target instanceof HTMLImageElement && target.dataset.ossOriginal) {
    restoreOriginalMediaImage(target, target.dataset.ossOriginal);
  }
}

export async function downloadPrivateAttachment(path: string, filename: string) {
  const url = URL.createObjectURL(await getPrivateAttachment(path));
  const link = document.createElement("a");
  link.href = url;
  link.download = filename;
  link.click();
  window.setTimeout(() => URL.revokeObjectURL(url), 1000);
}

export function PrivateHtml({ html }: { html: string }) {
  const container = useRef<HTMLDivElement>(null);
  useEffect(() => {
    const images = container.current?.querySelectorAll<HTMLImageElement>("img[data-private-image]");
    if (!images?.length) return;
    let active = true;
    const urls = new Map<string, Promise<string>>();
    const issued: string[] = [];
    for (const image of images) {
      const path = image.dataset.privateImage!;
      if (!urls.has(path)) {
        urls.set(path, getPrivateAttachment(path).then((blob) => {
          if (!blob.type.startsWith("image/")) throw new Error("Private attachment is not an image.");
          if (!active) return "";
          const url = URL.createObjectURL(blob);
          issued.push(url);
          return url;
        }));
      }
      void urls.get(path)?.then((url) => {
        if (active && url) image.src = url;
      }).catch(() => {
        if (active) image.title = "Private image unavailable";
      });
    }
    return () => {
      active = false;
      issued.forEach((url) => URL.revokeObjectURL(url));
    };
  }, [html]);
  return <div ref={container} onErrorCapture={recoverArticleImage} onClick={(event) => {
    const link = event.target instanceof Element ? event.target.closest<HTMLAnchorElement>("a[href]") : null;
    const path = link?.getAttribute("href") ?? "";
    if (!link || !/^\/media\/private\/[1-9][0-9]*$/.test(path)) return;
    event.preventDefault();
    void downloadPrivateAttachment(path, link.textContent?.trim() || "attachment").catch(() => {
      link.title = "Private attachment unavailable";
    });
  }} dangerouslySetInnerHTML={{ __html: sanitizeTrustedHtml(html, false, true) }} />;
}
