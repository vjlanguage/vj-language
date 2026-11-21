import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("public article pages use distinct backend results and survive refresh", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US" });
    await page.goto(new URL("/posts", origin).href);
    const pagination = page.getByRole("navigation", { name: "Pagination", exact: true });
    const next = pagination.getByRole("link", { name: "Next", exact: true });
    await next.waitFor();
    const firstArticle = await page.locator("main article h2").first().textContent();
    await next.click();
    await page.waitForURL((url) => url.searchParams.get("page") === "2");
    await pagination.getByLabel(/^Page 2 of /).waitFor();
    const secondArticle = await page.locator("main article h2").first().textContent();
    assert.notEqual(firstArticle, secondArticle);
    await page.reload();
    await pagination.getByLabel(/^Page 2 of /).waitFor();
    assert.equal(await page.locator("main article h2").first().textContent(), secondArticle);
    await pagination.getByRole("link", { name: "Previous", exact: true }).click();
    await page.waitForURL((url) => !url.searchParams.has("page"));
    await pagination.getByLabel(/^Page 1 of /).waitFor();
    assert.equal(await page.locator("main article h2").first().textContent(), firstArticle);
  } finally {
    await browser.close();
  }
});
