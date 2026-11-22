import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("finds a reply on its current comment page from a shared permalink", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const post = new URL("/posts/browser-comment-pages", origin);
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    page.setDefaultTimeout(8000);
    await page.goto(post.href);
    await page.getByRole("link", { name: "Comments", exact: true }).click();
    const pagination = page.getByRole("navigation", { name: "Comment pages" });
    await pagination.getByLabel("Page 1 of 2", { exact: true }).waitFor();
    await pagination.getByRole("link", { name: "Next", exact: true }).click();
    await pagination.getByLabel("Page 2 of 2", { exact: true }).waitFor();
    const permalink = page.getByRole("link", { name: "Link to comment by Fixture reply author", exact: true });
    const shared = new URL(await permalink.getAttribute("href"), origin);
    assert.match(shared.hash, /^#comment-[1-9][0-9]*$/);
    shared.searchParams.delete("comments_page");

    const reader = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    reader.setDefaultTimeout(8000);
    await reader.goto(shared.href);
    const pages = reader.getByRole("navigation", { name: "Comment pages" });
    await pages.getByLabel("Page 2 of 2", { exact: true }).waitFor();
    await reader.waitForURL((url) => url.searchParams.get("comments_page") === "2" && url.hash === shared.hash);
    const reply = reader.locator(shared.hash);
    assert.equal(await reply.getByText("Reply on the second comment page", { exact: true }).count(), 1);
    await reader.waitForFunction((target) => {
      const bounds = target.getBoundingClientRect();
      return document.activeElement === target && bounds.top >= 0 && bounds.bottom <= window.innerHeight;
    }, await reply.elementHandle(), { timeout: 8000 });

    await reader.reload();
    await pages.getByLabel("Page 2 of 2", { exact: true }).waitFor();
    assert.equal(new URL(reader.url()).hash, shared.hash);
    await pages.getByRole("link", { name: "Previous", exact: true }).click();
    await pages.getByLabel("Page 1 of 2", { exact: true }).waitFor();
    assert.equal(new URL(reader.url()).hash, "#comments");
    assert.equal(new URL(reader.url()).searchParams.has("comments_page"), false);

    await reader.getByRole("button", { name: "Language", exact: true }).click();
    await reader.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    const chinesePages = reader.getByRole("navigation", { name: "评论分页", exact: true });
    await chinesePages.getByRole("link", { name: "下一页", exact: true }).click();
    await chinesePages.getByLabel("第 2 页，共 2 页", { exact: true }).waitFor();
    await reader.getByRole("link", { name: "Fixture reply author 的评论链接", exact: true }).waitFor();

    await reader.getByRole("button", { name: "语言", exact: true }).click();
    await reader.getByRole("menuitemradio", { name: "العربية", exact: true }).click();
    await reader.reload();
    const arabicPages = reader.getByRole("navigation", { name: "صفحات التعليقات", exact: true });
    await arabicPages.getByLabel("الصفحة 2 من 2", { exact: true }).waitFor();
    assert.equal(await reader.locator("html").getAttribute("dir"), "rtl");
    await arabicPages.getByRole("link", { name: "السابق", exact: true }).click();
    await arabicPages.getByLabel("الصفحة 1 من 2", { exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
