import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("creates, updates, and deletes a category and a tag from the admin interface", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage();
    await page.goto(new URL("/admin/categories", origin).href);
    await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Sign in" }).click();

    for (const [collection, name] of [["Categories", "category"], ["Tags", "tag"]]) {
      if (name === "tag") await page.getByRole("link", { name: collection, exact: true }).click();
      await page.getByRole("heading", { name: collection, exact: true }).waitFor();
      const title = `Browser ${name} ${Date.now()}`;
      const renamed = `${title} edited`;
      const field = page.getByLabel("Name", { exact: true });
      await field.fill(title);
      await page.getByRole("button", { name: `Create ${name}` }).click();
      await page.getByRole("button", { name: `Edit ${title}`, exact: true }).click();
      assert.equal(await field.inputValue(), title);
      await field.fill(renamed);
      await page.getByRole("button", { name: `Update ${name}` }).click();
      const heading = page.getByRole("heading", { name: renamed, exact: true });
      await heading.waitFor();
      await page.reload();
      await heading.waitFor();
      await page.getByRole("button", { name: `Delete ${renamed}`, exact: true }).click();
      await heading.waitFor({ state: "detached" });
    }
  } finally {
    await browser.close();
  }
});
