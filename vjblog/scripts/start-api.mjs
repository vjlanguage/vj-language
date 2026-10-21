import { existsSync } from "node:fs";
import { resolve } from "node:path";
import { spawn } from "node:child_process";
import { verifyArtifactManifest } from "./artifact-manifest.mjs";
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
  process.env.VJBLOG_MIGRATE_BINARY?.trim() || resolve(packageRoot, ".vjbuild", "migrate"),
);
const manifestFile = resolve(
  process.env.VJBLOG_ARTIFACT_MANIFEST?.trim() || resolve(packageRoot, ".vjbuild", "artifact-manifest.json"),
);

if (!existsSync(apiBinary)) {
  console.error(`VJBlog API artifact not found: ${apiBinary}`);
  console.error("Run `npm run build:api` once before `npm start`.");
  process.exit(2);
}
if (!vjBinary || !existsSync(vjBinary)) {
  console.error("VJ compiler/runtime binary not found; set VJ_BIN or VJ_ARTIFACT_ROOT.");
  process.exit(2);
}

try {
  verifyArtifactManifest({ packageRoot, manifestFile, apiBinary, migrationBinary });
} catch (error) {
  console.error(error.message);
  console.error("Run `npm run build:api` to rebuild the matching API artifact pair.");
  process.exit(2);
}

const child = spawn(vjBinary, ["run", apiBinary, "--", ...process.argv.slice(2)], {
    cwd: packageRoot,
    env: {
        ...process.env,
        VJBLOG_PACKAGE_ROOT: process.env.VJBLOG_PACKAGE_ROOT?.trim() || packageRoot,
        VJ_ARTIFACT_ROOT: configuredArtifactRoot ||
          (existsSync(bundledVj) ? bundledArtifactRoot : process.env.VJ_ARTIFACT_ROOT),
    },
  stdio: "inherit",
});

for (const signal of ["SIGINT", "SIGTERM"]) {
  process.on(signal, () => child.kill(signal));
}

child.on("error", (error) => {
  console.error(`Failed to start VJBlog API: ${error.message}`);
  process.exit(1);
});
child.on("exit", (code, signal) => {
  if (signal) process.exit(1);
  process.exit(code ?? 1);
});
