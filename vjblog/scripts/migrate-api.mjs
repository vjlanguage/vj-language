import { existsSync } from "node:fs";
import { resolve } from "node:path";
import { spawn } from "node:child_process";
import { loadPackageEnv } from "./env-file.mjs";

const packageRoot = resolve(import.meta.dirname, "..");
loadPackageEnv(packageRoot);
const configuredArtifactRoot = process.env.VJ_ARTIFACT_ROOT?.trim();
const bundledArtifactRoot = resolve(packageRoot, "runtime");
const bundledVj = resolve(bundledArtifactRoot, "bin", "vj");
const vjBinary = process.env.VJ_BIN?.trim() ||
  (configuredArtifactRoot ? resolve(configuredArtifactRoot, "bin", "vj") : "") ||
  (existsSync(bundledVj) ? bundledVj : "");
const apiBinary = resolve(
  process.env.VJBLOG_API_BINARY?.trim() || resolve(packageRoot, ".vjbuild", "api"),
);
const migrationBinary = resolve(
  process.env.VJBLOG_MIGRATE_BINARY?.trim() || resolve(apiBinary, "..", "migrate"),
);

if (!existsSync(migrationBinary)) {
  console.error(`VJBlog migration artifact not found: ${migrationBinary}`);
  console.error("Run `npm run build:api` once before `npm run migrate`.");
  process.exit(2);
}
if (!vjBinary || !existsSync(vjBinary)) {
  console.error("VJ compiler/runtime binary not found; set VJ_BIN or VJ_ARTIFACT_ROOT.");
  process.exit(2);
}

const child = spawn(vjBinary, ["run", migrationBinary, "--", ...process.argv.slice(2)], {
  cwd: packageRoot,
  env: {
    ...process.env,
    VJBLOG_PACKAGE_ROOT: process.env.VJBLOG_PACKAGE_ROOT?.trim() || packageRoot,
  },
  stdio: "inherit",
});

child.on("error", (error) => {
  console.error(`Failed to start VJBlog migration: ${error.message}`);
  process.exit(1);
});
child.on("exit", (code, signal) => {
  if (signal) process.exit(1);
  process.exit(code ?? 1);
});
