import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("toggles the importer and retries a failed WordPress attachment from the browser", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    await page.goto(new URL("/admin/plugins", origin).href);
    await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Sign in", exact: true }).click();
    const disabled = page.getByRole("button", { name: "Disable WordPress importer", exact: true });
    const enabled = page.getByRole("button", { name: "Enable WordPress importer", exact: true });
    await disabled.or(enabled).waitFor();
    if (await disabled.isVisible()) await disabled.click();
    await enabled.waitFor();

    const imports = new URL("/admin/wordpress-imports", origin).href;
    const plugins = new URL("/admin/plugins", origin).href;
    await page.goto(imports);
    await page.getByText("WordPress importer is disabled.", { exact: true }).waitFor();
    await page.getByRole("link", { name: "Attachment transfers" }).click();
    const row = page.getByRole("row").filter({ has: page.getByText("701", { exact: true }) });
    await row.waitFor();
    assert.equal(await row.getByRole("button", { name: "Retry with file" }).count(), 0);

    await page.goto(plugins);
    await enabled.click();
    await disabled.waitFor();
    await page.goto(imports);
    await page.getByRole("combobox", { name: "Source status", exact: true }).selectOption("publish");
    await page.getByRole("button", { name: "Filter", exact: true }).click();
    await page.waitForURL((url) => url.searchParams.get("status") === "publish");
    const imported = page.getByRole("row").filter({ hasText: "browser #700" });
    await imported.getByText("Source status: Published", { exact: true }).waitFor();
    await imported.getByRole("link", { name: "Hello VJ Blog", exact: true }).click();
    await page.getByLabel("Title", { exact: true }).waitFor();
    assert.equal(await page.getByLabel("Title", { exact: true }).inputValue(), "Hello VJ Blog");
    await page.goBack();
    assert.equal(await page.getByRole("combobox", { name: "Source status", exact: true }).inputValue(), "publish");
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await imported.getByText("来源状态: 已发布", { exact: true }).waitFor();
    await page.getByRole("link", { name: "附件传输" }).click();
    const retry = row.getByRole("button", { name: "选择文件重试" });
    const bounds = await retry.boundingBox();
    assert.ok(bounds && bounds.x >= 0 && bounds.x + bounds.width <= 360);
    await retry.click();
    const form = page.getByRole("form", { name: "重试附件 701" });
    assert.equal(await form.evaluate((element) => {
      const table = element.closest('[data-slot="table-container"]');
      return table.scrollWidth <= table.clientWidth;
    }), true);
    const file = form.getByLabel(/已核对的文件/);
    assert.match(await file.getAttribute("accept"), /(?:^|,)\.png(?:,|$)/);
    await file.setInputFiles({ name: "reviewed.svg", mimeType: "image/svg+xml", buffer: Buffer.from("fixture") });
    await form.getByRole("button", { name: "重试附件" }).click();
    await page.getByRole("alert").getByText("请选择扩展名受支持的文件。", { exact: true }).waitFor();
    assert.equal(await retry.isVisible(), true);
    const png = await page.evaluate(() => {
      const canvas = document.createElement("canvas");
      canvas.width = canvas.height = 12;
      return canvas.toDataURL().split(",")[1];
    });
    await file.setInputFiles({ name: "reviewed.png", mimeType: "image/png", buffer: Buffer.from(png, "base64") });
    await retry.click();
    await retry.click();
    assert.equal(await file.evaluate((input) => input.files?.[0]?.name), "reviewed.png");
    await form.getByRole("button", { name: "重试附件" }).click();
    await page.getByText("附件已上传。", { exact: true }).waitFor();
    assert.equal(await page.getByText("请选择扩展名受支持的文件。", { exact: true }).count(), 0);
    await page.reload();
    await row.getByText("已上传", { exact: true }).filter({ visible: true }).waitFor();
    assert.equal(await retry.count(), 0);
    await page.getByRole("heading", { name: "附件传输", exact: true }).waitFor();
    await row.getByText("已上传", { exact: true }).filter({ visible: true }).waitFor();
    await page.getByRole("combobox", { name: "结果", exact: true }).selectOption("failed");
    await page.getByRole("button", { name: "筛选", exact: true }).click();
    await page.getByText("没有匹配的附件传输记录。", { exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
