import { expect, type Screen } from "e2e";
import { test } from "@e2e-dev/mobile";

const baseUrl = new URL(process.env.VJBLOG_MOBILE_E2E_URL ?? "http://localhost:5173");
const browser = process.env.VJBLOG_MOBILE_E2E_BROWSER ?? "com.heytap.browser";

async function ensureChinese(screen: Screen) {
  const navigationLabel = screen.getByText("文章", { exact: true });
  if (await navigationLabel.count()) {
    try {
      await expect(navigationLabel).toBeVisible({ timeout: 1_500 });
      return;
    } catch {
      // The current locale is not Chinese; select it through the reader menu.
    }
  }
  const trigger = screen.getByRole("button", { name: /^(Language|语言|भाषा|Idioma|اللغة|Langue|ভাষা)$/ });
  await trigger.tap();
  await screen.getByText("简体中文", { exact: true }).tap();
}

async function dismissCredentialPrompt(screen: Screen) {
  const dismiss = screen.getByRole("button", { name: /^(取消|Cancel|下次再说|Not now)$/ });
  try {
    await expect(dismiss).toBeVisible({ timeout: 3_000 });
    await dismiss.tap();
  } catch {
    // Browsers show this prompt only when they have not saved the test account.
  }
}
if (!["127.0.0.1", "localhost"].includes(baseUrl.hostname)) {
  throw new Error("Mobile E2E must use a local VJ Blog fixture.");
}

test("a visitor submits a comment and an administrator approves it on mobile", async ({ app, device, screen }) => {
  const marker = Date.now();
  const body = `Mobile moderation ${marker}`;
  const article = new URL("/posts/hello-vjblog#comments", baseUrl).href;
  const commentsUrl = new URL("/admin/comments", baseUrl);
  commentsUrl.searchParams.set("status", "pending");
  commentsUrl.searchParams.set("q", body);

  await app.open();
  await device.openLink(baseUrl.href, { app: browser });
  await ensureChinese(screen);
  await device.openLink(article, { app: browser });
  const notificationPrompt = screen.getByRole("button", { name: "暂不开启" });
  if (await notificationPrompt.count()) await notificationPrompt.tap();
  await expect(screen.getByText("发表评论", { exact: true })).toBeVisible();
  await screen.getByTestId("comment-name").tap();
  await screen.getByTestId("comment-name").fill("Mobile E2E reader");
  await device.back();
  await screen.getByTestId("comment-text").tap();
  await screen.getByTestId("comment-text").fill(body);
  await device.back();
  await screen.getByRole("button", { name: "提交评论" }).tap();
  await expect(screen.getByText("评论已提交，等待审核。", { exact: true })).toBeVisible();

  await device.openLink(new URL("/admin/posts", baseUrl).href, { app: browser });
  const username = screen.getByTestId("admin-username");
  try {
    await expect(username).toBeVisible({ timeout: 2_000 });
  } catch {
    const sections = screen.getByRole("button", { name: /^(Admin sections|后台导航)$/ });
    await expect(sections).toBeVisible();
    await sections.tap();
    const existingSignOut = screen.getByRole("button", { name: /^(Sign out|退出登录)$/ });
    await expect(existingSignOut).toBeVisible();
    await existingSignOut.tap();
    await expect(username).toBeVisible();
  }
  await device.openLink(commentsUrl.href, { app: browser });
  await expect(username).toBeVisible();
  await username.tap();
  await username.fill("admin");
  await device.back();
  await screen.getByTestId("admin-password").tap();
  await screen.getByTestId("admin-password").fill("admin");
  await device.back();
  await screen.getByRole("button", { name: "登录" }).tap();
  await dismissCredentialPrompt(screen);
  await expect(screen.getByRole("button", { name: "筛选" })).toBeVisible();
  await device.openLink(commentsUrl.href, { app: browser });
  await expect(screen.getByRole("button", { name: "筛选" })).toBeVisible();
  await screen.getByRole("button", { name: "筛选" }).tap();
  const comment = screen.getByRole("group", { name: new RegExp(body) });
  await expect(comment).toBeVisible();
  const approveComment = screen.getByRole("button", { name: /^批准评论 \d+$/ });
  await expect(approveComment).toBeVisible();
  await approveComment.tap();
  await expect(screen.getByText("已更新 1 条评论。", { exact: true })).toBeVisible();

  await device.openLink(article, { app: browser });
  await expect(screen.getByText(body)).toBeVisible();
});

