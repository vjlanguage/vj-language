import assert from "node:assert/strict";
import test from "node:test";
import { chromium } from "playwright-core";

const origin = new URL(process.env.VJBLOG_BROWSER_URL ?? "http://127.0.0.1:3101");
assert.ok(["127.0.0.1", "localhost"].includes(origin.hostname));

test("blocks password login after three failures from the same IP across accounts", { timeout: 30_000 }, async () => {
  const browser = await chromium.launch({ executablePath: process.env.VJBLOG_BROWSER_EXECUTABLE });
  try {
    const page = await browser.newPage({ locale: "en-US", viewport: { width: 360, height: 800 } });
    await page.goto(new URL("/admin/login", origin).href);
    const login = async (username, password) => {
      await page.getByLabel("Username", { exact: true }).fill(username);
      await page.getByLabel("Password", { exact: true }).fill(password);
      const response = page.waitForResponse((result) =>
        new URL(result.url()).pathname === "/api/auth/login" && result.request().method() === "POST");
      await page.getByRole("button", { name: "Sign in", exact: true }).click();
      return response;
    };
    const admin = process.env.VJBLOG_BROWSER_ADMIN ?? "admin";
    assert.equal((await login(admin, "wrong-password")).status(), 401);
    assert.equal((await login("missing-account", "wrong-password")).status(), 401);
    const third = await login(admin, "wrong-password");
    assert.equal(third.status(), 429);
    assert.equal((await third.json()).error, "login_ip_blocked");
    assert.equal(third.headers()["retry-after"], undefined);
    const blocked = page.getByRole("alert").getByText("Sign-in is blocked for this IP. Contact the site administrator.");
    await blocked.waitFor();

    await page.reload();
    const denied = await login(admin, process.env.VJBLOG_BROWSER_PASSWORD ?? "admin");
    assert.equal(denied.status(), 429);
    assert.equal((await denied.json()).error, "login_ip_blocked");
    await blocked.waitFor();
    assert.equal(new URL(page.url()).pathname, "/admin/login");
  } finally {
    await browser.close();
  }
});
