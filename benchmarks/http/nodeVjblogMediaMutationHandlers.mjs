import { randomBytes } from "node:crypto";
import { existsSync, mkdirSync, statSync, unlinkSync, writeFileSync } from "node:fs";
import { basename, join } from "node:path";
import Busboy from "busboy";

const MAX_UPLOAD_BYTES = 10 * 1024 * 1024;
const SUPPORTED = "PNG, JPEG, WEBP, GIF, PDF, ZIP, TXT, JSON, CSV, MP3, WAV, OGG, MP4, WEBM, MOV up to 10 MB";
const MIME_BY_EXTENSION = new Map([
  [".png", "image/png"], [".jpg", "image/jpeg"], [".jpeg", "image/jpeg"], [".webp", "image/webp"],
  [".gif", "image/gif"], [".pdf", "application/pdf"], [".zip", "application/zip"], [".txt", "text/plain"],
  [".json", "application/json"], [".csv", "text/csv"], [".mp3", "audio/mpeg"], [".wav", "audio/wav"],
  [".ogg", "audio/ogg"], [".mp4", "video/mp4"], [".webm", "video/webm"], [".mov", "video/quicktime"],
]);

const MESSAGES = {
  uploadFile: "A browser-selected file is required.", filename: "Every uploaded file must have a browser-provided filename.",
  empty: "The uploaded file payload was empty.", tooLarge: "Uploaded file exceeds the 10 MB limit.",
  alt: "Alt text is required.", unsupported: `Unsupported upload type. Allowed types: ${SUPPORTED}`,
  replacementLimit: "Only one replacement file can be submitted at a time.",
  replacementFile: "A browser-selected replacement file is required.", replacementEmpty: "The replacement file payload was empty.",
  replacementTooLarge: "Replacement file exceeds the 10 MB limit.",
  replacementMime: "Replacement file must keep the same MIME type as the current asset.",
  replacementWrite: "Could not write the replacement file.",
  replacementMetadata: "Could not update media metadata after replacing the file.",
};

function error(response, status, code, message) {
  return response.status(status).json({ error: code, message });
}

function parsePositiveInteger(value) {
  const text = String(value ?? "").trim();
  if (!/^[0-9]+$/.test(text)) return -1;
  const number = Number(text);
  return Number.isSafeInteger(number) && number > 0 ? number : -1;
}

function mediaId(request) {
  return parsePositiveInteger(request.params.id);
}

function safeUploadName(input, fallback) {
  const name = String(input ?? "").trim();
  if (name && !name.includes("/") && !name.includes("\\") && !name.startsWith(".") && !name.includes("..")) return name;
  let slug = name.toLowerCase().replace(/[^a-z0-9._ -]/g, "").replaceAll(" ", "-");
  while (slug.includes("--")) slug = slug.replaceAll("--", "-");
  while (slug.startsWith(".")) slug = slug.slice(1);
  return slug || fallback;
}

function validateUpload(name, rawMime, contents) {
  const mime = !rawMime || rawMime.toLowerCase() === "application/octet-stream"
    ? MIME_BY_EXTENSION.get(join("", name).slice(name.lastIndexOf(".")).toLowerCase()) ?? "application/octet-stream"
    : rawMime.trim().toLowerCase();
  const expected = MIME_BY_EXTENSION.get(name.slice(name.lastIndexOf(".")).toLowerCase()) ?? "application/octet-stream";
  const text = contents.toString("utf8").toLowerCase();
  if (!name || !MIME_BY_EXTENSION.has(name.slice(name.lastIndexOf(".")).toLowerCase()) || expected !== mime ||
      text.includes("<script") || text.includes("<svg") || text.includes("javascript:")) {
    return { ok: false, mime };
  }
  let signature = true;
  if (mime === "image/png") signature = contents.includes(Buffer.from("PNG"));
  else if (mime === "image/jpeg") signature = contents.includes(Buffer.from("JFIF")) || contents.includes(Buffer.from("Exif"));
  else if (mime === "image/webp" || mime === "audio/wav") signature = contents.length >= 12 && contents.subarray(0, 4).toString() === "RIFF";
  else if (mime === "image/gif") signature = contents.subarray(0, 6).toString() === "GIF87a" || contents.subarray(0, 6).toString() === "GIF89a";
  else if (mime === "application/pdf") signature = contents.subarray(0, 5).toString() === "%PDF-";
  else if (mime === "application/zip") signature = contents.subarray(0, 2).toString() === "PK";
  else if (mime === "audio/ogg") signature = contents.subarray(0, 4).toString() === "OggS";
  else if (mime === "video/mp4" || mime === "video/quicktime") signature = contents.length >= 12 && contents.subarray(4, 8).toString() === "ftyp";
  else if (mime === "video/webm") signature = text.includes("webm");
  return { ok: signature, mime };
}

