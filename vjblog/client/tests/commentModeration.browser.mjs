import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import test from "node:test";
import { chromium } from "playwright-core";

const baseUrl = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(baseUrl.hostname), "Run this test against a local fixture");
const slug = process.env.VJBLOG_BROWSER_POST ?? "hello-vjblog";

test("a visitor can submit a comment and an administrator can approve it for public view", { timeout: 60_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const reader = await browser.newPage();
    const admin = await browser.newPage({ viewport: { width: 360, height: 800 } });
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
    const suppliedAddress = "192.0.2.99";
    assert.equal((await reader.request.post(endpoint, {
      headers: { "X-Real-IP": suppliedAddress, "X-Forwarded-Proto": "https" },
      data: { author_name: "UI acceptance", body: bulkMessage },
    })).status(), 201);
    assert.equal(await reader.getByText(rowMessage, { exact: true }).count(), 0);

    await admin.goto(new URL("/admin/comments?status=pending", baseUrl).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    const row = admin.getByRole("row").filter({ hasText: rowMessage });
    const approve = row.getByRole("button", { name: /^Approve comment / });
    await approve.waitFor();
    const actionBounds = await approve.boundingBox();
    assert.ok(actionBounds && actionBounds.x >= 0 && actionBounds.x + actionBounds.width <= 360);
    const dimensions = await row.evaluate((element) => {
      const container = element.closest('[data-slot="table-container"]');
      return { scroll: container.scrollWidth, visible: container.clientWidth };
    });
    assert.ok(dimensions.scroll <= dimensions.visible, JSON.stringify(dimensions));
    assert.equal(await approve.getAttribute("data-slot"), "button");
    await approve.click();
    await admin.getByText("1 comment updated.").waitFor();
    await row.waitFor({ state: "detached" });

    const bulk = admin.getByRole("row").filter({ hasText: bulkMessage });
    const checkbox = bulk.getByRole("checkbox");
    await checkbox.waitFor();
    const selectionBounds = await checkbox.boundingBox();
    assert.ok(selectionBounds && selectionBounds.x >= 0 && selectionBounds.x + selectionBounds.width <= 360);
    assert.equal(await checkbox.getAttribute("data-slot"), "checkbox");
    await checkbox.check();
    const action = admin.getByRole("combobox", { name: "Moderation action" });
    assert.equal(await action.getAttribute("data-slot"), "native-select");
    await action.selectOption("spam");
    await admin.getByRole("button", { name: "Clear selection", exact: true }).click();
    await checkbox.check();
    assert.equal(await action.inputValue(), "");
    assert.equal(await admin.getByRole("button", { name: "Apply moderation", exact: true }).isDisabled(), true);
    await admin.getByRole("button", { name: "Approve selected" }).click();
    await bulk.waitFor({ state: "detached" });

    await reader.reload();
    await reader.getByText(rowMessage, { exact: true }).waitFor();
    await reader.getByText(bulkMessage, { exact: true }).waitFor();
    const discussion = await (await reader.request.get(endpoint)).json();
    const publicComment = discussion.items.find((item) => item.body === rowMessage);
    assert.ok(publicComment);
    assert.equal(Object.hasOwn(publicComment, "author_ip"), false);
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

    const postResponse = await reader.request.get(new URL(`/api/posts/${slug}`, baseUrl).href);
    assert.equal(postResponse.status(), 200);
    const { post: article } = await postResponse.json();
    await admin.goto(new URL(`/admin/comments?post_id=${article.id}`, baseUrl).href);
    const downloading = admin.waitForEvent("download");
    await admin.getByRole("button", { name: `Export all comments for post #${article.id}`, exact: true }).click();
    const download = await downloading;
    const exported = JSON.parse(await readFile(await download.path(), "utf8"));
    const submittedComment = exported.items.find((item) => item.body === rowMessage);
    assert.ok(submittedComment);
    assert.match(submittedComment.author_ip, /^[0-9a-f.:]+$/i);
    assert.equal(submittedComment.author_email, "");
    const secondComment = exported.items.find((item) => item.body === bulkMessage);
    assert.ok(secondComment);
    assert.equal(secondComment.author_ip, submittedComment.author_ip);
    assert.notEqual(secondComment.author_ip, suppliedAddress);
  } finally {
    await browser.close();
  }
});

