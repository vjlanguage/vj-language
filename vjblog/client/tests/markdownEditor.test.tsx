// @vitest-environment jsdom
import { cleanup, createEvent, fireEvent, render, screen, waitFor } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";
import MarkdownEditor from "../src/MarkdownEditor";
import { ApiError } from "../src/api";

const api = vi.hoisted(() => ({
  createMarkdownTemplate: vi.fn(),
  deleteMarkdownTemplate: vi.fn(),
  deletePrivateAttachment: vi.fn(),
  downloadPrivateAttachment: vi.fn(),
  getMarkdownTemplate: vi.fn(),
  getPrivateAttachment: vi.fn(),
  listAdminCollection: vi.fn(),
  listMarkdownTemplates: vi.fn(),
  listPrivateAttachments: vi.fn(),
  previewAdminContent: vi.fn(),
  updateMarkdownTemplate: vi.fn(),
  uploadAdminMedia: vi.fn(),
  uploadPrivateAttachment: vi.fn(),
}));
const safeHtml = vi.hoisted(() => ({ downloadPrivateAttachment: vi.fn() }));

vi.mock("../src/api", () => ({
  ...api,
  ApiError: class ApiError extends Error {
    status: number;
    code: string;
    constructor(status: number, code: string, message: string) { super(message); this.status = status; this.code = code; }
  },
}));
vi.mock("../src/safeHtml", async (importOriginal) => ({
  ...await importOriginal<typeof import("../src/safeHtml")>(),
  ...safeHtml,
}));
vi.mock("@uiw/react-md-editor/common", async () => {
  const { createElement } = await import("react");
  return {
    default: (props: { value: string; onChange: (value?: string) => void; textareaProps: Record<string, unknown> }) =>
      createElement("textarea", {
        ...props.textareaProps,
        value: props.value,
        onChange: (event: React.ChangeEvent<HTMLTextAreaElement>) => props.onChange(event.currentTarget.value),
      }),
  };
});
vi.mock("react-i18next", () => ({
  useTranslation: () => ({ t: (key: string, options?: { name?: string; size?: string }) => ({
    uploadImage: "Upload image",
    retryFailedUpload: "Retry failed upload",
    dismissRetries: "Dismiss retries",
    mediaLibrary: "Media library",
    privateAttachments: "Private attachments",
    templates: "Templates",
    findTemplate: "Find template",
    templateName: "Template name",
    saveMarkdownTemplate: "Save current Markdown as template",
    saveTemplateChanges: "Save template changes",
    templateMarkdown: "Template Markdown",
    editNamedTemplate: "Edit {{name}}",
    previewNamedTemplate: "Preview {{name}}",
    templatePreview: "Template preview",
    closeTemplatePreview: "Close template preview",
    deleteTemplate: "Delete template",
    deleteSharedTemplate: "Delete shared template?",
    deleteTemplateDescription: "{{name}} will be removed.",
    cancelAction: "Cancel",
    previousTemplates: "Previous templates",
    nextTemplates: "Next templates",
    noMatchingTemplates: "No matching templates.",
    loading: "Loading…",
    readerLoadFailed: "Unable to load.",
    retry: "Retry",
    insertImage: "Insert image",
    insertLink: "Insert link",
    uploadPrivateFiles: "Upload private files",
    insertPageBreak: "Insert page break",
    previewContent: "Preview content",
    renderPreview: "Render preview",
    articlePreview: "Article preview",
    stalePreview: "Preview is out of date.",
    hidePreview: "Hide preview",
    refreshPreview: "Refresh preview",
    attachmentReferenced: "Remove the private attachment from the editor before deleting it.",
    deleteNamedAttachment: "Delete {{name}}",
    deletePrivateAttachment: "Delete private attachment",
    insertNamedItem: "Insert {{name}}",
    attachmentDownload: "Download",
    downloadNamedAttachment: "Download {{name}}",
    deleteAttachment: "Delete attachment",
    searchAttachmentNames: "Search attachments",
    searchAttachments: "Search attachments",
    noAttachments: "No private attachments.",
    attachmentSize: "{{size}} bytes",
    attachmentPages: "Attachment pages",
    previousPage: "Previous page",
    nextPage: "Next page",
    pageOf: "Page {{page}} of {{total}}",
  }[key]?.replaceAll("{{name}}", options?.name ?? "").replace("{{size}}", options?.size ?? "") ?? key) }),
}));

