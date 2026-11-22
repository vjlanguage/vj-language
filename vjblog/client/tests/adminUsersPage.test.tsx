// @vitest-environment jsdom
import { cleanup, fireEvent, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };
const roleRequests: WorkerMessage[] = [];
const createRequests: WorkerMessage[] = [];
const passwordRequests: WorkerMessage[] = [];
const activeRequests: WorkerMessage[] = [];
const usersListRequests: WorkerMessage[] = [];
let sessionRole: "admin" | "editor" = "admin";
let memberRole = "author";
let memberActive = "1";
let activeFailure: { status: number; code: string; message: string } | null = null;
let roleFailure: { status: number; code: string; message: string } | null = null;
let createFailure: { status: number; code: string; message: string } | null = null;
let createdAccount: { id: string; username: string; display_name: string; role: string; is_active: string; created_at: string } | null = null;

class UsersApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    let error: { status: number; code: string; message: string } | null = null;
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: sessionRole, display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/preferences/users") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/users/2/role") {
      roleRequests.push(message);
      if (roleFailure) error = roleFailure;
      else {
        memberRole = (message.body as { role: string }).role;
        value = {};
      }
    } else if (message.path === "/api/v1/admin/users" && message.method === "POST") {
      createRequests.push(message);
      if (createFailure) error = createFailure;
      else {
        const input = message.body as { username: string; display_name: string; role: string };
        createdAccount = { id: "3", ...input, is_active: "1", created_at: "2026-11-22 00:00:00" };
        value = {};
      }
    } else if (message.path === "/api/v1/admin/users/2/password") {
      passwordRequests.push(message);
      value = {};
    } else if (message.path === "/api/v1/admin/users/2/active") {
      activeRequests.push(message);
      if (activeFailure) error = activeFailure;
      else {
        memberActive = (message.body as { is_active: string }).is_active;
        value = {};
      }
    } else if (message.path?.startsWith("/api/v1/admin/users?")) {
      usersListRequests.push(message);
      value = {
        items: [
          { id: "2", username: "writer", display_name: "Writer", role: memberRole,
            is_active: memberActive, created_at: "2026-11-01 00:00:00" },
          ...(createdAccount ? [createdAccount] : []),
        ],
        page: "1", page_size: "20", total_items: createdAccount ? "2" : "1", total_pages: "1",
      };
    }
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
      data: error ? { id: message.id, ok: false, error } : { id: message.id, ok: true, value },
    })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  roleRequests.length = 0;
  createRequests.length = 0;
  passwordRequests.length = 0;
  activeRequests.length = 0;
  usersListRequests.length = 0;
  sessionRole = "admin";
  memberRole = "author";
  memberActive = "1";
  activeFailure = null;
  roleFailure = null;
  createFailure = null;
  createdAccount = null;
});

