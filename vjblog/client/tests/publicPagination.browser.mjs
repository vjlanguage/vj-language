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

    await page.setViewportSize({ width: 360, height: 800 });
    await page.goto(new URL("/?page=1", origin).href);
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "বাংলা", exact: true }).click();
    const main = page.getByRole("main");
    const latest = main.getByRole("link", { name: "সর্বশেষ নিবন্ধ পড়ুন", exact: true });
    assert.equal(await latest.evaluate((link) => {
      const swatch = document.createElement("span");
      swatch.style.color = "var(--primary-foreground)";
      link.append(swatch);
      const matches = getComputedStyle(link).color === getComputedStyle(swatch).color;
      swatch.remove();
      return matches;
    }), true);
    await latest.click();
    await page.waitForURL((url) => url.hash === "#latest-articles");
    const explore = main.getByRole("navigation", { name: "ব্লগ ঘুরে দেখুন", exact: true });
    assert.equal(await explore.getByRole("link").evaluateAll(links =>
      links.every((link) => link.scrollWidth <= link.clientWidth)), true);
    await explore.getByRole("link", { name: "বিভাগ", exact: true }).click();
    await main.getByRole("heading", { name: "বিভাগ", exact: true }).waitFor();
    await page.goto(new URL("/posts?page=2", origin).href);
    await main.getByRole("heading", { name: "নিবন্ধ", exact: true }).waitFor();
    await main.getByText(/^\d+ পৃষ্ঠার মধ্যে 2$/).waitFor();
    assert.equal(await page.locator("main article h2").first().textContent(), secondArticle);
  } finally {
    await browser.close();
  }
});

test("homepage navigation and explore links remain reachable after scrolling and resizing", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", reducedMotion: "reduce" });
    await page.goto(origin.href);
    await page.locator(".reader-grid article").first().waitFor();
    await page.evaluate(() => document.fonts.ready);
    for (const width of [1360, 390, 768]) {
      await page.setViewportSize({ width, height: 740 });
      await page.evaluate(() => window.scrollTo(0, 0));
      await page.locator('a[href="#latest-articles"]').click();
      await page.waitForFunction(() => {
        const header = document.querySelector(".site-header").getBoundingClientRect();
        const bar = document.querySelector(".reader-explore").getBoundingClientRect();
        const heading = document.querySelector("#latest-articles").getBoundingClientRect();
        return Math.abs(header.top) < 1 && Math.abs(bar.top - header.bottom) <= 1 &&
          heading.top >= bar.bottom && heading.bottom <= innerHeight;
      }, null, { timeout: 4000 });
      await page.evaluate(() => window.scrollBy(0, 320));
      const positions = await page.evaluate(() => {
        const header = document.querySelector(".site-header").getBoundingClientRect();
        const bar = document.querySelector(".reader-explore").getBoundingClientRect();
        return [header.top, bar.top - header.bottom, document.documentElement.scrollWidth - innerWidth];
      });
      assert.ok(positions.every(value => Math.abs(value) <= 1), JSON.stringify({ width, positions }));
    }
    await page.locator('.reader-explore a[href="/categories"]').click();
    await page.waitForURL(url => url.pathname === "/categories");
  } finally {
    await browser.close();
  }
});
