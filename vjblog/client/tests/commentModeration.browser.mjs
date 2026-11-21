import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const baseUrl = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(baseUrl.hostname), "Run this test against a local fixture");
const slug = process.env.VJBLOG_BROWSER_POST ?? "hello-vjblog";

test("a visitor can submit a comment and an administrator can approve it for public view", { timeout: 60_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const reader = await browser.newPage();
    const admin = await browser.newPage();
    const marker = Date.now();
    const rowMessage = `Approve one comment ${marker}`;
    const bulkMessage = `Approve selected comment ${marker}`;
    const post = new URL(`/posts/${slug}`, baseUrl).href;
    const endpoint = new URL(`/api/posts/${slug}/comments`, baseUrl).href;

    await reader.goto(post);
    await reader.getByRole("link", { name: "Comments", exact: true }).click();
    const form = reader.getByRole("form", { name: "Leave a comment" });
    await form.getByLabel("Name", { exact: true }).fill("UI acceptance");
    await form.getByLabel("Comment", { exact: true }).fill(rowMessage);
    await form.getByRole("button", { name: "Submit comment" }).click();
    await reader.getByText("Your comment was submitted for moderation.").waitFor();
    const duplicate = await reader.request.post(endpoint, { data: { author_name: "UI acceptance", body: rowMessage } });
    assert.equal(duplicate.status(), 409);
    const honeypot = await reader.request.post(endpoint, {
      data: { author_name: "UI acceptance", body: "Honeypot fixture", website: "https://example.com" },
    });
    assert.equal(honeypot.status(), 422);
    assert.equal((await reader.request.post(endpoint, { data: { author_name: "UI acceptance", body: bulkMessage } })).status(), 201);
    assert.equal(await reader.getByText(rowMessage, { exact: true }).count(), 0);

    await admin.goto(new URL("/admin/comments?status=pending", baseUrl).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    const row = admin.getByRole("row").filter({ hasText: rowMessage });
    const approve = row.getByRole("button", { name: /^Approve comment / });
    await approve.waitFor();
    assert.equal(await approve.getAttribute("data-slot"), "button");
    await approve.click();
    await admin.getByText("1 comment updated.").waitFor();
    await row.waitFor({ state: "detached" });

    const bulk = admin.getByRole("row").filter({ hasText: bulkMessage });
    const checkbox = bulk.getByRole("checkbox");
    await checkbox.waitFor();
    assert.equal(await checkbox.getAttribute("data-slot"), "checkbox");
    await checkbox.check();
    assert.equal(await admin.getByRole("combobox", { name: "Moderation action" }).getAttribute("data-slot"), "native-select");
    await admin.getByRole("button", { name: "Approve selected" }).click();
    await bulk.waitFor({ state: "detached" });

    await reader.reload();
    await reader.getByText(rowMessage, { exact: true }).waitFor();
    await reader.getByText(bulkMessage, { exact: true }).waitFor();
    const thread = reader.locator("#comments > ol > li").filter({
      has: reader.getByText(rowMessage, { exact: true }),
    });
    await thread.getByRole("button", { name: "Reply", exact: true }).click();
    await form.getByRole("heading", { name: "Reply to UI acceptance", exact: true }).waitFor();
    const reply = `Visitor reply ${marker}`;
    await form.getByLabel("Name", { exact: true }).fill("Reply visitor");
    await form.getByLabel("Comment", { exact: true }).fill(reply);
    await form.getByRole("button", { name: "Submit comment" }).click();
    await reader.getByText("Your comment was submitted for moderation.").waitFor();
    assert.equal(await thread.getByText(reply, { exact: true }).count(), 0);
    await admin.reload();
    const pendingReply = admin.getByRole("row").filter({ hasText: reply });
    await pendingReply.getByRole("button", { name: /^Approve comment / }).click();
    await pendingReply.waitFor({ state: "detached" });
    await reader.reload();
    await thread.locator("ol li").getByText(reply, { exact: true }).waitFor();

    await admin.goto(new URL("/admin/comments?status=approved", baseUrl).href);
    await row.getByRole("button", { name: "Reply", exact: true }).click();
    const moderatorForm = admin.getByRole("form", { name: "Moderator reply" });
    const moderatorReply = `Moderator reply ${marker}`;
    await moderatorForm.getByRole("textbox").fill(moderatorReply);
    await moderatorForm.getByRole("button", { name: "Publish reply" }).click();
    await admin.getByText("Reply published.", { exact: true }).waitFor();
    await reader.reload();
    await thread.locator("ol li").getByText(moderatorReply, { exact: true }).waitFor();
    const approvedReply = admin.getByRole("row").filter({ hasText: reply });
    await approvedReply.getByRole("checkbox").check();
    await admin.getByRole("combobox", { name: "Moderation action" }).selectOption("spam");
    await admin.getByRole("button", { name: "Apply moderation", exact: true }).click();
    await approvedReply.waitFor({ state: "detached" });
    await reader.reload();
    await thread.locator("ol li").getByText(moderatorReply, { exact: true }).waitFor();
    assert.equal(await thread.getByText(reply, { exact: true }).count(), 0);
    await admin.reload();
    await admin.getByRole("heading", { name: "Comments", exact: true }).waitFor();
    assert.equal(await admin.getByLabel("Password").count(), 0);
  } finally {
    await browser.close();
  }
});

