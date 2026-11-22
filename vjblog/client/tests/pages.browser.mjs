import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("publishes a page in public navigation, trashes it, and restores it", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US" });
    const reader = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 780 } });
    await admin.goto(new URL("/admin/pages/new", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    const marker = Date.now();
    const title = `Browser page ${marker}`;
    const slug = `browser-page-${marker}`;
    const navigationLabel = `Browser menu ${marker}`;
    await admin.getByLabel("Title", { exact: true }).fill(title);
    await admin.getByLabel("Slug", { exact: true }).fill(slug);
    const longHeading = "MobileHeading".repeat(8);
    await admin.getByLabel("Body (Markdown)").fill(`## ${longHeading}`);
    await admin.getByLabel("Status", { exact: true }).selectOption("published");
    await admin.getByLabel("Show in navigation", { exact: true }).check();
    await admin.getByLabel("Navigation label", { exact: true }).fill(navigationLabel);
    await admin.getByRole("button", { name: "Publish", exact: true }).click();
    await admin.waitForURL(/\/admin\/pages\/\d+$/);

    const pageUrl = new URL(`/pages/${slug}`, origin);
    await reader.goto(origin.href);
    await reader.getByRole("navigation", { name: "Primary navigation" }).getByRole("link", { name: navigationLabel }).click();
    await reader.waitForURL(pageUrl.href);
    const bodyHeading = reader.getByRole("heading", { name: longHeading, exact: true });
    await bodyHeading.waitFor();
    assert.equal(await bodyHeading.evaluate((heading) => heading.scrollWidth <= heading.clientWidth), true);

    await admin.goto(new URL("/admin/pages", origin).href);
    const row = admin.getByRole("row").filter({ hasText: title });
    await admin.setViewportSize({ width: 360, height: 800 });
    const actions = row.getByRole("button", { name: `More actions for ${title}`, exact: true });
    await actions.waitFor();
    const bounds = await actions.boundingBox();
    assert.ok(bounds && bounds.x >= 0 && bounds.x + bounds.width <= 360);
    await actions.click();
    const confirmation = admin.getByRole("alertdialog", { name: "Move page to Trash?" });
    await admin.getByRole("menuitem", { name: "Move to Trash", exact: true }).click();
    const cancel = confirmation.getByRole("button", { name: "Cancel", exact: true });
    const confirm = confirmation.getByRole("button", { name: "Move to Trash", exact: true });
    const [cancelColor, confirmColor] = await Promise.all([
      cancel.evaluate((element) => getComputedStyle(element).color),
      confirm.evaluate((element) => getComputedStyle(element).color),
    ]);
    assert.notEqual(cancelColor, confirmColor);
    await cancel.click();
    await confirmation.waitFor({ state: "hidden" });
    assert.equal(await row.isVisible(), true);
    await admin.waitForFunction((title) => document.activeElement?.getAttribute("aria-label") === `More actions for ${title}`, title);
    await actions.press("Enter");
    const menu = admin.getByRole("menu", { name: `More actions for ${title}`, exact: true });
    await menu.getByRole("menuitem", { name: "Move to Trash", exact: true }).click();
    await confirmation.getByRole("button", { name: "Move to Trash", exact: true }).click();
    await row.waitFor({ state: "detached" });
    assert.equal((await reader.reload()).status(), 404);
    await reader.getByRole("heading", { name: "That page does not exist." }).waitFor();

    await admin.getByRole("navigation", { name: "Publication status" }).getByRole("link", { name: /^Trash/ }).click();
    await row.getByRole("button", { name: "Recover", exact: true }).click();
    await row.waitFor({ state: "detached" });
    assert.equal((await reader.reload()).status(), 200);
    await reader.getByRole("heading", { name: title, exact: true }).waitFor();
    await reader.getByRole("navigation", { name: "Primary navigation" }).getByRole("link", { name: navigationLabel }).waitFor();

    await admin.goto(new URL("/admin/pages", origin).href);
    await row.getByRole("checkbox").check();
    await admin.getByRole("combobox", { name: /Change status/ }).selectOption("draft");
    await admin.getByRole("button", { name: "Apply status", exact: true }).click();
    await admin.getByRole("alertdialog", { name: "Change publication status?" }).getByRole("button", { name: "Change status" }).click();
    await admin.getByText("1 of 1 pages updated.", { exact: true }).waitFor();
    await row.getByText("Draft", { exact: true }).filter({ visible: true }).waitFor();
    await row.getByRole("checkbox").check();
    await admin.getByRole("button", { name: "Move selected to Trash", exact: true }).click();
    const batchConfirmation = admin.getByRole("alertdialog", { name: "Move selected pages to Trash?" });
    await batchConfirmation.getByRole("button", { name: "Move to Trash", exact: true }).click();
    await row.waitFor({ state: "detached" });
    await admin.getByRole("navigation", { name: "Publication status" }).getByRole("link", { name: /^Trash/ }).click();
    await actions.click();
    await admin.getByRole("menuitem", { name: "Delete permanently", exact: true }).click();
    const permanentConfirmation = admin.getByRole("alertdialog", { name: "Delete page permanently?" });
    await permanentConfirmation.getByRole("button", { name: "Delete permanently", exact: true }).click();
    await row.waitFor({ state: "detached" });
    await admin.reload();
    await admin.getByText("No pages found.", { exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});

test("preserves a nested page parent while saving with the parent picker closed", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US", viewport: { width: 390, height: 844 } });
    const reader = await browser.newPage({ locale: "en-US" });
    const name = "Navigation child fixture";
    await admin.goto(new URL("/admin/pages", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    await admin.getByRole("row").filter({ hasText: name }).getByRole("button", { name: `More actions for ${name}` }).click();
    await admin.getByRole("menuitem", { name: "Edit navigation" }).click();
    const form = admin.getByRole("form", { name: `Navigation for ${name}` });
    assert.equal(await form.getByRole("button", { name: "Parent menu · browser-nav-parent" }).getAttribute("aria-expanded"), "false");
    await form.getByLabel("Navigation label", { exact: true }).fill("Updated nested link");
    await form.getByRole("button", { name: "Save navigation", exact: true }).click();
    await form.waitFor({ state: "detached" });

    await reader.goto(origin.href);
    const navigation = reader.getByRole("navigation", { name: "Primary navigation" });
    const trigger = navigation.getByRole("button", { name: "Navigation parent fixture", exact: true });
    await trigger.click();
    const nestedLink = navigation.getByRole("link", { name: "Updated nested link", exact: true });
    await nestedLink.waitFor();
    await nestedLink.press("Escape");
    await nestedLink.waitFor({ state: "hidden" });
    assert.equal(await trigger.evaluate((element) => element === document.activeElement), true);
    await trigger.click();
    await nestedLink.click();
    await reader.waitForURL(new URL("/pages/browser-nav-child", origin).href);
    await reader.getByRole("heading", { name, exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
