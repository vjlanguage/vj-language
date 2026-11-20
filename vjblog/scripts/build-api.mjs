import { existsSync, mkdirSync } from "node:fs";
import { resolve } from "node:path";
import { spawnSync } from "node:child_process";
import { writeArtifactManifest } from "./artifact-manifest.mjs";
import { loadPackageEnv } from "./env-file.mjs";

const packageRoot = resolve(import.meta.dirname, "..");
loadPackageEnv(packageRoot);
const repositoryRoot = resolve(process.env.VJ_WORKSPACE_ROOT?.trim() || resolve(packageRoot, ".."));
const configuredArtifactRoot = process.env.VJ_ARTIFACT_ROOT?.trim();
function resolveConfiguredPath(value) {
  if (!value) return "";
  if (value.startsWith("/")) return resolve(value);
  const candidates = [
    resolve(process.cwd(), value),
    resolve(packageRoot, value),
    resolve(packageRoot, "..", value),
  ];
  return candidates.find(candidate => existsSync(candidate)) || candidates[0];
}

const bundledArtifactRoot = resolve(packageRoot, "runtime");
const bundledArtifactBinary = resolve(bundledArtifactRoot, "bin", "vj");
const artifactRoot = resolveConfiguredPath(configuredArtifactRoot) ||
  (existsSync(bundledArtifactBinary) ? bundledArtifactRoot : "");
const vjBinary = process.env.VJ_BIN?.trim() ||
  (artifactRoot ? resolve(artifactRoot, "bin", "vj") : "");
const output = resolve(
  process.env.VJBLOG_API_BINARY?.trim() || resolve(packageRoot, ".vjbuild", "api"),
);
const migrationOutput = resolve(
  process.env.VJBLOG_MIGRATE_BINARY?.trim() || resolve(output, "..", "migrate"),
);

if (!vjBinary) {
  console.error("VJ_BIN, VJ_ARTIFACT_ROOT, or package runtime/bin/vj is required to build the VJBlog API.");
  console.error("Example: VJ_ARTIFACT_ROOT=/path/to/vj-artifact npm run build:api");
  process.exit(2);
}

function build(entry, destination) {
  mkdirSync(resolve(destination, ".."), { recursive: true });
  return spawnSync(
    vjBinary,
    [
      "build",
      resolve(packageRoot, entry),
    "--emit",
    "program",
    "-o",
      destination,
    ],
    {
      cwd: repositoryRoot,
      env: {
        ...process.env,
        ...(artifactRoot ? { VJ_ARTIFACT_ROOT: artifactRoot } : {}),
        VJBLOG_PACKAGE_ROOT: packageRoot,
      },
      stdio: "inherit",
    },
  );
}

for (const [entry, destination] of [["api.vj", output], ["migrate.vj", migrationOutput]]) {
  const result = build(entry, destination);
  if (result.error) {
    console.error(`Failed to launch VJ compiler for ${entry}: ${result.error.message}`);
    process.exit(1);
  }
  if (result.status !== 0) process.exit(result.status ?? 1);
}

writeArtifactManifest({
  packageRoot,
  manifestFile: resolve(output, "..", "artifact-manifest.json"),
  apiBinary: output,
  migrationBinary: migrationOutput,
});
