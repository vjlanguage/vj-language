import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("keeps homepage and title previews private until publishing and persists both settings", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US", viewport: { width: 390, height: 844 } });
    const reader = await browser.newPage({ locale: "en-US" });
    await admin.goto(new URL("/admin/settings", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();

    const input = admin.getByLabel(/^(Site title|站点标题)$/);
    const original = await input.inputValue();
    await admin.setViewportSize({ width: 320, height: 844 });
    const navigation = admin.getByRole("group", { name: "Navigation links", exact: true });
    const importLinks = navigation.getByRole("button", { name: "Import links from a WordPress migration report", exact: true });
    await importLinks.click();
    await navigation.getByLabel("Migration report", { exact: true }).waitFor();
    await navigation.getByRole("button", { name: "Add navigation link", exact: true }).click();
    await navigation.getByRole("group", { name: "New navigation link", exact: true }).waitFor();
    const overflow = await navigation.evaluate((element) => {
      const right = element.getBoundingClientRect().right;
      return [
        ...(right > window.innerWidth || element.scrollWidth > element.clientWidth
          ? [`Navigation links: ${right}, ${element.scrollWidth}/${element.clientWidth}`] : []),
        ...Array.from(element.querySelectorAll("button, input"))
          .filter((control) => control.getBoundingClientRect().right > right)
          .map((control) => control.textContent || control.getAttribute("placeholder") || control.outerHTML),
      ];
    });
    assert.deepEqual(overflow, []);
    await navigation.getByRole("button", { name: "Remove", exact: true }).click();
    await importLinks.click();
    await admin.setViewportSize({ width: 390, height: 844 });
    const homepageTitle = "Navigation child fixture";
    const chooseHomepage = async () => {
      await admin.getByRole("button", { name: /^(Choose published page|选择已发布页面)$/ }).click();
      const picker = admin.getByRole("region", { name: "Published pages" });
      await picker.getByRole("searchbox", { name: "Find page" }).fill(homepageTitle);
      await picker.getByRole("button", { name: /^(Search pages|搜索页面)$/ }).click();
      const result = picker.getByRole("button", { name: homepageTitle, exact: true });
      const bounds = await result.boundingBox();
      assert.ok(bounds && bounds.x >= 0 && bounds.x + bounds.width <= 390);
      await result.click();
    };
    const linkLabel = "Fixture navigation link";
    const addNavigationLink = async () => {
      await navigation.getByRole("button", { name: /^(Add navigation link|添加导航链接)$/ }).click();
      await navigation.getByLabel("Destination", { exact: true }).fill("/pages/browser-nav-parent");
      await navigation.getByLabel("Label", { exact: true }).fill(linkLabel);
    };
    const title = `Browser blog ${Date.now()}`;
    await input.fill(title);
    await chooseHomepage();
    await addNavigationLink();
    await admin.getByRole("button", { name: "Language", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await admin.getByRole("heading", { name: "设置", exact: true }).waitFor();
    await admin.getByText("有未发布的更改", { exact: true }).waitFor();
    const theme = admin.getByRole("combobox", { name: "公开站点主题", exact: true });
    const comments = admin.getByRole("combobox", { name: "新文章的评论", exact: true });
    const originalTheme = await theme.inputValue();
    const originalComments = await comments.inputValue();
    await theme.selectOption({ label: "经典" });
    await comments.selectOption({ label: "关闭" });
    await admin.getByRole("button", { name: "预览首页", exact: true }).click();
    const preview = admin.getByRole("region", { name: "未发布的首页预览" });
    await preview.getByText(title, { exact: true }).first().waitFor();
    await preview.getByRole("heading", { name: homepageTitle, exact: true }).waitFor();
    await preview.getByText(linkLabel, { exact: true }).waitFor();
    assert.equal(await preview.evaluate((element) => element.classList.contains("classic-theme")), true);
    await reader.goto(origin.href);
    await reader.getByRole("banner").getByRole("link", { name: original, exact: true }).waitFor();
    assert.equal(await reader.locator(".public-reader.classic-theme").count(), 0);
    assert.equal(await reader.getByRole("heading", { name: homepageTitle, exact: true }).count(), 0);
    assert.equal(await reader.getByRole("link", { name: linkLabel, exact: true }).count(), 0);

    await admin.getByRole("button", { name: "放弃未发布的更改" }).click();
    assert.equal(await input.inputValue(), original);
    assert.equal(await theme.inputValue(), originalTheme);
    assert.equal(await comments.inputValue(), originalComments);
    assert.equal(await navigation.getByRole("group", { name: linkLabel, exact: true }).count(), 0);
    assert.equal(await admin.getByRole("button", { name: "Use latest articles", exact: true }).count(), 0);
    await input.fill(title);
    await chooseHomepage();
    await addNavigationLink();
    await theme.selectOption({ label: "经典" });
    await comments.selectOption({ label: "关闭" });
    await admin.getByRole("button", { name: "发布设置" }).click();
    await admin.getByText("设置已保存。", { exact: true }).waitFor();
    await reader.reload();
    await reader.getByRole("banner").getByRole("link", { name: title, exact: true }).waitFor();
    await reader.getByRole("heading", { name: homepageTitle, exact: true }).waitFor();
    await reader.locator(".public-reader.classic-theme").waitFor();
    const publishedLink = reader.getByRole("link", { name: linkLabel, exact: true });
    assert.equal(await publishedLink.getAttribute("href"), "/pages/browser-nav-parent");
    await publishedLink.click();
    await reader.waitForURL((url) => url.pathname === "/pages/browser-nav-parent");
    await admin.reload();
    assert.equal(await input.inputValue(), title);
    assert.equal(await theme.inputValue(), "classic");
    assert.equal(await comments.inputValue(), "0");
    assert.equal(await navigation.getByLabel("Destination", { exact: true }).inputValue(), "/pages/browser-nav-parent");
    await admin.getByRole("link", { name: /^(Preview selected page|预览所选页面)$/ }).waitFor();

    const otherAdmin = await browser.newPage({ locale: "en-US" });
    await otherAdmin.goto(new URL("/admin/settings", origin).href);
    await otherAdmin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await otherAdmin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await otherAdmin.getByRole("button", { name: "Sign in", exact: true }).click();

    const oldDraft = `${title} draft`;
    const newerTitle = `${title} remote`;
    await input.fill(oldDraft);
    await otherAdmin.getByLabel("Site title", { exact: true }).fill(newerTitle);
    await otherAdmin.getByLabel("Tagline", { exact: true }).fill("Tagline from the other session");
    await otherAdmin.getByRole("button", { name: "Publish settings", exact: true }).click();
    await otherAdmin.getByText("Settings saved.", { exact: true }).waitFor();
    const publish = admin.getByRole("button", { name: "发布设置", exact: true });
    const keepEdits = admin.getByRole("button", { name: "加载最新设置并保留我的编辑", exact: true });
    await publish.click();
    await keepEdits.waitFor();
    await admin.getByText("有其他会话发布了设置。请先加载最新设置，再发布。", { exact: true }).waitFor();
    assert.equal(await publish.isDisabled(), true);
    await admin.reload();
    await keepEdits.waitFor();
    await admin.getByText("有其他会话发布了设置。请先加载最新设置，再发布。", { exact: true }).waitFor();
    assert.equal(await input.inputValue(), oldDraft);
    assert.equal(await publish.isDisabled(), true);
    await reader.goto(origin.href);
    await reader.getByRole("banner").getByRole("link", { name: newerTitle, exact: true }).waitFor();

    await keepEdits.click();
    await admin.getByText("发布前请检查双方都编辑过的字段：站点标题。", { exact: true }).waitFor();
    assert.equal(await input.inputValue(), oldDraft);
    assert.equal(await admin.getByLabel("副标题", { exact: true }).inputValue(), "Tagline from the other session");
    await publish.click();
    await admin.getByText("设置已保存。", { exact: true }).waitFor();
    await reader.reload();
    await reader.getByRole("banner").getByRole("link", { name: oldDraft, exact: true }).waitFor();

    for (const [suffix, explicitOpen] of [["default", false], ["override", true]]) {
      const slug = `browser-comments-${suffix}-${Date.now()}`;
      await otherAdmin.goto(new URL("/admin/posts/new", origin).href);
      await otherAdmin.getByLabel("Title", { exact: true }).fill(`Discussion fixture: ${suffix}`);
      await otherAdmin.getByLabel("Slug", { exact: true }).fill(slug);
      await otherAdmin.getByLabel("Body (Markdown)").fill("Discussion fixture");
      await otherAdmin.getByLabel("Status", { exact: true }).selectOption("published");
      const discussion = otherAdmin.getByRole("combobox", { name: "Comments", exact: true });
      assert.equal(await discussion.inputValue(), "");
      if (explicitOpen) await discussion.selectOption("1");
      await otherAdmin.getByRole("button", { name: "Publish", exact: true }).click();
      await otherAdmin.waitForURL(/\/admin\/posts\/\d+$/);
      await reader.goto(new URL(`/posts/${slug}#comments`, origin).href);
      const commentForm = reader.getByRole("form", { name: "Leave a comment", exact: true });
      if (explicitOpen) await commentForm.waitFor();
      else {
        await reader.getByText("Comments are closed for this article.", { exact: true }).waitFor();
        assert.equal(await commentForm.count(), 0);
      }
    }
  } finally {
    await browser.close();
  }
});
