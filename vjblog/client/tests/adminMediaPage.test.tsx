// @vitest-environment jsdom
import { act, cleanup, fireEvent, render, screen, waitFor, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = {
  id: number;
  type: string;
  path?: string;
  method?: string;
  body?: unknown;
  multipart?: [string, FormDataEntryValue][];
};
type MediaItem = {
  id: string;
  original_name: string;
  storage_path: string;
  mime_type: string;
  size_bytes: string;
  alt_text: string;
  caption: string;
  storage_provider: string;
  created_at: string;
  reference_status: string;
};

const media: MediaItem[] = [{
  id: "77", original_name: "cover.png", storage_path: "/media/uploads/cover.png", mime_type: "image/png",
  size_bytes: "24", alt_text: "Old alt", caption: "Old caption", storage_provider: "local",
  created_at: "2026-11-22 10:00:00", reference_status: "referenced",
}];
const requests: WorkerMessage[] = [];
const bulkRequests: WorkerMessage[] = [];
let mediaHasNextPage = false;
let failNextMediaPage = false;
let failMediaDetailsUpdate = false;
let failBulkMediaUpdate = false;
let failMediaViewSave = false;
let failedUploadName = "";
let nextUploadedId = 78;
const uploadBatches: string[][] = [];
const nextPageMedia: MediaItem = {
  id: "79", original_name: "next-page.png", storage_path: "/media/uploads/next-page.png", mime_type: "image/png",
  size_bytes: "36", alt_text: "Next page image", caption: "", storage_provider: "local",
  created_at: "2026-11-21 10:00:00", reference_status: "no_current_reference",
};

class MediaLibraryApiWorker extends EventTarget {
  postMessage(message: WorkerMessage) {
    requests.push(message);
    let value: unknown = {};
    let error: { status: number; code: string; message: string } | undefined;
    if (message.type === "session") {
      value = { authenticated: true, user: { id: "1", username: "admin", role: "admin", display_name: "Admin" } };
    } else if (message.path === "/api/v1/admin/preferences/media") {
      value = { page_size: "20" };
    } else if (message.path === "/api/v1/admin/preferences/media/view") {
      value = { media_view: "grid" };
      if (message.method === "PATCH") {
        if (failMediaViewSave) error = { status: 503, code: "service_unavailable", message: "Media view preference could not be saved." };
        else value = { media_view: (message.body as { media_view: string }).media_view };
      }
    } else if (message.path === "/api/v1/admin/preferences/media/columns") {
      value = { hidden_columns: "" };
    } else if (message.path === "/api/v1/admin/plugins") {
      value = { contract_version: "1", default_media_storage: "local", items: [] };
    } else if (message.path?.startsWith("/api/v1/admin/media?") && !message.method) {
      const query = new URLSearchParams(message.path.split("?")[1]);
      const search = query.get("q")?.toLowerCase() ?? "";
      const page = query.get("page") ?? "1";
      const all = page === "2" ? [nextPageMedia] : media.filter((item) => `${item.original_name} ${item.alt_text} ${item.caption}`.toLowerCase().includes(search));
      if (page === "2" && failNextMediaPage) error = { status: 503, code: "service_unavailable", message: "Media page temporarily unavailable." };
      value = { items: all, page, page_size: query.get("page_size") ?? "20", total_items: mediaHasNextPage ? "2" : String(all.length), total_pages: mediaHasNextPage ? "2" : "1" };
    } else if (message.path === "/api/v1/admin/media" && message.method === "POST") {
      const uploadedFile = message.multipart?.find(([key]) => key === "file")?.[1];
      const filename = uploadedFile instanceof File ? uploadedFile.name : "";
      uploadBatches.push([filename]);
      if (filename === failedUploadName) {
        error = { status: 500, code: "storage_unavailable", message: "The storage provider is temporarily unavailable." };
      }
      const newItem: MediaItem = {
        id: String(nextUploadedId++), original_name: "new-image.png", storage_path: "/media/uploads/new-image.png", mime_type: "image/png",
        size_bytes: "12", alt_text: "New image alt", caption: "New image caption", storage_provider: "oss",
        created_at: "2026-11-22 10:01:00", reference_status: "no_current_reference",
      };
      if (!error) {
        media.unshift(newItem);
        value = { media: [{ ...newItem }] };
      }
    } else if (message.path === "/api/v1/admin/media/bulk" && message.method === "POST") {
      bulkRequests.push(message);
      const body = message.body as { operation?: string; ids: string[]; alt_text?: string };
      if (body.operation === "delete") {
        value = { ok: false, results: body.ids.map((id) => ({ id, status: "referenced" })) };
      } else if (failBulkMediaUpdate) {
        error = { status: 503, code: "service_unavailable", message: "Selected media alt text update failed." };
      } else {
        for (const item of media.filter((candidate) => body.ids.includes(candidate.id))) item.alt_text = body.alt_text ?? "";
        value = { ok: true, results: body.ids.map((id) => ({ id, status: "updated" })) };
      }
    } else if (message.path?.match(/^\/api\/v1\/admin\/media\/[0-9]+\/preview$/)) {
      const id = message.path.split("/").at(-2);
      const item = id === nextPageMedia.id ? nextPageMedia : media.find((candidate) => candidate.id === id);
      value = { media: item ? { ...item } : undefined };
    } else if (message.path?.match(/^\/api\/v1\/admin\/media\/[0-9]+$/) && message.method === "PATCH") {
      const id = message.path.split("/").at(-1);
      const item = id === nextPageMedia.id ? nextPageMedia : media.find((candidate) => candidate.id === id);
      if (!item) throw new Error(`Unexpected media id ${id}`);
      if (message.multipart) {
        const form = new Map(message.multipart);
        item.alt_text = String(form.get("alt_text") ?? item.alt_text);
        item.storage_path = "/media/uploads/replaced-cover.png";
      } else if (failMediaDetailsUpdate) {
        error = { status: 503, code: "service_unavailable", message: "Media details could not be saved." };
      } else Object.assign(item, message.body);
      value = { media: { ...item } };
    } else if (message.path?.match(/^\/api\/v1\/admin\/media\/[0-9]+\/references\?/)) {
      const page = new URLSearchParams(message.path.split("?")[1]).get("page") ?? "1";
      value = {
        items: page === "2"
          ? [{ kind: "setting", id: "site_logo_media_id", label: "Site logo", state: "" }]
          : [{ kind: "post", id: "52", label: "Referenced article", state: "published" }],
        page, page_size: "20", total_items: "2", total_pages: "2",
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
  requests.length = 0;
  bulkRequests.length = 0;
  mediaHasNextPage = false;
  failNextMediaPage = false;
  failMediaDetailsUpdate = false;
  failBulkMediaUpdate = false;
  failMediaViewSave = false;
  failedUploadName = "";
  nextUploadedId = 78;
  uploadBatches.length = 0;
  media.splice(0, media.length, {
    id: "77", original_name: "cover.png", storage_path: "/media/uploads/cover.png", mime_type: "image/png",
    size_bytes: "24", alt_text: "Old alt", caption: "Old caption", storage_provider: "local",
    created_at: "2026-11-22 10:00:00", reference_status: "referenced",
  });
});

async function renderMediaLibrary(path = "/admin/media") {
  vi.stubGlobal("Worker", MediaLibraryApiWorker);
  vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
    const payload = String(input) === "/api/metadata"
      ? { site_title: "VJ Blog", site_tagline: "", home_page_slug: "" }
      : {};
    return new Response(JSON.stringify(payload), { headers: { "Content-Type": "application/json" } });
  }));
  vi.stubGlobal("matchMedia", vi.fn(() => ({ matches: false, addEventListener: vi.fn(), removeEventListener: vi.fn() })));
  window.history.replaceState({}, "", path);
  const { default: i18n, i18nReady } = await import("../src/i18n");
  await i18nReady;
  await i18n.changeLanguage("en");
  const { default: App } = await import("../src/App");
  const user = userEvent.setup();
  render(<App />);
  await screen.findByRole("heading", { name: "Media" });
  await screen.findByText("cover.png");
  return user;
}

