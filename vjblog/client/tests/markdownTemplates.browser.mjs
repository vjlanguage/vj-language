import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("creates, previews, edits, inserts, and deletes a shared Markdown template", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US" });
    await page.goto(new URL("/admin/posts/new", origin).href);
    await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Sign in", exact: true }).click();

    const editor = page.getByLabel("Body (Markdown)");
    const templates = page.getByRole("region", { name: "Markdown templates" });
    const toggle = page.getByRole("button", { name: "Templates", exact: true });
    const name = `Browser template ${Date.now()}`;
    await editor.fill("## Initial template");
    await toggle.click();
    await templates.getByLabel("Template name").fill(name);
    await templates.getByRole("button", { name: "Save current Markdown as template" }).click();
    await templates.getByRole("button", { name: `Preview ${name}` }).click();
    const preview = page.getByRole("region", { name: "Template preview" });
    await preview.getByRole("heading", { name: "Initial template", exact: true }).waitFor();
    await preview.getByRole("button", { name: "Close template preview" }).click();

    await templates.getByRole("button", { name: `Edit ${name}` }).click();
    const updated = "## Updated template";
    await templates.getByLabel("Template Markdown").fill(updated);
    await templates.getByRole("button", { name: "Save template changes" }).click();
    await templates.getByRole("button", { name: "Save current Markdown as template" }).waitFor();
    await editor.fill("");
    await templates.getByRole("button", { name: `Insert ${name}` }).click();
    await templates.waitFor({ state: "hidden" });
    assert.equal(await editor.inputValue(), updated);

    await toggle.click();
    await templates.getByRole("button", { name: `Edit ${name}` }).click();
    assert.equal(await templates.getByLabel("Template Markdown").inputValue(), updated);
    await page.setViewportSize({ width: 360, height: 800 });
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    const localizedTemplates = page.getByRole("region", { name: "Markdown 模板", exact: true });
    const deleteTemplate = localizedTemplates.getByRole("button", { name: "删除模板", exact: true });
    const confirmation = page.getByRole("alertdialog", { name: "删除共享模板？" });
    await deleteTemplate.click();
    await confirmation.getByText(`「${name}」将从共享模板库中移除。`, { exact: true }).waitFor();
    await confirmation.getByRole("button", { name: "取消", exact: true }).click();
    await confirmation.waitFor({ state: "hidden" });
    assert.equal(await localizedTemplates.getByLabel("模板 Markdown").inputValue(), updated);
    await deleteTemplate.click();
    await confirmation.getByRole("button", { name: "删除模板", exact: true }).click();
    await localizedTemplates.getByRole("button", { name: `插入「${name}」`, exact: true }).waitFor({ state: "hidden" });
    await page.getByText("工作副本已保存", { exact: true }).waitFor();
    await page.reload();
    await page.getByRole("button", { name: "恢复工作副本" }).click();
    await page.getByRole("button", { name: "模板", exact: true }).click();
    await localizedTemplates.getByText("没有匹配的模板。", { exact: true }).waitFor();
    assert.equal(await page.getByLabel("正文（Markdown）").inputValue(), updated);
  } finally {
    await browser.close();
  }
});