test("opens search from the public header and navigates to the matching article", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage();
    await page.goto(baseUrl.href);
    const search = page.getByRole("button", { name: "Search", exact: true });
    await search.focus();
    await page.keyboard.press("Control+k");
    const dialog = page.getByRole("dialog", { name: "Search the site" });
    await dialog.getByRole("searchbox").waitFor();
    await page.keyboard.press("Escape");
    await dialog.waitFor({ state: "hidden" });
    await page.waitForFunction((element) => element === document.activeElement, await search.elementHandle());
    await search.click();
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
    const languageTrigger = page.getByRole("button", { name: "Language", exact: true });
    const searchTrigger = page.getByRole("button", { name: "Search", exact: true });
    await languageTrigger.waitFor();
    for (const width of [360, 1280]) {
      await page.setViewportSize({ width, height: 780 });
      const [search, language] = await Promise.all([searchTrigger.boundingBox(), languageTrigger.boundingBox()]);
      assert.ok(search && language);
      assert.ok(Math.abs(search.y - language.y) < 1);
      assert.equal(search.height, language.height);
      const header = page.getByRole("banner");
      const firstNavLink = header.getByRole("navigation").getByRole("link").first();
      const expected = width === 360 ? searchTrigger : firstNavLink;
      await page.waitForFunction((element) => element.closest("header").children[1].contains(element),
        await expected.elementHandle());
      await header.getByRole("link", { name: "VJ Blog", exact: true }).focus();
      await page.keyboard.press("Tab");
      assert.equal(await expected.evaluate((element) => element === document.activeElement), true);
    }
    await page.setViewportSize({ width: 360, height: 780 });
    await languageTrigger.press("Enter");
    const menu = page.getByRole("menu", { name: "Language", exact: true });
    await menu.getByRole("menuitemradio", { name: "简体中文" }).click();
    await page.getByRole("button", { name: "搜索", exact: true }).click();
    const dialog = page.getByRole("dialog", { name: "站内搜索" });
    await dialog.waitFor();
    await dialog.evaluate(async (element) => {
      await Promise.all(element.getAnimations().map((animation) => animation.finished));
    });
    const bounds = await dialog.boundingBox();
    assert.ok(bounds && bounds.x >= 0 && bounds.x + bounds.width <= 360);
    await dialog.getByRole("button", { name: "关闭搜索", exact: true }).click();
    await dialog.waitFor({ state: "hidden" });
    await page.reload();
    await page.getByRole("form", { name: "发表评论" }).waitFor();
    assert.equal(await page.locator("html").getAttribute("lang"), "zh-CN");
    await page.getByRole("button", { name: "语言", exact: true }).click();
    const chineseMenu = page.getByRole("menu", { name: "语言", exact: true });
    assert.deepEqual(await chineseMenu.locator("[lang]").evaluateAll((labels) => labels.map((label) => label.lang)),
      ["en", "zh-CN", "hi", "es", "ar", "fr", "bn"]);
    assert.equal(await chineseMenu.getByRole("menuitemradio", { name: "简体中文" }).getAttribute("aria-checked"), "true");
    await chineseMenu.getByRole("menuitemradio", { name: "العربية" }).click();
    await page.getByRole("form", { name: "اترك تعليقًا" }).waitFor();
    assert.equal(await page.locator("html").getAttribute("dir"), "rtl");
    await page.getByRole("button", { name: "بحث", exact: true }).click();
    const arabicDialog = page.getByRole("dialog", { name: "البحث في الموقع" });
    const [arabicBounds, closeBounds] = await Promise.all([
      arabicDialog.boundingBox(), arabicDialog.getByRole("button", { name: "إغلاق البحث", exact: true }).boundingBox(),
    ]);
    assert.ok(arabicBounds && closeBounds && closeBounds.x < arabicBounds.x + arabicBounds.width / 2);
    await page.keyboard.press("Escape");
    await page.getByRole("button", { name: "اللغة", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "English", exact: true }).click();
    await page.getByRole("form", { name: "Leave a comment" }).waitFor();
    assert.equal(await page.locator("html").getAttribute("lang"), "en");
  } finally {
    await browser.close();
  }
});

