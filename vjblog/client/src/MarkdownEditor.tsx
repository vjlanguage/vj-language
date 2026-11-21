import { Checkbox } from "./components/ui/checkbox";
import { Label } from "./components/ui/label";
import { Button as ShadcnButton } from "./components/ui/button";
import { Input } from "./components/ui/input";
import { Textarea } from "./components/ui/textarea";
import MDEditor from "@uiw/react-md-editor/common";
import { useEffect, useRef, useState } from "react";
import { ApiError, createMarkdownTemplate, deleteMarkdownTemplate, deletePrivateAttachment, getMarkdownTemplate, listMarkdownTemplates, listPrivateAttachments, previewAdminContent, updateMarkdownTemplate, uploadAdminMedia, uploadPrivateAttachment, type AdminMedia } from "./api";
import { MediaImagePicker } from "./MediaImagePicker";
import { downloadPrivateAttachment, PrivateHtml, SafeHtml } from "./safeHtml";
import { useResource } from "./useResource";
import "./markdownEditor.css";

type Props = {
  id: string;
  author?: boolean;
  value: string;
  onChange: (value: string) => void;
  onBusyChange: (busy: boolean) => void;
  onUploaded: () => void;
  privateDocument?: { kind: "post" | "page"; id: string };
};

function markdownImage(media: Pick<AdminMedia, "alt_text" | "original_name" | "storage_path">) {
  const alt = (media.alt_text || media.original_name).replace(/[\r\n]/g, " ").replace(/[\\\[\]]/g, "\\$&");
  return `![${alt}](<${media.storage_path}>)`;
}

function privateAttachmentMarkdown(file: { original_name: string; storage_path: string; mime_type: string }) {
  const image = markdownImage({ ...file, alt_text: "" });
  return file.mime_type.startsWith("image/") ? image : image.slice(1);
}

const clipboardImageExtensions: Record<string, readonly string[]> = {
  "image/png": [".png"],
  "image/jpeg": [".jpg", ".jpeg"],
  "image/webp": [".webp"],
  "image/gif": [".gif"],
};

function clipboardImageName(file: File): string {
  const extension = clipboardImageExtensions[file.type];
  if (!extension || extension.some((suffix) => file.name.toLowerCase().endsWith(suffix))) return file.name;
  return `clipboard-image${extension[0]}`;
}

