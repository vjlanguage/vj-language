import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("follows article body pages and outline anchors without losing the selected page", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US" });
    const reader = await browser.newPage({ locale: "en-US" });
    await admin.goto(new URL("/admin/posts/new", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    const slug = `body-pages-${Date.now()}`;
    const body = admin.getByLabel("Body (Markdown)");
    await admin.getByLabel("Title", { exact: true }).fill("Browser article with numbered pages");
    await admin.getByLabel("Slug", { exact: true }).fill(slug);
    await body.fill("## First section\n\nFirst page text.");
    await body.press("End");
    await admin.getByRole("button", { name: "Insert page break" }).click();
    const withBreak = await body.inputValue();
    assert.match(withBreak, /First page text\.\s+\[\[page-break\]\]/);
    await body.fill(withBreak + "## Second section\n\nSecond page text.\n\n### Detail heading");
    await admin.getByLabel("Status", { exact: true }).selectOption("published");
    await admin.getByRole("button", { name: "Publish", exact: true }).click();
    await admin.waitForURL(/\/admin\/posts\/\d+$/);

    const url = new URL(`/posts/${slug}`, origin);
    await reader.goto(url.href);
    await reader.getByRole("heading", { name: "First section", exact: true }).waitFor();
    assert.equal(await reader.getByText("Second page text.", { exact: true }).count(), 0);
    const pagination = reader.getByRole("navigation", { name: "Content pages" });
    await pagination.getByRole("link", { name: "Next", exact: true }).click();
    await reader.getByRole("heading", { name: "Second section", exact: true }).waitFor();
    assert.equal(new URL(reader.url()).searchParams.get("body_page"), "2");
    assert.equal(await reader.getByText("First page text.", { exact: true }).count(), 0);
    const heading = reader.getByRole("heading", { name: "Detail heading", exact: true });
    const anchorId = await heading.getAttribute("id");
    assert.ok(anchorId);
    await reader.getByRole("navigation", { name: "Article outline" }).getByRole("link", { name: "Detail heading" }).click();
    await reader.waitForURL((current) => current.hash === `#${encodeURIComponent(anchorId)}`);
    await reader.reload();
    await heading.waitFor();
    assert.equal(new URL(reader.url()).searchParams.get("body_page"), "2");
    await pagination.getByRole("link", { name: "Previous", exact: true }).click();
    await reader.getByRole("heading", { name: "First section", exact: true }).waitFor();
    assert.equal(new URL(reader.url()).searchParams.has("body_page"), false);
  } finally {
    await browser.close();
  }
});