test("a reader switches language, searches the site, and opens a result on mobile", async ({ app, device, screen }) => {
  await app.open();
  await device.openLink(baseUrl.href, { app: browser });

  const languageTrigger = screen.getByRole("button", {
    name: /^(Language|语言|भाषा|Idioma|اللغة|Langue|ভাষা)$/,
  });
  await languageTrigger.tap();
  await screen.getByRole("menu-item", { name: "English", exact: true }).tap();

  await screen.getByRole("button", { name: "Search", exact: true }).tap();
  await expect(screen.getByText("Search the site", { exact: true })).toBeVisible();
  const query = screen.getByPlaceholder(/Search articles and pages/);
  await query.tap();
  await query.fill("Hello VJ Blog");
  await screen.getByRole("button", { name: "Search", exact: true }).last().tap();

  const excerpt = screen.getByText("The first seeded post for the VJ Blog foundation.", { exact: true });
  await screen.scrollUntilVisible(excerpt);
  await expect(excerpt).toBeVisible();
  const result = screen.getByText("Hello VJ Blog", { exact: true }).last();
  await expect(result).toBeVisible();
  const articleBody = screen.getByText(/This foundation proves the public rendering path/);
  try {
    await result.tap();
  } catch (error) {
    if (!(error instanceof Error) || !("code" in error) || error.code !== "ACTION_MAY_HAVE_COMMITTED") throw error;
  }
  await expect(articleBody).toBeVisible();

});

test("an administrator creates a draft and finds it in the mobile post list", async ({ app, device, screen }) => {
  const marker = Date.now();
  const title = `Mobile draft ${marker}`;
  const slug = `mobile-draft-${marker}`;

  await app.open();
  await device.openLink(baseUrl.href, { app: browser });
  await ensureChinese(screen);

  await device.openLink(new URL("/admin/posts/new", baseUrl).href, { app: browser });
  const username = screen.getByTestId("admin-username");
  let authenticated = false;
  try {
    await expect(username).toBeVisible({ timeout: 2_000 });
  } catch {
    authenticated = true;
  }
  if (!authenticated) {
    await username.fill("admin");
    await device.back();
    await screen.getByTestId("admin-password").fill("admin");
    await device.back();
    await screen.getByRole("button", { name: "登录" }).tap();
    await dismissCredentialPrompt(screen);
  }

  const titleField = screen.getByTestId("post-title");
  await expect(titleField).toBeVisible();
  await titleField.fill(title);
  await device.back();
  await screen.getByTestId("post-body").fill("## Mobile draft body");
  await device.back();
  const slugField = screen.getByTestId("post-slug");
  await screen.swipe({ from: { x: 350, y: 650 }, to: { x: 350, y: 280 }, duration: 500 });
  await screen.scrollUntilVisible(slugField, { direction: "down" });
  await slugField.tap();
  await slugField.pressSequentially(slug);
  await expect(screen.getByDisplayValue(slug)).toBeVisible();
  const commentsSetting = screen.getByTestId("post-comments");
  await screen.scrollUntilVisible(commentsSetting, { direction: "down" });
  await commentsSetting.tap();
  await screen.getByText("关闭", { exact: true }).tap();
  await commentsSetting.tap();
  await expect(screen.getByText("关闭", { exact: true })).toBeChecked();
  await device.back();
  const saveDraft = screen.getByRole("button", { name: "保存草稿", exact: true });
  await screen.scrollUntilVisible(saveDraft);
  await saveDraft.tap();

  await device.openLink(new URL("/admin/posts", baseUrl).href, { app: browser });
  const search = screen.getByPlaceholder("搜索", { exact: true });
  await search.fill(title);
  await device.back();
  const filter = screen.getByRole("button", { name: "筛选", exact: true });
  await screen.scrollUntilVisible(filter);
  await filter.tap();
  const savedDraft = screen.getByText(title, { exact: true });
  await screen.scrollUntilVisible(savedDraft);
  await expect(savedDraft).toBeVisible();
});
