import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("filters posts, reopens a page, and persists the admin page-size preference", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US" });
    await page.goto(new URL("/admin/posts", origin).href);
    await page.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await page.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await page.getByRole("button", { name: "Sign in" }).click();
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
  } finally {
    await browser.close();
  }
});
