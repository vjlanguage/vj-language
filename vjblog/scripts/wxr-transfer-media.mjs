import { readFile, readdir, stat } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as delay } from 'node:timers/promises';

const legacyMaxUploadBytes = 10 * 1024 * 1024;

const mimeTypes = new Map(Object.entries({
  png: 'image/png', jpg: 'image/jpeg', jpeg: 'image/jpeg', webp: 'image/webp',
  gif: 'image/gif', pdf: 'application/pdf', zip: 'application/zip',
  txt: 'text/plain', json: 'application/json', csv: 'text/csv',
  mp3: 'audio/mpeg', wav: 'audio/wav', ogg: 'audio/ogg',
  mp4: 'video/mp4', webm: 'video/webm', mov: 'video/quicktime',
}));

async function fetchAfterRateLimit(url, options, timeout) {
  const send = () => fetch(url, { ...options, signal: AbortSignal.timeout(timeout) });
  const response = await send();
  if (response.status !== 429) return response;
  const retryAfter = response.headers.get('retry-after');
  if (!/^[1-9][0-9]*$/.test(retryAfter ?? '') || Number(retryAfter) > 60) return response;
  await response.body?.cancel();
  await delay(Number(retryAfter) * 1000);
  return send();
}

async function request(url, token, body) {
  const response = await fetchAfterRateLimit(url, {
    method: body ? 'POST' : 'GET',
    headers: { Authorization: `Bearer ${token}` },
    body,
    redirect: 'error',
  }, 60_000);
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
      if (issues.includes('restricted_attachment_parent')) {
        throw new Error('Transfer this restricted attachment from its saved private document.');
      }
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
      if (files.length !== 1) {
        throw Object.assign(new Error('Provide exactly one supported local file for this attachment ID'), {
          code: files.length === 0 ? 'attachment_file_missing' : 'attachment_file_ambiguous',
        });
      }
      const { name, extension } = files[0];
      const path = join(context.directory, name);
      const { size } = await stat(path);
      const { maxUploadBytes } = context;
      if (size < 1 || size > maxUploadBytes) {
        return {
          ...result, status: 'failed', failure_stage: failureStage,
          error_code: size === 0 ? 'attachment_file_empty' : 'attachment_file_too_large',
          error: `Attachment is ${size} bytes. Select a file between 1 and ${maxUploadBytes} bytes.`,
          size_bytes: size, max_upload_bytes: maxUploadBytes,
        };
      }
      const form = new FormData();
      form.set('wordpress_transfer', '1');
      form.set('file', new Blob([await readFile(path)], { type: mimeTypes.get(extension) }), `${prefix}${extension}`);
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
    if (error.code) failure.error_code = error.code;
    return failure;
  }
}