afterEach(() => {
  cleanup();
  vi.clearAllMocks();
});

test("pasting a clipboard image uploads it and inserts Markdown at the caret", async () => {
  const uploaded = {
    id: "17", original_name: "clipboard.png", storage_path: "/media/uploads/clipboard.png",
    mime_type: "image/png", size_bytes: "24", alt_text: "clipboard.png", caption: "",
    storage_provider: "local",
  };
  api.uploadAdminMedia.mockResolvedValue({ media: [uploaded] });
  const onChange = vi.fn();
  const onBusyChange = vi.fn();
  const onUploaded = vi.fn();
  const { container } = render(<MarkdownEditor id="post-body" value="Hello world" onChange={onChange}
    onBusyChange={onBusyChange} onUploaded={onUploaded} />);
  const field = container.querySelector("textarea");
  expect(field).toBeTruthy();
  field!.focus();
  field!.setSelectionRange(6, 6);
  const image = new File(["png-data"], "clipboard.png", { type: "image/png" });
  const paste = createEvent.paste(field!, { clipboardData: { files: [image] } });

  fireEvent(field!, paste);

  expect(paste.defaultPrevented).toBe(true);
  await waitFor(() => expect(api.uploadAdminMedia).toHaveBeenCalledTimes(1));
  const form = api.uploadAdminMedia.mock.calls[0][0] as FormData;
  const uploadedFile = form.get("file") as File;
  expect(uploadedFile.name).toBe("clipboard.png");
  expect(uploadedFile.type).toBe("image/png");
  expect(form.get("alt_text")).toBe("clipboard.png");
  expect(onChange).toHaveBeenCalledWith("Hello ![clipboard.png](</media/uploads/clipboard.png>)world");
  expect(onUploaded).toHaveBeenCalledExactlyOnceWith();
  expect(onBusyChange.mock.calls).toEqual([[true], [false]]);
  expect(screen.queryByRole("alert")).toBeNull();
});

