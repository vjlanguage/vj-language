import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

async function chooseDate(page, picker, value) {
  await picker.click();
  const calendar = page.locator('[data-slot="popover-content"]').last();
  const [year, month, day] = value.split("-");
  await calendar.getByLabel("Choose the Year").selectOption(year);
  await calendar.getByLabel("Choose the Month").selectOption(String(Number(month) - 1));
  await calendar.locator(`[data-day="${Number(month)}/${Number(day)}/${year}"]`).click();
}

async function clearDate(page, picker) {
  await picker.click();
  await page.locator('[data-slot="popover-content"]').last().getByRole("button", { name: "Clear date", exact: true }).click();
}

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
    await page.setViewportSize({ width: 360, height: 800 });
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await page.getByRole("heading", { name: "新建文章", exact: true }).waitFor();
    await page.getByRole("button", { name: "上传图片", exact: true }).waitFor();
    await page.getByRole("button", { name: "模板", exact: true }).click();
    const templates = page.getByRole("region", { name: "Markdown 模板" });
    await templates.getByLabel("模板名称", { exact: true }).waitFor();
    await page.getByRole("button", { name: "模板", exact: true }).click();
    await page.getByRole("button", { name: "插入分页符", exact: true }).click();
    const localizedEditor = page.getByLabel("正文（Markdown）");
    assert.match(await localizedEditor.inputValue(), /\[\[page-break\]\]/);
    await localizedEditor.fill(markdown);
    await page.getByRole("button", { name: "预览", exact: true }).click();
    const preview = page.getByRole("region", { name: "文章预览" });
    await preview.getByRole("heading", { name: "Clipboard preview" }).waitFor();
    const image = preview.locator("img");
    await image.waitFor();
    await image.evaluate((element) => element.decode());
    assert.equal(await image.evaluate((element) => element.naturalWidth), 12);
    const previewBounds = await preview.boundingBox();
    assert.ok(previewBounds && previewBounds.height < 240 && previewBounds.x + previewBounds.width <= 360);
    await page.setViewportSize({ width: 1280, height: 800 });

    await page.getByRole("button", { name: "选择封面图片", exact: true }).click();
    const coverLibrary = page.getByRole("region", { name: "从媒体库选择封面图片", exact: true });
    await coverLibrary.getByRole("combobox", { name: "存储", exact: true }).selectOption({ label: "本地存储" });
    const imageSearch = coverLibrary.getByRole("searchbox", { name: "搜索图片", exact: true });
    await imageSearch.fill("missing-fixture");
    await coverLibrary.getByRole("button", { name: "搜索", exact: true }).click();
    await coverLibrary.getByText("没有匹配的图片。", { exact: true }).waitFor();
    const from = coverLibrary.getByLabel("上传起始日期（UTC）", { exact: true });
    const through = coverLibrary.getByLabel("上传截止日期（UTC）", { exact: true });
    await chooseDate(page, from, "2026-01-02");
    await chooseDate(page, through, "2026-01-01");
    await coverLibrary.getByText("上传截止日期不能早于起始日期。", { exact: true }).waitFor();
    assert.equal(await coverLibrary.getByRole("button", { name: "搜索", exact: true }).isDisabled(), true);
    await clearDate(page, from);
    await clearDate(page, through);
    await imageSearch.fill("");
    await coverLibrary.getByRole("button", { name: "搜索", exact: true }).click();
    await coverLibrary.getByRole("button", { name: /\.png$/i }).click();
    await page.getByRole("button", { name: "更换封面图片", exact: true }).waitFor();
    await page.getByRole("button", { name: "保存草稿", exact: true }).click();
    await page.waitForURL(/\/admin\/posts\/\d+$/);
    await page.reload();
    await page.getByRole("heading", { name: "编辑文章" }).waitFor();
    assert.equal(await page.getByLabel("正文（Markdown）").inputValue(), markdown.trimEnd());
    await page.getByRole("button", { name: "移除封面图片", exact: true }).click();
    await page.getByRole("button", { name: "保存草稿", exact: true }).click();
    await page.getByText("更改已保存。", { exact: true }).waitFor();
    await page.reload();
    await page.getByRole("button", { name: "选择封面图片", exact: true }).waitFor();
    await page.getByRole("button", { name: "语言", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "English", exact: true }).click();

    await page.goto(new URL("/admin/posts", origin).href);
    const row = page.getByRole("row").filter({ hasText: title });
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await row.getByRole("checkbox").check();
    await page.getByRole("button", { name: "更改分类或标签" }).click();
    const batchTaxonomy = page.getByRole("group", { name: "批量分类和标签", exact: true });
    await batchTaxonomy.getByRole("button", { name: "查找分类" }).click();
    await batchTaxonomy.getByRole("checkbox", { name: "Browser discovery category", exact: true }).check();
    await batchTaxonomy.getByRole("button", { name: "应用分类或标签", exact: true }).click();
    const confirmTaxonomy = page.getByRole("alertdialog", { name: "更改文章分类或标签？" });
    await confirmTaxonomy.getByText("为选中的 1 篇文章添加所选分类。", { exact: true }).waitFor();
    await confirmTaxonomy.getByRole("button", { name: "应用分类或标签" }).click();
    await page.getByText("已更新 1 篇文章中的 1 篇。", { exact: true }).waitFor();
    await page.getByRole("button", { name: "逐篇查看结果" }).click();
    await page.getByText(`${title} · 已完成`, { exact: true }).waitFor();
    await page.getByRole("button", { name: "语言", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "English", exact: true }).click();
    const more = row.getByRole("button", { name: `More actions for ${title}`, exact: true });
    await more.press("Enter");
    const menu = page.getByRole("menu");
    await menu.getByRole("menuitem", { name: "Move to Trash", exact: true }).waitFor();
    await page.keyboard.press("Escape");
    await menu.waitFor({ state: "hidden" });
    assert.equal(await more.evaluate((element) => element === document.activeElement), true);
    await more.click();
    await menu.waitFor();
    const openComments = menu.getByRole("menuitem", { name: "Open comments", exact: true });
    const closeComments = menu.getByRole("menuitem", { name: "Close comments", exact: true });
    const initiallyOpen = await closeComments.isVisible();
    await (initiallyOpen ? closeComments : openComments).click();
    await more.click();
    await (initiallyOpen ? openComments : closeComments).waitFor();
    await page.keyboard.press("Escape");
    await more.click();
    const confirmation = page.getByRole("alertdialog", { name: "Move post to Trash?" });
    await menu.getByRole("menuitem", { name: "Move to Trash", exact: true }).click();
    await confirmation.getByRole("button", { name: "Cancel", exact: true }).click();
    await confirmation.waitFor({ state: "hidden" });
    assert.equal(await row.isVisible(), true);
    await more.click();
    await menu.getByRole("menuitem", { name: "Move to Trash", exact: true }).click();
    await confirmation.getByRole("button", { name: "Move to Trash", exact: true }).click();
    await row.waitFor({ state: "detached" });
    const views = page.getByRole("navigation", { name: "Publication status" });
    await views.getByRole("link", { name: /^Trash/ }).click();
    await row.getByRole("button", { name: "Recover", exact: true }).click();
    await row.waitFor({ state: "detached" });
    await views.getByRole("link", { name: /^Draft/ }).click();
    await row.getByRole("link", { name: title }).click();
    assert.equal(await editor.inputValue(), markdown.trimEnd());
    await page.getByRole("group", { name: "Categories", exact: true }).getByRole("listitem").filter({ hasText: "Browser discovery category" }).waitFor();
  } finally {
    await browser.close();
  }
});
