import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname), "Run against a local fixture");

test("shows a localized 404 and returns readers to the article list", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    const main = page.getByRole("main");
    for (const path of ["/missing-browser-route", "/posts/missing-browser-post"]) {
      await page.goto(new URL(path, origin).href);
      await main.getByRole("heading", { name: "That page does not exist.", exact: true }).waitFor();
    }
    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "简体中文", exact: true }).click();
    await page.reload();
    await main.getByRole("heading", { name: "此页面不存在。", exact: true }).waitFor();
    const back = main.getByRole("link", { name: "返回文章列表", exact: true });
    assert.equal(await back.getAttribute("data-slot"), "button");
    await back.click();
    await page.waitForURL(new URL("/posts", origin).href);
    await main.locator("article").first().waitFor();
  } finally {
    await browser.close();
  }
});

test("restores the opened result on page two of search, categories, tags, and monthly archives", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 390, height: 844 } });
    page.setDefaultTimeout(8_000);
    await page.goto(origin.href);
    const nav = page.getByRole("navigation", { name: "Primary navigation" });
    const main = page.getByRole("main");
    const pagination = page.getByRole("navigation", { name: "Pagination", exact: true });
    const openJanuaryArchive = async () => {
      await main.locator('.archive-list a[href="/archive/2000/01"]').click();
      await page.waitForURL(new URL("/archive/2000/01", origin).href);
      await main.getByRole("heading", { name: /2000/ }).waitFor();
    };
    const roundTrip = async () => {
      await pagination.getByRole("link", { name: "Next", exact: true }).click();
      await pagination.getByLabel(/^Page 2 of /).waitFor();
      const resultsUrl = page.url();
      assert.equal(new URL(resultsUrl).searchParams.get("page"), "2");
      const title = await main.locator("article h2").last().innerText();
      const result = main.getByRole("link", { name: title, exact: true });
      await result.click();
      await main.getByRole("heading", { name: title, exact: true }).waitFor();
      await main.getByRole("link", { name: /Back to results/ }).click();
      await page.waitForURL(resultsUrl);
      await pagination.getByLabel(/^Page 2 of /).waitFor();
      await page.waitForFunction((link) => {
        const bounds = link.getBoundingClientRect();
        return link === document.activeElement && bounds.top >= 0 && bounds.bottom <= window.innerHeight;
      }, await result.elementHandle(), { timeout: 8_000 });
    };

    for (const [label, directory, term] of [
      ["Categories", "/categories", "Browser discovery category"],
      ["Tags", "/tags", "Browser discovery tag"],
    ]) {
      await nav.getByRole("link", { name: label, exact: true }).click();
      await main.getByRole("link", { name: term, exact: true }).click();
      await main.getByRole("heading", { name: term, exact: true }).waitFor();
      await roundTrip();
      assert.equal(await main.getByRole("link", { name: "Scheduled Example", exact: true }).count(), 0);
      await main.getByRole("link", { name: new RegExp(label) }).click();
      await page.waitForURL(new URL(directory, origin).href);
    }

    await nav.getByRole("link", { name: "Archive", exact: true }).click();
    await openJanuaryArchive();
    await roundTrip();
    await main.getByRole("link", { name: /Full archive/ }).click();
    await main.getByRole("heading", { name: "Browse by date", exact: true }).waitFor();

    await page.goto(new URL("/search?q=Pagination+sample&kind=post", origin).href);
    await roundTrip();
    const search = new URL(page.url()).searchParams;
    assert.equal(search.get("q"), "Pagination sample");
    assert.equal(search.get("kind"), "post");

    await page.getByRole("button", { name: "Language", exact: true }).click();
    await page.getByRole("menuitemradio", { name: "Français", exact: true }).click();
    await main.getByRole("heading", { name: "Rechercher sur le site", exact: true }).waitFor();
    const queryField = main.getByRole("searchbox", { name: "Rechercher des articles et des pages", exact: true });
    const type = main.getByRole("combobox", { name: "Type de contenu", exact: true });
    assert.equal(await queryField.inputValue(), "Pagination sample");
    assert.equal(await type.inputValue(), "post");
    assert.equal(new URL(page.url()).searchParams.get("page"), "2");
    await main.getByText("Résultats pour « Pagination sample »", { exact: true }).waitFor();
    await type.selectOption("page");
    await main.getByRole("button", { name: "Rechercher", exact: true }).click();
    await main.getByText("Aucun contenu correspondant.", { exact: true }).waitFor();
    assert.equal(new URL(page.url()).searchParams.get("kind"), "page");
    assert.equal(new URL(page.url()).searchParams.has("page"), false);

    const frenchNav = page.getByRole("navigation", { name: "Navigation principale", exact: true });
    for (const [label, term] of [
      ["Catégories", "Browser discovery category"],
      ["Étiquettes", "Browser discovery tag"],
    ]) {
      await frenchNav.getByRole("link", { name: label, exact: true }).click();
      await main.getByRole("heading", { name: label, exact: true }).waitFor();
      const card = main.getByRole("article").filter({ hasText: term });
      await card.getByText(/^Articles publics : /).waitFor();
      await card.getByRole("link", { name: term, exact: true }).click();
      await main.getByRole("heading", { name: term, exact: true }).waitFor();
      await main.getByRole("link", { name: label, exact: true }).click();
    }
    await frenchNav.getByRole("link", { name: "Archives", exact: true }).click();
    await main.getByRole("heading", { name: "Parcourir par date", exact: true }).waitFor();
    await openJanuaryArchive();
    await main.getByRole("link", { name: "Toutes les archives", exact: true }).click();
    await main.getByRole("heading", { name: "Parcourir par date", exact: true }).waitFor();
  } finally {
    await browser.close();
  }
});
