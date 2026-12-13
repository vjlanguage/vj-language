import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("follows article body pages and outline anchors without losing the selected page", { timeout: 30_000 }, async (testContext) => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US" });
    const reader = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    admin.setDefaultTimeout(8_000);
    reader.setDefaultTimeout(8_000);
    await admin.goto(new URL("/admin/posts/new", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    const slug = `body-pages-${Date.now()}`;
    const body = admin.getByLabel("Body (Markdown)");
    if (await body.isDisabled()) {
      testContext.diagnostic(`Editor status: ${await admin.locator('[data-testid="admin-post-editor"]').innerText()}`);
    }
    await admin.getByLabel("Title", { exact: true }).fill("Browser article with numbered pages");
    await admin.getByLabel("Slug", { exact: true }).fill(slug);
    await body.fill("## First section\n\nFirst page text.");
    await body.press("End");
    await admin.getByRole("button", { name: "Insert page break" }).click();
    const withBreak = await body.inputValue();
    assert.equal(withBreak, "## First section\n\nFirst page text.\n\n[[page-break]]\n\n");
    const paragraphs = "A paragraph of article content. ".repeat(80);
    const markdown = `${withBreak}## Second section\n\nSecond page text.\n\n${paragraphs}\n\n### Detail heading\n\n${paragraphs}`;
    await body.fill(markdown);
    assert.equal(await body.inputValue(), markdown);
    await admin.getByLabel("Status", { exact: true }).selectOption("published");
    await admin.getByRole("button", { name: "Publish", exact: true }).click();
    await admin.waitForURL(/\/admin\/posts\/\d+$/);

    const url = new URL(`/posts/${slug}`, origin);
    await reader.goto(url.href);
    await reader.getByRole("heading", { name: "First section", exact: true }).waitFor();
    assert.equal(await reader.getByText("Second page text.", { exact: true }).count(), 0);
    const pagination = reader.getByRole("navigation", { name: "Content pages" });
    await pagination.getByRole("link", { name: "Next", exact: true }).click();
    try {
      await reader.getByRole("heading", { name: "Second section", exact: true }).waitFor();
    } catch (error) {
      testContext.diagnostic(`Reader URL: ${reader.url()}`);
      testContext.diagnostic((await reader.locator("main").innerText()).slice(0, 500));
      throw error;
    }
    assert.equal(new URL(reader.url()).searchParams.get("body_page"), "2");
    assert.equal(await reader.getByText("First page text.", { exact: true }).count(), 0);
    const heading = reader.getByRole("heading", { name: "Detail heading", exact: true });
    const anchorId = await heading.getAttribute("id");
    assert.ok(anchorId);
    await reader.getByRole("navigation", { name: "Article outline" }).getByRole("link", { name: "Detail heading" }).click();
    await reader.waitForURL((current) => current.hash === `#${encodeURIComponent(anchorId)}`);
    const directReader = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    const assertAnchorVisible = async (page) => {
      const target = page.getByRole("heading", { name: "Detail heading", exact: true });
      await page.waitForFunction((element) => {
        const bounds = element.getBoundingClientRect();
        return bounds.top >= 0 && bounds.bottom <= window.innerHeight;
      }, await target.elementHandle(), { timeout: 8_000 });
      assert.equal(new URL(page.url()).searchParams.get("body_page"), "2");
    };
    await assertAnchorVisible(reader);
    await reader.reload();
    await assertAnchorVisible(reader);
    await directReader.goto(reader.url());
    await assertAnchorVisible(directReader);
    await pagination.getByRole("link", { name: "Previous", exact: true }).click();
    await reader.getByRole("heading", { name: "First section", exact: true }).waitFor();
    assert.equal(new URL(reader.url()).searchParams.has("body_page"), false);

    await reader.getByRole("button", { name: "Language", exact: true }).click();
    await reader.getByRole("menuitemradio", { name: "Español", exact: true }).click();
    url.searchParams.set("body_page", "99");
    assert.equal((await reader.goto(url.href)).status(), 404);
    await reader.getByRole("heading", { name: "Esa página no existe.", exact: true }).waitFor();
    const back = reader.getByRole("link", { name: "Volver a los artículos", exact: true });
    assert.equal(await back.evaluate((link) => {
      const swatch = document.createElement("span");
      swatch.style.color = "var(--primary-foreground)";
      link.append(swatch);
      const matches = getComputedStyle(link).color === getComputedStyle(swatch).color;
      swatch.remove();
      return matches;
    }), true);
    await back.click();
    await reader.waitForURL(new URL("/posts", origin).href);
  } finally {
    await browser.close();
  }
});

test("a published multilingual outline targets the selected heading across viewport sizes and history", { timeout: 60_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const admin = await browser.newPage({ locale: "en-US" });
    admin.setDefaultTimeout(8_000);
    await admin.goto(new URL("/admin/posts/new", origin).href);
    await admin.getByLabel("Username").fill(process.env.VJBLOG_BROWSER_ADMIN ?? "admin");
    await admin.getByLabel("Password").fill(process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    await admin.getByRole("button", { name: "Sign in", exact: true }).click();
    const slug = `article-outline-${Date.now()}`;
    const titles = ["开头", "详情", "Section 2", "Comments", "摘要", "摘要"];
    const paragraph = "Some text to separate these headings. ".repeat(70);
    const markdown = titles.map((title, index) => `${index % 2 ? "###" : "##"} ${title}\n\n${paragraph}`).join("\n\n");
    await admin.getByLabel("Title", { exact: true }).fill("Article outline coverage");
    await admin.getByLabel("Slug", { exact: true }).fill(slug);
    await admin.getByLabel("Body (Markdown)").fill(markdown);
    await admin.getByLabel("Status", { exact: true }).selectOption("published");
    await admin.getByRole("button", { name: "Publish", exact: true }).click();
    await admin.waitForURL(/\/admin\/posts\/\d+$/);

    for (const width of [1280, 360]) {
      const reader = await browser.newPage({ locale: "en-US", viewport: { width, height: 780 } });
      reader.setDefaultTimeout(8_000);
      await reader.goto(new URL(`/posts/${slug}?ref=mail`, origin).href);
      const links = reader.getByRole("navigation", { name: "Article outline" }).getByRole("link");
      await links.first().waitFor();
      assert.deepEqual(await links.allTextContents(), titles);
      const hrefs = await links.evaluateAll(items => items.map(link => link.href));
      assert.equal(new Set(hrefs).size, titles.length);
      assert.ok(hrefs.every(href => new URL(href).search === "?ref=mail" && new URL(href).hash !== "#comments"));
      const assertTarget = async index => {
        await reader.waitForURL(hrefs[index]);
        await reader.waitForFunction(i => {
          const heading = document.querySelectorAll("#content-body h2, #content-body h3")[i];
          if (!heading || document.getElementById(decodeURIComponent(location.hash.slice(1))) !== heading) return false;
          const { top, bottom } = heading.getBoundingClientRect();
          return top >= 0 && top < 48 && bottom <= innerHeight;
        }, index);
      };
      for (const index of titles.keys()) {
        await links.nth(index).click();
        await assertTarget(index);
      }
      await reader.goBack();
      await assertTarget(titles.length - 2);
      await reader.goForward();
      await assertTarget(titles.length - 1);
      await reader.reload();
      await assertTarget(titles.length - 1);
      await links.last().click();
      await assertTarget(titles.length - 1);
      await reader.close();
    }
  } finally {
    await browser.close();
  }
});
