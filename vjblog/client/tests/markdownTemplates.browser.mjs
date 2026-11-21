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
    page.once("dialog", (dialog) => dialog.accept());
    await templates.getByRole("button", { name: "Delete template" }).click();
    await templates.getByRole("button", { name: `Insert ${name}` }).waitFor({ state: "hidden" });
    await page.getByText("Working copy saved", { exact: true }).waitFor();
    await page.reload();
    await page.getByRole("button", { name: "Restore working copy" }).click();
    await toggle.click();
    await templates.getByText("No matching templates.", { exact: true }).waitFor();
    assert.equal(await editor.inputValue(), updated);
  } finally {
    await browser.close();
  }
});
