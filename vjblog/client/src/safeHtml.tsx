import type { ReactElement } from "react";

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
  if (normalized.startsWith("http://") || normalized.startsWith("https://") || normalized.startsWith("/media/uploads/") || normalized.startsWith("#")) return value;
  return null;
}

function sanitizeElement(element: Element) {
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
      const safe = safeUrl(attribute.value, name);
      if (safe === null) element.removeAttribute(attribute.name);
      else element.setAttribute(name, safe);
    }
  }
  if (tagName === "a" && element.getAttribute("target") === "_blank") {
    element.setAttribute("rel", "noreferrer noopener");
  }
  if (tagName === "img") {
    element.setAttribute("loading", "lazy");
    element.setAttribute("decoding", "async");
  }
}

export function sanitizeTrustedHtml(html: string) {
  if (typeof document === "undefined") return "";
  const template = document.createElement("template");
  template.innerHTML = html;
  for (const element of Array.from(template.content.querySelectorAll("*"))) sanitizeElement(element);
  return template.innerHTML;
}

export function SafeHtml({ html, className }: { html: string; className?: string }): ReactElement {
  return <div className={className} dangerouslySetInnerHTML={{ __html: sanitizeTrustedHtml(html) }} />;
}
