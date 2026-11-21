import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("redirects former public article and page slugs to the published replacement", { timeout: 45_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US" });
    const reader = await browser.newPage({ locale: "en-US" });
    await admin.goto(new URL("/admin/posts/new", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    for (const collection of ["posts", "pages"]) {
      if (collection === "pages") await admin.goto(new URL("/admin/pages/new", origin).href);
      const marker = Date.now();
      const title = `Permalink fixture ${marker}`;
      const first = `first-${marker}`;
      const replacement = `replacement-${marker}`;
      const field = admin.getByLabel("Slug", { exact: true });
      await admin.getByLabel("Title", { exact: true }).fill(title);
      await field.fill(first);
      await admin.getByLabel("Body (Markdown)").fill("## Stable permalink body");
      await admin.getByLabel("Status", { exact: true }).selectOption("published");
      await admin.getByRole("button", { name: "Publish", exact: true }).click();
      await admin.waitForURL(new RegExp(`/admin/${collection}/[0-9]+$`));

      const oldUrl = new URL(`/${collection}/${first}`, origin).href;
      const newPath = `/${collection}/${replacement}`;
      assert.equal((await reader.goto(oldUrl)).status(), 200);
      await reader.getByRole("heading", { name: title, exact: true }).waitFor();
      await field.fill(replacement);
      await admin.getByRole("button", { name: "Update published content", exact: true }).click();
      await admin.getByText("Changes saved.", { exact: true }).waitFor();

      const redirect = await reader.request.get(oldUrl, { maxRedirects: 0 });
      assert.equal(redirect.status(), 301);
      assert.equal(redirect.headers().location, newPath);
      assert.equal((await reader.goto(oldUrl)).status(), 200);
      await reader.waitForURL(new URL(newPath, origin).href);
      await reader.getByRole("heading", { name: "Stable permalink body" }).waitFor();
      const publicOrigin = process.env.VJBLOG_BROWSER_CANONICAL_ORIGIN;
      if (publicOrigin) {
        assert.equal(await reader.locator('link[rel="canonical"]').getAttribute("href"), new URL(newPath, publicOrigin).href);
      }
    }
  } finally {
    await browser.close();
  }
});