test("opens a linked media detail and closes back to the same filtered library", async () => {
  const user = await renderMediaLibrary("/admin/media?provider=local#media-77");
  const form = await screen.findByRole("form", { name: "Edit details" });
  expect(within(form).getByRole("heading", { name: "cover.png" })).toBeTruthy();

  await user.click(within(form).getByRole("button", { name: "Cancel" }));

  await waitFor(() => expect(window.location.hash).toBe(""));
  expect(window.location.search).toBe("?provider=local");
  expect(screen.queryByRole("form", { name: "Edit details" })).toBeNull();
});

test("lists media references and pages through the reference destinations", async () => {
  const user = await renderMediaLibrary();
  const card = screen.getByRole("img", { name: "Old alt" }).closest("article")!;
  await user.click(within(card).getByRole("button", { name: "Edit details" }));
  const references = await screen.findByRole("region", { name: "Where this file is used" });
  expect(within(references).getByRole("link", { name: "Referenced article" }).getAttribute("href")).toBe("/admin/posts/52");
  await user.click(within(references).getByRole("button", { name: "Next" }));

  expect(await within(references).findByRole("link", { name: "Site logo" })).toBeTruthy();
  expect(within(references).getByRole("link", { name: "Site logo" }).getAttribute("href")).toBe("/admin/settings");
});

