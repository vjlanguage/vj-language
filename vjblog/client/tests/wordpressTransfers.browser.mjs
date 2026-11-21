import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("toggles the importer and retries a failed WordPress attachment from the browser", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US" });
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
    const row = page.getByRole("row").filter({ has: page.getByRole("cell", { name: "701", exact: true }) });
    await row.waitFor();
    assert.equal(await row.getByRole("button", { name: "Retry with file" }).count(), 0);

    await page.goto(plugins);
    await enabled.click();
    await disabled.waitFor();
    await page.goto(imports);
    await page.getByRole("link", { name: "Attachment transfers" }).click();
    const retry = row.getByRole("button", { name: "Retry with file" });
    await retry.click();
    const form = page.getByRole("form", { name: "Retry attachment 701" });
    const file = form.getByLabel(/Reviewed file/);
    const png = await page.evaluate(() => {
      const canvas = document.createElement("canvas");
      canvas.width = canvas.height = 12;
      return canvas.toDataURL().split(",")[1];
    });
    await file.setInputFiles({ name: "reviewed.png", mimeType: "image/png", buffer: Buffer.from(png, "base64") });
    await retry.click();
    await retry.click();
    assert.equal(await file.evaluate((input) => input.files?.[0]?.name), "reviewed.png");
    await form.getByRole("button", { name: "Retry attachment" }).click();
    await page.getByText("Attachment uploaded.", { exact: true }).waitFor();
    await page.reload();
    await row.getByRole("cell", { name: "Uploaded", exact: true }).waitFor();
    assert.equal(await retry.count(), 0);
  } finally {
    await browser.close();
  }
});
