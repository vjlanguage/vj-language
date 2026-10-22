import { createHash } from "node:crypto";
import { existsSync, readFileSync, renameSync, statSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";
import { loadPackageEnv } from "./env-file.mjs";

export const ARTIFACT_MANIFEST_SCHEMA = 1;

function sha256File(path) {
  const hash = createHash("sha256");
  hash.update(readFileSync(path));
  return hash.digest("hex");
}

function descriptor(path, packageRoot) {
  const absolute = resolve(path);
  return {
    file: absolute.startsWith(`${packageRoot}/`)
      ? absolute.slice(packageRoot.length + 1)
      : absolute,
    size: statSync(absolute).size,
    sha256: sha256File(absolute),
  };
}

export function writeArtifactManifest({ packageRoot, manifestFile, apiBinary, migrationBinary }) {
  const packageJson = JSON.parse(readFileSync(resolve(packageRoot, "package.json"), "utf8"));
  const manifest = {
    schema: ARTIFACT_MANIFEST_SCHEMA,
    package: { name: packageJson.name, version: packageJson.version },
    target: { platform: process.platform, arch: process.arch },
    artifacts: {
      api: descriptor(apiBinary, packageRoot),
      migration: descriptor(migrationBinary, packageRoot),
    },
  };
  const temporary = `${manifestFile}.${process.pid}.tmp`;
  writeFileSync(temporary, `${JSON.stringify(manifest, null, 2)}\n`, "utf8");
  renameSync(temporary, manifestFile);
}

export function verifyArtifactManifest({ packageRoot, manifestFile, apiBinary, migrationBinary }) {
  if (!existsSync(manifestFile)) {
    throw new Error(`VJBlog artifact manifest not found: ${manifestFile}`);
  }
  let manifest;
  try {
    manifest = JSON.parse(readFileSync(manifestFile, "utf8"));
  } catch (error) {
    throw new Error(`VJBlog artifact manifest is invalid: ${error.message}`);
  }
  if (manifest.schema !== ARTIFACT_MANIFEST_SCHEMA) {
    throw new Error(`VJBlog artifact manifest schema ${manifest.schema ?? "missing"} is unsupported`);
  }
  if (manifest.target?.platform !== process.platform || manifest.target?.arch !== process.arch) {
    throw new Error(
      `VJBlog artifact target mismatch: manifest=${manifest.target?.platform}/${manifest.target?.arch} ` +
      `host=${process.platform}/${process.arch}`,
    );
  }
  for (const [name, path] of [["api", apiBinary], ["migration", migrationBinary]]) {
    const expected = manifest.artifacts?.[name];
    const actualPath = resolve(path);
    if (!expected || !existsSync(actualPath)) {
      throw new Error(`VJBlog ${name} artifact is missing: ${actualPath}`);
    }
    const actual = descriptor(actualPath, packageRoot);
    if (actual.size !== expected.size || actual.sha256 !== expected.sha256) {
      throw new Error(
        `VJBlog ${name} artifact does not match its manifest: ` +
        `expected=${expected.sha256}/${expected.size} actual=${actual.sha256}/${actual.size}`,
      );
    }
  }
  return manifest;
}

if (import.meta.main) {
  const packageRoot = resolve(import.meta.dirname, "..");
  loadPackageEnv(packageRoot);
  const apiBinary = process.env.VJBLOG_API_BINARY?.trim() || resolve(packageRoot, ".vjbuild", "api");
  const migrationBinary = process.env.VJBLOG_MIGRATE_BINARY?.trim() || resolve(packageRoot, ".vjbuild", "migrate");
  const manifestFile = process.env.VJBLOG_ARTIFACT_MANIFEST?.trim() ||
    resolve(packageRoot, ".vjbuild", "artifact-manifest.json");
  verifyArtifactManifest({ packageRoot, manifestFile, apiBinary, migrationBinary });
  console.log(`VJBlog artifact manifest: PASS (${manifestFile})`);
}