test("uploads a media file with its metadata and persists the selected library view", async () => {
  const user = await renderMediaLibrary();
  const file = new File(["image-bytes"], "new-image.png", { type: "image/png" });
  await user.upload(screen.getByLabelText("Upload files"), file);
  await user.type(screen.getByLabelText("Alt text"), "New image alt");
  await user.type(screen.getByLabelText("Caption"), "New image caption");
  await user.click(screen.getByRole("button", { name: "Upload media" }));

  await screen.findByText("New image alt");
  const upload = requests.find((request) => request.path === "/api/v1/admin/media" && request.method === "POST");
  expect(upload?.multipart?.map(([key, value]) => [key, value instanceof File ? value.name : value])).toEqual([
    ["file", "new-image.png"], ["alt_text", "New image alt"], ["caption", "New image caption"],
  ]);
  expect(await screen.findByText("Files uploaded to Alibaba Cloud OSS: 1")).toBeTruthy();

  await user.click(screen.getByRole("button", { name: "List view" }));

  await waitFor(() => expect(requests.some((request) =>
    request.path === "/api/v1/admin/preferences/media/view" && request.method === "PATCH" &&
    (request.body as { media_view?: string }).media_view === "list",
  )).toBe(true));
  expect(screen.getByRole("table", { name: "Media library" })).toBeTruthy();
});

test("restores the current media view when saving a view preference fails", async () => {
  failMediaViewSave = true;
  const user = await renderMediaLibrary();
  await user.click(screen.getByRole("button", { name: "List view" }));

  expect(await screen.findByText("Media view could not be saved.")).toBeTruthy();
  expect(screen.getByRole("button", { name: "Grid view" }).getAttribute("aria-pressed")).toBe("true");
  expect(screen.getByRole("button", { name: "List view" }).getAttribute("aria-pressed")).toBe("false");
});

