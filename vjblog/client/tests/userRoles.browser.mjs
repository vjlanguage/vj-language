import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

async function signIn(page, username, password) {
  await page.getByLabel("Username", { exact: true }).fill(username);
  await page.getByLabel("Password", { exact: true }).fill(password);
  await page.getByRole("button", { name: "Sign in", exact: true }).click();
}

test("role changes, password reset, and deactivation revoke browser sessions", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    const member = await browser.newPage({ locale: "en-US" });
    const users = new URL("/admin/users", origin).href;
    await admin.goto(users);
    await signIn(admin, process.env.VJBLOG_BROWSER_ADMIN ?? "admin", process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("heading", { name: "Users", exact: true }).waitFor();
    await admin.getByRole("button", { name: "Language", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await admin.getByRole("button", { name: "创建账号", exact: true }).click();
    const form = admin.getByRole("form", { name: "创建账号" });
    const username = `browser-${Date.now()}`;
    const password = "Disposable-browser-fixture-2026";
    await form.getByLabel("用户名").fill(username);
    const role = form.getByRole("combobox", { name: "角色", exact: true });
    await admin.setViewportSize({ width: 320, height: 800 });
    const roleText = await form.getByText("角色", { exact: true }).boundingBox();
    const roleField = await role.boundingBox();
    const usernameField = await form.getByLabel("用户名").boundingBox();
    assert.ok(roleText && roleField && usernameField);
    assert.ok(roleText.y + roleText.height <= roleField.y);
    assert.ok(Math.abs(roleField.x - usernameField.x) < 1);
    assert.ok(Math.abs(roleField.width - usernameField.width) < 1);
    await role.selectOption("author");
    await admin.setViewportSize({ width: 360, height: 800 });
    await form.getByLabel("初始密码").fill(password);
    await form.getByRole("button", { name: "创建账号", exact: true }).click();

    const row = admin.getByRole("row").filter({ hasText: username });
    await row.waitFor();
    const table = admin.getByRole("table", { name: "用户账号" });
    assert.equal(await table.evaluate((element) => {
      const container = element.closest('[data-slot="table-container"]');
      return container.scrollWidth <= container.clientWidth;
    }), true);
    await member.goto(users);
    await signIn(member, username, password);
    await member.getByRole("heading", { name: "My drafts", exact: true }).waitFor();
    assert.equal(new URL(member.url()).pathname, "/admin/posts");

    await row.getByRole("combobox", { name: `${username} 的角色` }).selectOption({ label: "编辑" });
    const saveRole = row.getByRole("button", { name: "保存角色", exact: true });
    const roleConfirmation = admin.getByRole("alertdialog", { name: "更改账号角色？" });
    await saveRole.click();
    await roleConfirmation.getByText(`将 ${username} 的角色改为「编辑」，并结束其现有会话。`, { exact: true }).waitFor();
    await roleConfirmation.getByRole("button", { name: "取消", exact: true }).click();
    await roleConfirmation.waitFor({ state: "hidden" });
    await member.reload();
    await member.getByRole("heading", { name: "My drafts", exact: true }).waitFor();
    await saveRole.click();
    await roleConfirmation.getByRole("button", { name: "更改角色", exact: true }).click();
    await admin.getByText("账号角色已更改，现有会话已结束。").waitFor();
    await member.reload();
    await member.getByRole("heading", { name: "Sign in to publish" }).waitFor();
    await signIn(member, username, password);
    await member.getByRole("heading", { name: "Posts", exact: true }).waitFor();
    await member.goto(users);
    await member.getByText("Only administrators can manage users.", { exact: true }).waitFor();
    await member.getByRole("link", { name: "Posts", exact: true }).click();
    await member.getByRole("heading", { name: "Posts", exact: true }).waitFor();

    const newPassword = "Updated-disposable-fixture-2026";
    const resetButton = row.getByRole("button", { name: "重置密码", exact: true });
    const resetBounds = await resetButton.boundingBox();
    assert.ok(resetBounds && resetBounds.width >= 44 && resetBounds.height >= 44 && resetBounds.x + resetBounds.width <= 360);
    await resetButton.click();
    const reset = admin.getByRole("form", { name: "重置账号密码" });
    assert.equal(await reset.locator("legend").evaluate((legend) => legend === document.activeElement), true);
    await reset.getByRole("button", { name: "取消", exact: true }).click();
    assert.equal(await resetButton.evaluate((button) => button === document.activeElement), true);
    await resetButton.click();
    await reset.getByLabel("新密码").fill(newPassword);
    await reset.getByRole("button", { name: "重置密码", exact: true }).click();
    await admin.getByText("密码已重置，现有会话已结束。").waitFor();
    await member.reload();
    await member.getByRole("heading", { name: "Sign in to publish" }).waitFor();
    await signIn(member, username, password);
    await member.getByText("Invalid username or password.", { exact: true }).waitFor();
    await signIn(member, username, newPassword);
    await member.getByRole("heading", { name: "Posts", exact: true }).waitFor();

    await admin.getByRole("heading", { name: "用户", exact: true }).waitFor();
    const statusFilter = admin.getByRole("combobox", { name: "状态", exact: true });
    const filter = admin.getByRole("button", { name: "筛选", exact: true });
    await admin.getByRole("searchbox", { name: "搜索", exact: true }).fill(username);
    await statusFilter.selectOption("active");
    await filter.click();
    await admin.waitForURL((url) => url.searchParams.get("status") === "active");
    await row.getByText("编辑 · 已启用", { exact: true }).waitFor();
    await row.getByRole("button", { name: "停用", exact: true }).click();
    const deactivation = admin.getByRole("alertdialog", { name: "停用账号？" });
    await deactivation.getByText(`${username} 将被退出登录，账号重新启用前无法登录。`, { exact: true }).waitFor();
    await deactivation.getByRole("button", { name: "停用", exact: true }).click();
    const empty = admin.getByText("没有匹配的用户。", { exact: true });
    await empty.waitFor();
    assert.equal(await row.count(), 0);
    await statusFilter.selectOption("inactive");
    await filter.click();
    await admin.waitForURL((url) => url.searchParams.get("status") === "inactive");
    await row.getByText("编辑 · 已停用", { exact: true }).waitFor();
    await member.reload();
    await member.getByRole("heading", { name: "Sign in to publish" }).waitFor();
    await signIn(member, username, newPassword);
    await member.getByText("Invalid username or password.", { exact: true }).waitFor();
    await row.getByRole("button", { name: "重新启用", exact: true }).click();
    await empty.waitFor();
    assert.equal(await row.count(), 0);
    await statusFilter.selectOption("active");
    await filter.click();
    await admin.waitForURL((url) => url.searchParams.get("status") === "active");
    await admin.reload();
    assert.equal(await statusFilter.inputValue(), "active");
    await row.getByText("编辑 · 已启用", { exact: true }).waitFor();
    await signIn(member, username, newPassword);
    await member.getByRole("heading", { name: "Posts", exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