async function main() {
  const [reportPath, directory, source, apiOrigin, ...options] = process.argv.slice(2);
  const token = process.env.VJBLOG_ACCESS_TOKEN;
  if (!reportPath || !directory || !/^[a-z0-9-]{1,32}$/.test(source ?? '') || !apiOrigin || !token) {
    throw new Error('Usage: set VJBLOG_ACCESS_TOKEN and pass <preflight.json> <files-directory> <source-key> <api-origin> [--attachment ID ... | --resume-from transfer.json]. Use 1–32 lowercase letters, digits or hyphens for the source key.');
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
  const completed = [];
  const resuming = options[0] === '--resume-from';
  if (resuming) {
    if (options.length !== 2) throw new Error('Use --resume-from with one transfer report.');
    const previous = JSON.parse(await readFile(options[1], 'utf8'));
    if (previous.format !== 'vjblog-wxr-media-transfer' || previous.version !== 1 || previous.source !== source ||
        !Array.isArray(previous.attachments) || !Array.isArray(previous.unprocessed_attachment_ids)) {
      throw new Error('Expected a transfer report for the same source with unprocessed attachment IDs.');
    }
    if (previous.destination_origin !== undefined && previous.destination_origin !== origin.origin) {
      throw new Error('The transfer report belongs to a different destination origin.');
    }
    for (const id of previous.unprocessed_attachment_ids) selection.add(id);
    for (const item of previous.attachments) {
      if (item.status === 'failed') selection.add(item.source_id);
      else if (item.status === 'uploaded' || item.status === 'already_imported') completed.push(item);
    }
  }
  for (let index = resuming ? options.length : 0; index < options.length; index += 2) {
    const id = options[index + 1];
    if (options[index] !== '--attachment' || !/^[1-9][0-9]*$/.test(id ?? '')) {
      throw new Error('Use --attachment with a positive WordPress attachment ID.');
    }
    selection.add(id);
  }
  const counts = new Map();
  const sourceUrls = new Map();
  for (const { source_id: id, url } of report.attachments) {
    counts.set(id, (counts.get(id) ?? 0) + 1);
    sourceUrls.set(id, url);
  }
  for (const id of selection) {
    if (typeof id !== 'string' || !/^[1-9][0-9]*$/.test(id)) throw new Error('Expected a positive WordPress attachment ID.');
    if (!counts.has(id)) throw new Error(`Attachment ${id} is absent from the preflight report.`);
  }
  const completedIds = new Set();
  for (const { source_id, source_url } of completed) {
    if (counts.get(source_id) !== 1 || sourceUrls.get(source_id) !== source_url ||
        selection.has(source_id) || completedIds.has(source_id)) {
      throw new Error('Completed attachments in the transfer report must match the current preflight report.');
    }
    completedIds.add(source_id);
  }
  const importer = await request(new URL('/api/v1/admin/plugins/wordpress-importer', origin), token);
  if (importer.enabled !== true) throw new Error('Enable the WordPress importer before transferring attachments.');
  const files = new Map();
  for (const entry of await readdir(directory, { withFileTypes: true })) {
    const match = /^([1-9][0-9]*)\.([a-z0-9]+)$/i.exec(entry.name);
    if (!entry.isFile() || !match || !mimeTypes.has(match[2].toLowerCase())) continue;
    const [, sourceId, extension] = match;
    const candidates = files.get(sourceId) ?? [];
    candidates.push({ name: entry.name, extension: extension.toLowerCase() });
    files.set(sourceId, candidates);
  }
  const maxUploadBytes = importer.max_upload_bytes ?? legacyMaxUploadBytes;
  const context = { source, directory, files, counts, token, maxUploadBytes, endpoint: new URL('/api/v1/admin/media', origin) };
  const historyUrl = new URL("/api/v1/admin/wordpress-attachment-transfers", origin);
  const targets = resuming || selection.size
    ? report.attachments.filter(({ source_id }) => selection.has(source_id))
    : report.attachments;
  const attachments = [];
  const history = [];
  let historyError;
  let stopped;
  async function flushHistory() {
    if (!history.length) return;
    const batch = history.splice(0);
    try {
      const response = await fetchAfterRateLimit(historyUrl, {
        method: "POST",
        headers: { Authorization: `Bearer ${token}`, "Content-Type": "application/json" },
        body: JSON.stringify(batch.map(({ source_id, status, failure_stage = "" }) =>
          ({ source, source_id, status, failure_stage }))),
        redirect: "error",
      }, 15_000);
      if (!response.ok) throw new Error(`Attachment results could not be recorded (HTTP ${response.status}).`);
      for (const item of batch) delete item.history_pending;
    } catch (error) {
      historyError ??= error;
      for (const item of batch) item.history_pending = true;
    }
  }
  async function queueHistory(item) {
    history.push(item);
    if (history.length === 50) await flushHistory();
  }
  for (const item of completed) {
    if (item.history_pending && /^[1-9][0-9]{0,14}$/.test(item.source_id)) await queueHistory(item);
  }
  for (const attachment of targets) {
    const result = await transfer(attachment, context);
    attachments.push(result);
    if (result.error_code === 'plugin_disabled') {
      stopped = result.error_code;
      break;
    }
    const { source_id, retryable } = result;
    if (!retryable && /^[1-9][0-9]{0,14}$/.test(source_id)) {
      await queueHistory(result);
    }
  }
  await flushHistory();
  const summary = {
    selected: completed.length + targets.length,
    uploaded: 0,
    already_imported: 0,
    failed: 0,
    unprocessed: targets.length - attachments.length,
  };
  const allAttachments = [...completed, ...attachments];
  for (const { status } of allAttachments) summary[status]++;
  const unprocessed_attachment_ids = targets.slice(attachments.length).map(({ source_id }) => source_id);
  console.log(JSON.stringify({
    format: 'vjblog-wxr-media-transfer', version: 1, source, destination_origin: origin.origin,
    attachments: allAttachments, summary, stopped, unprocessed_attachment_ids,
  }, null, 2));
  if (historyError) throw historyError;

  if (summary.failed > 0) process.exitCode = 1;
}

main().catch((error) => {
  console.error(error.message);
  process.exitCode = 1;
});
