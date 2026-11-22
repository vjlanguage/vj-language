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

test("returns an author's draft, approves its replacement, and publishes it explicitly", { timeout: 60_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US" });
    const author = await browser.newPage({ locale: "en-US" });
    const reader = await browser.newPage({ locale: "en-US" });
    const marker = Date.now();
    const username = `review-${marker}`;
    const password = "Disposable-review-fixture-2026";
    const title = `Browser review ${marker}`;
    const slug = `browser-review-${marker}`;
    const publicUrl = new URL(`/posts/${slug}`, origin).href;
    await admin.goto(new URL("/admin/users", origin).href);
    await signIn(admin, process.env.VJBLOG_BROWSER_ADMIN ?? "admin", process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Create account", exact: true }).click();
    const account = admin.getByRole("form", { name: "Create account" });
    await account.getByLabel("Username").fill(username);
    await account.getByLabel("Role").selectOption("author");
    await account.getByLabel("Initial password").fill(password);
    await account.getByRole("button", { name: "Create account", exact: true }).click();
    await admin.getByText("Account created.", { exact: true }).waitFor();

    await author.goto(new URL("/admin/posts/new", origin).href);
    await signIn(author, username, password);
    await author.getByLabel("Title", { exact: true }).fill(title);
    await author.getByLabel("Slug", { exact: true }).fill(slug);
    await author.getByLabel("Body (Markdown)").fill("## Original draft body");
    await author.getByRole("button", { name: "Save and return to drafts" }).click();
    const draft = author.getByRole("article").filter({ has: author.getByRole("heading", { name: title, exact: true }) });
    await draft.getByRole("button", { name: "Submit for review" }).click();
    await draft.getByText("Review: submitted", { exact: true }).waitFor();

    await admin.getByRole("link", { name: "Reviews", exact: true }).click();
    await admin.setViewportSize({ width: 360, height: 800 });
    const row = admin.getByRole("row").filter({ has: admin.getByRole("link", { name: title, exact: true }) });
    const returnButton = row.getByRole("button", { name: "Return for changes" });
    await returnButton.waitFor();
    const bounds = await returnButton.boundingBox();
    assert.ok(bounds && bounds.x >= 0 && bounds.x + bounds.width <= 360);
    await returnButton.click();
    await row.getByLabel("Review notes").fill("Add the final heading.");
    assert.equal(await row.evaluate((element) => {
      const container = element.closest('[data-slot="table-container"]');
      return container.scrollWidth <= container.clientWidth;
    }), true);
    await row.getByRole("button", { name: "Confirm return" }).click();
    await row.getByText("Add the final heading.", { exact: true }).waitFor();
    await author.reload();
    await draft.getByText("Review: returned", { exact: true }).waitFor();
    await draft.getByRole("link", { name: title, exact: true }).click();
    await author.getByLabel("Body (Markdown)").fill("## Final reviewed body");
    await author.getByRole("button", { name: "Save and return to drafts" }).click();
    await draft.getByRole("button", { name: "Submit for review" }).click();
    await draft.getByText("Review: submitted", { exact: true }).waitFor();

    await admin.reload();
    await row.getByRole("button", { name: "Approve", exact: true }).click();
    const publish = row.getByRole("button", { name: "Publish approved draft" });
    await publish.waitFor();
    assert.equal(await publish.textContent(), "Publish");
    const publishBounds = await publish.boundingBox();
    assert.ok(publishBounds && publishBounds.x >= 0 && publishBounds.x + publishBounds.width <= 360);
    await row.getByRole("link", { name: "Review history" }).click();
    await admin.getByRole("heading", { name: "Review history", exact: true }).waitFor();
    const history = admin.locator("main ol > li");
    await history.filter({ hasText: "Add the final heading." }).waitFor();
    assert.deepEqual(await history.locator("strong").allTextContents(), ["approved", "submitted", "returned", "submitted"]);
    await admin.getByRole("link", { name: "Back to review queue" }).click();
    assert.equal((await reader.goto(publicUrl)).status(), 404);
    await publish.click();
    await publish.waitFor({ state: "hidden" });
    assert.equal((await reader.reload()).status(), 200);
    await reader.getByRole("heading", { name: "Final reviewed body", exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