test("inserts a page break at the active Markdown selection", async () => {
  const user = userEvent.setup();
  const onChange = vi.fn();
  const { container } = render(<MarkdownEditor id="post-body" value="Before after" onChange={onChange}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  const field = container.querySelector("textarea")!;
  field.focus();
  field.setSelectionRange(7, 7);

  await user.click(screen.getByRole("button", { name: "Insert page break" }));

  expect(onChange).toHaveBeenCalledWith("Before \n\n[[page-break]]\n\nafter");
});

test("assigns a compatible filename to a pasted image without an extension", async () => {
  api.uploadAdminMedia.mockResolvedValue({ media: [{
    id: "19", original_name: "clipboard-image.png", storage_path: "/media/uploads/clipboard-image.png",
    mime_type: "image/png", size_bytes: "24", alt_text: "clipboard-image.png", caption: "", storage_provider: "local",
  }] });
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  const field = container.querySelector("textarea")!;
  fireEvent.paste(field, { clipboardData: { files: [new File(["png"], "clipboard", { type: "image/png" })] } });

  await waitFor(() => expect(api.uploadAdminMedia).toHaveBeenCalledOnce());
  expect((api.uploadAdminMedia.mock.calls[0][0] as FormData).get("file")).toMatchObject({ name: "clipboard-image.png" });
});

test("ignores empty drags and prevents a second image drop while an upload is active", async () => {
  let finishUpload!: (result: { media: { id: string; original_name: string; storage_path: string; mime_type: string; size_bytes: string; alt_text: string; caption: string; storage_provider: string }[] }) => void;
  api.uploadAdminMedia.mockReturnValueOnce(new Promise((resolve) => { finishUpload = resolve; }));
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  const field = container.querySelector("textarea")!;

  const plainTextDrag = createEvent.dragOver(field, { dataTransfer: { files: [], types: ["text/plain"] } });
  fireEvent(field, plainTextDrag);
  expect(plainTextDrag.defaultPrevented).toBe(false);
  const emptyDrop = createEvent.drop(field, { dataTransfer: { files: [], types: ["Files"] } });
  fireEvent(field, emptyDrop);
  expect(emptyDrop.defaultPrevented).toBe(false);
  expect(api.uploadAdminMedia).not.toHaveBeenCalled();

  const firstImage = new File(["first"], "first.png", { type: "image/png" });
  fireEvent(field, createEvent.drop(field, { dataTransfer: { files: [firstImage], types: ["Files"] } }));
  await waitFor(() => expect(screen.getByRole("status").textContent).toBe("Uploading file 1 of 1: first.png"));
  const secondDrop = createEvent.drop(field, {
    dataTransfer: { files: [new File(["second"], "second.png", { type: "image/png" })], types: ["Files"] },
  });
  fireEvent(field, secondDrop);

  expect(secondDrop.defaultPrevented).toBe(true);
  expect(api.uploadAdminMedia).toHaveBeenCalledOnce();
  finishUpload({ media: [{
    id: "31", original_name: "first.png", storage_path: "/media/uploads/first.png", mime_type: "image/png",
    size_bytes: "5", alt_text: "first.png", caption: "", storage_provider: "local",
  }] });
  await waitFor(() => expect(screen.getByRole("status").textContent).toBe(""));
});

test("inserts an escaped media caption from the library at the current selection", async () => {
  api.listAdminCollection.mockResolvedValue({
    items: [{
      id: "20", original_name: "ridge.png", storage_path: "/media/ridge.png", mime_type: "image/png",
      size_bytes: "24", alt_text: "ridge [view]", caption: "  At dawn!  ", storage_provider: "local",
    }],
    page: "1", page_size: "20", total_items: "1", total_pages: "1",
  });
  const user = userEvent.setup();
  const onChange = vi.fn();
  const { container } = render(<MarkdownEditor id="post-body" value="Draft tail" onChange={onChange}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  const field = container.querySelector("textarea")!;
  field.focus();
  field.setSelectionRange(5, 6);

  await user.click(screen.getByRole("button", { name: "Media library" }));
  await user.click(screen.getByRole("checkbox", { name: "Include image caption" }));
  await user.click(await screen.findByRole("button", { name: "ridge.png" }));

  expect(onChange).toHaveBeenCalledWith("Draft\n\n![ridge \\[view\\]](</media/ridge.png>)\n\nAt dawn\\!\n\ntail");
});

test("reports an upload response without media and keeps the draft unchanged", async () => {
  api.uploadAdminMedia.mockResolvedValue({ media: [] });
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  fireEvent.change(container.querySelector('input[type="file"]')!, {
    target: { files: [new File(["png"], "image.png", { type: "image/png" })] },
  });

  expect((await screen.findByRole("alert")).textContent).toContain("image.png: Upload did not return an image.");
  expect(api.uploadAdminMedia).toHaveBeenCalledOnce();
});

test("keeps an inserted image and reports when its open preview cannot refresh", async () => {
  api.uploadAdminMedia.mockResolvedValue({ media: [{
    id: "23", original_name: "image.png", storage_path: "/media/image.png", mime_type: "image/png",
    size_bytes: "3", alt_text: "image.png", caption: "", storage_provider: "local",
  }] });
  api.previewAdminContent.mockResolvedValueOnce({ body_html: "<p>Initial preview</p>" }).mockRejectedValueOnce(new Error("Preview service unavailable."));
  const onChange = vi.fn();
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={onChange}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  const user = userEvent.setup();

  await user.click(screen.getByRole("button", { name: "Preview content" }));
  await screen.findByText("Initial preview");
  fireEvent.change(container.querySelector('input[type="file"]')!, {
    target: { files: [new File(["png"], "image.png", { type: "image/png" })] },
  });

  expect((await screen.findByRole("alert")).textContent).toContain("Files were inserted. Refresh the preview to try rendering again.");
  expect(onChange).toHaveBeenCalledWith("![image.png](</media/image.png>)Draft");
  expect(api.uploadAdminMedia).toHaveBeenCalledOnce();
});

test("refuses to upload private attachments before the draft has an id", async () => {
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} privateDocument={{ kind: "page", id: "" }} />);
  fireEvent.change(container.querySelector('input[type="file"]')!, {
    target: { files: [new File(["pdf"], "report.pdf", { type: "application/pdf" })] },
  });

  expect(screen.getByRole("alert").textContent).toContain("Save this content as private before uploading files.");
  expect(api.uploadPrivateAttachment).not.toHaveBeenCalled();
});

