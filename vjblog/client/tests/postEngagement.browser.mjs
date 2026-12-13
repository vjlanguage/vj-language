import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("records article views and likes, shares a link, and shows metrics on its list card", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const context = await browser.newContext();
    await context.grantPermissions(["clipboard-read", "clipboard-write"], { origin: origin.origin });
    await context.addInitScript(() => Object.defineProperty(navigator, "share", { configurable: true, value: undefined }));
    const page = await context.newPage();
    await page.goto(new URL("/posts/hello-vjblog", origin).href);
    const engagement = page.locator(".reader-engagement");
    await engagement.getByText("1 views", { exact: true }).waitFor();
    await engagement.getByRole("button", { name: "0 likes", exact: true }).click();
    await engagement.getByRole("button", { name: "1 likes", exact: true }).waitFor();
    await engagement.getByRole("button", { name: "Share", exact: true }).click();
    await engagement.getByRole("button", { name: "Link copied", exact: true }).waitFor();
    assert.equal(await page.evaluate(() => navigator.clipboard.readText()), page.url());

    await page.reload();
    await engagement.getByText("1 views", { exact: true }).waitFor();
    await engagement.getByRole("button", { name: "1 likes", exact: true }).waitFor();
    await page.goto(new URL("/posts", origin).href);
    const card = page.locator("article").filter({ has: page.getByRole("link", { name: "Hello VJ Blog", exact: true }) }).first();
    await card.getByText("1 views", { exact: true }).waitFor();
    await card.getByText("1 likes", { exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
