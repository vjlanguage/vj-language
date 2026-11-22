import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local HTTPS OSS fixture");

test("filters failed OSS cleanup objects, retries one, and empties the remaining queue", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 390, height: 844 } });
    await page.goto(new URL("/admin/plugins", origin).href);
    await page.getByLabel("Username").fill("admin");
    await page.getByLabel("Password").fill("admin");
    await page.getByRole("button", { name: "Sign in", exact: true }).click();
    await page.getByRole("link", { name: "Cleanup failures: 1", exact: true }).click();
    const table = page.getByRole("table", { name: "OSS cleanup queue" });
    const retry = table.getByRole("button", { name: "Retry cleanup for retry-fixture.png", exact: true });
    await retry.waitFor();
    assert.equal(await table.getByText("batch-fixture.png", { exact: true }).count(), 0);
    const bounds = await retry.boundingBox();
    assert.ok(bounds && bounds.x >= 0 && bounds.x + bounds.width <= 390);
    await retry.click();
    await page.getByText("Cleanup finished for retry-fixture.png.", { exact: true }).waitFor();
    await page.getByText("No objects awaiting cleanup.", { exact: true }).waitFor();

    await page.getByRole("combobox", { name: "Status", exact: true }).selectOption("");
    await page.getByRole("button", { name: "Filter", exact: true }).click();
    await table.getByText("batch-fixture.png", { exact: true }).waitFor();
    await page.getByRole("button", { name: "Run cleanup now", exact: true }).click();
    await page.getByText("Cleanup pass finished. Remaining in the full queue: 0. With a recorded failure: 0.", { exact: true }).waitFor();
    await page.getByText("No objects awaiting cleanup.", { exact: true }).waitFor();
    await page.reload();
    await page.getByText("No objects awaiting cleanup.", { exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
