import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("discovers a public post through categories, tags, and the monthly archive", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 390, height: 844 } });
    await page.goto(origin.href);
    const nav = page.getByRole("navigation", { name: "Primary navigation" });
    const main = page.getByRole("main");
    const title = "Pagination sample 30";

    for (const [label, directory, term] of [
      ["Categories", "/categories", "Browser discovery category"],
      ["Tags", "/tags", "Browser discovery tag"],
    ]) {
      await nav.getByRole("link", { name: label, exact: true }).click();
      await main.getByRole("link", { name: term, exact: true }).click();
      await main.getByRole("heading", { name: term, exact: true }).waitFor();
      await main.getByRole("link", { name: title, exact: true }).click();
      await main.getByRole("heading", { name: title, exact: true }).waitFor();
      await main.getByRole("link", { name: /Back to results/ }).click();
      await main.getByRole("heading", { name: term, exact: true }).waitFor();
      assert.equal(await main.getByRole("link", { name: "Scheduled Example", exact: true }).count(), 0);
      await main.getByRole("link", { name: new RegExp(label) }).click();
      await page.waitForURL(new URL(directory, origin).href);
    }

    await nav.getByRole("link", { name: "Archive", exact: true }).click();
    await main.getByRole("link").filter({ has: page.getByText("2000-01", { exact: true }) }).click();
    await main.getByRole("heading", { name: "2000-01", exact: true }).waitFor();
    await main.getByRole("link", { name: title, exact: true }).click();
    await main.getByRole("heading", { name: title, exact: true }).waitFor();
    await main.getByRole("link", { name: /Back to results/ }).click();
    await main.getByRole("link", { name: /Full archive/ }).click();
    await main.getByRole("heading", { name: "Browse by date", exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
