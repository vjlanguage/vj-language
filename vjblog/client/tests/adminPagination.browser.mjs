import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

async function chooseDate(page, label, value) {
  await page.getByLabel(label, { exact: true }).click();
  const calendar = page.locator('[data-slot="popover-content"]').last();
  const [year, month, day] = value.split("-");
  await calendar.getByLabel("Choose the Year").selectOption(year);
  await calendar.getByLabel("Choose the Month").selectOption(String(Number(month) - 1));
  await calendar.locator(`[data-day="${Number(month)}/${Number(day)}/${year}"]`).click();
}

test("filters posts, reopens a page, and persists the admin page-size preference", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US" });
    await page.goto(new URL("/admin/posts", origin).href);
    await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Sign in" }).click();
    await page.setViewportSize({ width: 360, height: 800 });
    const posts = page.getByRole("table", { name: "Admin posts", exact: true });
    const menuTrigger = posts.getByRole("button", { name: /More actions for/ }).first();
    await menuTrigger.waitFor();
    const bounds = await menuTrigger.boundingBox();
    assert.ok(bounds && bounds.x >= 0 && bounds.x + bounds.width <= 360);
    assert.equal(await posts.evaluate((table) => {
      const container = table.closest('[data-slot="table-container"]');
      return container.scrollWidth <= container.clientWidth;
    }), true);
    const editTrigger = posts.getByRole("button", { name: "Quick Edit", exact: true }).first();
    const newPost = page.getByRole("link", { name: "New post", exact: true });
    const columns = page.getByRole("button", { name: "Table columns", exact: true });
    assert.equal(await columns.getAttribute("data-variant"), "outline");
    await columns.click();
    assert.equal(await columns.getAttribute("aria-expanded"), "true");
    await columns.click();
    assert.equal(await editTrigger.getAttribute("data-variant"), "outline");
    assert.equal(await newPost.getAttribute("data-variant"), "default");
    const [editBackground, createBackground] = await Promise.all([
      editTrigger.evaluate((element) => getComputedStyle(element).backgroundColor),
      newPost.evaluate((element) => getComputedStyle(element).backgroundColor),
    ]);
    assert.notEqual(editBackground, createBackground);
    await editTrigger.click();
    const quickEdit = posts.getByRole("form", { name: /^Quick edit / });
    const cancel = quickEdit.getByRole("button", { name: "Cancel", exact: true });
    await cancel.waitFor();
    const cancelBounds = await cancel.boundingBox();
    assert.ok(cancelBounds && cancelBounds.x >= 0 && cancelBounds.x + cancelBounds.width <= 360);
    await cancel.click();
    await page.setViewportSize({ width: 1280, height: 800 });
    const pagination = page.getByRole("navigation", { name: "List pagination" });
    await pagination.getByRole("link", { name: "Next", exact: true }).click();
    await page.waitForURL((url) => url.searchParams.get("page") === "2");
    await page.reload();
    const pageField = pagination.getByRole("spinbutton", { name: "Page" });
    assert.equal(await pageField.inputValue(), "2");
    await pageField.fill("3");
    await pagination.getByRole("button", { name: "Go" }).click();
    await page.waitForURL((url) => url.searchParams.get("page") === "3");

    await page.getByRole("searchbox", { name: "Search", exact: true }).fill("Pagination sample");
    await page.getByRole("combobox", { name: "Items per page" }).selectOption("50");
    const saved = page.waitForResponse((response) =>
      new URL(response.url()).pathname === "/api/v1/admin/preferences/posts" && response.request().method() === "PATCH");
    await page.getByRole("button", { name: "Filter", exact: true }).click();
    await page.waitForURL((url) => !url.searchParams.has("page") && url.searchParams.get("q") === "Pagination sample");
    await pagination.getByText("55 results").waitFor();
    assert.equal((await saved).status(), 200);
    await page.goto(new URL("/admin/posts", origin).href);
    await pagination.getByRole("link", { name: "Next", exact: true }).waitFor();
    assert.equal(await page.getByRole("combobox", { name: "Items per page" }).inputValue(), "50");

    await page.goto(new URL("/admin/posts?q=Pagination+sample", origin).href);
    await page.setViewportSize({ width: 360, height: 800 });
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    const chinesePager = page.getByRole("navigation", { name: "列表分页", exact: true });
    await chinesePager.getByText("共 55 条结果", { exact: true }).waitFor();
    await chinesePager.getByRole("spinbutton", { name: "页面", exact: true }).fill("2");
    await chinesePager.getByRole("button", { name: "跳转", exact: true }).click();
    await page.waitForURL((url) => url.searchParams.get("page") === "2" && url.searchParams.get("q") === "Pagination sample");
    await page.reload();
    assert.equal(await chinesePager.getByRole("spinbutton", { name: "页面", exact: true }).inputValue(), "2");
    await chinesePager.getByRole("link", { name: "首页", exact: true }).click();
    await page.waitForURL((url) => (url.searchParams.get("page") ?? "1") === "1" && url.searchParams.get("q") === "Pagination sample");
    const fromDate = page.getByLabel("发布起始日期（UTC）", { exact: true });
    const throughDate = page.getByLabel("发布截止日期（UTC）", { exact: true });
    await chooseDate(page, "发布起始日期（UTC）", "2000-01-02");
    await chooseDate(page, "发布截止日期（UTC）", "2000-01-04");
    await page.getByRole("button", { name: "筛选", exact: true }).click();
    await page.waitForURL((url) =>
      url.searchParams.get("published_from") === "2000-01-02" &&
      url.searchParams.get("published_through") === "2000-01-04");
    await chinesePager.getByText("共 3 条结果", { exact: true }).waitFor();
    await page.reload();
    await chinesePager.getByText("共 3 条结果", { exact: true }).waitFor();
    assert.equal(await page.locator('input[name="published_from"]').inputValue(), "2000-01-02");
    assert.equal(await page.locator('input[name="published_through"]').inputValue(), "2000-01-04");
    const categories = page.getByRole("group", { name: "分类", exact: true });
    await categories.getByRole("button", { name: "查找分类", exact: true }).click();
    await categories.getByRole("checkbox", { name: "Browser discovery category", exact: true }).check();
    const tags = page.getByRole("group", { name: "标签", exact: true });
    await tags.getByRole("button", { name: "查找标签", exact: true }).click();
    await tags.getByRole("checkbox", { name: "Browser discovery tag", exact: true }).check();
    const authors = page.getByRole("group", { name: "作者", exact: true });
    await authors.getByRole("button", { name: "查找作者", exact: true }).click();
    await authors.getByRole("button", { name: "未分配", exact: true }).click();
    await page.getByRole("button", { name: "筛选", exact: true }).click();
    await page.waitForURL((url) => url.searchParams.has("category_id") &&
      url.searchParams.has("tag_id") && url.searchParams.get("author_id") === "unassigned");
    await chinesePager.getByText("共 3 条结果", { exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});

test("opens the localized overview and follows its current pending-comment count", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    await page.goto(new URL("/admin", origin).href);
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await page.getByLabel("用户名", { exact: true }).fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("密码", { exact: true }).fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "登录", exact: true }).click();
    await page.getByRole("heading", { name: "概览", exact: true }).waitFor();
    const menuButton = page.getByRole("button", { name: "后台导航", exact: true });
    const menu = page.getByRole("dialog", { name: "后台导航", exact: true });
    await menuButton.press("Enter");
    const close = menu.getByRole("button", { name: "关闭后台导航", exact: true });
    await close.waitFor();
    await page.waitForFunction((button) => {
      const bounds = button.getBoundingClientRect();
      return bounds.width >= 44 && bounds.right <= innerWidth;
    }, await close.elementHandle());
    await page.keyboard.press("Escape");
    await menu.waitFor({ state: "hidden" });
    await page.waitForFunction((button) => button === document.activeElement, await menuButton.elementHandle());
    await menuButton.click();
    await menu.getByRole("link", { name: "页面", exact: true }).click();
    await page.waitForURL((url) => url.pathname === "/admin/pages");
    await menu.waitFor({ state: "hidden" });
    await page.getByRole("heading", { name: "页面", exact: true }).waitFor();
    await page.getByRole("link", { name: "新建页面", exact: true }).waitFor();
    await page.getByRole("combobox", { name: "排序", exact: true }).selectOption({ label: "公开导航顺序" });
    await page.getByRole("combobox", { name: "可见性", exact: true }).selectOption({ label: "公开" });
    await page.getByRole("combobox", { name: "导航", exact: true }).selectOption({ label: "在导航中显示" });
    await page.getByRole("button", { name: "筛选", exact: true }).click();
    await page.waitForURL((url) => url.searchParams.get("sort") === "navigation" &&
      url.searchParams.get("visibility") === "public" && url.searchParams.get("navigation") === "visible");
    const row = page.getByRole("row").filter({ hasText: "Navigation child fixture" });
    await row.getByRole("button", { name: "快速编辑", exact: true }).click();
    const edit = page.getByRole("form", { name: "快速编辑「Navigation child fixture」" });
    await edit.getByLabel("标题", { exact: true }).fill("Unsaved localized edit");
    await edit.getByRole("button", { name: "取消", exact: true }).click();
    await row.getByRole("link", { name: "Navigation child fixture", exact: true }).waitFor();
    await row.getByRole("button", { name: "「Navigation child fixture」的更多操作", exact: true }).click();
    await page.getByRole("menuitem", { name: "移至回收站", exact: true }).click();
    const move = page.getByRole("alertdialog", { name: "将页面移入回收站？" });
    await move.getByRole("button", { name: "取消", exact: true }).click();
    await move.waitFor({ state: "hidden" });
    await row.getByRole("link", { name: "Navigation child fixture", exact: true }).waitFor();
    await row.getByRole("checkbox").check();
    await page.getByText("已选中 1 个页面（含其他页）", { exact: true }).waitFor();
    await page.getByRole("combobox", { name: "更改状态", exact: true }).selectOption({ label: "草稿" });
    await page.getByRole("button", { name: "应用状态", exact: true }).click();
    const change = page.getByRole("alertdialog", { name: "更改发布状态？" });
    await change.getByText("将选中的 1 项内容设为「草稿」。", { exact: true }).waitFor();
    await change.getByRole("button", { name: "取消", exact: true }).click();
    assert.equal(await row.getByRole("checkbox").isChecked(), true);
    await page.getByRole("button", { name: "应用状态", exact: true }).click();
    await change.getByRole("button", { name: "更改状态", exact: true }).click();
    await page.getByText("已更新 1 个页面中的 1 个。", { exact: true }).waitFor();
    await page.goto(new URL("/admin/pages?status=draft", origin).href);
    await row.getByText("草稿", { exact: true }).filter({ visible: true }).waitFor();
    const columns = page.getByRole("button", { name: "表格列", exact: true });
    await columns.click();
    await page.getByRole("group", { name: "可选列" }).getByRole("checkbox", { name: "更新时间" }).waitFor();
    const views = page.getByRole("navigation", { name: "发布状态", exact: true });
    await views.getByRole("link", { name: /^回收站/ }).click();
    await page.getByText("未找到页面。", { exact: true }).waitFor();
    await menuButton.click();
    await menu.getByRole("link", { name: "概览", exact: true }).click();
    await page.getByRole("heading", { name: "概览", exact: true }).waitFor();
    const writePost = page.getByRole("link", { name: "写文章", exact: true });
    const draftCount = page.getByRole("link", { name: /^\d+ 草稿文章$/ });
    const scheduledCount = page.getByRole("link", { name: /^\d+ 定时发布的文章$/ });
    assert.equal(await writePost.getAttribute("href"), "/admin/posts/new");
    const [writeBox, draftBox, scheduledBox] = await Promise.all([
      writePost.boundingBox(), draftCount.boundingBox(), scheduledCount.boundingBox(),
    ]);
    assert.ok(writeBox && draftBox && scheduledBox);
    assert.ok(writeBox.y < draftBox.y);
    assert.equal(draftBox.y, scheduledBox.y);
    assert.notEqual(draftBox.x, scheduledBox.x);
    const pending = page.getByRole("link", { name: "1 待审核评论", exact: true });
    await pending.click();
    await page.waitForURL((url) => url.pathname === "/admin/comments" && url.searchParams.get("status") === "pending");
    await page.getByRole("row").filter({ hasText: "Approve from the translated queue" }).waitFor();
  } finally {
    await browser.close();
  }
});

