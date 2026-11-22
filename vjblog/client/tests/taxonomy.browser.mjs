import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("creates, updates, and deletes a category and a tag from the admin interface", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    await page.goto(new URL("/admin/categories", origin).href);
    await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Sign in" }).click();

    for (const [collection, name] of [["Categories", "category"], ["Tags", "tag"]]) {
      if (name === "tag") {
        await page.getByRole("button", { name: "Admin sections", exact: true }).click();
        await page.getByRole("dialog", { name: "Admin sections" }).getByRole("link", { name: collection, exact: true }).click();
      }
      await page.getByRole("heading", { name: collection, exact: true }).waitFor();
      const title = `Browser ${name} ${Date.now()}`;
      const renamed = `${title} ${"LongName".repeat(12)}Edited`;
      const description = `Description for ${title}`;
      const field = page.getByLabel("Name", { exact: true });
      await field.fill(title);
      if (name === "category") await page.getByLabel("Description", { exact: true }).fill(description);
      else assert.equal(await page.getByLabel("Description", { exact: true }).count(), 0);
      await page.getByRole("button", { name: `Create ${name}` }).click();
      const edit = page.getByRole("button", { name: `Edit ${title}`, exact: true });
      await edit.click();
      assert.equal(await page.getByRole("heading", { name: `Edit ${name}`, exact: true }).evaluate((heading) => heading === document.activeElement), true);
      await field.fill("Unsaved change");
      await page.getByRole("button", { name: "Cancel edit", exact: true }).click();
      assert.equal(await edit.evaluate((button) => button === document.activeElement), true);
      await edit.click();
      assert.equal(await field.inputValue(), title);
      await field.fill(renamed);
      await page.getByRole("button", { name: `Update ${name}` }).click();
      const heading = page.getByRole("heading", { name: renamed, exact: true });
      await heading.waitFor();
      await page.reload();
      await heading.waitFor();
      if (name === "category") await page.getByText(description, { exact: true }).waitFor();
      const remove = page.getByRole("button", { name: `Delete ${renamed}`, exact: true });
      await remove.click();
      const confirm = page.getByRole("alertdialog", { name: `Delete ${name}?` });
      await confirm.getByRole("button", { name: "Cancel", exact: true }).click();
      await confirm.waitFor({ state: "hidden" });
      await heading.waitFor();
      await remove.click();
      await confirm.getByRole("button", { name: `Delete ${name}`, exact: true }).click();
      await page.getByText(`Deleted ${renamed}.`, { exact: true }).waitFor();
      const statusFits = await page.getByText(`Deleted ${renamed}.`, { exact: true }).evaluate((message) =>
        message.scrollWidth <= message.clientWidth);
      assert.equal(statusFits, true);
      await heading.waitFor({ state: "detached" });
      const loaded = page.waitForResponse((response) => response.ok() &&
        new URL(response.url()).pathname === `/api/v1/admin/${collection.toLowerCase()}`);
      await page.reload();
      const payload = await (await loaded).json();
      assert.ok(payload.items.every((item) => item.name !== renamed));
    }
  } finally {
    await browser.close();
  }
});
