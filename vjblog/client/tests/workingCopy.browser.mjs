import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("recovers and discards autosaved changes without altering the public post", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US" });
    const reader = await browser.newPage({ locale: "en-US" });
    const originalTitle = "Hello VJ Blog";
    const draftTitle = "Only visible in the working copy";
    const draftBody = "## Unsaved draft heading";
    await admin.goto(new URL("/admin/posts", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    await admin.getByRole("searchbox", { name: "Search", exact: true }).fill(originalTitle);
    await admin.getByRole("button", { name: "Filter", exact: true }).click();
    await admin.getByRole("link", { name: originalTitle, exact: true }).click();
    const title = admin.getByLabel("Title", { exact: true });
    const body = admin.getByLabel("Body (Markdown)");
    const initialBody = await body.inputValue();
    await title.fill(draftTitle);
    await body.fill(draftBody);
    await admin.getByText("Working copy saved", { exact: true }).waitFor();

    const publicUrl = new URL("/posts/hello-vjblog", origin).href;
    await reader.goto(publicUrl);
    await reader.getByRole("heading", { name: originalTitle, exact: true }).waitFor();
    assert.equal(await reader.getByText(draftTitle, { exact: true }).count(), 0);

    await admin.reload();
    await admin.getByText("A working copy is available.", { exact: true }).waitFor();
    assert.equal(await title.inputValue(), originalTitle);
    await admin.getByRole("button", { name: "Language", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await admin.getByText("有可恢复的工作副本。", { exact: true }).waitFor();
    await admin.getByRole("button", { name: "恢复工作副本", exact: true }).click();
    await admin.getByRole("button", { name: "语言", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "English", exact: true }).click();
    assert.equal(await title.inputValue(), draftTitle);
    assert.equal(await body.inputValue(), draftBody);
    await admin.getByText("Working copy saved", { exact: true }).waitFor();

    await admin.reload();
    await admin.getByRole("button", { name: "Discard working copy", exact: true }).click();
    await admin.getByText("A working copy is available.", { exact: true }).waitFor({ state: "hidden" });
    await admin.reload();
    assert.equal(await title.inputValue(), originalTitle);
    assert.equal(await body.inputValue(), initialBody);
    assert.equal(await admin.getByRole("button", { name: "Restore working copy" }).count(), 0);
    await reader.reload();
    await reader.getByRole("heading", { name: originalTitle, exact: true }).waitFor();
    assert.equal(await reader.getByRole("heading", { name: "Unsaved draft heading" }).count(), 0);
    const editorUrl = admin.url();
    const posts = admin.getByRole("link", { name: "Posts", exact: true }).first();
    const confirmation = admin.getByRole("alertdialog", { name: "Leave the editor?" });
    await body.fill("## Keep editing");
    await posts.click();
    await confirmation.getByRole("button", { name: "Stay in editor" }).click();
    await confirmation.waitFor({ state: "hidden" });
    assert.equal(admin.url(), editorUrl);
    assert.equal(await body.inputValue(), "## Keep editing");
    await body.fill("## Leave the editor");
    await posts.click();
    await confirmation.getByRole("button", { name: "Leave editor", exact: true }).click();
    await admin.waitForURL((url) => url.pathname === "/admin/posts");
  } finally {
    await browser.close();
  }
});
