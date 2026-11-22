// @vitest-environment jsdom
import { cleanup, fireEvent, render, screen, waitFor } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, beforeEach, expect, test, vi } from "vitest";
import { MemoryRouter, Route, Routes, useSearchParams } from "react-router-dom";
import { ReaderSearch } from "../src/ReaderSearch";

vi.mock("react-i18next", () => ({
  useTranslation: () => ({
    t: (key: string) => ({
      search: "Search",
      searchTitle: "Search the site",
      searchDescription: "Search public articles and pages.",
      closeSearch: "Close search",
      searchLabel: "Search articles and pages",
      searchPlaceholder: "Enter a title or topic",
    }[key] ?? key),
  }),
}));

function SearchDestination() {
  const [params] = useSearchParams();
  return <output data-testid="destination-query">{params.get("q") ?? ""}</output>;
}

function renderSearch() {
  return render(<MemoryRouter initialEntries={["/"]}>
    <ReaderSearch />
    <Routes>
      <Route path="/" element={<span />} />
      <Route path="/search" element={<SearchDestination />} />
    </Routes>
  </MemoryRouter>);
}

beforeEach(() => {
  window.history.replaceState({}, "", "/");
});
afterEach(cleanup);

test("opens and closes from the keyboard shortcut", async () => {
  renderSearch();

  fireEvent.keyDown(window, { key: "k", ctrlKey: true });
  expect(await screen.findByRole("dialog", { name: "Search the site" })).toBeTruthy();

  fireEvent.keyDown(window, { key: "k", metaKey: true });
  await waitFor(() => expect(screen.queryByRole("dialog", { name: "Search the site" })).toBeNull());
});

test("shows the platform-specific shortcut hint on Apple platforms", () => {
  const originalPlatform = Object.getOwnPropertyDescriptor(navigator, "platform");
  Object.defineProperty(navigator, "platform", { configurable: true, value: "MacIntel" });
  renderSearch();

  expect(screen.getByText("⌘ K")).toBeTruthy();
  if (originalPlatform) Object.defineProperty(navigator, "platform", originalPlatform);
  else Reflect.deleteProperty(navigator, "platform");
});

test("submits a trimmed search query to the search route", async () => {
  const user = userEvent.setup();
  renderSearch();
  await user.click(screen.getAllByRole("button", { name: "Search", exact: true }).at(-1)!);
  await user.type(screen.getByRole("searchbox", { name: "Search articles and pages" }), "  VJ Blog  ");
  await user.click(screen.getByRole("button", { name: "Search", exact: true }));

  expect((await screen.findByTestId("destination-query")).textContent).toBe("VJ Blog");
  await waitFor(() => expect(screen.queryByRole("dialog", { name: "Search the site" })).toBeNull());
});

test("keeps the dialog open without navigating for a blank query", async () => {
  renderSearch();
  fireEvent.click(screen.getByRole("button", { name: "Search", exact: true }));
  const form = screen.getByRole("searchbox", { name: "Search articles and pages" }).closest("form")!;
  fireEvent.submit(form);

  expect(screen.getByRole("dialog", { name: "Search the site" })).toBeTruthy();
  expect(screen.queryByTestId("destination-query")).toBeNull();
});
