import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("compares and restores earlier post and page revisions", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const context = await browser.newContext({ locale: "en-US" });
    const page = await context.newPage();
    await page.goto(new URL("/admin/posts/new", origin).href);
    await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Sign in", exact: true }).click();

    for (const collection of ["posts", "pages"]) {
      if (collection === "pages") await page.goto(new URL("/admin/pages/new", origin).href);
      const marker = Date.now();
      const originalTitle = `Original ${collection} ${marker}`;
      const originalBody = "## Original revision body";
      const updatedTitle = `Updated ${collection} ${marker}`;
      const updatedBody = "## Updated revision body";
      const title = page.getByLabel("Title", { exact: true });
      const body = page.getByLabel("Body (Markdown)");
      const save = page.getByRole("button", { name: "Save draft", exact: true });
      await title.fill(originalTitle);
      await page.getByLabel("Slug", { exact: true }).fill(`revision-${collection}-${marker}`);
      await body.fill(originalBody);
      await save.click();
      await page.waitForURL(new RegExp(`/admin/${collection}/[0-9]+$`));
      const editorUrl = page.url();
      await title.fill(updatedTitle);
      await body.fill(updatedBody);
      await save.click();
      await page.getByText("Changes saved.", { exact: true }).waitFor();

      await page.getByRole("link", { name: collection === "posts" ? "Posts" : "Pages", exact: true }).first().click();
      const row = page.getByRole("row").filter({ has: page.getByRole("link", { name: updatedTitle, exact: true }) });
      await row.getByRole("button", { name: `More actions for ${updatedTitle}` }).click();
      await page.getByRole("menuitem", { name: "Revisions", exact: true }).click();
      const chinese = collection === "pages";
      if (chinese) {
        await page.setViewportSize({ width: 360, height: 800 });
        await page.getByRole("button", { name: "Language", exact: true }).click();
        await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
        await page.getByRole("heading", { name: "修订历史", exact: true }).waitFor();
      }
      const revision = page.getByRole("combobox", { name: chinese ? "修订版本" : "Revision", exact: true });
      const originalOption = revision.locator("option").filter({ hasText: originalTitle });
      await originalOption.waitFor({ state: "attached" });
      await revision.selectOption(await originalOption.getAttribute("value"));
      const comparison = page.getByRole("table", { name: chinese ? "变更的元数据" : "Changed metadata" });
      await comparison.getByRole("cell", { name: originalTitle }).waitFor();
      await comparison.getByRole("cell", { name: updatedTitle }).waitFor();
      if (chinese) {
        assert.equal(await comparison.evaluate((table) => {
          const container = table.closest('[data-slot="table-container"]');
          return container.scrollWidth <= container.clientWidth;
        }), true);
      }
      await page.getByText(originalBody, { exact: true }).waitFor();
      await page.getByText(updatedBody, { exact: true }).waitFor();
      const restoreLabel = chinese ? "恢复修订版本" : "Restore revision";
      const restore = page.getByRole("button", { name: restoreLabel, exact: true });
      const confirmation = page.getByRole("alertdialog", { name: chinese ? "恢复此修订版本？" : "Restore this revision?" });
      await restore.click();
      await page.keyboard.press("Escape");
      await confirmation.waitFor({ state: "hidden" });
      await page.waitForFunction((label) => document.activeElement?.textContent === label, restoreLabel);
      await comparison.getByRole("cell", { name: updatedTitle }).waitFor();
      if (collection === "posts") {
        const otherEditor = await context.newPage();
        await otherEditor.goto(editorUrl);
        await otherEditor.getByLabel("Body (Markdown)").fill("## Saved from another tab");
        await otherEditor.getByRole("button", { name: "Save draft", exact: true }).click();
        await otherEditor.getByText("Changes saved.", { exact: true }).waitFor();
        await otherEditor.close();
        await restore.click();
        await confirmation.getByRole("button", { name: restoreLabel, exact: true }).click();
        await page.getByRole("button", { name: "Load current content" }).click();
        await page.getByText("## Saved from another tab", { exact: true }).waitFor();
      }
      await restore.click();
      await confirmation.getByRole("button", { name: restoreLabel, exact: true }).click();
      await page.getByText(chinese ? "已恢复修订版本。" : "Revision restored.", { exact: true }).waitFor();
      await page.getByRole("link", { name: chinese ? "返回编辑器" : "Back to editor", exact: true }).click();
      await page.reload();
      const restoredTitle = page.getByLabel(chinese ? "标题" : "Title", { exact: true });
      const restoredBody = page.getByLabel(chinese ? "正文（Markdown）" : "Body (Markdown)");
      assert.equal(await restoredTitle.inputValue(), originalTitle);
      assert.equal(await restoredBody.inputValue(), originalBody);
    }
  } finally {
    await browser.close();
  }
});
