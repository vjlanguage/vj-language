import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");

test("article outline links scroll to the matching repeated heading", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ viewport: { width: 1280, height: 800 } });
    page.setDefaultTimeout(8_000);
    await page.goto(new URL("/posts/outline-browser-fixture", origin).href);
    const outline = page.locator(".reader-outline");
    const links = outline.getByRole("link");
    assert.equal(await links.count(), 2);
    const ids = await links.evaluateAll((items) => items.map((item) => decodeURIComponent(new URL(item.href).hash.slice(1))));
    assert.equal(new Set(ids).size, 2);

    await links.nth(1).click();
    const target = page.locator(`[id="${ids[1]}"]`);
    await target.waitFor();
    await page.waitForFunction((id) => location.hash === `#${id}`, ids[1]);
    assert.equal((await target.innerText()).trim(), "Second repeated heading");
    const metrics = await target.evaluate((element) => ({ top: element.getBoundingClientRect().top, scrollY, height: document.documentElement.scrollHeight, viewport: innerHeight }));
    assert.ok(metrics.top < 120, JSON.stringify(metrics));

    await page.reload();
    const reloadedTarget = page.locator(`[id="${ids[1]}"]`);
    assert.equal((await reloadedTarget.innerText()).trim(), "Second repeated heading");
    assert.ok((await reloadedTarget.evaluate((element) => element.getBoundingClientRect().top)) < 120);
  } finally {
    await browser.close();
  }
});
