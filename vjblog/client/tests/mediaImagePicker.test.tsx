// @vitest-environment jsdom
import { cleanup, fireEvent, render, screen, waitFor } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";
import { MediaImagePicker } from "../src/MediaImagePicker";

const { listAdminCollection } = vi.hoisted(() => ({ listAdminCollection: vi.fn() }));

vi.mock("../src/api", () => ({ listAdminCollection }));
vi.mock("react-i18next", () => ({
  useTranslation: () => ({ t: (key: string, options?: Record<string, unknown>) => ({
    searchImages: "Search images",
    uploadedDateFrom: "Uploaded from (UTC)",
    uploadedDateThrough: "Uploaded through (UTC)",
    search: "Search",
    mediaStorage: "Storage",
    allStorage: "All storage",
    localStorageLabel: "Local storage",
    invalidUploadDates: "The end date cannot be before the start date.",
    loading: "Loading…",
    readerLoadFailed: "Unable to load.",
    retry: "Retry",
    noMatchingImages: "No matching images.",
    previousPage: "Previous",
    nextPage: "Next",
    pageOf: `Page ${options?.page} of ${options?.total}`,
  }[key] ?? key) }),
}));

const media = {
  id: "17", original_name: "ridge.png", storage_path: "/media/ridge.png", mime_type: "image/png",
  size_bytes: "128", alt_text: "Mountain ridge", caption: "At dawn",
};

function page(query: URLSearchParams) {
  return {
    items: [media], page: query.get("page") ?? "1", page_size: "20",
    total_items: "1", total_pages: "1",
  };
}

afterEach(() => {
  cleanup();
  vi.clearAllMocks();
});

test("filters the image library and returns the selected media item", async () => {
  listAdminCollection.mockImplementation((_collection: string, query: URLSearchParams) => Promise.resolve(page(query)));
  const onSelect = vi.fn();
  const user = userEvent.setup();
  render(<MediaImagePicker label="Choose a cover image" onSelect={onSelect} />);

  await user.click(await screen.findByRole("button", { name: "ridge.png" }));
  expect(onSelect).toHaveBeenCalledExactlyOnceWith(media);

  await user.type(screen.getByRole("searchbox", { name: "Search images" }), "  ridge dawn  ");
  await user.type(screen.getByLabelText("Uploaded from (UTC)"), "2026-11-01");
  await user.type(screen.getByLabelText("Uploaded through (UTC)"), "2026-11-22");
  await user.selectOptions(screen.getByRole("combobox", { name: "Storage" }), "oss");
  await user.click(screen.getByRole("button", { name: "Search", exact: true }));

  await waitFor(() => expect(listAdminCollection).toHaveBeenLastCalledWith("media", expect.any(URLSearchParams)));
  const query = listAdminCollection.mock.lastCall?.[1] as URLSearchParams;
  expect(query.get("q")).toBe("ridge dawn");
  expect(query.get("uploaded_from")).toBe("2026-11-01");
  expect(query.get("uploaded_through")).toBe("2026-11-22");
  expect(query.get("provider")).toBe("oss");
  expect(query.get("mime")).toBe("image");
});

test("blocks a reversed upload date range without issuing a filtered request", async () => {
  listAdminCollection.mockImplementation((_collection: string, query: URLSearchParams) => Promise.resolve(page(query)));
  const user = userEvent.setup();
  render(<MediaImagePicker label="Choose an inline image" onSelect={vi.fn()} />);
  await screen.findByRole("button", { name: "ridge.png" });

  await user.type(screen.getByLabelText("Uploaded from (UTC)"), "2026-11-22");
  await user.type(screen.getByLabelText("Uploaded through (UTC)"), "2026-11-01");

  expect(screen.getByRole("alert").textContent).toBe("The end date cannot be before the start date.");
  expect((screen.getByRole("button", { name: "Search", exact: true }) as HTMLButtonElement).disabled).toBe(true);
  expect(listAdminCollection).toHaveBeenCalledTimes(1);
});

test("recovers from a media request error and shows the empty result state", async () => {
  listAdminCollection
    .mockRejectedValueOnce(new Error("Temporary network failure"))
    .mockResolvedValueOnce({ ...page(new URLSearchParams()), items: [], total_items: "0", total_pages: "0" });
  const user = userEvent.setup();
  render(<MediaImagePicker label="Choose an image" onSelect={vi.fn()} />);

  expect((await screen.findByRole("alert")).textContent).toContain("Unable to load.");
  await user.click(screen.getByRole("button", { name: "Retry" }));

  expect(await screen.findByText("No matching images.")).toBeTruthy();
  expect(listAdminCollection).toHaveBeenCalledTimes(2);
});

test("moves between image pages and disables selection when the picker is read-only", async () => {
  listAdminCollection.mockImplementation((_collection: string, query: URLSearchParams) => Promise.resolve({
    ...page(query), page: query.get("page") ?? "1", total_pages: "2",
  }));
  const onSelect = vi.fn();
  const user = userEvent.setup();
  render(<MediaImagePicker label="Choose an image" disabled onSelect={onSelect} />);

  const item = await screen.findByRole("button", { name: "ridge.png" });
  expect((item as HTMLButtonElement).disabled).toBe(true);
  await user.click(screen.getByRole("button", { name: "Next" }));

  await waitFor(() => expect(listAdminCollection).toHaveBeenLastCalledWith("media", expect.any(URLSearchParams)));
  expect((listAdminCollection.mock.lastCall?.[1] as URLSearchParams).get("page")).toBe("2");
  await user.click(screen.getByRole("button", { name: "Previous" }));
  await waitFor(() => expect((listAdminCollection.mock.lastCall?.[1] as URLSearchParams).get("page")).toBe("1"));
  expect(onSelect).not.toHaveBeenCalled();
});

test("uses Enter to search and restores the original OSS image after a styled URL fails", async () => {
  const ossMedia = { ...media, storage_path: "/media/oss/vjblog/ridge.webp" };
  listAdminCollection.mockImplementation((_collection: string, query: URLSearchParams) => Promise.resolve({
    ...page(query), items: [ossMedia],
  }));
  const user = userEvent.setup();
  render(<MediaImagePicker label="Choose an image" onSelect={vi.fn()} />);

  await screen.findByRole("button", { name: "ridge.png" });
  const image = document.querySelector("img")!;
  expect(image.getAttribute("src")).toContain("?style=");
  fireEvent.error(image);
  expect(image.getAttribute("src")).toBe(ossMedia.storage_path);

  const search = screen.getByRole("searchbox", { name: "Search images" });
  await user.type(search, "ridge{Enter}");
  await waitFor(() => expect((listAdminCollection.mock.lastCall?.[1] as URLSearchParams).get("q")).toBe("ridge"));
});
