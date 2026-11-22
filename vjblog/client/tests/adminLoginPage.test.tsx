// @vitest-environment jsdom
import { cleanup, render, screen, waitFor } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type Message = { id: number; type: string; username?: string; password?: string; path?: string };
const loginRequests: Message[] = [];
const sessionRequests: Message[] = [];
let loginSuccess = false;
let browserSession = false;
let sessionFailures = 0;
let loginFailure: { status: number; code: string; message: string } = {
  status: 401, code: "invalid_credentials", message: "Invalid username or password.",
};

class LoginPageWorker extends EventTarget {
  postMessage(message: Message) {
    if (message.type === "login") loginRequests.push(message);
    if (message.type === "session") sessionRequests.push(message);
    let data: Record<string, unknown>;
    if (message.type === "session") {
      if (sessionFailures > 0) {
        sessionFailures -= 1;
        data = { id: message.id, ok: false, error: { status: 503, code: "backend_error", message: "Session service unavailable." } };
      } else data = { id: message.id, ok: true, value: browserSession
        ? { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } }
        : { authenticated: false, user: null } };
    } else if (message.type === "login" && loginSuccess) {
      browserSession = true;
      data = { id: message.id, ok: true, value: { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } } };
    } else if (message.type === "request" && message.path === "/api/v1/admin/preferences/users") {
      data = { id: message.id, ok: true, value: { page_size: "20" } };
    } else if (message.type === "request" && message.path === "/api/v1/admin/preferences/users/columns") {
      data = { id: message.id, ok: true, value: { hidden_columns: "" } };
    } else if (message.type === "request" && message.path?.startsWith("/api/v1/admin/users?")) {
      data = { id: message.id, ok: true, value: {
        items: [{ id: "2", username: "writer", display_name: "Writer", role: "author", is_active: "1", created_at: "2026-11-01 00:00:00" }],
        page: "1", page_size: "20", total_items: "1", total_pages: "1",
      } };
    } else {
      data = { id: message.id, ok: false, error: loginFailure };
    }
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", { data })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  loginRequests.length = 0;
  sessionRequests.length = 0;
  loginSuccess = false;
  browserSession = false;
  sessionFailures = 0;
  loginFailure = { status: 401, code: "invalid_credentials", message: "Invalid username or password." };
  sessionStorage.clear();
});

async function renderLoginPage(state: unknown = null, waitForLoginForm = true) {
  vi.stubGlobal("Worker", LoginPageWorker);
  vi.stubGlobal("fetch", vi.fn(async () => new Response(JSON.stringify({
    site_title: "VJ Blog", site_tagline: "", home_page_slug: "",
  }), { headers: { "Content-Type": "application/json" } })));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({ usr: state, key: "login-test", idx: 0 }, "", "/admin/login");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  if (waitForLoginForm) await screen.findByRole("heading", { name: "Sign in to publish" });
  return user;
}

test("shows the blocked-IP response from the login API", async () => {
  loginFailure = { status: 403, code: "login_ip_blocked", message: "Sign-in is blocked for this IP." };
  const user = await renderLoginPage();
  await user.type(screen.getByLabelText("Username"), "admin");
  await user.type(screen.getByLabelText("Password"), "incorrect");
  await user.click(screen.getByRole("button", { name: "Sign in" }));

  await waitFor(() => expect(loginRequests).toHaveLength(1));
  expect(loginRequests[0]).toMatchObject({ type: "login", username: "admin", password: "incorrect" });
  expect(await screen.findByText("Sign-in is blocked for this IP. Contact the site administrator.")).toBeTruthy();
});

test("retains the protected destination after a rejected sign-in", async () => {
  const user = await renderLoginPage({ returnTo: "/admin/comments?status=pending" });
  await user.type(screen.getByLabelText("Username"), "admin");
  await user.type(screen.getByLabelText("Password"), "wrong");
  await user.click(screen.getByRole("button", { name: "Sign in" }));

  expect(await screen.findByText("Invalid username or password.")).toBeTruthy();
  expect(window.location.pathname).toBe("/admin/login");
});

test("signs in to the requested admin page and restores the session after an app reload", async () => {
  loginSuccess = true;
  const user = await renderLoginPage({ returnTo: "/admin/users" });
  await user.type(screen.getByLabelText("Username"), "admin");
  await user.type(screen.getByLabelText("Password"), "correct password");
  await user.click(screen.getByRole("button", { name: "Sign in" }));

  expect(await screen.findByRole("heading", { name: "Users" })).toBeTruthy();
  expect(await screen.findByRole("row", { name: /writer.*Author/ })).toBeTruthy();
  expect(loginRequests).toHaveLength(1);

  cleanup();
  vi.resetModules();
  window.history.replaceState(null, "", "/admin/users");
  const { default: App } = await import("../src/App");
  render(<App />);

  expect(await screen.findByRole("heading", { name: "Users" })).toBeTruthy();
  expect(await screen.findByRole("row", { name: /writer.*Author/ })).toBeTruthy();
  expect(sessionRequests).toHaveLength(2);
});

test("recovers from an unavailable session check using the retry action", async () => {
  sessionFailures = 1;
  const user = await renderLoginPage(null, false);

  expect(await screen.findByText("Session service unavailable.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Try again" }));

  expect(await screen.findByRole("heading", { name: "Sign in to publish" })).toBeTruthy();
  expect(sessionRequests).toHaveLength(2);
});
