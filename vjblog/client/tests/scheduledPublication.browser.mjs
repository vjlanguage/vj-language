import assert from "node:assert/strict";
import test from "node:test";
import { setTimeout as delay } from "node:timers/promises";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

async function chooseDate(page, field, value) {
  await field.click();
  const calendar = page.locator('[data-slot="popover-content"]').last();
  const [year, month, day] = value.split("-");
  await calendar.getByLabel("Choose the Year").selectOption(year);
  await calendar.getByLabel("Choose the Month").selectOption(String(Number(month) - 1));
  await calendar.locator(`[data-day="${Number(month)}/${Number(day)}/${year}"]`).click();
}

async function chooseTime(page, field, value) {
  await field.selectOption(value);
}

test("schedules a post and records the due publication without publishing it twice", { timeout: 120_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US", timezoneId: "Asia/Singapore", viewport: { width: 390, height: 844 } });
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
    const due = Date.now() + 60_000;
    const singaporeLocalTime = new Date(due + 8 * 60 * 60 * 1000).toISOString().slice(0, 19);
    const publishTime = admin.getByLabel("Publish time (Asia/Singapore)");
    await publishTime.waitFor();
    const dateBounds = await publishTime.boundingBox();
    assert.ok(dateBounds && dateBounds.x >= 0 && dateBounds.x + dateBounds.width <= 390);
    const [publishDate, publishClock] = singaporeLocalTime.split("T");
    const [publishHour, publishMinute] = publishClock.split(":");
    await chooseDate(admin, publishTime.locator("#post-publish-time-date"), publishDate);
    await chooseTime(admin, publishTime.locator("#post-publish-time-hour"), publishHour);
    await chooseTime(admin, publishTime.locator("#post-publish-time-minute"), publishMinute);
    await admin.getByRole("button", { name: "Schedule publication", exact: true }).click();
    await admin.waitForURL(/\/admin\/posts\/\d+$/);
    assert.equal((await reader.goto(publicUrl)).status(), 404);

    await admin.getByRole("button", { name: "Admin sections", exact: true }).click();
    await admin.getByRole("dialog", { name: "Admin sections" }).getByRole("link", { name: "Publication runs", exact: true }).click();
    const run = admin.getByRole("button", { name: "Run due publication", exact: true });
    await run.waitFor();
    await admin.setViewportSize({ width: 320, height: 844 });
    const runBounds = await run.boundingBox();
    const headingBounds = await admin.getByRole("heading", { name: "Publication runs", exact: true }).boundingBox();
    assert.ok(runBounds && headingBounds && runBounds.y >= headingBounds.y + headingBounds.height);
    assert.ok(runBounds.x >= 0 && runBounds.x + runBounds.width <= 320);
    await admin.setViewportSize({ width: 390, height: 844 });
    // Wait for the scheduled boundary on the real backend clock.
    await delay(Math.max(0, due + 250 - Date.now()));
    await run.click();
    await admin.getByText("Published 1 scheduled posts.", { exact: true }).waitFor();
    assert.equal((await reader.reload()).status(), 200);
    await reader.getByRole("heading", { name: "Scheduled browser body", exact: true }).waitFor();
    const runs = admin.getByRole("table", { name: "Recorded publication runs" });
    const rows = runs.getByRole("row").filter({ has: admin.getByRole("cell", { name: /^Succeeded/ }) });
    await rows.filter({ has: admin.getByRole("cell", { name: "1", exact: true }) }).waitFor();
    await run.click();
    await admin.getByText("No scheduled posts are due.", { exact: true }).first().waitFor();
    await rows.filter({ has: admin.getByRole("cell", { name: "0", exact: true }) }).waitFor();

    await admin.getByRole("combobox", { name: "Result", exact: true }).selectOption("error");
    await admin.getByRole("button", { name: "Filter", exact: true }).click();
    await admin.getByText("No publication runs found.", { exact: true }).waitFor();
    await admin.getByRole("button", { name: "Language", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await admin.getByText("没有发布记录。", { exact: true }).waitFor();
    assert.equal(await admin.getByRole("combobox", { name: "结果", exact: true }).inputValue(), "error");
    await admin.getByRole("button", { name: "运行到期发布", exact: true }).click();
    await admin.getByText("没有到期的定时文章。", { exact: true }).waitFor();
    await admin.getByRole("combobox", { name: "结果", exact: true }).selectOption("ok");
    await admin.getByRole("button", { name: "筛选", exact: true }).click();
    const localizedRuns = admin.getByRole("table", { name: "发布运行记录" });
    await localizedRuns.getByRole("cell", { name: "没有到期的定时文章。", exact: true }).first().waitFor();
    await admin.getByRole("button", { name: "语言", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "English", exact: true }).click();
    await admin.getByText("No scheduled posts are due.", { exact: true }).first().waitFor();

    await admin.getByRole("button", { name: "Admin sections", exact: true }).click();
    await admin.getByRole("dialog", { name: "Admin sections" }).getByRole("link", { name: "Activity", exact: true }).click();
    await admin.getByRole("combobox", { name: "Resulting status", exact: true }).selectOption("published");
    await admin.getByRole("button", { name: "Filter", exact: true }).click();
    await admin.waitForURL((url) => url.searchParams.get("status") === "published");
    await admin.reload();
    const activity = admin.getByRole("row").filter({ hasText: title });
    await activity.getByText("Scheduled → Published", { exact: true }).waitFor();
    await admin.getByRole("button", { name: "Language", exact: true }).click();
    await admin.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await admin.getByRole("heading", { name: "发布活动", exact: true }).waitFor();
    const resultingStatus = admin.getByRole("combobox", { name: "变更后状态" });
    assert.equal(await resultingStatus.inputValue(), "published");
    assert.equal(await resultingStatus.locator('option[value=""]').count(), 1);
    await activity.getByText("定时发布 → 已发布", { exact: true }).waitFor();
    const activityTable = admin.getByRole("table", { name: "发布状态变更记录" });
    assert.equal(await activityTable.evaluate((element) => {
      const container = element.closest('[data-slot="table-container"]');
      return container.scrollWidth <= container.clientWidth;
    }), true);

    const login = await reader.request.post(new URL("/api/auth/login", origin).href, { data: {
      username: process.env.VJBLOG_BROWSER_ADMIN ?? "admin",
      password: process.env.VJBLOG_BROWSER_PASSWORD ?? "admin",
    } });
    assert.equal(login.status(), 200);
    const { access_token: token } = await login.json();
    for (let index = 1; index <= 20; index++) {
      const created = await reader.request.post(new URL("/api/v1/admin/posts", origin).href, {
        headers: { Authorization: `Bearer ${token}` },
        data: { title: `${title} result ${index}`, slug: `${slug}-result-${index}`, status: "published", body_source: "Activity pagination fixture" },
      });
      assert.equal(created.status(), 201);
    }
    await admin.getByRole("searchbox", { name: "搜索", exact: true }).fill(title);
    await admin.getByRole("button", { name: "筛选", exact: true }).click();
    const pageRows = activityTable.getByRole("row").filter({ has: admin.getByRole("cell") });
    await activityTable.waitFor();
    await admin.getByText("共 21 条结果", { exact: true }).waitFor();
    assert.equal(await pageRows.count(), 20);
    await admin.getByRole("link", { name: "下一页", exact: true }).click();
    await admin.waitForURL((url) => url.searchParams.get("page") === "2");
    await activity.getByText("定时发布 → 已发布", { exact: true }).waitFor();
    assert.equal(await pageRows.count(), 1);
    assert.equal(await resultingStatus.inputValue(), "published");
    assert.equal(await admin.getByRole("searchbox", { name: "搜索", exact: true }).inputValue(), title);
    await admin.reload();
    await activity.getByText("定时发布 → 已发布", { exact: true }).waitFor();
    assert.equal(await pageRows.count(), 1);
  } finally {
    await browser.close();
  }
});
