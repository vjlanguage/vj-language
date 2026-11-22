// @vitest-environment jsdom
import { cleanup, render, screen, waitFor } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";
import { TaxonomyPicker } from "../src/TaxonomyPicker";

const { listAdminCollection } = vi.hoisted(() => ({ listAdminCollection: vi.fn() }));

vi.mock("../src/api", () => ({ listAdminCollection }));
vi.mock("react-i18next", () => ({
  useTranslation: () => ({ t: (key: string, options?: Record<string, unknown>) => ({
    categories: "Categories",
    tags: "Tags",
    removeTerm: "Remove",
    findCategories: "Find categories",
    searchCategories: "Search categories",
    findTags: "Find tags",
    searchTags: "Search tags",
    search: "Search",
    loading: "Loading…",
    readerLoadFailed: "Unable to load.",
    retry: "Retry",
    noMatchingCategories: "No matching categories.",
    noMatchingTags: "No matching tags.",
    pickerPages: `${options?.label} pages`,
    pageOf: `Page ${options?.page} of ${options?.total}`,
    previousPage: "Previous",
    nextPage: "Next",
  }[key] ?? key) }),
}));

const categoryRows = [
  { id: "1", name: "Existing category", slug: "existing-category", description: "" },
  { id: "2", name: "New category", slug: "new-category", description: "" },
];

afterEach(() => {
  cleanup();
  vi.clearAllMocks();
});

test("searches categories and replaces a single selection", async () => {
  listAdminCollection.mockImplementation((_collection: string, query: URLSearchParams) => {
    const ids = query.get("ids");
    const items = ids ? categoryRows.filter(({ id }) => ids.split(",").includes(id)) : categoryRows;
    return Promise.resolve({ items, page: query.get("page") ?? "1", page_size: "20", total_items: "2", total_pages: "1" });
  });
  const onChange = vi.fn();
  const user = userEvent.setup();
  const { rerender } = render(<TaxonomyPicker collection="categories" selected={["1"]} onChange={onChange} single />);

  expect(await screen.findByText("Existing category")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Find categories" }));
  await screen.findByRole("checkbox", { name: "New category" });
  await user.click(screen.getByRole("checkbox", { name: "New category" }));
  expect(onChange).toHaveBeenLastCalledWith(["2"]);

  rerender(<TaxonomyPicker collection="categories" selected={["2"]} onChange={onChange} single />);
  expect(await screen.findByText("New category")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Remove" }));
  expect(onChange).toHaveBeenLastCalledWith([]);
});

test("trims a taxonomy search before requesting the result page", async () => {
  listAdminCollection.mockImplementation((_collection: string, query: URLSearchParams) => Promise.resolve({
    items: categoryRows, page: query.get("page") ?? "1", page_size: "20", total_items: "2", total_pages: "1",
  }));
  const user = userEvent.setup();
  render(<TaxonomyPicker collection="tags" selected={[]} onChange={vi.fn()} />);
  await user.click(screen.getByRole("button", { name: "Find tags" }));
  await user.type(screen.getByRole("searchbox", { name: "Search tags" }), "  release notes  ");
  await user.click(screen.getByRole("button", { name: "Search", exact: true }));

  await waitFor(() => expect(listAdminCollection).toHaveBeenLastCalledWith("tags", expect.any(URLSearchParams)));
  expect((listAdminCollection.mock.lastCall?.[1] as URLSearchParams).get("q")).toBe("release notes");
});

test("recovers the selected taxonomy labels after a failed lookup", async () => {
  listAdminCollection
    .mockRejectedValueOnce(new Error("Temporary network failure"))
    .mockResolvedValueOnce({ items: [categoryRows[0]], page: "1", page_size: "100", total_items: "1", total_pages: "1" });
  const user = userEvent.setup();
  render(<TaxonomyPicker collection="categories" selected={["1"]} onChange={vi.fn()} />);

  expect((await screen.findByRole("alert")).textContent).toContain("Unable to load.");
  await user.click(screen.getByRole("button", { name: "Retry" }));

  expect(await screen.findByText("Existing category")).toBeTruthy();
  expect(listAdminCollection).toHaveBeenCalledTimes(2);
});

test("adds multiple selected tags and renders an empty search result", async () => {
  listAdminCollection.mockImplementation((_collection: string, query: URLSearchParams) => Promise.resolve({
    items: query.get("q") ? [] : categoryRows,
    page: query.get("page") ?? "1", page_size: "20", total_items: query.get("q") ? "0" : "2",
    total_pages: query.get("q") ? "0" : "2",
  }));
  const onChange = vi.fn();
  const user = userEvent.setup();
  render(<TaxonomyPicker collection="tags" selected={["1"]} onChange={onChange} />);

  await screen.findByText("Existing category");
  await user.click(screen.getByRole("button", { name: "Find tags" }));
  await user.click(await screen.findByRole("checkbox", { name: "New category" }));
  expect(onChange).toHaveBeenLastCalledWith(["1", "2"]);

  await user.type(screen.getByRole("searchbox", { name: "Search tags" }), "missing");
  await user.click(screen.getByRole("button", { name: "Search", exact: true }));
  expect(await screen.findByText("No matching tags.")).toBeTruthy();
});

test("removes a checked term and navigates taxonomy result pages in both directions", async () => {
  listAdminCollection.mockImplementation((_collection: string, query: URLSearchParams) => Promise.resolve({
    items: categoryRows,
    page: query.get("page") ?? "1", page_size: "20", total_items: "21", total_pages: "2",
  }));
  const onChange = vi.fn();
  const user = userEvent.setup();
  render(<TaxonomyPicker collection="tags" selected={["1"]} onChange={onChange} />);

  await screen.findByText("Existing category");
  await user.click(screen.getByRole("button", { name: "Find tags" }));
  await user.click(await screen.findByRole("checkbox", { name: "Existing category" }));
  expect(onChange).toHaveBeenLastCalledWith([]);
  await user.click(screen.getByRole("button", { name: "Next" }));
  await waitFor(() => expect((listAdminCollection.mock.lastCall?.[1] as URLSearchParams).get("page")).toBe("2"));
  await user.click(screen.getByRole("button", { name: "Previous" }));
  await waitFor(() => expect((listAdminCollection.mock.lastCall?.[1] as URLSearchParams).get("page")).toBe("1"));

  const search = screen.getByRole("searchbox", { name: "Search tags" });
  await user.type(search, "release{Enter}");
  await waitFor(() => expect((listAdminCollection.mock.lastCall?.[1] as URLSearchParams).get("q")).toBe("release"));
});