test("keeps only failed files in the upload form so a partial upload can be retried", async () => {
  failedUploadName = "retry-image.png";
  const user = await renderMediaLibrary();
  await user.upload(screen.getByLabelText("Upload files"), [
    new File(["ok"], "saved-image.png", { type: "image/png" }),
    new File(["retry"], "retry-image.png", { type: "image/png" }),
  ]);
  const altFields = screen.getAllByLabelText("Alt text");
  await user.type(altFields[0], "Saved description");
  await user.type(altFields[1], "Retry description");
  await user.click(screen.getByRole("button", { name: "Upload media" }));

  expect(await screen.findByText("The storage provider is temporarily unavailable.")).toBeTruthy();
  expect(await screen.findByText("Files uploaded to Alibaba Cloud OSS: 1")).toBeTruthy();
  expect(uploadBatches).toEqual([["saved-image.png"], ["retry-image.png"]]);
  expect(screen.getByRole("button", { name: "Retry remaining uploads" })).toBeTruthy();
  expect((screen.getByLabelText("Alt text") as HTMLInputElement).value).toBe("Retry description");

  failedUploadName = "";
  await user.click(screen.getByRole("button", { name: "Retry remaining uploads" }));
  expect(await screen.findByText("Files uploaded to Alibaba Cloud OSS: 1")).toBeTruthy();
  expect(uploadBatches).toEqual([["saved-image.png"], ["retry-image.png"], ["retry-image.png"]]);
});

test("saves media details from the selected item and refreshes the library", async () => {
  const user = await renderMediaLibrary();
  const card = screen.getByRole("img", { name: "Old alt" }).closest("article");
  expect(card).not.toBeNull();
  await user.click(within(card as HTMLElement).getByRole("button", { name: "Edit details" }));
  const form = await screen.findByRole("form", { name: "Edit details" });
  await user.clear(within(form).getByLabelText("Alt text"));
  await user.type(within(form).getByLabelText("Alt text"), "A new accessible description");
  await user.clear(within(form).getByLabelText("Caption"));
  await user.type(within(form).getByLabelText("Caption"), "Updated caption");
  await user.click(within(form).getByRole("button", { name: "Save changes" }));

  await waitFor(() => expect(requests.some((request) => request.path === "/api/v1/admin/media/77" && request.method === "PATCH" &&
    request.body && (request.body as Record<string, unknown>).alt_text === "A new accessible description" &&
    (request.body as Record<string, unknown>).caption === "Updated caption")).toBe(true));
  await screen.findByText("A new accessible description");
  expect(screen.queryByRole("form", { name: "Edit media details" })).toBeNull();
});

test("copies the original media URL and offers a selectable fallback when clipboard access fails", async () => {
  const writeText = vi.fn().mockResolvedValueOnce(undefined).mockRejectedValueOnce(new Error("Clipboard unavailable."));
  vi.stubGlobal("navigator", new Proxy(window.navigator, {
    get(target, property) { return property === "clipboard" ? { writeText } : Reflect.get(target, property, target); },
  }));
  const user = await renderMediaLibrary();
  const card = screen.getByRole("img", { name: "Old alt" }).closest("article")!;
  await user.click(within(card).getByRole("button", { name: "Edit details" }));

  await user.click(await screen.findByRole("button", { name: "Copy file URL" }));
  expect(writeText).toHaveBeenLastCalledWith("http://localhost:3000/media/uploads/cover.png");
  expect(await screen.findByText("File URL copied.")).toBeTruthy();

  await user.click(screen.getByRole("button", { name: "Copy file URL" }));
  const fallback = await screen.findByRole("textbox", { name: "Copy this file URL" });
  expect((fallback as HTMLInputElement).value).toBe("http://localhost:3000/media/uploads/cover.png");
});

test("preserves media detail edits after a save error and accepts a retry", async () => {
  failMediaDetailsUpdate = true;
  const user = await renderMediaLibrary();
  const card = screen.getByRole("img", { name: "Old alt" }).closest("article")!;
  await user.click(within(card).getByRole("button", { name: "Edit details" }));
  const form = await screen.findByRole("form", { name: "Edit details" });
  const altText = within(form).getByLabelText("Alt text");
  await user.clear(altText);
  await user.type(altText, "Replacement description");
  await user.click(within(form).getByRole("button", { name: "Save changes" }));

  expect(await screen.findByText("Media details could not be saved.")).toBeTruthy();
  expect((screen.getByLabelText("Alt text") as HTMLInputElement).value).toBe("Replacement description");

  failMediaDetailsUpdate = false;
  await user.click(screen.getByRole("button", { name: "Save changes" }));
  await waitFor(() => expect(screen.queryByRole("form", { name: "Edit details" })).toBeNull());
  expect(screen.getByText("Replacement description")).toBeTruthy();
});

