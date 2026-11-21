import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("pastes an image, previews it, and reopens the saved Markdown draft", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const context = await browser.newContext({ permissions: ["clipboard-read", "clipboard-write"] });
    const page = await context.newPage();
    await page.goto(new URL("/admin/posts/new", origin).href);
    await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Sign in", exact: true }).click();
    const title = "Clipboard draft " + Date.now();
    await page.getByLabel("Title", { exact: true }).fill(title);

    const editor = page.getByLabel("Body (Markdown)");
    await editor.fill("## Clipboard preview\n\n");
    await page.evaluate(async () => {
      const canvas = document.createElement("canvas");
      canvas.width = canvas.height = 12;
      const image = canvas.getContext("2d");
      image.fillStyle = "#723cb7";
      image.fillRect(0, 0, 12, 12);
      const png = await new Promise((resolve) => canvas.toBlob(resolve, "image/png"));
      await navigator.clipboard.write([new ClipboardItem({ "image/png": png })]);
    });
    await editor.focus();
    const upload = page.waitForResponse((response) =>
      new URL(response.url()).pathname === "/api/v1/admin/media" && response.request().method() === "POST");
    await editor.press("ControlOrMeta+v");
    assert.equal((await upload).status(), 201);

    await page.waitForFunction(() => document.querySelector("#post-body")?.value.includes("/media/uploads/"));
    const markdown = await editor.inputValue();
    assert.match(markdown, /^## Clipboard preview\s+!\[[^\]]+\]\(<?\/media\/uploads\//);
    await page.getByRole("button", { name: "Preview", exact: true }).click();
    const preview = page.getByRole("region", { name: "Article preview" });
    await preview.getByRole("heading", { name: "Clipboard preview" }).waitFor();
    const image = preview.locator("img");
    await image.waitFor();
    await image.evaluate((element) => element.decode());
    assert.equal(await image.evaluate((element) => element.naturalWidth), 12);

    await page.getByRole("button", { name: "Save draft", exact: true }).click();
    await page.waitForURL(/\/admin\/posts\/\d+$/);
    await page.reload();
    await page.getByRole("heading", { name: "Edit post" }).waitFor();
    assert.equal(await page.getByLabel("Body (Markdown)").inputValue(), markdown.trimEnd());

    await page.goto(new URL("/admin/posts", origin).href);
    const row = page.getByRole("row").filter({ hasText: title });
    page.once("dialog", (dialog) => dialog.accept());
    await row.getByRole("button", { name: "Move to Trash", exact: true }).click();
    await row.waitFor({ state: "detached" });
    const views = page.getByRole("navigation", { name: "Publication status" });
    await views.getByRole("link", { name: /^Trash/ }).click();
    await row.getByRole("button", { name: "Recover", exact: true }).click();
    await row.waitFor({ state: "detached" });
    await views.getByRole("link", { name: /^Draft/ }).click();
    await row.getByRole("link", { name: title }).click();
    assert.equal(await editor.inputValue(), markdown.trimEnd());
  } finally {
    await browser.close();
  }
});
