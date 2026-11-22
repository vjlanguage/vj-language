import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local OSS fixture");

test("private images render for staff and remain inaccessible to visitors", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US" });
    const reader = await browser.newPage({ locale: "en-US" });
    await admin.goto(new URL("/admin/posts/new", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    const slug = `private-browser-${Date.now()}`;
    await admin.getByLabel("Title", { exact: true }).fill(slug);
    await admin.getByLabel("Slug", { exact: true }).fill(slug);
    const editor = admin.getByLabel("Body (Markdown)");
    await editor.fill("## Private attachment\n\n");
    await admin.getByLabel("Visibility", { exact: true }).selectOption("1");
    await admin.getByLabel("Status", { exact: true }).selectOption("published");
    await admin.getByRole("button", { name: "Publish", exact: true }).click();
    await admin.waitForURL(/\/admin\/posts\/\d+$/);

    const png = await admin.evaluate(() => {
      const canvas = document.createElement("canvas");
      canvas.width = canvas.height = 12;
      return canvas.toDataURL().split(",")[1];
    });
    async function upload() {
      const chooser = admin.waitForEvent("filechooser");
      await admin.getByRole("button", { name: "Upload private files" }).click();
      await (await chooser).setFiles({ name: "private-fixture.png", mimeType: "image/png", buffer: Buffer.from(png, "base64") });
      await admin.waitForFunction(() => document.querySelector("#post-body")?.value.includes("/media/private/"));
    }
    await upload();
    await admin.getByRole("button", { name: "Language", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await admin.getByRole("button", { name: "私有附件", exact: true }).click();
    const files = admin.getByRole("region", { name: "私有附件" });
    const remove = files.getByRole("button", { name: "删除「private-fixture.png」", exact: true });
    const confirmation = admin.getByRole("alertdialog", { name: "删除私有附件？" });
    const search = files.getByRole("searchbox", { name: "搜索附件名称" });
    await search.fill("missing-name");
    await files.getByRole("button", { name: "搜索附件", exact: true }).click();
    await files.getByText("没有匹配的私有附件。", { exact: true }).waitFor();
    await search.fill("");
    await files.getByRole("button", { name: "搜索附件", exact: true }).click();
    await remove.click();
    await admin.getByText("请先从编辑器正文中移除私有附件的引用，然后再删除。").waitFor();
    assert.equal(await confirmation.isVisible(), false);
    await admin.getByLabel("正文（Markdown）").fill("## Private attachment\n\n");
    await remove.click();
    await confirmation.getByRole("button", { name: "取消", exact: true }).click();
    await confirmation.waitFor({ state: "hidden" });
    await remove.click();
    await confirmation.getByRole("button", { name: "删除附件", exact: true }).click();
    await files.getByText("暂无私有附件。").waitFor();
    await admin.getByRole("button", { name: "语言", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "English", exact: true }).click();
    await upload();
    const attachment = (await editor.inputValue()).match(/\/media\/private\/\d+/)?.[0];
    assert.ok(attachment);
    await admin.getByRole("button", { name: "Preview", exact: true }).click();
    const previewImage = admin.getByRole("region", { name: "Article preview" }).locator("img");
    await previewImage.waitFor();
    await admin.waitForFunction(() => document.querySelector('section[aria-label="Article preview"] img')?.naturalWidth === 12);
    await admin.getByRole("button", { name: "Update published content", exact: true }).click();
    await admin.getByText("Changes saved.", { exact: true }).waitFor();
    await admin.reload();
    await admin.getByRole("button", { name: "Language", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await admin.getByText("只有获授权的工作人员可以阅读此内容。", { exact: false }).waitFor();
    await admin.getByRole("link", { name: "阅读私有内容", exact: true }).click();
    await admin.getByRole("link", { name: "返回编辑器", exact: true }).waitFor();
    await admin.waitForFunction(() => document.querySelector("img[data-private-image]")?.naturalWidth === 12);
    assert.equal((await reader.goto(new URL(`/posts/${slug}`, origin).href)).status(), 404);
    assert.equal((await reader.request.get(new URL(attachment, origin).href)).status(), 404);

    await admin.getByRole("button", { name: "语言", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "English", exact: true }).click();
    const pageTitle = `Private page ${Date.now()}`;
    const pageSlug = `private-page-${Date.now()}`;
    await admin.goto(new URL("/admin/pages/new", origin).href);
    await admin.getByLabel("Title", { exact: true }).fill(pageTitle);
    await admin.getByLabel("Slug", { exact: true }).fill(pageSlug);
    await admin.getByLabel("Body (Markdown)").fill("## Private page attachment");
    await admin.getByLabel("Visibility", { exact: true }).selectOption("1");
    await admin.getByLabel("Status", { exact: true }).selectOption("published");
    await admin.getByRole("button", { name: "Publish", exact: true }).click();
    await admin.waitForURL(/\/admin\/pages\/\d+$/);
    const pageChooser = admin.waitForEvent("filechooser");
    await admin.getByRole("button", { name: "Upload private files" }).click();
    await (await pageChooser).setFiles({ name: "private-page-fixture.png", mimeType: "image/png", buffer: Buffer.from(png, "base64") });
    await admin.waitForFunction(() => document.querySelector("#page-body")?.value.includes("/media/private/"));
    const pageAttachment = (await admin.getByLabel("Body (Markdown)").inputValue()).match(/\/media\/private\/\d+/)?.[0];
    assert.ok(pageAttachment);
    await admin.getByRole("button", { name: "Update published content", exact: true }).click();
    await admin.getByText("Changes saved.", { exact: true }).waitFor();
    assert.equal((await reader.goto(new URL(`/pages/${pageSlug}`, origin).href)).status(), 404);
    assert.equal((await reader.request.get(new URL(pageAttachment, origin).href)).status(), 404);
    await admin.getByRole("link", { name: "Read private content", exact: true }).click();
    await admin.waitForFunction(() => document.querySelector("img[data-private-image]")?.naturalWidth === 12);

    await admin.goto(new URL("/admin/plugins", origin).href);
    await admin.getByRole("link", { name: "Objects awaiting cleanup: 1", exact: true }).click();
    await admin.getByRole("button", { name: "Run cleanup now", exact: true }).click();
    await admin.getByText("No objects awaiting cleanup.", { exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