test("updates alt text for selected media and reloads the library result", async () => {
  const user = await renderMediaLibrary();
  await user.click(screen.getByRole("checkbox", { name: "Select cover.png" }));
  await user.type(screen.getByRole("textbox", { name: "Alt text for selected media" }), "Updated cover description");
  await user.click(screen.getByRole("button", { name: "Update selected alt text" }));

  await waitFor(() => expect(bulkRequests).toHaveLength(1));
  expect(bulkRequests[0]).toMatchObject({
    path: "/api/v1/admin/media/bulk", method: "POST",
    body: { operation: "update_alt_text", ids: ["77"], alt_text: "Updated cover description" },
  });
  expect(await screen.findByText("Media operation completed.")).toBeTruthy();
  await waitFor(() => expect(screen.getByText("Updated cover description")).toBeTruthy());
});

test("keeps the media selection after a bulk alt-text error and retries successfully", async () => {
  failBulkMediaUpdate = true;
  const user = await renderMediaLibrary();
  await user.click(screen.getByRole("checkbox", { name: "Select cover.png" }));
  const altText = screen.getByRole("textbox", { name: "Alt text for selected media" });
  await user.type(altText, "Retry this description");
  await user.click(screen.getByRole("button", { name: "Update selected alt text" }));

  expect(await screen.findByText("Selected media alt text update failed.")).toBeTruthy();
  expect(screen.getByRole("checkbox", { name: "Select cover.png" }).getAttribute("aria-checked")).toBe("true");

  failBulkMediaUpdate = false;
  await user.click(screen.getByRole("button", { name: "Update selected alt text" }));
  expect(await screen.findByText("Media operation completed.")).toBeTruthy();
  expect(screen.getByText("Retry this description")).toBeTruthy();
});

test("confirms media deletion and retains referenced files returned by the server", async () => {
  const user = await renderMediaLibrary();
  await user.click(screen.getByRole("checkbox", { name: "Select cover.png" }));
  await user.click(screen.getByRole("button", { name: "Delete selected" }));
  expect(screen.getByRole("alertdialog")).toBeTruthy();
  expect(screen.getByText("Selected files (1) will be deleted if they are unused.")).toBeTruthy();
  const { default: i18n } = await import("../src/i18n");
  await act(async () => { await i18n.changeLanguage("ar"); });
  const dialog = within(screen.getByRole("alertdialog"));
  expect(dialog.getByRole("button", { name: "إلغاء" })).toBeTruthy();
  await user.click(dialog.getByRole("button", { name: "حذف الملفات" }));
  await act(async () => { await i18n.changeLanguage("en"); });

  await waitFor(() => expect(bulkRequests).toHaveLength(1));
  expect(bulkRequests[0]).toMatchObject({
    path: "/api/v1/admin/media/bulk", method: "POST", body: { operation: "delete", ids: ["77"] },
  });
  expect(await screen.findByText("Some media operations did not complete.")).toBeTruthy();
  expect(screen.getByText("#77 · referenced")).toBeTruthy();
  expect(screen.getByText("cover.png")).toBeTruthy();
  expect(screen.getByRole("checkbox", { name: "Select cover.png" }).getAttribute("aria-checked")).toBe("true");
});