test("exports a post's comments and erases selected data while retaining its replies", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    const endpoint = new URL("/api/posts/browser-comment-pages", baseUrl);
    const { post } = await (await admin.request.get(endpoint.href)).json();
    await admin.goto(new URL(`/admin/comments?post_id=${post.id}&q=Comment+page+thread+1`, baseUrl).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    const exportButton = admin.getByRole("button", { name: `Export all comments for post #${post.id}`, exact: true });
    const exportComments = async () => {
      const downloading = admin.waitForEvent("download");
      await exportButton.click();
      const download = await downloading;
      assert.equal(download.suggestedFilename(), `post-${post.id}-comments.json`);
      return JSON.parse(await readFile(await download.path(), "utf8"));
    };
    const before = await exportComments();
    const thread = before.items.find((item) => item.body === "Comment page thread 1");
    const reply = before.items.find((item) => item.body === "Reply on the second comment page");
    assert.ok(thread && reply);
    assert.equal(reply.parent_id, thread.id);
    assert.equal(thread.author_email, "comment-fixture@example.test");
    assert.equal(thread.author_url, "https://example.test/comment-fixture");
    assert.equal(thread.author_ip, "192.0.2.42");

    const checkbox = admin.getByRole("checkbox", { name: `Select comment ${thread.id}`, exact: true });
    await checkbox.check();
    const erase = admin.getByRole("button", { name: "Erase selected comment data", exact: true });
    const confirmation = admin.getByRole("alertdialog", { name: "Erase comment data?" });
    await erase.click();
    await confirmation.getByText("Replies will be kept.", { exact: false }).waitFor();
    await confirmation.getByRole("button", { name: "Cancel", exact: true }).click();
    await confirmation.waitFor({ state: "hidden" });
    assert.equal(await checkbox.isChecked(), true);
    assert.deepEqual(await exportComments(), before);
    await erase.click();
    await confirmation.getByRole("button", { name: "Erase data", exact: true }).click();
    await admin.getByText("1 comment updated.", { exact: true }).waitFor();
    const after = await exportComments();
    const erased = after.items.find((item) => item.id === thread.id);
    assert.equal(erased.author_name, "Removed");
    assert.equal(erased.body, "[Comment removed]");
    for (const key of ["author_email", "author_url", "author_ip"]) assert.equal(erased[key], "");
    assert.deepEqual(after.items.find((item) => item.id === reply.id), reply);
  } finally {
    await browser.close();
  }
});

