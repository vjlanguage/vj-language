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
    await page.getByLabel("Upload files").setInputFiles({ name: filename, mimeType: "image/png", buffer: Buffer.from(png, "base64") });
    await page.getByLabel("Alt text", { exact: true }).fill("Original description");
    await page.getByRole("button", { name: "Upload media", exact: true }).click();

    const card = page.locator("article").filter({ has: page.getByRole("link", { name: filename, exact: true }) });
    const imageLink = card.getByRole("link", { name: filename, exact: true });
    const imagePath = await imageLink.getAttribute("href");
    assert.equal((await page.request.get(new URL(imagePath, origin).href)).status(), 200);
    await card.getByRole("button", { name: "Edit details" }).click();
    const details = page.getByRole("form", { name: "Media details" });
    assert.equal(await details.getByLabel("Alt text").inputValue(), "Original description");
    await details.getByLabel("Alt text").fill("Revised description");
    await details.getByRole("button", { name: "Save details" }).click();
    await details.waitFor({ state: "detached" });
    await page.reload();
    await card.getByRole("img", { name: "Revised description" }).waitFor();

    await card.getByRole("checkbox", { name: `Select ${filename}` }).check();
    page.once("dialog", (dialog) => dialog.accept());
    await page.getByRole("button", { name: "Delete selected", exact: true }).click();
    await card.waitFor({ state: "detached" });
    assert.equal((await page.request.get(new URL(imagePath, origin).href)).status(), 404);
  } finally {
    await browser.close();
  }
});
