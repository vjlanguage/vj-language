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
    const admin = await browser.newPage({ locale: "en-US" });
    const member = await browser.newPage({ locale: "en-US" });
    const users = new URL("/admin/users", origin).href;
    await admin.goto(users);
    await signIn(admin, process.env.VJBLOG_BROWSER_ADMIN ?? "admin", process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Create account", exact: true }).click();
    const form = admin.getByRole("form", { name: "Create account" });
    const username = `browser-${Date.now()}`;
    const password = "Disposable-browser-fixture-2026";
    await form.getByLabel("Username").fill(username);
    await form.getByLabel("Role").selectOption("author");
    await form.getByLabel("Initial password").fill(password);
    await form.getByRole("button", { name: "Create account", exact: true }).click();

    const row = admin.getByRole("row").filter({ hasText: username });
    await row.waitFor();
    await member.goto(users);
    await signIn(member, username, password);
    await member.getByRole("heading", { name: "My drafts", exact: true }).waitFor();
    assert.equal(new URL(member.url()).pathname, "/admin/posts");

    await row.getByRole("combobox", { name: `Role for ${username}` }).selectOption("editor");
    admin.once("dialog", (dialog) => dialog.accept());
    await row.getByRole("button", { name: "Save role", exact: true }).click();
    await admin.getByText("Account role changed. Existing sessions were revoked.").waitFor();
    await member.reload();
    await member.getByRole("heading", { name: "Sign in to publish" }).waitFor();
    await signIn(member, username, password);
    await member.getByRole("heading", { name: "Posts", exact: true }).waitFor();
    await member.goto(users);
    await member.getByText("Only administrators can manage users.", { exact: true }).waitFor();
    await member.getByRole("link", { name: "Posts", exact: true }).click();
    await member.getByRole("heading", { name: "Posts", exact: true }).waitFor();

    const newPassword = "Updated-disposable-fixture-2026";
    await row.getByRole("button", { name: "Reset password", exact: true }).click();
    const reset = admin.getByRole("form", { name: "Reset account password" });
    await reset.getByLabel("New password").fill(newPassword);
    await reset.getByRole("button", { name: "Reset password", exact: true }).click();
    await admin.getByText("Password reset. Existing sessions were revoked.").waitFor();
    await member.reload();
    await member.getByRole("heading", { name: "Sign in to publish" }).waitFor();
    await signIn(member, username, password);
    await member.getByText("Invalid username or password.", { exact: true }).waitFor();
    await signIn(member, username, newPassword);
    await member.getByRole("heading", { name: "Posts", exact: true }).waitFor();

    admin.once("dialog", (dialog) => dialog.accept());
    await row.getByRole("button", { name: "Deactivate", exact: true }).click();
    await row.getByRole("cell", { name: "Inactive", exact: true }).waitFor();
    await member.reload();
    await member.getByRole("heading", { name: "Sign in to publish" }).waitFor();
  } finally {
    await browser.close();
  }
});