test("confirms a role change, sends the prior role, and refreshes the account row", async () => {
  vi.stubGlobal("Worker", UsersApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/users");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  expect(await screen.findByRole("heading", { name: "Users" })).toBeTruthy();
  expect(await screen.findByRole("row", { name: /writer.*Author/ })).toBeTruthy();
  await user.selectOptions(screen.getByRole("combobox", { name: "Role for writer" }), "editor");
  await user.click(screen.getByRole("button", { name: "Save role" }));
  expect(screen.getByRole("alertdialog").textContent).toContain("Change writer to Editor");
  await user.click(screen.getByRole("button", { name: "Change role" }));

  await waitFor(() => expect(roleRequests).toHaveLength(1));
  expect(roleRequests[0]).toMatchObject({
    type: "request",
    path: "/api/v1/admin/users/2/role",
    method: "PATCH",
    body: { role: "editor", expected_role: "author" },
  });
  expect(await screen.findByText("Account role changed. Existing sessions were revoked.")).toBeTruthy();
  expect(await screen.findByRole("row", { name: /writer.*Editor/ })).toBeTruthy();
});

test("keeps the previous account role and reports a failed role change", async () => {
  roleFailure = { status: 503, code: "service_unavailable", message: "Account service unavailable." };
  vi.stubGlobal("Worker", UsersApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/users");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  const row = await screen.findByRole("row", { name: /writer.*Author/ });
  await user.selectOptions(within(row).getByRole("combobox", { name: "Role for writer" }), "editor");
  await user.click(within(row).getByRole("button", { name: "Save role" }));
  await user.click(screen.getByRole("button", { name: "Change role" }));

  expect(await screen.findByText("Account service unavailable.")).toBeTruthy();
  expect(roleRequests).toHaveLength(1);
  expect(within(row).getAllByText("Author", { exact: true })).toHaveLength(2);
});

test("creates an account with a bcrypt password hash and refreshes the list", async () => {
  vi.stubGlobal("Worker", UsersApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/users");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await screen.findByRole("heading", { name: "Users" });
  await user.click(screen.getAllByRole("button", { name: "Create account" })[0]);
  const form = screen.getByRole("form", { name: "Create account" });
  await user.type(within(form).getByLabelText("Username"), "reviewer");
  await user.type(within(form).getByLabelText("Display name"), "Review Editor");
  await user.selectOptions(within(form).getByRole("combobox"), "editor");
  await user.type(within(form).getByLabelText("Initial password"), "a long secure pass");
  await user.click(within(form).getByRole("button", { name: "Create account" }));

  await waitFor(() => expect(createRequests).toHaveLength(1));
  const body = createRequests[0].body as { username: string; display_name: string; role: string; password_hash: string };
  expect(body).toMatchObject({ username: "reviewer", display_name: "Review Editor", role: "editor" });
  expect(body.password_hash).toMatch(/^\$2[aby]\$12\$/);
  expect(body.password_hash).not.toBe("a long secure pass");
  expect(await screen.findByText("Account created.")).toBeTruthy();
  expect(await screen.findByRole("row", { name: /reviewer.*Review Editor/ })).toBeTruthy();
});

test("keeps account form values after the server rejects account creation", async () => {
  createFailure = { status: 409, code: "username_taken", message: "Username is already taken." };
  vi.stubGlobal("Worker", UsersApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/users");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await screen.findByRole("heading", { name: "Users" });
  await user.click(screen.getAllByRole("button", { name: "Create account" })[0]);
  const form = screen.getByRole("form", { name: "Create account" });
  await user.type(within(form).getByLabelText("Username"), "writer");
  await user.type(within(form).getByLabelText("Display name"), "Writer Two");
  await user.type(within(form).getByLabelText("Initial password"), "a long secure pass");
  await user.click(within(form).getByRole("button", { name: "Create account" }));

  expect(await screen.findByText("Username is already taken.")).toBeTruthy();
  expect((within(form).getByLabelText("Username") as HTMLInputElement).value).toBe("writer");
  expect((within(form).getByLabelText("Display name") as HTMLInputElement).value).toBe("Writer Two");
  expect((within(form).getByLabelText("Initial password") as HTMLInputElement).value).toBe("a long secure pass");
  expect(screen.queryByRole("row", { name: /writer.*Writer Two/ })).toBeNull();
  expect(createRequests).toHaveLength(1);
});

test("rejects a short password before sending an account creation request", async () => {
  vi.stubGlobal("Worker", UsersApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/users");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await screen.findByRole("heading", { name: "Users" });
  await user.click(screen.getAllByRole("button", { name: "Create account" })[0]);
  const form = screen.getByRole("form", { name: "Create account" });
  await user.type(within(form).getByLabelText("Username"), "reviewer");
  await user.type(within(form).getByLabelText("Initial password"), "short");
  fireEvent.submit(form);

  expect(await screen.findByText("Use at least 12 characters and at most 72 UTF-8 bytes for the password.")).toBeTruthy();
  expect(createRequests).toHaveLength(0);
});

test("resets another account password, revokes sessions, and closes the form", async () => {
  vi.stubGlobal("Worker", UsersApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/users");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  const row = await screen.findByRole("row", { name: /writer.*Author/ });
  await user.click(within(row).getByRole("button", { name: "Reset password" }));
  const form = screen.getByRole("form", { name: "Reset account password" });
  await user.type(within(form).getByLabelText("New password"), "replacement secure pass");
  await user.click(within(form).getByRole("button", { name: "Reset password" }));

  await waitFor(() => expect(passwordRequests).toHaveLength(1));
  expect(passwordRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/users/2/password", method: "PATCH",
  });
  expect((passwordRequests[0].body as { password_hash: string }).password_hash).toMatch(/^\$2[aby]\$12\$/);
  expect(await screen.findByText("Password reset. Existing sessions were revoked.")).toBeTruthy();
  expect(screen.queryByRole("form", { name: "Reset account password" })).toBeNull();
});

test("requires confirmation before deactivation and allows reactivation", async () => {
  vi.stubGlobal("Worker", UsersApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/users");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  const writerRow = await screen.findByRole("row", { name: /writer.*Author/ });
  await user.click(within(writerRow).getByRole("button", { name: "Deactivate" }));
  expect(screen.getByRole("alertdialog").textContent).toContain("will be signed out and unable to sign in until reactivated");
  expect(activeRequests).toHaveLength(0);
  await user.click(screen.getAllByRole("button", { name: "Deactivate" }).at(-1)!);

  await waitFor(() => expect(activeRequests).toHaveLength(1));
  expect(activeRequests[0]).toMatchObject({
    type: "request", path: "/api/v1/admin/users/2/active", method: "PATCH", body: { is_active: "0" },
  });
  const inactiveRow = await screen.findByRole("row", { name: /writer.*Inactive/ });
  await user.click(within(inactiveRow).getByRole("button", { name: "Reactivate" }));

  await waitFor(() => expect(activeRequests).toHaveLength(2));
  expect(activeRequests[1]).toMatchObject({
    type: "request", path: "/api/v1/admin/users/2/active", method: "PATCH", body: { is_active: "1" },
  });
  expect(await screen.findByRole("row", { name: /writer.*Active/ })).toBeTruthy();
});

test("keeps the account active and reports a failed status change", async () => {
  activeFailure = { status: 503, code: "backend_error", message: "Account service unavailable." };
  vi.stubGlobal("Worker", UsersApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/users");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  const writerRow = await screen.findByRole("row", { name: /writer.*Author/ });
  await user.click(within(writerRow).getByRole("button", { name: "Deactivate" }));
  await user.click(screen.getAllByRole("button", { name: "Deactivate" }).at(-1)!);

  expect(await screen.findByText("Account service unavailable.")).toBeTruthy();
  expect(activeRequests).toHaveLength(1);
  expect(await screen.findByRole("row", { name: /writer.*Active/ })).toBeTruthy();
});

test("shows the administrator-only page to editors without requesting user records", async () => {
  sessionRole = "editor";
  vi.stubGlobal("Worker", UsersApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/users");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  render(<App />);

  expect(await screen.findByText("Only administrators can manage users.")).toBeTruthy();
  expect(usersListRequests).toHaveLength(0);
});

test("applies account search and status filters and resets pagination", async () => {
  vi.stubGlobal("Worker", UsersApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/users?page=3&role=author");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  await screen.findByRole("heading", { name: "Users" });
  const search = screen.getByRole("searchbox", { name: "Search" });
  await user.type(search, " writer ");
  await user.selectOptions(screen.getByRole("combobox", { name: "Status" }), "inactive");
  await user.click(screen.getByRole("button", { name: "Filter" }));

  await waitFor(() => expect(usersListRequests.length).toBeGreaterThan(1));
  const latest = new URLSearchParams(usersListRequests.at(-1)?.path?.split("?")[1]);
  expect(latest.get("q")).toBe("writer");
  expect(latest.get("status")).toBe("inactive");
  expect(latest.get("role")).toBe("author");
  expect(latest.get("page")).toBe("1");
  expect(window.location.search).not.toContain("page=3");
});
