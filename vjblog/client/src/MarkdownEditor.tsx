import { AlertDialog, AlertDialogAction, AlertDialogCancel, AlertDialogContent, AlertDialogDescription, AlertDialogFooter, AlertDialogHeader, AlertDialogTitle, AlertDialogTrigger } from "./components/ui/alert-dialog";
import { Checkbox } from "./components/ui/checkbox";
import { Label } from "./components/ui/label";
import { Button as ShadcnButton } from "./components/ui/button";
import { Input } from "./components/ui/input";
import { Textarea } from "./components/ui/textarea";
import MDEditor from "@uiw/react-md-editor/common";
import { getCommands, type ICommand } from "@uiw/react-md-editor/commands";
import type { TranslationKey } from "./i18n";
import { useTranslation } from "react-i18next";
import type { TFunction } from "i18next";
import { useEffect, useLayoutEffect, useMemo, useRef, useState } from "react";
import { ApiError, createMarkdownTemplate, deleteMarkdownTemplate, deletePrivateAttachment, getMarkdownTemplate, listMarkdownTemplates, listPrivateAttachments, previewAdminContent, updateMarkdownTemplate, uploadAdminMedia, uploadPrivateAttachment, type AdminMedia } from "./api";
import { MediaImagePicker } from "./MediaImagePicker";
import { downloadPrivateAttachment, PrivateHtml, SafeHtml } from "./safeHtml";
import { useResource } from "./useResource";
import "./markdownEditor.css";

const markdownCommandLabels: Record<string, TranslationKey> = {
  bold: "markdownBold", italic: "markdownItalic", strikethrough: "markdownStrike",
  hr: "markdownRule", title: "markdownHeadings", link: "markdownLink", quote: "markdownQuote",
  code: "markdownCode", codeBlock: "markdownCodeBlock", comment: "markdownComment",
  image: "markdownImage", table: "markdownTable", help: "markdownHelp",
  "unordered-list": "markdownList", "ordered-list": "markdownNumberedList", "checked-list": "markdownTaskList",
};