test("retains the admin session and language after reload and mirrors the Arabic navigation", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    await page.goto(new URL("/admin", origin).href);
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "Français", exact: true }).click();
    await page.getByLabel("Nom d’utilisateur", { exact: true }).fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Mot de passe", { exact: true }).fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Se connecter", exact: true }).click();
    const frenchHeading = page.getByRole("heading", { name: "Vue d’ensemble", exact: true });
    await frenchHeading.waitFor();
    await page.reload();
    await frenchHeading.waitFor();
    assert.equal(await page.locator("html").getAttribute("lang"), "fr");
    const frenchMenu = page.getByRole("button", { name: "Navigation d’administration", exact: true });
    await frenchMenu.click();
    const frenchPanel = page.getByRole("dialog", { name: "Navigation d’administration", exact: true });
    assert.equal(await frenchPanel.getAttribute("data-side"), "right");
    await frenchPanel.getByRole("button", { name: "Fermer la navigation d’administration", exact: true }).click();
    await frenchPanel.waitFor({ state: "hidden" });

    await page.getByRole("button", { name: "Langue", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "العربية", exact: true }).click();
    const arabicHeading = page.getByRole("heading", { name: "نظرة عامة", exact: true });
    await arabicHeading.waitFor();
    await page.reload();
    await arabicHeading.waitFor();
    assert.equal(await page.locator("html").getAttribute("dir"), "rtl");
    await page.getByRole("button", { name: "التنقل في الإدارة", exact: true }).click();
    const arabicPanel = page.getByRole("dialog", { name: "التنقل في الإدارة", exact: true });
    assert.equal(await arabicPanel.getAttribute("data-side"), "left");
    await arabicPanel.getByRole("button", { name: "تسجيل الخروج", exact: true }).click();
    const signIn = page.getByRole("heading", { name: "سجّل الدخول للنشر", exact: true });
    await signIn.waitFor();
    await page.reload();
    await signIn.waitFor();
    await page.goto(new URL("/admin/comments?status=pending", origin).href);
    await signIn.waitFor();
    await page.waitForURL((url) => url.pathname === "/admin/login");
    await page.getByLabel("اسم المستخدم", { exact: true }).fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("كلمة المرور", { exact: true }).fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "تسجيل الدخول", exact: true }).click();
    await page.waitForURL((url) => url.pathname === "/admin/comments" && url.searchParams.get("status") === "pending");
    await page.getByRole("heading", { name: "التعليقات", exact: true }).waitFor();
    await page.getByText("Approve from the translated queue", { exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