test("previews and closes a selected Markdown template", async () => {
  api.listMarkdownTemplates.mockResolvedValue({
    items: [{ id: "template-preview", name: "Release notes" }], page: "1", page_size: "10", total_items: "1", total_pages: "1",
  });
  api.getMarkdownTemplate.mockResolvedValue({ id: "template-preview", name: "Release notes", body_source: "## Notes" });
  api.previewAdminContent.mockResolvedValue({ body_html: "<p>Rendered release notes</p>" });
  const user = userEvent.setup();
  render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()} onBusyChange={vi.fn()} onUploaded={vi.fn()} />);

  await user.click(screen.getByRole("button", { name: "Templates" }));
  await user.click(await screen.findByRole("button", { name: "Preview Release notes" }));
  const preview = await screen.findByRole("region", { name: "Template preview" });
  expect(preview.textContent).toContain("Rendered release notes");
  await user.click(screen.getByRole("button", { name: "Close template preview" }));
  expect(screen.queryByRole("region", { name: "Template preview" })).toBeNull();
});

test("moves through template result pages and prevents Enter from submitting the editor form", async () => {
  api.listMarkdownTemplates.mockImplementation(async (query: URLSearchParams) => ({
    items: [{ id: `template-${query.get("page")}`, name: `Template ${query.get("page")}` }],
    page: query.get("page") ?? "1", page_size: "10", total_items: "11", total_pages: "2",
  }));
  const user = userEvent.setup();
  render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()} onBusyChange={vi.fn()} onUploaded={vi.fn()} />);

  await user.click(screen.getByRole("button", { name: "Templates" }));
  await screen.findByRole("button", { name: "Insert Template 1" });
  await user.click(screen.getByRole("button", { name: "Next templates" }));
  await screen.findByRole("button", { name: "Insert Template 2" });
  await user.click(screen.getByRole("button", { name: "Previous templates" }));
  await screen.findByRole("button", { name: "Insert Template 1" });

  const search = screen.getByRole("textbox", { name: "Find template" });
  await user.type(search, "release{Enter}");
  expect((api.listMarkdownTemplates.mock.lastCall?.[0] as URLSearchParams).get("q")).toBe("release");
});

test("shows a preview error and lets the editor close a current preview", async () => {
  api.previewAdminContent.mockRejectedValueOnce(new Error("Renderer unavailable."));
  const user = userEvent.setup();
  render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()} onBusyChange={vi.fn()} onUploaded={vi.fn()} />);

  await user.click(screen.getByRole("button", { name: "Preview content" }));
  expect((await screen.findByRole("alert")).textContent).toContain("Renderer unavailable.");
  api.previewAdminContent.mockResolvedValueOnce({ body_html: "<p>Draft preview</p>" });
  await user.click(screen.getByRole("button", { name: "Refresh preview" }));
  expect(await screen.findByText("Draft preview")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Hide preview" }));
  expect(screen.queryByRole("region", { name: "Article preview" })).toBeNull();
});

test("confirms deletion of a private attachment not referenced by the draft", async () => {
  api.listPrivateAttachments.mockResolvedValue({
    items: [{ id: "42", original_name: "report.pdf", storage_path: "/media/private/42", mime_type: "application/pdf", size_bytes: "12" }],
    page: "1", page_size: "20", total_items: "1", total_pages: "1",
  });
  api.deletePrivateAttachment.mockResolvedValue({ ok: true });
  const user = userEvent.setup();
  render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()} onBusyChange={vi.fn()} onUploaded={vi.fn()}
    privateDocument={{ kind: "post", id: "9" }} />);

  await user.click(screen.getByRole("button", { name: "Private attachments" }));
  await user.click(await screen.findByRole("button", { name: "Delete report.pdf" }));
  await user.click(screen.getAllByRole("button", { name: "Delete attachment" }).at(-1)!);

  await waitFor(() => expect(api.deletePrivateAttachment).toHaveBeenCalledExactlyOnceWith("42"));
});

