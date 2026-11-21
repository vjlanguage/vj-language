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
    const chooser = admin.waitForEvent("filechooser");
    await admin.getByRole("button", { name: "Upload private files" }).click();
    await (await chooser).setFiles({ name: "private-fixture.png", mimeType: "image/png", buffer: Buffer.from(png, "base64") });
    await admin.waitForFunction(() => document.querySelector("#post-body")?.value.includes("/media/private/"));
    const attachment = (await editor.inputValue()).match(/\/media\/private\/\d+/)?.[0];
    assert.ok(attachment);
    await admin.getByRole("button", { name: "Preview", exact: true }).click();
    const previewImage = admin.getByRole("region", { name: "Article preview" }).locator("img");
    await previewImage.waitFor();
    await admin.waitForFunction(() => document.querySelector('section[aria-label="Article preview"] img')?.naturalWidth === 12);
    await admin.getByRole("button", { name: "Update published content", exact: true }).click();
    await admin.getByText("Changes saved.", { exact: true }).waitFor();
    await admin.reload();
    await admin.getByRole("link", { name: "Read private content" }).click();
    await admin.waitForFunction(() => document.querySelector("img[data-private-image]")?.naturalWidth === 12);
    assert.equal((await reader.goto(new URL(`/posts/${slug}`, origin).href)).status(), 404);
    assert.equal((await reader.request.get(new URL(attachment, origin).href)).status(), 404);
  } finally {
    await browser.close();
  }
});