function parseMultipart(request) {
  return new Promise((resolve, reject) => {
    let parser;
    try {
      parser = Busboy({ headers: request.headers, limits: { fileSize: MAX_UPLOAD_BYTES, files: 256, fields: 256, parts: 512 } });
    } catch (cause) {
      reject(cause);
      return;
    }
    const fields = Object.create(null);
    const files = [];
    let failure;
    parser.on("field", (name, value) => { fields[name] = value; });
    parser.on("file", (fieldName, stream, info) => {
      const chunks = [];
      let size = 0;
      stream.on("data", chunk => { size += chunk.length; chunks.push(chunk); });
      stream.on("limit", () => { failure ??= new Error("file_limit"); });
      stream.on("error", reject);
      stream.on("end", () => files.push({ fieldName, filename: info.filename, mimeType: info.mimeType, contents: Buffer.concat(chunks, size) }));
    });
    parser.on("error", reject);
    parser.on("close", () => failure ? reject(failure) : resolve({ fields, files }));
    parser.end(request.rawBody);
  });
}

function mediaPath(root, storagePath) {
  const stored = String(storagePath ?? "");
  return join(root, stored.startsWith("/") ? stored.slice(1) : stored);
}

async function findMedia(readOne, id) {
  return readOne(`SELECT id, storage_path, original_name, mime_type, size_bytes, alt_text, created_at
    FROM media WHERE id = ? LIMIT 1`, [id]);
}

async function deleteMediaRow(write, id) {
  const idText = String(id);
  await write("UPDATE posts SET cover_media_id = 0, updated_at = CURRENT_TIMESTAMP WHERE cover_media_id = ?", [id]);
  await write("UPDATE pages SET cover_media_id = 0, updated_at = CURRENT_TIMESTAMP WHERE cover_media_id = ?", [id]);
  await write("UPDATE users SET avatar_media_id = 0 WHERE avatar_media_id = ?", [id]);
  await write("UPDATE post_revisions SET cover_media_id = 0 WHERE cover_media_id = ?", [id]);
  await write("UPDATE page_revisions SET cover_media_id = 0 WHERE cover_media_id = ?", [id]);
  await write("UPDATE site_settings SET value = '0', updated_at = CURRENT_TIMESTAMP WHERE key = 'site_logo_media_id' AND value = ?", [idText]);
  await write("UPDATE site_settings SET value = '0', updated_at = CURRENT_TIMESTAMP WHERE key = 'site_favicon_media_id' AND value = ?", [idText]);
  await write("DELETE FROM media WHERE id = ?", [id]);
}

function uniqueStoredPath(root, originalName) {
  const dot = originalName.lastIndexOf(".");
  const extension = dot > 0 ? originalName.slice(dot) : "";
  const rawBase = dot > 0 ? originalName.slice(0, dot) : originalName;
  let base = rawBase.toLowerCase().replace(/[^a-z0-9._ -]/g, "").replaceAll(" ", "-") || "media-upload";
  while (base.includes("--")) base = base.replaceAll("--", "-");
  const filename = `${base}-${randomBytes(16).toString("base64url")}${extension}`;
  const directory = join(root, "media", "uploads");
  mkdirSync(directory, { recursive: true });
  return join(directory, filename);
}

function mediaObject(row) {
  return { id: String(row.id), storage_path: row.storage_path, original_name: row.original_name,
    mime_type: row.mime_type, size_bytes: String(row.size_bytes), alt_text: row.alt_text, created_at: row.created_at };
}