test("downloads a private attachment and returns the editor to an idle state", async () => {
  api.listPrivateAttachments.mockResolvedValue({
    items: [{ id: "42", original_name: "report.pdf", storage_path: "/media/private/42", mime_type: "application/pdf", size_bytes: "12" }],
    page: "1", page_size: "20", total_items: "1", total_pages: "1",
  });
  safeHtml.downloadPrivateAttachment.mockResolvedValue(undefined);
  const user = userEvent.setup();
  render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()} onBusyChange={vi.fn()} onUploaded={vi.fn()}
    privateDocument={{ kind: "post", id: "9" }} />);

  await user.click(screen.getByRole("button", { name: "Private attachments" }));
  await user.click(await screen.findByRole("button", { name: "Download report.pdf" }));

  await waitFor(() => expect(safeHtml.downloadPrivateAttachment).toHaveBeenCalledExactlyOnceWith("/media/private/42", "report.pdf"));
  expect(screen.getByRole("status").textContent).toBe("");
});

test("reports a private attachment download error and restores its action", async () => {
  api.listPrivateAttachments.mockResolvedValue({
    items: [{ id: "42", original_name: "report.pdf", storage_path: "/media/private/42", mime_type: "application/pdf", size_bytes: "12" }],
    page: "1", page_size: "20", total_items: "1", total_pages: "1",
  });
  safeHtml.downloadPrivateAttachment.mockRejectedValueOnce(new Error("Permission denied."));
  const user = userEvent.setup();
  render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()} onBusyChange={vi.fn()} onUploaded={vi.fn()}
    privateDocument={{ kind: "post", id: "9" }} />);

  await user.click(screen.getByRole("button", { name: "Private attachments" }));
  await user.click(await screen.findByRole("button", { name: "Download report.pdf" }));

  expect((await screen.findByRole("alert")).textContent).toContain("Permission denied.");
  expect(screen.getByRole("button", { name: "Download report.pdf" }).hasAttribute("disabled")).toBe(false);
});

test("retries an image upload when OSS storage is temporarily unavailable", async () => {
  const uploaded = {
    id: "18", original_name: "retry.png", storage_path: "/media/uploads/retry.png",
    mime_type: "image/png", size_bytes: "24", alt_text: "retry.png", caption: "",
    storage_provider: "local",
  };
  api.uploadAdminMedia.mockRejectedValueOnce(new ApiError(503, "storage_unavailable", "Storage is temporarily unavailable."));
  api.uploadAdminMedia.mockResolvedValueOnce({ media: [uploaded] });
  const onChange = vi.fn();
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={onChange}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  const field = container.querySelector("textarea")!;
  field.focus();
  field.setSelectionRange(5, 5);
  const input = container.querySelector('input[type="file"]')!;
  fireEvent.change(input, { target: { files: [new File(["png-data"], "retry.png", { type: "image/png" })] } });

  expect((await screen.findByRole("alert")).textContent).toContain("retry.png: Storage is temporarily unavailable.");
  const retry = screen.getByRole("button", { name: "Retry failed upload" });
  await fireEvent.click(retry);

  await waitFor(() => expect(onChange).toHaveBeenCalledWith("Draft\n\n![retry.png](</media/uploads/retry.png>)"));
  expect(api.uploadAdminMedia).toHaveBeenCalledTimes(2);
  expect(screen.queryByRole("button", { name: "Retry failed upload" })).toBeNull();
});

