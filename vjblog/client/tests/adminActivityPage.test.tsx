// @vitest-environment jsdom
import { pickDate } from "./pickDate";
import { cleanup, render, screen, waitFor } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = { id: number; type: string; path?: string; method?: string; body?: unknown };
const activityRequests: WorkerMessage[] = [];

class ActivityApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    let value: unknown = {};
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/preferences/activity") {
      value = { page_size: "20" };
    } else if (message.path?.startsWith("/api/v1/admin/activity?")) {
      activityRequests.push(message);
      value = {
        items: [{
          kind: "page", revision_id: "r9", content_id: "9", title: "Release notes",
          status: "published", previous_status: "draft", actor: "Admin", created_at: "2026-11-20 10:00:00",
        }],
        page: "1", page_size: "20", total_items: "1", total_pages: "1",
      };
    }
    queueMicrotask(() => this.dispatchEvent(new MessageEvent("message", {
      data: { id: message.id, ok: true, value },
    })));
  }
}

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.resetModules();
  activityRequests.length = 0;
});

test("filters publication activity and renders the recorded status transition", async () => {
  vi.stubGlobal("Worker", ActivityApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", "/admin/activity?page=3");
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);

  expect(await screen.findByRole("heading", { name: "Publication activity" })).toBeTruthy();
  expect(await screen.findByText("Release notes")).toBeTruthy();
  await user.selectOptions(screen.getByLabelText("Content type"), "page");
  await user.selectOptions(screen.getByLabelText("Resulting status"), "published");
  await pickDate("Recorded from (UTC)", "2026-11-01");
  await user.click(screen.getByRole("button", { name: "Filter" }));

  await waitFor(() => expect(activityRequests.length).toBeGreaterThan(1));
  const requestUrl = new URL(activityRequests.at(-1)?.path ?? "", "http://localhost");
  expect(requestUrl.searchParams.get("kind")).toBe("page");
  expect(requestUrl.searchParams.get("status")).toBe("published");
  expect(requestUrl.searchParams.get("recorded_from")).toBe("2026-11-01");
  expect(requestUrl.searchParams.get("page")).toBe("1");
  expect(screen.getByText("Draft → Published")).toBeTruthy();
  expect(screen.getByRole("row", { name: /Release notes.*Admin/ })).toBeTruthy();
});