async function uploadFiles({ root, files, altText, readOne, write }) {
  const created = [];
  const uploads = files.filter(file => file.fieldName === "file");
  if (!uploads.length) return { response: [400, "validation_error", MESSAGES.uploadFile] };
  for (const file of uploads) {
    let originalName = String(file.filename ?? "").trim();
    let mimeType = file.mimeType ?? "";
    if (!originalName) return { response: [400, "validation_error", MESSAGES.filename] };
    if (!file.contents.length) return { response: [400, "validation_error", MESSAGES.empty] };
    if (file.contents.length > MAX_UPLOAD_BYTES) return { response: [413, "payload_too_large", MESSAGES.tooLarge] };
    const validation = validateUpload(originalName, mimeType, file.contents);
    mimeType = validation.mime;
    if (!validation.ok) return { response: [415, "unsupported_media_type", MESSAGES.unsupported] };
    originalName = safeUploadName(originalName, "media-upload");
    const storagePath = uniqueStoredPath(root, originalName);
    try {
      writeFileSync(storagePath, file.contents, { flag: "wx" });
    } catch {
      return { response: [500, "internal_error", "Could not write the uploaded file to disk."] };
    }
    const storageRelative = `/media/uploads/${basename(storagePath)}`;
    let insert;
    try {
      insert = await write(`INSERT INTO media (storage_path, original_name, mime_type, size_bytes, alt_text)
        VALUES (?, ?, ?, ?, ?)`, [storageRelative, originalName, mimeType, file.contents.length, altText]);
    } catch {
      unlinkSync(storagePath);
      return { response: [500, "internal_error", "Could not persist media metadata."] };
    }
    const row = await findMedia(readOne, Number(insert.lastInsertRowid));
    if (row) created.push(mediaObject(row));
  }
  return { created };
}