test("prevents deleting a private attachment that is still referenced by the draft", async () => {
  api.listPrivateAttachments.mockResolvedValue({
    items: [{ id: "42", original_name: "report.pdf", storage_path: "/media/private/42", mime_type: "application/pdf", size_bytes: "12" }],
    page: "1", page_size: "20", total_items: "1", total_pages: "1",
  });
  render(<MarkdownEditor id="post-body" value="[report.pdf](</media/private/42>)" onChange={vi.fn()}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} privateDocument={{ kind: "post", id: "9" }} />);
  await screen.getByRole("button", { name: "Private attachments" }).click();

  const remove = await screen.findByRole("button", { name: "Delete report.pdf" });
  await fireEvent.click(remove);

  expect((await screen.findByRole("alert")).textContent).toContain(
    "Remove the private attachment from the editor before deleting it.",
  );
  expect(api.deletePrivateAttachment).not.toHaveBeenCalled();
  expect(screen.queryByRole("heading", { name: "Delete private attachment" })).toBeNull();
});

test("inserts a private document link at the current editor caret", async () => {
  api.listPrivateAttachments.mockResolvedValue({
    items: [{ id: "42", original_name: "report.pdf", storage_path: "/media/private/42", mime_type: "application/pdf", size_bytes: "12" }],
    page: "1", page_size: "20", total_items: "1", total_pages: "1",
  });
  const user = (await import("@testing-library/user-event")).default.setup();
  const onChange = vi.fn();
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={onChange}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} privateDocument={{ kind: "post", id: "9" }} />);
  const field = container.querySelector("textarea")!;
  field.focus();
  field.setSelectionRange(5, 5);
  await user.click(screen.getByRole("button", { name: "Private attachments" }));
  await user.click(await screen.findByRole("button", { name: "Insert report.pdf" }));

  expect(onChange).toHaveBeenCalledWith("Draft[report.pdf](</media/private/42>)");
  expect(api.listPrivateAttachments).toHaveBeenCalledWith("post", "9", 1, "");
});

