export function canRetryWordPressAttachment(importerEnabled: boolean, status: string, stage: string) {
  return importerEnabled && status === "failed" && (stage === "local_file" || stage === "upload");
}

const wordpressAttachmentExtensions = new Set([
  "png", "jpg", "jpeg", "webp", "gif", "pdf", "zip", "txt",
  "json", "csv", "mp3", "wav", "ogg", "mp4", "webm", "mov",
]);

export const wordpressAttachmentAccept = [...wordpressAttachmentExtensions].map((extension) => `.${extension}`).join(",");

export function wordpressAttachmentExtension(filename: string) {
  const extension = filename.match(/\.([a-z0-9]+)$/i)?.[1].toLowerCase();
  return extension && wordpressAttachmentExtensions.has(extension) ? extension : undefined;
}