test("approves the current comment in a mixed batch and refreshes the stale comment", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const queue = new URL("/admin/comments?q=Comment+page+thread+2", baseUrl).href;
    const stale = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    const fresh = await browser.newPage({ locale: "en-US" });
    const thread = (page) => page.getByRole("row").filter({
      has: page.getByText("Comment page thread 2", { exact: true }),
    });
    const reader = await browser.newPage({ locale: "en-US" });
    const message = "Comment page thread 2 new submission";
    const endpoint = new URL(`/api/posts/${slug}/comments`, baseUrl).href;
    const submitted = await reader.request.post(endpoint, {
      data: { author_name: "Mixed batch fixture", body: message },
    });
    assert.equal(submitted.status(), 201);
    const newComment = stale.getByRole("row").filter({ has: stale.getByText(message, { exact: true }) });
    for (const page of [stale, fresh]) {
      await page.goto(queue);
      await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
      await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
      await page.getByRole("button", { name: "Sign in", exact: true }).click();
      await thread(page).getByRole("checkbox").check();
    }
    await newComment.getByRole("checkbox").check();
    await fresh.getByRole("combobox", { name: "Moderation action" }).selectOption("pending");
    await fresh.getByRole("button", { name: "Apply moderation", exact: true }).click();
    await fresh.getByText("1 comment updated.", { exact: true }).waitFor();

    await stale.getByRole("button", { name: "Language", exact: true }).click();
    await stale.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await stale.getByRole("combobox", { name: "审核操作" }).selectOption("approved");
    const request = stale.waitForResponse((response) =>
      new URL(response.url()).pathname === "/api/v1/admin/comments/moderate" && response.request().method() === "PATCH");
    await stale.getByRole("button", { name: "应用审核操作", exact: true }).click();
    const { results } = await (await request).json();
    assert.equal(results.length, 2);
    const failed = results.find(({ error }) => error === "comment_conflict");
    assert.ok(failed);
    assert.equal(failed.retryable, undefined);
    assert.equal(results.filter(({ outcome }) => !outcome).length, 1);
    const conflict = stale.getByRole("alert").filter({ hasText: "已更新 1 条评论，共 2 条。" });
    await conflict.getByText(/评论已变更或被移除/).waitFor();
    await thread(stale).getByText(/^待审核 · /).waitFor();
    await newComment.getByRole("button", { name: "回复", exact: true }).waitFor();
    assert.equal(await newComment.getByRole("checkbox").isChecked(), false);
    await reader.goto(new URL(`/posts/${slug}#comments`, baseUrl).href);
    await reader.getByText(message, { exact: true }).waitFor();
    const approve = thread(stale).getByRole("button", { name: /^批准评论 / });
    assert.equal(await thread(stale).getByRole("checkbox").isChecked(), false);
    await approve.click();
    await stale.getByText("已更新 1 条评论。", { exact: true }).waitFor();
    await thread(stale).getByRole("button", { name: "回复", exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});

test("switches the CMS language before sign-in and approves a comment after refresh", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const message = "Approve from the translated queue";
    const reader = await browser.newPage();
    await reader.goto(new URL("/posts/browser-comment-pages#comments", baseUrl).href);
    const discussion = reader.locator("#comments");
    await discussion.getByText("Comment page thread 22", { exact: true }).waitFor();
    assert.equal(await discussion.getByText(message, { exact: true }).count(), 0);

    const admin = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    await admin.goto(new URL("/admin/comments?status=pending&q=Approve+from+the+translated+queue", baseUrl).href);
    await admin.getByRole("button", { name: "Language", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await admin.getByRole("heading", { name: "登录后台", exact: true }).waitFor();
    await admin.getByLabel("用户名", { exact: true }).fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("密码", { exact: true }).fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "登录", exact: true }).click();
    await admin.getByRole("button", { name: "后台导航", exact: true }).click();
    const navigation = admin.getByRole("dialog", { name: "后台导航", exact: true });
    assert.equal(await navigation.getByRole("link", { name: "评论", exact: true }).getAttribute("aria-current"), "page");
    await navigation.getByRole("button", { name: "关闭后台导航", exact: true }).click();
    await navigation.waitFor({ state: "hidden" });
    await admin.reload();
    await admin.getByRole("heading", { name: "评论", exact: true }).waitFor();
    const status = admin.getByRole("combobox", { name: "状态", exact: true });
    assert.equal(await status.inputValue(), "pending");
    await admin.getByRole("button", { name: "筛选", exact: true }).click();
    const pendingComment = admin.getByRole("row").filter({ hasText: "Approve from the translated queue" });
    const checkbox = pendingComment.getByRole("checkbox", { name: /^选择评论 / });
    await checkbox.check();
    const action = admin.getByRole("combobox", { name: "审核操作", exact: true });
    await action.getByRole("option", { name: "标记为垃圾评论", exact: true }).waitFor({ state: "attached" });
    await admin.getByText("已选择 1 条评论", { exact: true }).waitFor();
    const approveSelected = await admin.getByRole("button", { name: "批准所选", exact: true }).boundingBox();
    const clearSelection = await admin.getByRole("button", { name: "清除选择", exact: true }).boundingBox();
    assert.ok(approveSelected && clearSelection && Math.abs(approveSelected.y - clearSelection.y) < 2);
    assert.ok(clearSelection.x + clearSelection.width <= 360);
    const erase = admin.getByRole("button", { name: "擦除所选评论数据", exact: true });
    const apply = admin.getByRole("button", { name: "应用审核操作", exact: true });
    const eraseBounds = await erase.boundingBox();
    const applyBounds = await apply.boundingBox();
    assert.ok(eraseBounds && applyBounds && eraseBounds.y >= applyBounds.y + applyBounds.height);
    await erase.click();
    const confirmation = admin.getByRole("alertdialog", { name: "擦除评论数据？", exact: true });
    await confirmation.getByRole("button", { name: "取消", exact: true }).click();
    await confirmation.waitFor({ state: "hidden" });
    assert.equal(await checkbox.isChecked(), true);
    await action.selectOption("approved");
    await admin.getByRole("button", { name: "应用审核操作", exact: true }).click();
    await admin.getByText("已更新 1 条评论。", { exact: true }).waitFor();
    await admin.getByText("没有匹配的评论。", { exact: true }).waitFor();
    assert.equal(await admin.locator("html").getAttribute("lang"), "zh-CN");
    await reader.reload();
    await discussion.getByText(message, { exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
