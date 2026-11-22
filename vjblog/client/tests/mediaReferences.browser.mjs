import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("persists the media list view and protects an image referenced by a published post", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US" });
    const mediaUrl = new URL("/admin/media", origin).href;
    await page.goto(mediaUrl);
    await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Sign in", exact: true }).click();
    const marker = Date.now();
    const filename = `referenced-${marker}.png`;
    const png = await page.evaluate(() => {
      const canvas = document.createElement("canvas");
      canvas.width = canvas.height = 12;
      return canvas.toDataURL().split(",")[1];
    });
    await page.getByLabel("Upload files").setInputFiles({ name: filename, mimeType: "image/png", buffer: Buffer.from(png, "base64") });
    await page.getByLabel("Alt text", { exact: true }).fill("Referenced fixture image");
    await page.getByRole("button", { name: "Upload media", exact: true }).click();
    const imageLink = page.getByRole("link", { name: filename, exact: true });
    const path = await imageLink.getAttribute("href");
    assert.ok(path);

    await page.setViewportSize({ width: 360, height: 800 });
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    const list = page.getByRole("button", { name: "列表视图", exact: true });
    await list.click();
    const localizedLibrary = page.getByRole("table", { name: "媒体库", exact: true });
    await localizedLibrary.waitFor();
    await page.reload();
    await localizedLibrary.waitFor();
    assert.equal(await list.getAttribute("aria-pressed"), "true");
    const uploadedRow = localizedLibrary.getByRole("row").filter({
      has: page.getByRole("link", { name: filename, exact: true }),
    });
    await uploadedRow.getByText("本地文件系统", { exact: true }).first().waitFor();
    await page.setViewportSize({ width: 1280, height: 720 });
    await page.getByRole("button", { name: "语言", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "English", exact: true }).click();
    const library = page.getByRole("table", { name: "Media library", exact: true });

    await page.getByRole("link", { name: "Upload history" }).click();
    const uploads = page.getByRole("table", { name: "Recorded media uploads" });
    const upload = uploads.getByRole("row").filter({ hasText: filename });
    await upload.getByRole("cell", { name: "Uploaded", exact: true }).waitFor();
    await page.setViewportSize({ width: 390, height: 844 });
    await upload.getByText("Local filesystem", { exact: true }).filter({ visible: true }).waitFor();
    const historyLink = upload.getByRole("link");
    const bounds = await historyLink.boundingBox();
    assert.ok(bounds && bounds.x >= 0 && bounds.x + bounds.width <= 390);
    await historyLink.click();
    await page.getByRole("form", { name: "Edit details" }).getByRole("heading", { name: filename }).waitFor();
    await page.setViewportSize({ width: 1280, height: 720 });

    const title = `Media reference ${marker}`;
    await page.goto(new URL("/admin/posts/new", origin).href);
    await page.getByLabel("Title", { exact: true }).fill(title);
    await page.getByLabel("Slug", { exact: true }).fill(`media-reference-${marker}`);
    await page.getByLabel("Body (Markdown)").fill(`![Fixture image](<${path}>)`);
    await page.getByLabel("Status", { exact: true }).selectOption("published");
    await page.getByRole("button", { name: "Publish", exact: true }).click();
    await page.waitForURL(/\/admin\/posts\/\d+$/);
    const editorPath = new URL(page.url()).pathname;

    await page.goto(mediaUrl);
    const row = library.getByRole("row").filter({ has: imageLink });
    await row.getByRole("cell", { name: "Currently referenced", exact: true }).waitFor();
    await page.setViewportSize({ width: 360, height: 800 });
    await row.getByText("Currently referenced", { exact: true }).filter({ visible: true }).waitFor();
    assert.equal(await library.evaluate((table) => {
      const container = table.closest('[data-slot="table-container"]');
      return container.scrollWidth <= container.clientWidth;
    }), true);
    const editDetails = await row.getByRole("button", { name: "Edit details" }).boundingBox();
    assert.ok(editDetails && editDetails.x + editDetails.width <= 360);
    await page.setViewportSize({ width: 1280, height: 720 });
    await row.getByRole("button", { name: "Edit details" }).click();
    const references = page.getByRole("region", { name: "Where this file is used" });
    const reference = references.getByRole("link", { name: title, exact: true })
      .and(references.locator(`a[href="${editorPath}"]`));
    await reference.click();
    await page.getByRole("link", { name: /Back to media references/ }).click();
    await reference.waitFor();
    const details = page.getByRole("form", { name: "Edit details" });
    assert.equal(await details.getByRole("heading", { name: filename }).evaluate((heading) =>
      heading === document.activeElement), true);
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    const localizedReference = page.getByRole("region", { name: "文件引用位置" })
      .getByRole("listitem").filter({ has: page.locator(`a[href="${editorPath}"]`) });
    await localizedReference.getByText(/文章 · 已发布/).waitFor();
    await page.getByRole("button", { name: "语言", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "English", exact: true }).click();
    await reference.waitFor();
    await page.setViewportSize({ width: 390, height: 844 });
    assert.equal(await details.evaluate((form) => {
      const right = form.getBoundingClientRect().right;
      return Array.from(form.querySelectorAll("input, textarea")).every((field) =>
        field.getBoundingClientRect().right <= right);
    }), true);
    await page.setViewportSize({ width: 1280, height: 720 });

    await page.goto(mediaUrl);
    assert.equal(await page.getByRole("button", { name: "Delete selected", exact: true }).count(), 0);
    await row.getByRole("checkbox", { name: `Select ${filename}` }).check();
    await page.getByRole("button", { name: "Delete selected", exact: true }).click();
    await page.getByRole("alertdialog", { name: "Delete selected media?" }).getByRole("button", { name: "Delete files" }).click();
    await page.getByText("Some media operations did not complete.", { exact: true }).waitFor();
    await page.getByRole("button", { name: "Results by media ID" }).click();
    await page.getByText(/#\d+ · referenced/).waitFor();
    assert.equal((await page.request.get(new URL(path, origin).href)).status(), 200);
  } finally {
    await browser.close();
  }
});
