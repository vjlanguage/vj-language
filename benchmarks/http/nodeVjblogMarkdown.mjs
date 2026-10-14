import { createRequire } from "node:module";

const require = createRequire(import.meta.url);
const cmark = require("cmark-gfm");
const EXTENSIONS = Object.freeze({
  table: true,
  strikethrough: true,
  autolink: true,
  tagfilter: true,
  tasklist: true,
});

export function renderCommonMarkGfm(source) {
  return cmark.renderHtmlSync(source, { extensions: EXTENSIONS });
}

function escapeHtml(value) {
  return String(value).replaceAll("&", "&amp;").replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;").replaceAll('"', "&quot;").replaceAll("'", "&#39;");
}

function slugifyHeading(value) {
  let slug = "";
  for (const character of value.trim().toLowerCase()) {
    if (/^[a-z0-9]$/.test(character)) slug += character;
    else if ((character === " " || character === "-" || character === "_") && slug && !slug.endsWith("-")) slug += "-";
  }
  return slug.replace(/-+$/g, "") || "section";
}

function normalizeTaskListInputs(html) {
  return html.replace(/<input\b[^>]*>/g, tag => {
    const attrs = tag.replace(/\sclass="(?:contains-task-list|task-list-item|task-list-item-checkbox)"/g, "");
    if (!/\btype="checkbox"/.test(attrs) || !/\bdisabled(?:="")?(?:\s|\/?>)/.test(attrs)) return attrs;
    return `<input type="checkbox" disabled${/\bchecked(?:="")?(?:\s|\/?>)/.test(attrs) ? " checked" : ""}>`;
  }).replace(/ class="(?:contains-task-list|task-list-item|task-list-item-checkbox)"/g, "");
}

function normalizeParagraphs(html) {
  const parts = html.split(/(<blockquote\b[^>]*>[\s\S]*?<\/blockquote>)/g);
  return parts.map((part, index) => index % 2 ? part : part.replace(/<p>([\s\S]*?)<\/p>/g,
    (_whole, content) => `<p>${content.replaceAll("\n", "<br>\n")}</p>`)).join("");
}

function rewriteHeadings(html) {
  return html.replace(/<h([1-6])>([\s\S]*?)<\/h\1>/g,
    (_whole, level, content) => `<h${level} id="${slugifyHeading(content)}">${content}</h${level}>`);
}

function rewriteAnchors(html) {
  return html.replace(/<a\b([^>]*)>([\s\S]*?)<\/a>/g, (whole, rawAttrs, content) => {
    const href = rawAttrs.match(/\bhref="([^"]*)"/);
    if (!href) return whole;
    const url = href[1];
    if (url.startsWith("/media/uploads/")) {
      const path = url.split(/[?#]/, 1)[0].toLowerCase();
      const kind = /\.(?:mp3|wav|ogg)$/.test(path) ? "audio" : /\.(?:mp4|webm|mov)$/.test(path) ? "video" : "";
      if (kind) return `<${kind} controls preload="metadata" src="${escapeHtml(url)}" title="${escapeHtml(content)}"></${kind}>`;
    }
    if (/^https?:\/\//.test(url) && !/\btarget=/.test(rawAttrs)) {
      const title = rawAttrs.match(/\btitle="([^"]*)"/);
      return `<a href="${escapeHtml(url)}"${title ? ` title="${escapeHtml(title[1])}"` : ""} target="_blank" rel="noreferrer">${content}</a>`;
    }
    return whole;
  });
}

function rewriteImages(html) {
  return html.replace(/<img\b([^>]*)\/?\s*>/g, (whole, attrs) => {
    const attr = name => attrs.match(new RegExp(`\\b${name}="([^"]*)"`))?.[1] ?? "";
    const src = attr("src");
    if (!src || /\b(?:loading|decoding|referrerpolicy)=/.test(attrs)) return whole;
    const title = attr("title");
    return `<img src="${escapeHtml(src)}" alt="${escapeHtml(attr("alt"))}"${title ? ` title="${escapeHtml(title)}"` : ""} loading="lazy" decoding="async"${/^https?:\/\//.test(src) ? ' referrerpolicy="no-referrer"' : ""}>`;
  });
}

export function applyBlogHtmlContract(sourceHtml) {
  let html = sourceHtml.replace(/<!-- raw HTML omitted -->\n?/g, "")
    .replace(/<br\s*\/>/g, "<br>").replace(/<hr\s*\/>/g, "<hr>");
  html = normalizeParagraphs(html);
  html = html.replace(/<li><p>([\s\S]*?)<\/p><\/li>/g, "<li>$1</li>")
    .replace(/\n(?=<\/?(?:ul|ol)\b)/g, "")
    .replace(/<hr\s*\/>/g, "<hr>")
    .replace(/>\n+(?=<)/g, ">");
  html = normalizeTaskListInputs(html);
  html = rewriteHeadings(html);
  html = rewriteAnchors(html);
  html = rewriteImages(html);
  return html.replace(/[\r\n]+$/g, "");
}

export function renderVjblogMarkdown(source) {
  const normalized = String(source).replace(/\r\n?/g, "\n").replace(/<!--more-->|<!-- more -->/g, "");
  const lines = normalized.split("\n");
  const quoted = lines.map((line, index) => {
    const isQuote = value => value.trimStart().startsWith("> ");
    return isQuote(line) && isQuote(lines[index + 1] ?? "") && !line.endsWith("  ") ? `${line}  ` : line;
  });
  return applyBlogHtmlContract(renderCommonMarkGfm(quoted.join("\n")));
}