test("loads and appends the next media page in grid view", async () => {
  mediaHasNextPage = true;
  const user = await renderMediaLibrary();
  await user.click(screen.getByRole("button", { name: "Load next media page" }));

  expect(await screen.findByText("next-page.png")).toBeTruthy();
  const nextPageRequest = requests.find((request) => request.path?.startsWith("/api/v1/admin/media?") &&
    new URLSearchParams(request.path.split("?")[1]).get("page") === "2");
  expect(nextPageRequest).toBeTruthy();
  expect(new URLSearchParams(nextPageRequest?.path?.split("?")[1]).get("page_size")).toBe("20");
  expect(screen.getByText("2 files shown")).toBeTruthy();
});

test("keeps saved details for an item loaded from the next grid page", async () => {
  mediaHasNextPage = true;
  const user = await renderMediaLibrary();
  await user.click(screen.getByRole("button", { name: "Load next media page" }));
  const card = await screen.findByRole("img", { name: "Next page image" }).then((image) => image.closest("article")!);
  await user.click(within(card).getByRole("button", { name: "Edit details" }));
  const form = await screen.findByRole("form", { name: "Edit details" });
  const altText = within(form).getByLabelText("Alt text");
  await user.clear(altText);
  await user.type(altText, "Updated next page description");
  await user.click(within(form).getByRole("button", { name: "Save changes" }));

  expect(await screen.findByText("Updated next page description")).toBeTruthy();
  expect(screen.getByText("2 files shown")).toBeTruthy();
  expect(requests.filter((request) => request.path?.startsWith("/api/v1/admin/media?")).map((request) => request.path)).toHaveLength(2);
});

test("selects media across loaded grid pages and clears the combined selection", async () => {
  mediaHasNextPage = true;
  const user = await renderMediaLibrary();
  await user.click(screen.getByRole("button", { name: "Load next media page" }));
  await screen.findByText("next-page.png");

  await user.click(screen.getByRole("button", { name: "Select current page" }));
  expect(screen.getByText("1 selected across pages")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Select loaded files" }));
  expect(screen.getByText("2 selected across pages")).toBeTruthy();
  expect(screen.getByText("2 of 2 loaded files selected")).toBeTruthy();

  await user.click(screen.getByRole("button", { name: "Deselect loaded files" }));
  expect(screen.queryByText("2 selected across pages")).toBeNull();
  expect(screen.getByRole("button", { name: "Select current page" })).toBeTruthy();
});

test("reports a failed grid page request and retries it without losing the existing items", async () => {
  mediaHasNextPage = true;
  failNextMediaPage = true;
  const user = await renderMediaLibrary();
  await user.click(screen.getByRole("button", { name: "Load next media page" }));

  expect((await screen.findByRole("alert")).textContent).toContain("Media page temporarily unavailable.");
  expect(screen.getByText("cover.png")).toBeTruthy();
  expect(screen.getByRole("button", { name: "Retry loading next page" })).toBeTruthy();

  failNextMediaPage = false;
  await user.click(screen.getByRole("button", { name: "Retry loading next page" }));

  expect(await screen.findByText("next-page.png")).toBeTruthy();
  expect(screen.getByText("2 files shown")).toBeTruthy();
});

test("replaces a selected media file and reports completion", async () => {
  const user = await renderMediaLibrary();
  await user.click(screen.getByRole("checkbox", { name: "Select cover.png" }));
  await user.type(screen.getByRole("textbox", { name: "Alt text for selected media" }), "Replacement cover description");
  await user.upload(screen.getByLabelText("Replacement file for selected item"),
    new File(["replacement"], "replacement.png", { type: "image/png" }));
  await user.click(screen.getByRole("button", { name: "Replace selected file" }));

  const replacement = await waitFor(() => {
    const request = requests.find((item) => item.path === "/api/v1/admin/media/77" && item.method === "PATCH");
    expect(request).toBeTruthy();
    return request!;
  });
  expect(replacement.multipart?.map(([key, value]) => [key, value instanceof File ? value.name : value])).toEqual([
    ["replacement_file", "replacement.png"], ["alt_text", "Replacement cover description"],
  ]);
  expect(await screen.findByText("File replaced.")).toBeTruthy();
});
