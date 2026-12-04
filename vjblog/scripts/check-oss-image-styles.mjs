import { randomUUID } from "node:crypto";
import { resolve } from "node:path";
import { setTimeout as delay } from "node:timers/promises";
import imageStyles from "../config/oss-image-styles.json" with { type: "json" };
import { loadPackageEnv } from "./env-file.mjs";
import { createOSSClient } from "./oss-credentials.mjs";
import { ossConfiguration } from "./oss-media-worker.mjs";

const requireSharedCache = process.argv.includes("--require-shared-cache");
const checkExpiry = process.argv.includes("--check-expiry");
const checkReplacement = process.argv.includes("--check-replacement");
// A solid 1920 × 32 PNG is wider than every configured variant.
const png = Buffer.from(
  "iVBORw0KGgoAAAANSUhEUgAAB4AAAAAgCAAAAADWcjp6AAAAr0lEQVR4nO3OQQEAMBACIKMv+lqcDyEBeQDAubQDALAo7QAALEo7AACL0g4AwKK0AwCwKO0AACxKOwAAi9IOAMCitAMAsCjtAAAsSjsAAIvSDgDAorQDALAo7QAALEo7AACL0g4AwKK0AwCwKO0AACxKOwAAi9IOAMCitAMAsCjtAAAsSjsAAIvSDgDAorQDALAo7QAALEo7AACL0g4AwKK0AwCwKO0AACxKOwAAiz5SIwcJM7K7CAAAAABJRU5ErkJggg==",
  "base64",
);

const replacementPng = Buffer.from("iVBORw0KGgoAAAANSUhEUgAAB4AAAAAgCAAAAADWcjp6AAAAl0lEQVR4nO3VMQ0AMAzAsPIHPZXFctRGkC/zAIDvpg4AgIsMGAACBgwAAQMGgIABA0DAgAEgYMAAEDBgAAgYMAAEDBgAAgYMAAEDBoCAAQNAwIABIGDAABAwYAAIGDAABAwYAAIGDAABAwaAgAEDQMCAASBgwAAQMGAACBgwAAQMGAACBgwAAQMGgIABA0DAgAEgYMAAEFiCki3zOs91lAAAAABJRU5ErkJggg==", "base64");

function webpWidth(image) {
  if (image.length < 30 || image.toString("ascii", 0, 4) !== "RIFF" ||
      image.toString("ascii", 8, 12) !== "WEBP") return null;
  switch (image.toString("ascii", 12, 16)) {
    case "VP8X": return image.readUIntLE(24, 3) + 1;
    case "VP8L": return image[20] === 0x2f ? (image.readUInt16LE(21) & 0x3fff) + 1 : null;
    case "VP8 ": return image.readUIntBE(23, 3) === 0x9d012a ? image.readUInt16LE(26) & 0x3fff : null;
    default: return null;
  }
}

function styleResult(slot, style, status, type, body) {
  const expectedWidth = Number(/-(\d+)$/.exec(style)?.[1]);
  const width = type?.split(";")[0] === "image/webp" ? webpWidth(body) : null;
  return { slot, style, status, bytes: body.length, width, expected_width: expectedWidth, ok: status === 200 && width === expectedWidth };
}

