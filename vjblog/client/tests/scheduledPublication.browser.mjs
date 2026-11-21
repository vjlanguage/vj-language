import assert from "node:assert/strict";
import test from "node:test";
import { setTimeout as delay } from "node:timers/promises";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("schedules a post and records the due publication without publishing it twice", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US", timezoneId: "Asia/Singapore" });
    const reader = await browser.newPage({ locale: "en-US" });
    await admin.goto(new URL("/admin/posts/new", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();

    const marker = Date.now();
    const title = `Scheduled browser post ${marker}`;
    const slug = `scheduled-browser-${marker}`;
    const publicUrl = new URL(`/posts/${slug}`, origin).href;
    await admin.getByLabel("Title", { exact: true }).fill(title);
    await admin.getByLabel("Slug", { exact: true }).fill(slug);
    await admin.getByLabel("Body (Markdown)").fill("## Scheduled browser body");
    await admin.getByLabel("Status", { exact: true }).selectOption("scheduled");
    const due = Date.now() + 8000;
    const singaporeLocalTime = new Date(due + 8 * 60 * 60 * 1000).toISOString().slice(0, 19);
    await admin.getByLabel("Publish time (Asia/Singapore)").fill(singaporeLocalTime);
    await admin.getByRole("button", { name: "Schedule publication", exact: true }).click();
    await admin.waitForURL(/\/admin\/posts\/\d+$/);
    assert.equal((await reader.goto(publicUrl)).status(), 404);

    await admin.getByRole("link", { name: "Publication runs", exact: true }).click();
    const run = admin.getByRole("button", { name: "Run due publication", exact: true });
    await run.waitFor();
    // Wait for the scheduled boundary on the real backend clock.
    await delay(Math.max(0, due + 250 - Date.now()));
    await run.click();
    await admin.getByText("Published 1 scheduled posts.", { exact: true }).waitFor();
    assert.equal((await reader.reload()).status(), 200);
    await reader.getByRole("heading", { name: "Scheduled browser body", exact: true }).waitFor();
    const rows = admin.getByRole("row").filter({ has: admin.getByRole("cell", { name: "Succeeded", exact: true }) });
    await rows.filter({ has: admin.getByRole("cell", { name: "1", exact: true }) }).waitFor();
    await run.click();
    await admin.getByText("No scheduled posts are due.", { exact: true }).waitFor();
    await rows.filter({ has: admin.getByRole("cell", { name: "0", exact: true }) }).waitFor();

    await admin.getByRole("link", { name: "Activity", exact: true }).click();
    const activity = admin.getByRole("row").filter({ hasText: title }).filter({
      has: admin.getByRole("cell", { name: "published", exact: true }),
    });
    await activity.getByRole("cell", { name: "scheduled", exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