export function registerMediaMutationHandlers(app, { root, readOne, write, requireAuthenticatedUser }) {
  app.post("/api/v1/admin/media", async (request, response) => {
    if (!await requireAuthenticatedUser(request, response)) return;
    if (!/^multipart\/form-data\b/i.test(request.get("content-type") ?? "")) {
      return error(response, 400, "invalid_request", "Multipart form data is required.");
    }
    let form;
    try { form = await parseMultipart(request); }
    catch (cause) {
      return error(response, cause.message === "file_limit" ? 413 : 400, cause.message === "file_limit" ? "payload_too_large" : "invalid_request",
        cause.message === "file_limit" ? MESSAGES.tooLarge : "Multipart form data is invalid.");
    }
    const result = await uploadFiles({ root, files: form.files, altText: String(form.fields.alt_text ?? "").trim(), readOne, write });
    if (result.response) return error(response, ...result.response);
    return response.status(201).json({ media: result.created });
  });

  app.patch("/api/v1/admin/media/:id", async (request, response) => {
    if (!await requireAuthenticatedUser(request, response)) return;
    const id = mediaId(request);
    const media = await findMedia(readOne, id);
    if (id <= 0 || !media) return error(response, 404, "not_found", "Media not found.");
    let altText;
    let replacementFiles = [];
    const contentType = request.get("content-type") ?? "";
    if (/^multipart\/form-data\b/i.test(contentType)) {
      let form;
      try { form = await parseMultipart(request); }
      catch (cause) {
        return error(response, cause.message === "file_limit" ? 413 : 400,
          cause.message === "file_limit" ? "payload_too_large" : "invalid_request",
          cause.message === "file_limit" ? MESSAGES.replacementTooLarge : "Multipart form data is invalid.");
      }
      altText = String(form.fields.alt_text ?? "").trim();
      replacementFiles = form.files.filter(file => file.fieldName === "replacement_file");
      if (replacementFiles.length > 1) return error(response, 400, "validation_error", MESSAGES.replacementLimit);
    } else {
      if (!request.body || typeof request.body !== "object" || Array.isArray(request.body)) {
        return error(response, 400, "invalid_request", "A JSON object is required.");
      }
      altText = typeof request.body.alt_text === "string" ? request.body.alt_text.trim() : "";
    }
    if (!altText) return error(response, 400, "validation_error", MESSAGES.alt);
    const replacement = replacementFiles[0];
    if (replacement) {
      const filename = String(replacement.filename ?? "").trim();
      let mime = replacement.mimeType ?? "";
      if (!filename) return error(response, 400, "validation_error", MESSAGES.replacementFile);
      if (!replacement.contents.length) return error(response, 400, "validation_error", MESSAGES.replacementEmpty);
      if (replacement.contents.length > MAX_UPLOAD_BYTES) return error(response, 413, "payload_too_large", MESSAGES.replacementTooLarge);
      const validation = validateUpload(filename, mime, replacement.contents);
      mime = validation.mime;
      if (!validation.ok) return error(response, 415, "unsupported_media_type", MESSAGES.unsupported);
      if (mime !== media.mime_type) return error(response, 400, "validation_error", MESSAGES.replacementMime);
      const path = mediaPath(root, media.storage_path);
      try { writeFileSync(path, replacement.contents); }
      catch { return error(response, 500, "internal_error", MESSAGES.replacementWrite); }
      try { await write("UPDATE media SET alt_text = ?, size_bytes = ? WHERE id = ?", [altText, replacement.contents.length, id]); }
      catch { return error(response, 500, "internal_error", MESSAGES.replacementMetadata); }
    } else {
      try { await write("UPDATE media SET alt_text = ? WHERE id = ?", [altText, id]); }
      catch { return error(response, 500, "internal_error", "Could not update media metadata."); }
    }
    return response.json({ media: mediaObject(await findMedia(readOne, id)) });
  });

  app.delete("/api/v1/admin/media/:id", async (request, response) => {
    if (!await requireAuthenticatedUser(request, response)) return;
    const id = mediaId(request);
    const media = await findMedia(readOne, id);
    if (id <= 0 || !media) return error(response, 404, "not_found", "Media not found.");
    const path = mediaPath(root, media.storage_path);
    try {
      if (existsSync(path) && statSync(path).isFile()) unlinkSync(path);
    } catch {
      return error(response, 500, "internal_error", "Could not remove the stored media file.");
    }
    try { await deleteMediaRow(write, id); }
    catch { return error(response, 500, "internal_error", "Could not remove the media metadata row."); }
    return response.json({ ok: true, id: String(id) });
  });

  app.post("/api/v1/admin/media/bulk", async (request, response) => {
    if (!await requireAuthenticatedUser(request, response)) return;
    if (!request.body || typeof request.body !== "object" || Array.isArray(request.body)) {
      return error(response, 400, "invalid_request", "A JSON object is required.");
    }
    const operation = typeof request.body.operation === "string" ? request.body.operation.trim() : "";
    const ids = (Array.isArray(request.body.ids) ? request.body.ids : [])
      .map(parsePositiveInteger).filter(id => id > 0);
    if (!ids.length) return error(response, 400, "validation_error", "At least one media id is required.");
    if (operation === "update_alt_text") {
      const altText = typeof request.body.alt_text === "string" ? request.body.alt_text.trim() : "";
      if (!altText) return error(response, 400, "validation_error", MESSAGES.alt);
      let updated = 0;
      for (const id of ids) {
        if (await findMedia(readOne, id)) {
          await write("UPDATE media SET alt_text = ? WHERE id = ?", [altText, id]);
          updated++;
        }
      }
      return response.json({ ok: true, operation, updated: String(updated) });
    }
    if (operation === "delete") {
      let deleted = 0;
      for (const id of ids) {
        const media = await findMedia(readOne, id);
        if (!media) continue;
        const path = mediaPath(root, media.storage_path);
        try { if (existsSync(path) && statSync(path).isFile()) unlinkSync(path); }
        catch { return error(response, 500, "internal_error", "Could not remove the stored media file."); }
        await deleteMediaRow(write, id);
        deleted++;
      }
      return response.json({ ok: true, operation, deleted: String(deleted) });
    }
    return error(response, 400, "validation_error", "Unsupported media bulk operation.");
  });
}