async function checkStyle(client, configuration, object, slot, style, replacement = false) {
  const process = `style/${style}`;
  if (configuration.publicOrigin) {
    const expires = checkExpiry ? 10 : 60;
    const signed = new URL(await client.asyncSignatureUrl(object, { method: "GET", expires, process }));
    const expiryCheckTime = Date.now() + (expires + 2) * 1000;
    const url = `${configuration.publicOrigin}${signed.pathname}${signed.search}`;
    const fetchVariant = () => fetch(url, { redirect: "error", signal: AbortSignal.timeout(5000) });
    const response = await fetchVariant();
    const body = Buffer.from(await response.arrayBuffer());
    const result = styleResult(slot, style, response.status, response.headers.get("content-type"), body);
    if (!result.ok) return result;
    if (replacement) {
      const etag = response.headers.get("etag");
      if (!etag) return { ...result, ok: false, replacement: { reason: "missing_etag" } };
      const conditional = () => fetch(url, {
        headers: { "If-None-Match": etag }, redirect: "error", signal: AbortSignal.timeout(5000),
      });
      const before = await conditional();
      await before.body?.cancel();
      // The same pixels in a different color must produce different bytes in every style.
      await client.put(object, replacementPng, { mime: "image/png", headers: { "Cache-Control": "public, max-age=30" } });
      const after = await conditional();
      const updated = Buffer.from(await after.arrayBuffer());
      const changedBody = !body.equals(updated);
      const changedEtag = !!after.headers.get("etag") && etag !== after.headers.get("etag");
      const validReplacement = styleResult(slot, style, after.status, after.headers.get("content-type"), updated).ok;
      return { ...result, ok: before.status === 304 && validReplacement && changedBody && changedEtag,
        replacement: { before: before.status, after: after.status, changed_body: changedBody, changed_etag: changedEtag } };
    }
    const repeat = await fetchVariant();
    const repeatBody = Buffer.from(await repeat.arrayBuffer());
    const firstRequestId = response.headers.get("x-oss-request-id");
    const repeatRequestId = repeat.headers.get("x-oss-request-id");
    const sameBody = body.equals(repeatBody);
    const cacheStatus = repeat.headers.get("cache-status") ?? repeat.headers.get("x-cache");
    const sharedCacheHit = /(?:^|[;,\s])hit(?:$|[;,\s])/i.test(cacheStatus ?? "");
    let expired;
    if (checkExpiry) {
      await delay(Math.max(0, expiryCheckTime - Date.now()));
      const response = await fetchVariant();
      expired = { status: response.status, rejected: response.status === 403 };
      await response.body?.cancel();
    }
    return {
      ...result,
      ok: repeat.status === 200 && sameBody && (!requireSharedCache || sharedCacheHit) && (!expired || expired.rejected),
      ...(expired && { expired }),
      repeat: {
        status: repeat.status,
        same_body: sameBody,
        age: repeat.headers.get("age"),
        cache_control: repeat.headers.get("cache-control"),
        cache_status: cacheStatus,
        shared_cache_hit: sharedCacheHit,
        distinct_oss_request_id: firstRequestId && repeatRequestId ? firstRequestId !== repeatRequestId : null,
      },
    };
  }
  const { res, content } = await client.get(object, { process });
  return styleResult(slot, style, res.status, res.headers["content-type"], content);
}

try {
  loadPackageEnv(resolve(import.meta.dirname, ".."));
  const configuration = ossConfiguration(process.env);
  if (!configuration) throw new Error("Configure Alibaba Cloud OSS before checking image styles.");
  if ((requireSharedCache || checkExpiry || checkReplacement) && !configuration.publicOrigin) throw new Error("A public OSS proxy is required.");
  if (checkReplacement && (requireSharedCache || checkExpiry)) throw new Error("Run replacement verification separately.");
  const client = await createOSSClient(configuration);
  const object = `${configuration.prefix}/.probe/${randomUUID()}.png`;
  let results;
  if (checkReplacement) {
    results = await Promise.all(Object.entries(imageStyles).map(async ([slot, style]) => {
      const fixture = `${object.slice(0, -4)}-${slot}.png`;
      try {
        await client.put(fixture, png, { mime: "image/png", headers: { "Cache-Control": "public, max-age=30" } });
        return await checkStyle(client, configuration, fixture, slot, style, true);
      } finally {
        await client.delete(fixture);
      }
    }));
  } else {
    try {
      await client.put(object, png, { mime: "image/png", headers: { "Cache-Control": requireSharedCache || checkExpiry ? "public, max-age=30" : "no-store" } });
      results = await Promise.all(Object.entries(imageStyles).map(async ([slot, style]) => {
        try {
          return await checkStyle(client, configuration, object, slot, style);
        } catch (error) {
          return { slot, style, status: error.status ?? null, ok: false };
        }
      }));
    } finally {
      await client.delete(object);
    }
  }
  console.log(JSON.stringify({ public_origin: configuration.publicOrigin || null, styles: results }, null, 2));
  if (results.some(({ ok }) => !ok)) process.exitCode = 1;
} catch {
  console.error("OSS image-style check could not complete. Verify the configured credentials and probe-object permissions.");
  process.exitCode = 1;
}