export default function MarkdownEditor({ id, value, onChange, onBusyChange, onUploaded, author, privateDocument }: Props) {
  const editor = useRef<HTMLDivElement>(null);
  const uploadInput = useRef<HTMLInputElement>(null);
  const [preview, setPreview] = useState<{ markdown: string; html: string }>();
  const [previewOpen, setPreviewOpen] = useState(false);
  const [mediaOpen, setMediaOpen] = useState(false);
  const [privateOpen, setPrivateOpen] = useState(false);
  const [privatePage, setPrivatePage] = useState(1);
  const [privateSearchInput, setPrivateSearchInput] = useState("");
  const [privateSearch, setPrivateSearch] = useState("");
  const privateFiles = useResource(
    () => listPrivateAttachments(privateDocument!.kind, privateDocument!.id, privatePage, privateSearch),
    JSON.stringify([privateDocument?.kind, privateDocument?.id, privatePage, privateSearch]),
    privateOpen && !!privateDocument?.id,
  );
  const resolvedPrivatePage = privateFiles.data?.page;
  useEffect(() => {
    if (resolvedPrivatePage) setPrivatePage(Number(resolvedPrivatePage));
  }, [resolvedPrivatePage]);
  function findPrivateAttachments() {
    setPrivateSearch(privateSearchInput.trim());
    setPrivatePage(1);
  }
  const [includeCaption, setIncludeCaption] = useState(false);
  const [busy, setBusy] = useState("");
  const [uploadProgress, setUploadProgress] = useState<{ index: number; total: number; name: string }>();
  const editingLocked = busy === "Uploading image…" || busy === "Uploading private files…" || busy === "Loading template…";
  const [error, setError] = useState("");
  const uploadDestination = privateDocument ? `${privateDocument.kind}:${privateDocument.id}` : "public";
  const [retryBatch, setRetryBatch] = useState<{ destination: string; entries: { file: File; name: string }[] }>();
  const retryUploads = retryBatch?.destination === uploadDestination ? retryBatch.entries : [];
  const [templatesOpen, setTemplatesOpen] = useState(false);
  const [templateName, setTemplateName] = useState("");
  const [editingTemplate, setEditingTemplate] = useState<Awaited<ReturnType<typeof getMarkdownTemplate>> | null>(null);
  const [templateBody, setTemplateBody] = useState("");
  const [templatePreview, setTemplatePreview] = useState<{ name: string; html: string } | null>(null);
  const [templateSearch, setTemplateSearch] = useState({ q: "", page: 1 });
  const templateQuery = new URLSearchParams({ q: templateSearch.q, page: String(templateSearch.page), page_size: "10" });
  const templates = useResource(() => listMarkdownTemplates(templateQuery), templateQuery.toString(), templatesOpen);

  async function run(label: string, action: () => Promise<void>) {
    setError("");
    setBusy(label);
    const changesDocument = label === "Uploading image…" || label === "Uploading private files…" || label === "Loading template…";
    if (changesDocument) onBusyChange(true);
    try {
      await action();
    } catch (reason) {
      setError(reason instanceof Error ? reason.message : "The editor action failed.");
    } finally {
      if (changesDocument) onBusyChange(false);
      setUploadProgress(undefined);
      setBusy("");
    }
  }

  function editorSelection() {
    const field = editor.current?.querySelector("textarea");
    const start = field?.selectionStart ?? value.length;
    const end = field?.selectionEnd ?? start;
    return { field, start, end };
  }

  function insertText(text: string, { field, start, end } = editorSelection()) {
    const next = value.slice(0, start) + text + value.slice(end);
    onChange(next);
    requestAnimationFrame(() => {
      field?.focus();
      field?.setSelectionRange(start + text.length, start + text.length);
    });
    return next;
  }

  function insertImage(item: AdminMedia, withCaption = false) {
    const caption = withCaption ? item.caption?.replace(/\s+/g, " ").trim() : "";
    const escapedCaption = caption?.replace(/[!-/:-@[-`{-~]/g, "\\$&");
    insertText(escapedCaption ? `\n\n${markdownImage(item)}\n\n${escapedCaption}\n\n` : markdownImage(item));
  }

  function upload(entries: { file: File; name: string }[], retry = false) {
    if (privateDocument && !privateDocument.id) {
      setError("Save this content as private before uploading files.");
      return;
    }
    const selection = editorSelection();
    if (retry) selection.start = selection.end;
    void run(privateDocument ? "Uploading private files…" : "Uploading image…", async () => {
      const inserts: string[] = [];
      const failures: string[] = [];
      const retryable: typeof entries = [];
      for (const [index, entry] of entries.entries()) {
        const { file, name } = entry;
        setUploadProgress({ index: index + 1, total: entries.length, name });
        const form = new FormData();
        form.append("file", file, name);
        form.append("alt_text", name);
        try {
          if (privateDocument) {
            const attachment = await uploadPrivateAttachment(privateDocument.kind, privateDocument.id, form);
            inserts.push(privateAttachmentMarkdown({ ...attachment, original_name: name }));
          } else {
            const result = await uploadAdminMedia(form);
            if (!result.media[0]) throw new Error("Upload did not return an image.");
            inserts.push(markdownImage(result.media[0]));
          }
        } catch (reason) {
          if (reason instanceof ApiError && reason.code === "storage_unavailable") retryable.push(entry);
          failures.push(`${name}: ${reason instanceof Error ? reason.message : "Upload failed."}`);
        }
      }
      let uploadedMarkdown: string | undefined;
      if (inserts.length) {
        uploadedMarkdown = insertText((retry ? "\n\n" : "") + inserts.join("\n\n"), selection);
        setMediaOpen(false);
        if (privateDocument) privateFiles.retry();
        else onUploaded();
      }
      setRetryBatch({
        destination: uploadDestination,
        entries: [...retryUploads.filter((entry) => !entries.includes(entry)), ...retryable],
      });
      if (previewOpen && uploadedMarkdown !== undefined) {
        try {
          await updatePreview(uploadedMarkdown);
        } catch {
          failures.push("Files were inserted. Refresh the preview to try rendering again.");
        }
      }
      if (failures.length) setError(failures.join(" · "));
    });
  }

  async function updatePreview(markdown: string) {
    const result = await previewAdminContent(markdown);
    setPreview({ markdown, html: result.body_html });
  }

  function renderPreview() {
    setPreviewOpen(true);
    void run("Rendering preview…", () => updatePreview(value));
  }

  return <div className="markdown-workspace">
    <div className="markdown-actions">
      <ShadcnButton type="button" className="secondary-button" disabled={!!busy} onClick={() => uploadInput.current?.click()}>
        {privateDocument ? "Upload private files" : "Upload image"}
      </ShadcnButton>
      <Input ref={uploadInput} type="file" accept={privateDocument ? undefined : "image/*"} multiple hidden onChange={(event) => {
        const files = Array.from(event.currentTarget.files ?? []);
        event.currentTarget.value = "";
        if (files.length) upload(files.map((file) => ({ file, name: file.name })));
      }} />
      <ShadcnButton type="button" className="secondary-button" disabled={!!busy} aria-expanded={mediaOpen}
        onClick={() => setMediaOpen(!mediaOpen)}>Media library</ShadcnButton>
      {!!privateDocument?.id && <ShadcnButton type="button" className="secondary-button" aria-expanded={privateOpen}
        onClick={() => { setPrivatePage(1); setPrivateOpen(!privateOpen); }}>Private attachments</ShadcnButton>}
      <ShadcnButton type="button" className="secondary-button" disabled={!!busy} aria-expanded={templatesOpen}
        onClick={() => setTemplatesOpen(!templatesOpen)}>Templates</ShadcnButton>
      <ShadcnButton type="button" className="secondary-button" disabled={!!busy}
        onClick={() => insertText("\n\n[[page-break]]\n\n")}>Insert page break</ShadcnButton>
      <ShadcnButton type="button" className="secondary-button" disabled={!!busy} aria-expanded={previewOpen} onClick={() => {
        if (previewOpen && preview?.markdown === value) setPreviewOpen(false);
        else renderPreview();
      }}>{previewOpen ? (preview?.markdown === value ? "Hide preview" : "Refresh preview") : "Preview"}</ShadcnButton>
    </div>
    {templatesOpen && <section aria-label="Markdown templates" onKeyDown={(event) => {
      if (event.key === "Enter" && event.target instanceof HTMLInputElement && !event.nativeEvent.isComposing) {
        event.preventDefault();
      }
    }}>
      <div className="markdown-actions">
        <Label>Find template <Input value={templateSearch.q} onChange={(event) => setTemplateSearch({ q: event.target.value, page: 1 })} /></Label>
        {!author && <>
        <Label>Template name <Input value={templateName} onChange={(event) => setTemplateName(event.target.value)} maxLength={100} /></Label>
        <ShadcnButton type="button" disabled={!!busy || !templateName.trim() || !(editingTemplate ? templateBody : value).trim()} onClick={() => void run("Saving template…", async () => {
          if (editingTemplate) {
            await updateMarkdownTemplate(editingTemplate.id, { name: templateName, body_source: templateBody,
              expected_name: editingTemplate.name, expected_body_source: editingTemplate.body_source });
          } else {
            await createMarkdownTemplate(templateName, value);
          }
          setEditingTemplate(null);
          setTemplatePreview(null);
          setTemplateName("");
          setTemplateSearch({ q: "", page: 1 });
          templates.retry();
        })}>{editingTemplate ? "Save template changes" : "Save current Markdown as template"}</ShadcnButton>
        </>}
      </div>
      {!author && editingTemplate && <div className="markdown-actions">
        <Label>Template Markdown <Textarea value={templateBody} rows={5} disabled={!!busy}
          onChange={(event) => setTemplateBody(event.target.value)} /></Label>
        <ShadcnButton type="button" disabled={!!busy} onClick={() => setTemplateBody(value)}>Copy current Markdown</ShadcnButton>
        <ShadcnButton type="button" disabled={!!busy} onClick={() => { setEditingTemplate(null); setTemplateName(""); }}>Cancel template edit</ShadcnButton>
        <ShadcnButton type="button" className="danger-button" disabled={!!busy} onClick={() => {
          if (!window.confirm(`Delete the shared template “${editingTemplate.name}”?`)) return;
          void run("Deleting template…", async () => {
            await deleteMarkdownTemplate(editingTemplate.id, editingTemplate.name, editingTemplate.body_source);
            setEditingTemplate(null);
            setTemplatePreview(null);
            setTemplateName("");
            templates.retry();
          });
        }}>Delete template</ShadcnButton>
      </div>}
      {templates.loading && <p role="status">Loading templates…</p>}
      {templates.error !== null && <ShadcnButton type="button" onClick={templates.retry}>Retry loading templates</ShadcnButton>}
      {templates.data?.items.length === 0 && <p>No matching templates.</p>}
      {templates.data?.items.map((item) => <div className="markdown-actions" key={item.id}>
        <ShadcnButton type="button" className="secondary-button" disabled={!!busy}
        onClick={() => void run("Loading template…", async () => {
          const template = await getMarkdownTemplate(item.id);
          insertText(template.body_source);
          setTemplatesOpen(false);
        })}>Insert {item.name}</ShadcnButton>
        {!author && <ShadcnButton type="button" className="secondary-button" disabled={!!busy}
          onClick={() => void run("Opening template…", async () => {
            const template = await getMarkdownTemplate(item.id);
            setEditingTemplate(template);
            setTemplateName(template.name);
            setTemplateBody(template.body_source);
          })}>Edit {item.name}</ShadcnButton>}
        <ShadcnButton type="button" className="secondary-button" disabled={!!busy}
          onClick={() => void run("Rendering template preview…", async () => {
            setTemplatePreview(null);
            const template = await getMarkdownTemplate(item.id);
            const preview = await previewAdminContent(template.body_source);
            setTemplatePreview({ name: template.name, html: preview.body_html });
          })}>Preview {item.name}</ShadcnButton>
      </div>)}
      {templatePreview && <section className="markdown-preview post-detail" aria-label="Template preview">
        <h2>{templatePreview.name}</h2>
        <SafeHtml html={templatePreview.html} />
        <ShadcnButton type="button" className="secondary-button" onClick={() => setTemplatePreview(null)}>Close template preview</ShadcnButton>
      </section>}
      {templates.data && Number(templates.data.total_pages) > 1 && <div className="markdown-actions">
        <ShadcnButton type="button" disabled={Number(templates.data.page) <= 1} onClick={() => setTemplateSearch({ ...templateSearch, page: Number(templates.data?.page) - 1 })}>Previous templates</ShadcnButton>
        <ShadcnButton type="button" disabled={templates.data.page === templates.data.total_pages} onClick={() => setTemplateSearch({ ...templateSearch, page: Number(templates.data?.page) + 1 })}>Next templates</ShadcnButton>
      </div>}
    </section>}
    {mediaOpen && <>
      <Label><Checkbox checked={includeCaption} disabled={!!busy}
        onCheckedChange={(checked) => setIncludeCaption((checked === true))} /> Include image caption</Label>
      <MediaImagePicker label="Insert image from media library" disabled={!!busy} onSelect={(item) => {
        insertImage(item, includeCaption);
        setMediaOpen(false);
      }} />
    </>}
    {privateOpen && !!privateDocument?.id && <section aria-label="Private attachments" className="editor-fields">
      <Label>Search attachment names <Input type="search" value={privateSearchInput}
        onChange={(event) => setPrivateSearchInput(event.target.value)}
        onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            findPrivateAttachments();
          }
        }} /></Label>
      <ShadcnButton type="button" onClick={findPrivateAttachments}>Search attachments</ShadcnButton>
      {privateFiles.loading && <p role="status">Loading private attachments…</p>}
      {privateFiles.error !== null && <p role="alert">
        Unable to load private attachments. <ShadcnButton type="button" onClick={privateFiles.retry}>Retry</ShadcnButton>
      </p>}
      {privateFiles.data?.items.length === 0 && <p>{privateSearch ? "No matching private attachments." : "No private attachments yet."}</p>}
      {!!privateFiles.data?.items.length && <ul>
        {privateFiles.data.items.map((file) => <li key={file.id}>{file.original_name} · {file.size_bytes} bytes
          <ShadcnButton type="button" disabled={!!busy}
            aria-label={`Insert ${file.original_name}`}
            onClick={() => insertText(privateAttachmentMarkdown(file))}>
            {file.mime_type.startsWith("image/") ? "Insert image" : "Insert link"}
          </ShadcnButton>
          <ShadcnButton type="button" className="secondary-button" disabled={!!busy}
            aria-label={`Download ${file.original_name}`} onClick={() => {
              void run("Downloading private attachment…", () => downloadPrivateAttachment(file.storage_path, file.original_name));
            }}>Download</ShadcnButton>
          <ShadcnButton type="button" className="danger-button" disabled={!!busy}
            aria-label={`Delete ${file.original_name}`} onClick={() => {
              if (value.match(/\/media\/private\/[1-9][0-9]*/g)?.includes(file.storage_path)) {
                setError("Remove the private attachment from the editor before deleting it.");
                return;
              }
              if (!window.confirm(`Delete private attachment ${file.original_name}?`)) return;
              void run("Deleting private attachment…", async () => {
                await deletePrivateAttachment(file.id);
                privateFiles.retry();
              });
            }}>Delete</ShadcnButton>
        </li>)}
      </ul>}
      {privateFiles.data && Number(privateFiles.data.total_pages) > 1 && <nav aria-label="Private attachment pages">
        <ShadcnButton type="button" disabled={Number(privateFiles.data.page) <= 1} onClick={() => setPrivatePage(Number(privateFiles.data?.page) - 1)}>Previous</ShadcnButton>
        <span>Page {privateFiles.data.page} of {privateFiles.data.total_pages}</span>
        <ShadcnButton type="button" disabled={privateFiles.data.page === privateFiles.data.total_pages} onClick={() => setPrivatePage(Number(privateFiles.data?.page) + 1)}>Next</ShadcnButton>
      </nav>}
    </section>}
    <div ref={editor} data-color-mode="light" className={previewOpen ? "markdown-editor-split" : undefined}>
      <MDEditor value={value} onChange={(next) => onChange(next ?? "")} preview="edit" extraCommands={[]} height={390}
        textareaProps={{
          id,
          required: true,
          readOnly: editingLocked,
          onDragOver: (event) => {
            if (!event.dataTransfer.types.includes("Files")) return;
            event.preventDefault();
            event.dataTransfer.dropEffect = busy ? "none" : "copy";
          },
          onDrop: (event) => {
            const files = Array.from(event.dataTransfer.files);
            if (!files.length) return;
            event.preventDefault();
            if (busy) return;
            if (!privateDocument && files.some((file) => !file.type.startsWith("image/"))) {
              setError("Drop only images into public content.");
              return;
            }
            upload(files.map((file) => ({ file, name: file.name })));
          },
          onPaste: (event) => {
            const images = Array.from(event.clipboardData.files).filter((file) => file.type.startsWith("image/"));
            if (images.length) {
              event.preventDefault();
              if (!busy) upload(images.map((file) => ({ file, name: clipboardImageName(file) })));
            }
          },
        }}
      />
      {previewOpen && <section className="markdown-preview post-detail" aria-label="Article preview">
        {preview && preview.markdown !== value && <p>Preview is out of date.</p>}
        {preview && (privateDocument ? <PrivateHtml html={preview.html} /> : <SafeHtml html={preview.html} />)}
      </section>}
    </div>
    <div role="status">{uploadProgress
      ? `Uploading file ${uploadProgress.index} of ${uploadProgress.total}: ${uploadProgress.name}`
      : busy}</div>
    {error && <p role="alert">{error}</p>}
    {retryUploads.length > 0 && <div className="markdown-actions">
      <ShadcnButton type="button" disabled={!!busy} onClick={() => upload(retryUploads, true)}>
        Retry {retryUploads.length === 1 ? "failed upload" : `${retryUploads.length} failed uploads`}
      </ShadcnButton>
      <ShadcnButton type="button" className="secondary-button" disabled={!!busy} onClick={() => {
        setRetryBatch(undefined);
        setError("");
      }}>Dismiss retries</ShadcnButton>
    </div>}
  </div>;
}
