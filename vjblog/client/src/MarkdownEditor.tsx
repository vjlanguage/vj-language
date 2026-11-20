import MDEditor from "@uiw/react-md-editor";
import { useRef, useState } from "react";
import { createMarkdownTemplate, deleteMarkdownTemplate, getMarkdownTemplate, listMarkdownTemplates, previewAdminContent, updateMarkdownTemplate, uploadAdminMedia, type AdminMedia } from "./api";
import { MediaImagePicker } from "./MediaImagePicker";
import { SafeHtml } from "./safeHtml";
import { useResource } from "./useResource";
import "./markdownEditor.css";

type Props = {
  id: string;
  author?: boolean;
  value: string;
  onChange: (value: string) => void;
  onBusyChange: (busy: boolean) => void;
  onUploaded: () => void;
};

function markdownImage(media: AdminMedia) {
  const alt = (media.alt_text || media.original_name).replace(/[\r\n]/g, " ").replace(/[\\\[\]]/g, "\\$&");
  return `![${alt}](<${media.storage_path}>)`;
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

export default function MarkdownEditor({ id, value, onChange, onBusyChange, onUploaded, author }: Props) {
  const editor = useRef<HTMLDivElement>(null);
  const uploadInput = useRef<HTMLInputElement>(null);
  const [preview, setPreview] = useState<{ markdown: string; html: string }>();
  const [previewOpen, setPreviewOpen] = useState(false);
  const [mediaOpen, setMediaOpen] = useState(false);
  const [includeCaption, setIncludeCaption] = useState(false);
  const [busy, setBusy] = useState("");
  const [error, setError] = useState("");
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
    const changesDocument = label === "Uploading image…" || label === "Loading template…";
    if (changesDocument) onBusyChange(true);
    try {
      await action();
    } catch (reason) {
      setError(reason instanceof Error ? reason.message : "The editor action failed.");
    } finally {
      if (changesDocument) onBusyChange(false);
      setBusy("");
    }
  }

  function insertText(text: string) {
    const field = editor.current?.querySelector("textarea");
    const start = field?.selectionStart ?? value.length;
    const end = field?.selectionEnd ?? start;
    onChange(value.slice(0, start) + text + value.slice(end));
    requestAnimationFrame(() => {
      field?.focus();
      field?.setSelectionRange(start + text.length, start + text.length);
    });
  }

  function insertImage(item: AdminMedia, withCaption = false) {
    const caption = withCaption ? item.caption?.replace(/\s+/g, " ").trim() : "";
    const escapedCaption = caption?.replace(/[!-/:-@[-`{-~]/g, "\\$&");
    insertText(escapedCaption ? `\n\n${markdownImage(item)}\n\n${escapedCaption}\n\n` : markdownImage(item));
  }

  function upload(file: File, name = file.name) {
    void run("Uploading image…", async () => {
      const form = new FormData();
      form.append("file", file, name);
      form.append("alt_text", name);
      const result = await uploadAdminMedia(form);
      if (!result.media[0]) throw new Error("Upload did not return an image.");
      insertImage(result.media[0]);
      setMediaOpen(false);
      onUploaded();
    });
  }

  function renderPreview() {
    setPreviewOpen(true);
    void run("Rendering preview…", async () => {
      const result = await previewAdminContent(value);
      setPreview({ markdown: value, html: result.body_html });
    });
  }

  return <div className="markdown-workspace">
    <div className="markdown-actions">
      <button type="button" className="secondary-button" disabled={!!busy} onClick={() => uploadInput.current?.click()}>Upload image</button>
      <input ref={uploadInput} type="file" accept="image/*" hidden onChange={(event) => {
        const file = event.currentTarget.files?.[0];
        event.currentTarget.value = "";
        if (file) upload(file);
      }} />
      <button type="button" className="secondary-button" disabled={!!busy} aria-expanded={mediaOpen}
        onClick={() => setMediaOpen(!mediaOpen)}>Media library</button>
      {!author && <button type="button" className="secondary-button" disabled={!!busy} aria-expanded={templatesOpen}
        onClick={() => setTemplatesOpen(!templatesOpen)}>Templates</button>}
      <button type="button" className="secondary-button" disabled={!!busy} aria-expanded={previewOpen} onClick={() => {
        if (previewOpen && preview?.markdown === value) setPreviewOpen(false);
        else renderPreview();
      }}>{previewOpen ? (preview?.markdown === value ? "Hide preview" : "Refresh preview") : "Preview"}</button>
    </div>
    {templatesOpen && <section aria-label="Markdown templates" onKeyDown={(event) => {
      if (event.key === "Enter" && event.target instanceof HTMLInputElement && !event.nativeEvent.isComposing) {
        event.preventDefault();
      }
    }}>
      <div className="markdown-actions">
        <label>Find template <input value={templateSearch.q} onChange={(event) => setTemplateSearch({ q: event.target.value, page: 1 })} /></label>
        <label>Template name <input value={templateName} onChange={(event) => setTemplateName(event.target.value)} maxLength={100} /></label>
        <button type="button" disabled={!!busy || !templateName.trim() || !(editingTemplate ? templateBody : value).trim()} onClick={() => void run("Saving template…", async () => {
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
        })}>{editingTemplate ? "Save template changes" : "Save current Markdown as template"}</button>
      </div>
      {editingTemplate && <div className="markdown-actions">
        <label>Template Markdown <textarea value={templateBody} rows={5} disabled={!!busy}
          onChange={(event) => setTemplateBody(event.target.value)} /></label>
        <button type="button" disabled={!!busy} onClick={() => setTemplateBody(value)}>Copy current Markdown</button>
        <button type="button" disabled={!!busy} onClick={() => { setEditingTemplate(null); setTemplateName(""); }}>Cancel template edit</button>
        <button type="button" className="danger-button" disabled={!!busy} onClick={() => {
          if (!window.confirm(`Delete the shared template “${editingTemplate.name}”?`)) return;
          void run("Deleting template…", async () => {
            await deleteMarkdownTemplate(editingTemplate.id, editingTemplate.name, editingTemplate.body_source);
            setEditingTemplate(null);
            setTemplatePreview(null);
            setTemplateName("");
            templates.retry();
          });
        }}>Delete template</button>
      </div>}
      {templates.loading && <p role="status">Loading templates…</p>}
      {templates.error !== null && <button type="button" onClick={templates.retry}>Retry loading templates</button>}
      {templates.data?.items.length === 0 && <p>No matching templates.</p>}
      {templates.data?.items.map((item) => <div className="markdown-actions" key={item.id}>
        <button type="button" className="secondary-button" disabled={!!busy}
        onClick={() => void run("Loading template…", async () => {
          const template = await getMarkdownTemplate(item.id);
          insertText(template.body_source);
          setTemplatesOpen(false);
        })}>Insert {item.name}</button>
        <button type="button" className="secondary-button" disabled={!!busy}
          onClick={() => void run("Opening template…", async () => {
            const template = await getMarkdownTemplate(item.id);
            setEditingTemplate(template);
            setTemplateName(template.name);
            setTemplateBody(template.body_source);
          })}>Edit {item.name}</button>
        <button type="button" className="secondary-button" disabled={!!busy}
          onClick={() => void run("Rendering template preview…", async () => {
            setTemplatePreview(null);
            const template = await getMarkdownTemplate(item.id);
            const preview = await previewAdminContent(template.body_source);
            setTemplatePreview({ name: template.name, html: preview.body_html });
          })}>Preview {item.name}</button>
      </div>)}
      {templatePreview && <section className="markdown-preview post-detail" aria-label="Template preview">
        <h2>{templatePreview.name}</h2>
        <SafeHtml html={templatePreview.html} />
        <button type="button" className="secondary-button" onClick={() => setTemplatePreview(null)}>Close template preview</button>
      </section>}
      {templates.data && Number(templates.data.total_pages) > 1 && <div className="markdown-actions">
        <button type="button" disabled={Number(templates.data.page) <= 1} onClick={() => setTemplateSearch({ ...templateSearch, page: Number(templates.data?.page) - 1 })}>Previous templates</button>
        <button type="button" disabled={templates.data.page === templates.data.total_pages} onClick={() => setTemplateSearch({ ...templateSearch, page: Number(templates.data?.page) + 1 })}>Next templates</button>
      </div>}
    </section>}
    {mediaOpen && <>
      <label><input type="checkbox" checked={includeCaption} disabled={!!busy}
        onChange={(event) => setIncludeCaption(event.target.checked)} /> Include image caption</label>
      <MediaImagePicker label="Insert image from media library" disabled={!!busy} onSelect={(item) => {
        insertImage(item, includeCaption);
        setMediaOpen(false);
      }} />
    </>}
    <div ref={editor} data-color-mode="light" className={previewOpen ? "markdown-editor-split" : undefined}>
      <MDEditor value={value} onChange={(next) => onChange(next ?? "")} preview="edit" extraCommands={[]} height={390}
        textareaProps={{
          id,
          required: true,
          readOnly: busy === "Uploading image…" || busy === "Loading template…",
          onPaste: (event) => {
            const image = Array.from(event.clipboardData.files).find((file) => file.type.startsWith("image/"));
            if (image) {
              event.preventDefault();
              if (!busy) upload(image, clipboardImageName(image));
            }
          },
        }}
      />
      {previewOpen && <section className="markdown-preview post-detail" aria-label="Article preview">
        {preview && preview.markdown !== value && <p>Preview is out of date.</p>}
        {preview && <SafeHtml html={preview.html} />}
      </section>}
    </div>
    <div role="status">{busy}</div>
    {error && <p role="alert">{error}</p>}
  </div>;
}
