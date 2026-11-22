import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("saves storage settings and manages a local image through the media library", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US" });
    await page.goto(new URL("/admin/plugins", origin).href);
    await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Sign in", exact: true }).click();
    await page.getByRole("button", { name: "Check Local filesystem", exact: true }).click();
    await page.getByText("Local filesystem storage check passed.", { exact: true }).waitFor();
    const folder = "browser-fixture-" + Date.now();
    await page.getByLabel("OSS upload folder").fill(folder);
    const saved = page.waitForResponse((response) =>
      new URL(response.url()).pathname === "/api/v1/admin/plugins" && response.request().method() === "PATCH");
    await page.getByRole("button", { name: "Save storage settings" }).click();
    assert.equal((await saved).status(), 200);
    await page.reload();
    assert.equal(await page.getByLabel("OSS upload folder").inputValue(), folder);
    assert.equal(await page.getByLabel("Default for new uploads").inputValue(), "local");

    await page.getByRole("link", { name: "Media", exact: true }).click();
    const png = await page.evaluate(() => {
      const canvas = document.createElement("canvas");
      canvas.width = canvas.height = 12;
      return canvas.toDataURL().split(",")[1];
    });
    const filename = folder + ".png";
    await page.setViewportSize({ width: 360, height: 800 });
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await page.getByRole("button", { name: "网格视图", exact: true }).click();
    await page.getByLabel("上传文件", { exact: true }).setInputFiles({ name: filename, mimeType: "image/png", buffer: Buffer.from(png, "base64") });
    await page.getByLabel("替代文本", { exact: true }).fill("Original description");
    await page.getByRole("button", { name: "上传媒体", exact: true }).click();
    await page.getByText("已上传至本地文件系统：1 个文件", { exact: true }).waitFor();
    const fileType = page.getByRole("combobox", { name: "文件类型", exact: true });
    await fileType.selectOption({ label: "音频" });
    await page.getByRole("button", { name: "筛选", exact: true }).click();
    await page.getByText("未找到媒体。", { exact: true }).waitFor();
    await fileType.selectOption({ label: "图片" });
    await page.getByRole("button", { name: "筛选", exact: true }).click();
    await page.getByRole("link", { name: filename, exact: true }).waitFor();
    const checkbox = page.getByRole("checkbox", { name: `选择 ${filename}`, exact: true });
    assert.equal(await checkbox.isChecked(), false);
    await page.getByRole("button", { name: "选择当前页", exact: true }).click();
    assert.equal(await checkbox.isChecked(), true);
    const selectionStatus = page.getByText(/本页 \d+ 项，已选 \d+ 项/);
    await selectionStatus.waitFor();
    const selectedPageCount = (await selectionStatus.innerText()).match(/^本页 (\d+) 项，已选 (\d+) 项$/);
    assert.ok(selectedPageCount);
    assert.equal(selectedPageCount[1], selectedPageCount[2]);
    await page.getByRole("button", { name: "取消选择当前页", exact: true }).click();
    assert.equal(await checkbox.isChecked(), false);
    await page.getByText(/^本页 \d+ 项，已选 0 项$/).waitFor();
    const uploadedCard = page.locator("article").filter({
      has: page.getByRole("link", { name: filename, exact: true }),
    });
    const editDetails = uploadedCard.getByRole("button", { name: "编辑详情", exact: true });
    await editDetails.click();
    const chineseDetails = page.getByRole("form", { name: "编辑详情", exact: true });
    await chineseDetails.getByRole("region", { name: "文件引用位置" }).getByText("未找到引用。").waitFor();
    const originalPath = await chineseDetails.getByRole("link", { name: "打开原文件" }).getAttribute("href");
    await page.context().grantPermissions(["clipboard-read", "clipboard-write"], { origin: origin.origin });
    await chineseDetails.getByRole("button", { name: "复制文件链接" }).click();
    await chineseDetails.getByText("已复制文件链接。").waitFor();
    assert.equal(await page.evaluate(() => navigator.clipboard.readText()), new URL(originalPath, origin).href);
    await chineseDetails.getByLabel("替代文本").fill("Discarded description");
    await chineseDetails.getByRole("button", { name: "取消", exact: true }).click();
    await chineseDetails.waitFor({ state: "detached" });
    await editDetails.and(page.locator(":focus")).waitFor();
    await page.setViewportSize({ width: 1280, height: 800 });
    await page.getByRole("button", { name: "语言", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "English", exact: true }).click();

    const card = page.locator("article").filter({ has: page.getByRole("link", { name: filename, exact: true }) });
    const imageLink = card.getByRole("link", { name: filename, exact: true });
    const imagePath = await imageLink.getAttribute("href");
    assert.equal((await page.request.get(new URL(imagePath, origin).href)).status(), 200);
    await card.getByRole("button", { name: "Edit details" }).click();
    const details = page.getByRole("form", { name: "Edit details" });
    assert.equal(await details.getByLabel("Alt text").inputValue(), "Original description");
    await details.getByLabel("Alt text").fill("Revised description");
    await details.getByRole("button", { name: "Save changes" }).click();
    await details.waitFor({ state: "detached" });
    await page.reload();
    await card.getByRole("img", { name: "Revised description" }).waitFor();

    await card.getByRole("checkbox", { name: `Select ${filename}` }).check();
    await page.getByRole("button", { name: "Delete selected", exact: true }).click();
    await page.getByRole("alertdialog", { name: "Delete selected media?" }).getByRole("button", { name: "Delete files" }).click();
    await card.waitFor({ state: "detached" });
    assert.equal((await page.request.get(new URL(imagePath, origin).href)).status(), 404);
  } finally {
    await browser.close();
  }
});