test("refreshes a stale article preview after the Markdown changes", async () => {
  api.previewAdminContent.mockResolvedValue({ body_html: "<p>Rendered preview</p>" });
  const user = (await import("@testing-library/user-event")).default.setup();
  const onChange = vi.fn();
  const view = render(<MarkdownEditor id="post-body" value="Original" onChange={onChange}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  await user.click(screen.getByRole("button", { name: "Preview content" }));

  expect(await screen.findByText("Rendered preview")).toBeTruthy();
  expect(api.previewAdminContent).toHaveBeenCalledWith("Original");
  view.rerender(<MarkdownEditor id="post-body" value="Updated" onChange={onChange}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  expect(screen.getByText("Preview is out of date.")).toBeTruthy();
  await user.click(screen.getByRole("button", { name: "Refresh preview" }));

  await waitFor(() => expect(api.previewAdminContent).toHaveBeenLastCalledWith("Updated"));
  expect(api.previewAdminContent).toHaveBeenCalledTimes(2);
});

test("creates a shared Markdown template from the current draft and clears the form", async () => {
  api.listMarkdownTemplates.mockResolvedValue({
    items: [{ id: "template-1", name: "Release notes" }], page: "1", page_size: "10", total_items: "1", total_pages: "1",
  });
  api.createMarkdownTemplate.mockResolvedValue({ id: "template-1" });
  const user = (await import("@testing-library/user-event")).default.setup();
  render(<MarkdownEditor id="post-body" value="## Draft notes" onChange={vi.fn()}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);

  await user.click(screen.getByRole("button", { name: "Templates" }));
  await user.type(screen.getByRole("textbox", { name: "Template name" }), "Release notes");
  await user.click(screen.getByRole("button", { name: "Save current Markdown as template" }));

  await waitFor(() => expect(api.createMarkdownTemplate).toHaveBeenCalledExactlyOnceWith("Release notes", "## Draft notes"));
  expect(await screen.findByRole("button", { name: "Insert Release notes" })).toBeTruthy();
  expect((screen.getByRole("textbox", { name: "Template name" }) as HTMLInputElement).value).toBe("");
});

test("inserts a selected template at the editor caret", async () => {
  api.listMarkdownTemplates.mockResolvedValue({
    items: [{ id: "template-2", name: "Signature" }], page: "1", page_size: "10", total_items: "1", total_pages: "1",
  });
  api.getMarkdownTemplate.mockResolvedValue({ id: "template-2", name: "Signature", body_source: "\n\n— VJ Team" });
  const user = (await import("@testing-library/user-event")).default.setup();
  const onChange = vi.fn();
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={onChange}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  const field = container.querySelector("textarea")!;
  field.focus();
  field.setSelectionRange(5, 5);

  await user.click(screen.getByRole("button", { name: "Templates" }));
  await user.click(await screen.findByRole("button", { name: "Insert Signature" }));

  await waitFor(() => expect(onChange).toHaveBeenCalledWith("Draft\n\n— VJ Team"));
  expect(api.getMarkdownTemplate).toHaveBeenCalledExactlyOnceWith("template-2");
  expect(screen.queryByRole("region", { name: "Markdown templates" })).toBeNull();
});

test("updates a shared template with its original values as the concurrency expectation", async () => {
  api.listMarkdownTemplates.mockResolvedValue({
    items: [{ id: "template-3", name: "Old title" }], page: "1", page_size: "10", total_items: "1", total_pages: "1",
  });
  api.getMarkdownTemplate.mockResolvedValue({ id: "template-3", name: "Old title", body_source: "Old body" });
  api.updateMarkdownTemplate.mockResolvedValue({ id: "template-3" });
  const user = (await import("@testing-library/user-event")).default.setup();
  render(<MarkdownEditor id="post-body" value="Current draft" onChange={vi.fn()}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);

  await user.click(screen.getByRole("button", { name: "Templates" }));
  await user.click(await screen.findByRole("button", { name: "Edit Old title" }));
  await user.clear(screen.getByRole("textbox", { name: "Template name" }));
  await user.type(screen.getByRole("textbox", { name: "Template name" }), "New title");
  await user.clear(screen.getByRole("textbox", { name: "Template Markdown" }));
  await user.type(screen.getByRole("textbox", { name: "Template Markdown" }), "New body");
  await user.click(screen.getByRole("button", { name: "Save template changes" }));

  await waitFor(() => expect(api.updateMarkdownTemplate).toHaveBeenCalledExactlyOnceWith("template-3", {
    name: "New title", body_source: "New body", expected_name: "Old title", expected_body_source: "Old body",
  }));
});

test("allows template deletion only after confirming the alert dialog", async () => {
  api.listMarkdownTemplates.mockResolvedValue({
    items: [{ id: "template-4", name: "Disposable" }], page: "1", page_size: "10", total_items: "1", total_pages: "1",
  });
  api.getMarkdownTemplate.mockResolvedValue({ id: "template-4", name: "Disposable", body_source: "Body" });
  api.deleteMarkdownTemplate.mockResolvedValue({ ok: true });
  const user = (await import("@testing-library/user-event")).default.setup();
  render(<MarkdownEditor id="post-body" value="Current draft" onChange={vi.fn()}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);

  await user.click(screen.getByRole("button", { name: "Templates" }));
  await user.click(await screen.findByRole("button", { name: "Edit Disposable" }));
  await user.click(screen.getByRole("button", { name: "Delete template" }));
  expect(api.deleteMarkdownTemplate).not.toHaveBeenCalled();
  const confirm = screen.getAllByRole("button", { name: "Delete template" }).at(-1)!;
  await user.click(confirm);

  await waitFor(() => expect(api.deleteMarkdownTemplate).toHaveBeenCalledExactlyOnceWith("template-4", "Disposable", "Body"));
});

test("uploads a private document and inserts a link into its owning article", async () => {
  api.uploadPrivateAttachment.mockResolvedValue({
    id: "private-11", original_name: "report.pdf", storage_path: "/media/private/11", mime_type: "application/pdf", size_bytes: "12",
  });
  api.listPrivateAttachments.mockResolvedValue({
    items: [], page: "1", page_size: "20", total_items: "0", total_pages: "1",
  });
  const onChange = vi.fn();
  const onBusyChange = vi.fn();
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={onChange}
    onBusyChange={onBusyChange} onUploaded={vi.fn()} privateDocument={{ kind: "post", id: "9" }} />);
  const field = container.querySelector("textarea")!;
  field.focus();
  field.setSelectionRange(5, 5);
  fireEvent.change(container.querySelector('input[type="file"]')!, {
    target: { files: [new File(["pdf-data"], "report.pdf", { type: "application/pdf" })] },
  });

  await waitFor(() => expect(api.uploadPrivateAttachment).toHaveBeenCalledTimes(1));
  const [kind, documentId, form] = api.uploadPrivateAttachment.mock.calls[0] as [string, string, FormData];
  expect([kind, documentId]).toEqual(["post", "9"]);
  expect((form.get("file") as File).name).toBe("report.pdf");
  expect(onChange).toHaveBeenCalledWith("Draft[report.pdf](</media/private/11>)");
  expect(onBusyChange.mock.calls).toEqual([[true], [false]]);
});

test("searches private attachments and requests the next result page", async () => {
  api.listPrivateAttachments.mockImplementation(async (_kind: string, _id: string, page: number, search: string) => ({
    items: [{ id: String(page), original_name: `${search || "file"}-${page}.pdf`, storage_path: `/media/private/${page}`, mime_type: "application/pdf", size_bytes: "12" }],
    page: String(page), page_size: "20", total_items: "21", total_pages: "2",
  }));
  const user = (await import("@testing-library/user-event")).default.setup();
  render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} privateDocument={{ kind: "page", id: "12" }} />);

  await user.click(screen.getByRole("button", { name: "Private attachments" }));
  await screen.findByText(/file-1\.pdf/);
  const search = screen.getByRole("searchbox", { name: "Search attachments" });
  await user.type(search, "report");
  await user.keyboard("{Enter}");
  await screen.findByText(/report-1\.pdf/);
  expect(api.listPrivateAttachments).toHaveBeenLastCalledWith("page", "12", 1, "report");

  await user.click(screen.getByRole("button", { name: "Next page" }));
  await screen.findByText(/report-2\.pdf/);
  expect(api.listPrivateAttachments).toHaveBeenLastCalledWith("page", "12", 2, "report");
});