function localizeMarkdownCommand(command: ICommand, t: TFunction): ICommand {
  const heading = /^heading([1-6])$/.exec(command.name ?? "");
  const key = markdownCommandLabels[command.name ?? ""];
  if (!heading && !key) return command;
  const label = heading ? t("markdownHeading", { level: heading[1] }) : t(key);
  const shortcut = command.buttonProps?.["aria-label"]?.match(/ \(ctrl .+\)$/i)?.[0] ?? "";
  const buttonProps = { ...command.buttonProps, "aria-label": `${label}${shortcut}`, title: `${label}${shortcut}` };
  return Array.isArray(command.children)
    ? { ...command, buttonProps, children: command.children.map((child) => localizeMarkdownCommand(child, t)) }
    : { ...command, buttonProps };
}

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
  const { t } = useTranslation();
  const toolbarCommands = useMemo(() => getCommands().map((command) => localizeMarkdownCommand(command, t)), [t]);
  const editor = useRef<HTMLDivElement>(null);
  const uploadInput = useRef<HTMLInputElement>(null);
  const insertionCaret = useRef<number | null>(null);
  useLayoutEffect(() => {
    const position = insertionCaret.current;
    if (position === null) return;
    insertionCaret.current = null;
    const field = editor.current?.querySelector("textarea");
    field?.focus();
    field?.setSelectionRange(position, position);
  }, [value]);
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
    const next = `${value.slice(0, start)}${text}${value.slice(end)}`;
    const position = start + text.length;
    if (next === value) {
      field?.focus();
      field?.setSelectionRange(position, position);
    } else {
      insertionCaret.current = position;
      onChange(next);
    }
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
        uploadedMarkdown = insertText(`${(retry ? "\n\n" : "")}${inserts.join("\n\n")}`, selection);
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
    void run(t("renderPreview"), () => updatePreview(value));
  }

  return <div className="markdown-workspace">
    <div className="markdown-actions">
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!!busy} onClick={() => uploadInput.current?.click()}>
        {t(privateDocument ? "uploadPrivateFiles" : "uploadImage")}
      </ShadcnButton>
      <Input ref={uploadInput} type="file" accept={privateDocument ? undefined : "image/*"} multiple hidden onChange={(event) => {
        const files = Array.from(event.currentTarget.files ?? []);
        event.currentTarget.value = "";
        if (files.length) upload(files.map((file) => ({ file, name: file.name })));
      }} />
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!!busy} aria-expanded={mediaOpen}
        onClick={() => setMediaOpen(!mediaOpen)}>{t("mediaLibrary")}</ShadcnButton>
      {!!privateDocument?.id && <ShadcnButton type="button" variant="outline" className="secondary-button" aria-expanded={privateOpen}
        onClick={() => { setPrivatePage(1); setPrivateOpen(!privateOpen); }}>{t("privateAttachments")}</ShadcnButton>}
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!!busy} aria-expanded={templatesOpen}
        onClick={() => setTemplatesOpen(!templatesOpen)}>{t("templates")}</ShadcnButton>
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!!busy}
        onClick={() => insertText("\n\n[[page-break]]\n\n")}>{t("insertPageBreak")}</ShadcnButton>
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!!busy} aria-expanded={previewOpen} onClick={() => {
        if (previewOpen && preview?.markdown === value) setPreviewOpen(false);
        else renderPreview();
      }}>{t(previewOpen ? (preview?.markdown === value ? "hidePreview" : "refreshPreview") : "previewContent")}</ShadcnButton>
    </div>
    {templatesOpen && <section aria-label={t("markdownTemplates")} onKeyDown={(event) => {
      if (event.key === "Enter" && event.target instanceof HTMLInputElement && !event.nativeEvent.isComposing) {
        event.preventDefault();
      }
    }}>
      <div className="markdown-actions">
        <Label>{t("findTemplate")} <Input value={templateSearch.q} onChange={(event) => setTemplateSearch({ q: event.target.value, page: 1 })} /></Label>
        {!author && <>
        <Label>{t("templateName")} <Input value={templateName} onChange={(event) => setTemplateName(event.target.value)} maxLength={100} /></Label>
        <ShadcnButton type="button" disabled={!!busy || !templateName.trim() || !(editingTemplate ? templateBody : value).trim()} onClick={() => void run(t("savingContent"), async () => {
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
        })}>{t(editingTemplate ? "saveTemplateChanges" : "saveMarkdownTemplate")}</ShadcnButton>
        </>}
      </div>
      {!author && editingTemplate && <div className="markdown-actions">
        <Label>{t("templateMarkdown")} <Textarea value={templateBody} rows={5} disabled={!!busy}
          onChange={(event) => setTemplateBody(event.target.value)} /></Label>
        <ShadcnButton type="button" disabled={!!busy} onClick={() => setTemplateBody(value)}>{t("copyCurrentMarkdown")}</ShadcnButton>
        <ShadcnButton type="button" disabled={!!busy} onClick={() => { setEditingTemplate(null); setTemplateName(""); }}>{t("cancelTemplateEdit")}</ShadcnButton>
        <AlertDialog>
          <AlertDialogTrigger asChild><ShadcnButton type="button" variant="outline" disabled={!!busy}>{t("deleteTemplate")}</ShadcnButton></AlertDialogTrigger>
          <AlertDialogContent>
            <AlertDialogHeader>
              <AlertDialogTitle>{t("deleteSharedTemplate")}</AlertDialogTitle>
              <AlertDialogDescription>{t("deleteTemplateDescription", { name: editingTemplate.name })}</AlertDialogDescription>
            </AlertDialogHeader>
            <AlertDialogFooter>
              <AlertDialogCancel>{t("cancelAction")}</AlertDialogCancel>
              <AlertDialogAction variant="destructive" disabled={!!busy} onClick={() => void run(t("loading"), async () => {
                await deleteMarkdownTemplate(editingTemplate.id, editingTemplate.name, editingTemplate.body_source);
                setEditingTemplate(null);
                setTemplatePreview(null);
                setTemplateName("");
                templates.retry();
              })}>{t("deleteTemplate")}</AlertDialogAction>
            </AlertDialogFooter>
          </AlertDialogContent>
        </AlertDialog>
      </div>}
      {templates.loading && <p role="status">{t("loading")}</p>}
      {templates.error !== null && <ShadcnButton type="button" onClick={templates.retry}>{t("retry")}</ShadcnButton>}
      {templates.data?.items.length === 0 && <p>{t("noMatchingTemplates")}</p>}
      {templates.data?.items.map((item) => <div className="markdown-actions" key={item.id}>
        <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!!busy}
        onClick={() => void run(t("loading"), async () => {
          const template = await getMarkdownTemplate(item.id);
          insertText(template.body_source);
          setTemplatesOpen(false);
        })}>{t("insertNamedItem", { name: item.name })}</ShadcnButton>
        {!author && <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!!busy}
          onClick={() => void run(t("loading"), async () => {
            const template = await getMarkdownTemplate(item.id);
            setEditingTemplate(template);
            setTemplateName(template.name);
            setTemplateBody(template.body_source);
          })}>{t("editNamedTemplate", { name: item.name })}</ShadcnButton>}
        <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!!busy}
          onClick={() => void run(t("renderPreview"), async () => {
            setTemplatePreview(null);
            const template = await getMarkdownTemplate(item.id);
            const preview = await previewAdminContent(template.body_source);
            setTemplatePreview({ name: template.name, html: preview.body_html });
          })}>{t("previewNamedTemplate", { name: item.name })}</ShadcnButton>
      </div>)}
      {templatePreview && <section className="markdown-preview post-detail" aria-label={t("templatePreview")}>
        <h2>{templatePreview.name}</h2>
        <SafeHtml html={templatePreview.html} />
        <ShadcnButton type="button" variant="outline" className="secondary-button" onClick={() => setTemplatePreview(null)}>{t("closeTemplatePreview")}</ShadcnButton>
      </section>}
      {templates.data && Number(templates.data.total_pages) > 1 && <div className="markdown-actions">
        <ShadcnButton type="button" disabled={Number(templates.data.page) <= 1} onClick={() => setTemplateSearch({ ...templateSearch, page: Number(templates.data?.page) - 1 })}>{t("previousTemplates")}</ShadcnButton>
        <ShadcnButton type="button" disabled={templates.data.page === templates.data.total_pages} onClick={() => setTemplateSearch({ ...templateSearch, page: Number(templates.data?.page) + 1 })}>{t("nextTemplates")}</ShadcnButton>
      </div>}
    </section>}
    {mediaOpen && <>
      <Label><Checkbox checked={includeCaption} disabled={!!busy}
        onCheckedChange={(checked) => setIncludeCaption((checked === true))} /> Include image caption</Label>
      <MediaImagePicker label={t("insertImageFromLibrary")} disabled={!!busy} onSelect={(item) => {
        insertImage(item, includeCaption);
        setMediaOpen(false);
      }} />
    </>}
    {privateOpen && !!privateDocument?.id && <section aria-label={t("privateAttachments")} className="editor-fields">
      <Label>{t("searchAttachmentNames")} <Input type="search" value={privateSearchInput}
        onChange={(event) => setPrivateSearchInput(event.target.value)}
        onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            findPrivateAttachments();
          }
        }} /></Label>
      <ShadcnButton type="button" onClick={findPrivateAttachments}>{t("searchAttachments")}</ShadcnButton>
      {privateFiles.loading && <p role="status">{t("loading")}</p>}
      {privateFiles.error !== null && <p role="alert">
        {t("readerLoadFailed")} <ShadcnButton type="button" onClick={privateFiles.retry}>{t("retry")}</ShadcnButton>
      </p>}
      {privateFiles.data?.items.length === 0 && <p>{t(privateSearch ? "noMatchingAttachments" : "noAttachments")}</p>}
      {!!privateFiles.data?.items.length && <ul>
        {privateFiles.data.items.map((file) => <li key={file.id}>{file.original_name} · {t("attachmentSize", { size: file.size_bytes })}
          <ShadcnButton type="button" disabled={!!busy}
            aria-label={t("insertNamedItem", { name: file.original_name })}
            onClick={() => insertText(privateAttachmentMarkdown(file))}>
            {t(file.mime_type.startsWith("image/") ? "insertImage" : "insertLink")}
          </ShadcnButton>
          <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!!busy}
            aria-label={t("downloadNamedAttachment", { name: file.original_name })} onClick={() => {
              void run(t("loading"), () => downloadPrivateAttachment(file.storage_path, file.original_name));
            }}>{t("attachmentDownload")}</ShadcnButton>
          <AlertDialog>
            <AlertDialogTrigger asChild>
              <ShadcnButton type="button" variant="outline" disabled={!!busy} aria-label={t("deleteNamedAttachment", { name: file.original_name })} onClick={(event) => {
                if (value.match(/\/media\/private\/[1-9][0-9]*/g)?.includes(file.storage_path)) {
                  event.preventDefault();
                  setError(t("attachmentReferenced"));
                }
              }}>{t("deleteAttachment")}</ShadcnButton>
            </AlertDialogTrigger>
            <AlertDialogContent>
              <AlertDialogHeader>
                <AlertDialogTitle>{t("deletePrivateAttachment")}</AlertDialogTitle>
                <AlertDialogDescription>{t("deleteAttachmentDescription", { name: file.original_name })}</AlertDialogDescription>
              </AlertDialogHeader>
              <AlertDialogFooter>
                <AlertDialogCancel>{t("cancelAction")}</AlertDialogCancel>
                <AlertDialogAction variant="destructive" disabled={!!busy} onClick={() => void run(t("loading"), async () => {
                  await deletePrivateAttachment(file.id);
                  privateFiles.retry();
                })}>{t("deleteAttachment")}</AlertDialogAction>
              </AlertDialogFooter>
            </AlertDialogContent>
          </AlertDialog>
        </li>)}
      </ul>}
      {privateFiles.data && Number(privateFiles.data.total_pages) > 1 && <nav aria-label={t("attachmentPages")}>
        <ShadcnButton type="button" disabled={Number(privateFiles.data.page) <= 1} onClick={() => setPrivatePage(Number(privateFiles.data?.page) - 1)}>{t("previousPage")}</ShadcnButton>
        <span>{t("pageOf", { page: privateFiles.data.page, total: privateFiles.data.total_pages })}</span>
        <ShadcnButton type="button" disabled={privateFiles.data.page === privateFiles.data.total_pages} onClick={() => setPrivatePage(Number(privateFiles.data?.page) + 1)}>{t("nextPage")}</ShadcnButton>
      </nav>}
    </section>}
    <div ref={editor} data-color-mode="light" className={previewOpen ? "markdown-editor-split" : undefined}>
      <MDEditor value={value} onChange={(next) => onChange(next ?? "")} preview="edit" commands={toolbarCommands} extraCommands={[]} height={390}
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
      {previewOpen && <section className="markdown-preview post-detail" aria-label={t("articlePreview")}>
        {preview && preview.markdown !== value && <p>{t("stalePreview")}</p>}
        {preview && (privateDocument ? <PrivateHtml html={preview.html} /> : <SafeHtml html={preview.html} />)}
      </section>}
    </div>
    <div role="status">{uploadProgress
      ? `Uploading file ${uploadProgress.index} of ${uploadProgress.total}: ${uploadProgress.name}`
      : busy}</div>
    {error && <p role="alert">{error}</p>}
    {retryUploads.length > 0 && <div className="markdown-actions">
      <ShadcnButton type="button" disabled={!!busy} onClick={() => upload(retryUploads, true)}>
        {retryUploads.length === 1 ? t("retryFailedUpload") : t("retryFailedUploadCount", { number: retryUploads.length })}
      </ShadcnButton>
      <ShadcnButton type="button" variant="outline" className="secondary-button" disabled={!!busy} onClick={() => {
        setRetryBatch(undefined);
        setError("");
      }}>{t("dismissRetries")}</ShadcnButton>
    </div>}
  </div>;
}
