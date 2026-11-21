export function canRetryWordPressAttachment(importerEnabled: boolean, status: string, stage: string) {
  return importerEnabled && status === "failed" && (stage === "local_file" || stage === "upload");
}

export function wordpressAttachmentExtension(filename: string) {
  return filename.match(/\.([a-z0-9]+)$/i)?.[1].toLowerCase();
}