test("rejects non-image drops into public Markdown without uploading them", async () => {
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={vi.fn()}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  const field = container.querySelector("textarea")!;
  const drop = createEvent.drop(field, {
    dataTransfer: { files: [new File(["pdf-data"], "report.pdf", { type: "application/pdf" })], types: ["Files"] },
  });

  fireEvent(field, drop);

  expect(drop.defaultPrevented).toBe(true);
  expect(screen.getByRole("alert").textContent).toBe("Drop only images into public content.");
  expect(api.uploadAdminMedia).not.toHaveBeenCalled();
});

test("uploads a dropped image and clears a dismissed retry batch", async () => {
  const uploaded = {
    id: "29", original_name: "dropped.png", storage_path: "/media/uploads/dropped.png",
    mime_type: "image/png", size_bytes: "24", alt_text: "dropped.png", caption: "",
    storage_provider: "local",
  };
  api.uploadAdminMedia.mockResolvedValueOnce({ media: [uploaded] });
  api.uploadAdminMedia.mockRejectedValueOnce(new ApiError(503, "storage_unavailable", "Storage temporarily unavailable."));
  const onChange = vi.fn();
  const { container } = render(<MarkdownEditor id="post-body" value="Draft" onChange={onChange}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  const field = container.querySelector("textarea")!;
  field.focus();
  field.setSelectionRange(5, 5);
  const dragOver = createEvent.dragOver(field, { dataTransfer: { files: [], types: ["Files"] } });
  fireEvent(field, dragOver);
  expect(dragOver.defaultPrevented).toBe(true);

  fireEvent(field, createEvent.drop(field, {
    dataTransfer: { files: [new File(["png-data"], "dropped.png", { type: "image/png" })], types: ["Files"] },
  }));
  await waitFor(() => expect(onChange).toHaveBeenCalledWith("Draft![dropped.png](</media/uploads/dropped.png>)"));

  fireEvent.change(container.querySelector('input[type="file"]')!, {
    target: { files: [new File(["png-data"], "retry.png", { type: "image/png" })] },
  });
  await screen.findByRole("button", { name: "Retry failed upload" });
  await userEvent.setup().click(screen.getByRole("button", { name: "Dismiss retries" }));

  expect(screen.queryByRole("button", { name: "Retry failed upload" })).toBeNull();
  expect(screen.queryByRole("alert")).toBeNull();
});
