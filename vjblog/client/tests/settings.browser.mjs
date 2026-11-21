import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("keeps settings preview private until publishing and persists the published title", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US" });
    const reader = await browser.newPage({ locale: "en-US" });
    await admin.goto(new URL("/admin/settings", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();

    const input = admin.getByLabel("Site title", { exact: true });
    const original = await input.inputValue();
    const title = `Browser blog ${Date.now()}`;
    await input.fill(title);
    await admin.getByRole("button", { name: "Preview homepage" }).click();
    const preview = admin.getByRole("region", { name: "Unpublished homepage preview" });
    await preview.getByText(title, { exact: true }).first().waitFor();
    await reader.goto(origin.href);
    await reader.getByRole("banner").getByRole("link", { name: original, exact: true }).waitFor();

    await admin.getByRole("button", { name: "Discard unpublished changes" }).click();
    assert.equal(await input.inputValue(), original);
    await input.fill(title);
    await admin.getByRole("button", { name: "Publish settings" }).click();
    await admin.getByText("Settings saved.", { exact: true }).waitFor();
    await reader.reload();
    await reader.getByRole("banner").getByRole("link", { name: title, exact: true }).waitFor();
    await admin.reload();
    assert.equal(await input.inputValue(), title);
  } finally {
    await browser.close();
  }
});