test("opens search from the public header and navigates to the matching article", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage();
    await page.goto(baseUrl.href);
    await page.getByRole("button", { name: "Search", exact: true }).click();
    const dialog = page.getByRole("dialog", { name: "Search the site" });
    await dialog.getByRole("searchbox", { name: "Search articles and pages" }).fill("Hello VJ Blog");
    await dialog.getByRole("button", { name: "Search", exact: true }).click();
    await page.getByRole("link", { name: "Hello VJ Blog", exact: true }).click();
    await page.getByRole("heading", { name: "Hello VJ Blog", exact: true }).waitFor();
    assert.equal(new URL(page.url()).pathname, "/posts/hello-vjblog");
  } finally {
    await browser.close();
  }
});

test("switches the reader to Simplified Chinese and keeps it after refresh", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 780 } });
    await page.goto(new URL(`/posts/${slug}`, baseUrl).href);
    await page.getByRole("combobox", { name: "Language" }).selectOption("zh-CN");
    await page.getByRole("button", { name: "搜索", exact: true }).click();
    const dialog = page.getByRole("dialog", { name: "站内搜索" });
    await dialog.waitFor();
    await dialog.evaluate(async (element) => {
      await Promise.all(element.getAnimations().map((animation) => animation.finished));
    });
    const bounds = await dialog.boundingBox();
    assert.ok(bounds && bounds.x >= 0 && bounds.x + bounds.width <= 360);
    await page.keyboard.press("Escape");
    await page.reload();
    await page.getByRole("form", { name: "发表评论" }).waitFor();
    assert.equal(await page.locator("html").getAttribute("lang"), "zh-CN");
    const languagePicker = page.getByRole("combobox", { name: "语言" });
    assert.deepEqual(await languagePicker.locator("option").evaluateAll((options) => options.map((option) => option.value)),
      ["en", "zh-CN", "hi", "es", "ar", "fr", "bn"]);
    await languagePicker.selectOption("ar");
    await page.getByRole("form", { name: "اترك تعليقًا" }).waitFor();
    assert.equal(await page.locator("html").getAttribute("dir"), "rtl");
    await page.getByRole("button", { name: "بحث", exact: true }).click();
    const arabicDialog = page.getByRole("dialog", { name: "البحث في الموقع" });
    const [arabicBounds, closeBounds] = await Promise.all([
      arabicDialog.boundingBox(), arabicDialog.locator('[data-slot="dialog-close"]').boundingBox(),
    ]);
    assert.ok(arabicBounds && closeBounds && closeBounds.x < arabicBounds.x + arabicBounds.width / 2);
    await page.keyboard.press("Escape");
    await page.getByRole("combobox", { name: "اللغة" }).selectOption("en");
    await page.getByRole("form", { name: "Leave a comment" }).waitFor();
    assert.equal(await page.locator("html").getAttribute("lang"), "en");
  } finally {
    await browser.close();
  }
});
