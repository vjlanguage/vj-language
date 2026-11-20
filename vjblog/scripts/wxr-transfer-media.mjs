import { readFile, readdir, stat } from 'node:fs/promises';
import { join } from 'node:path';

const mimeTypes = new Map(Object.entries({
  png: 'image/png', jpg: 'image/jpeg', jpeg: 'image/jpeg', webp: 'image/webp',
  gif: 'image/gif', pdf: 'application/pdf', zip: 'application/zip',
  txt: 'text/plain', json: 'application/json', csv: 'text/csv',
  mp3: 'audio/mpeg', wav: 'audio/wav', ogg: 'audio/ogg',
  mp4: 'video/mp4', webm: 'video/webm', mov: 'video/quicktime',
}));

async function request(url, token, body) {
  const response = await fetch(url, {
    method: body ? 'POST' : 'GET',
    headers: { Authorization: `Bearer ${token}` },
    body,
    redirect: 'error',
    signal: AbortSignal.timeout(60_000),
  });
  if (!response.ok) {
    const payload = await response.json().catch(() => null);
    const error = new Error(payload?.message ?? `Media API returned HTTP ${response.status}`);
    error.code = payload?.error;
    throw error;
  }
  return response.json();
}

async function transfer(attachment, context) {
  const { source_id: sourceId, url, issues, alt_text: altText, caption } = attachment;
  const result = { source_id: sourceId, source_url: url };
  const captionTooLong = typeof caption === 'string' && [...caption.trim()].length > 500;
  if (captionTooLong) result.warnings = ['caption_too_long'];
  let failureStage = "preflight";
  try {
    if (!/^[1-9][0-9]*$/.test(sourceId) || issues.length || context.counts.get(sourceId) !== 1) {
      throw new Error('Resolve the attachment ID and preflight issues before transfer');
    }
    const prefix = `wxr-${context.source}-${sourceId}.`;
    failureStage = "lookup";
    const lookup = new URL(context.endpoint);
    lookup.searchParams.set('q', prefix);
    lookup.searchParams.set('page_size', '100');
    const page = await request(lookup, context.token);
    if (Number(page.total_pages) > 1) throw new Error('Too many media matches for this attachment');
    const matches = page.items.filter(({ original_name: name }) =>
      name.startsWith(prefix) && mimeTypes.has(name.slice(prefix.length)));
    if (matches.length > 1) throw new Error('Multiple destination media records match this attachment');
    let [media] = matches;
    let status = 'already_imported';
    if (!media) {
      failureStage = "local_file";
      const files = context.files.get(sourceId) ?? [];
      if (files.length !== 1) throw new Error('Provide exactly one supported local file for this attachment ID');
      const { name, extension } = files[0];
      const path = join(context.directory, name);
      const { size } = await stat(path);
      if (size < 1 || size > 10 * 1024 * 1024) throw new Error('Attachment must be between 1 byte and 10 MiB');
      const form = new FormData();
      form.set('wordpress_transfer', '1');
      form.set('file', new Blob([await readFile(path)], { type: mimeTypes.get(extension) }), prefix + extension);
      if (typeof altText === 'string' && altText) form.set('alt_text', altText);
      if (typeof caption === 'string' && caption && !captionTooLong) form.set('caption', caption);
      failureStage = "upload";
      const created = await request(context.endpoint, context.token, form);
      [media] = created.media;
      status = created.reused ? 'already_imported' : 'uploaded';
    }
    return { ...result, status, media_id: media.id, storage_path: media.storage_path,
      storage_provider: media.storage_provider };
  } catch (error) {
    const failure = { ...result, status: 'failed', failure_stage: failureStage, error: error.message };
    if (error.code === 'attachment_upload_in_progress' || error.code === 'plugin_disabled') failure.retryable = true;
    return failure;
  }
}

async function main() {
  const [reportPath, directory, source, apiOrigin, ...options] = process.argv.slice(2);
  const token = process.env.VJBLOG_ACCESS_TOKEN;
  if (!reportPath || !directory || !/^[a-z0-9-]{1,32}$/.test(source ?? '') || !apiOrigin || !token) {
    throw new Error('Usage: set VJBLOG_ACCESS_TOKEN and pass <preflight.json> <files-directory> <source-key> <api-origin> [--attachment ID ...]. Use 1–32 lowercase letters, digits or hyphens for the source key.');
  }
  const origin = new URL(apiOrigin);
  const loopback = ['localhost', '127.0.0.1', '[::1]'].includes(origin.hostname);
  if (origin.protocol !== 'https:' && !(origin.protocol === 'http:' && loopback)) {
    throw new Error('Use an HTTPS API origin or a local loopback HTTP API');
  }
  const report = JSON.parse(await readFile(reportPath, 'utf8'));
  if (report.format !== 'vjblog-wxr-preflight' || report.version !== 1 || !Array.isArray(report.attachments)) {
    throw new Error('Expected a version 1 VJ Blog WXR preflight report');
  }
  const selection = new Set();
  for (let index = 0; index < options.length; index += 2) {
    const id = options[index + 1];
    if (options[index] !== '--attachment' || !/^[1-9][0-9]*$/.test(id ?? '')) {
      throw new Error('Use --attachment with a positive WordPress attachment ID.');
    }
    selection.add(id);
  }
  const counts = new Map();
  for (const { source_id: id } of report.attachments) counts.set(id, (counts.get(id) ?? 0) + 1);
  for (const id of selection) {
    if (!counts.has(id)) throw new Error(`Attachment ${id} is absent from the preflight report.`);
  }
  const files = new Map();
  for (const entry of await readdir(directory, { withFileTypes: true })) {
    const match = /^([1-9][0-9]*)\.([a-z0-9]+)$/i.exec(entry.name);
    if (!entry.isFile() || !match || !mimeTypes.has(match[2].toLowerCase())) continue;
    const [, sourceId, extension] = match;
    const candidates = files.get(sourceId) ?? [];
    candidates.push({ name: entry.name, extension: extension.toLowerCase() });
    files.set(sourceId, candidates);
  }
  const context = { source, directory, files, counts, token, endpoint: new URL('/api/v1/admin/media', origin) };
  const attachments = [];
  for (const attachment of report.attachments) {
    if (!selection.size || selection.has(attachment.source_id)) attachments.push(await transfer(attachment, context));
  }
  console.log(JSON.stringify({ format: 'vjblog-wxr-media-transfer', version: 1, source, attachments }, null, 2));
  const history = attachments.filter(({ source_id, retryable }) => !retryable && /^[1-9][0-9]{0,14}$/.test(source_id))
    .map(({ source_id, status, failure_stage = "" }) => ({ source, source_id, status, failure_stage }));
  const historyUrl = new URL("/api/v1/admin/wordpress-attachment-transfers", origin);
  for (let start = 0; start < history.length; start += 50) {
    const response = await fetch(historyUrl, {
      method: "POST",
      headers: { Authorization: `Bearer ${token}`, "Content-Type": "application/json" },
      body: JSON.stringify(history.slice(start, start + 50)),
      redirect: "error",
      signal: AbortSignal.timeout(15_000),
    });
    if (!response.ok) throw new Error(`Attachment results could not be recorded (HTTP ${response.status}).`);
  }

  if (attachments.some(({ status }) => status === 'failed')) process.exitCode = 1;
}

main().catch((error) => {
  console.error(error.message);
  process.exitCode = 1;
});
