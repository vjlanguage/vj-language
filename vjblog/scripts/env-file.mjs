import { loadEnvFile } from "node:process";
import { resolve } from "node:path";

// Defaults are installed before configuration is read; process values win.
export function loadPackageEnv(packageRoot) {
  const explicit = process.env.VJ_ENV_FILE;
  const file = explicit !== undefined ? resolve(explicit) : resolve(packageRoot, ".env");
  try {
    loadEnvFile(file);
  } catch (error) {
    if (explicit === undefined && error.code === "ENOENT") return;
    throw new Error(`Environment file could not be loaded: ${file}`);
  }
}
