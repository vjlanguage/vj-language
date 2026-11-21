#!/usr/bin/env python3
"""Keep the published vjblog npm package limited to starter source."""

from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[4]
PACKAGE_ROOT = ROOT / "vjblog"

REQUIRED = {
    "package.json",
    "npm-shrinkwrap.json",
    "vj.json",
    "api.vj",
    "client/package.json",
    "client/package-lock.json",
    "client/src/App.tsx",
    "client/src/AdminPluginControls.tsx",
    "client/src/MarkdownEditor.tsx",
    "client/src/MediaImagePicker.tsx",
    "client/src/api.ts",
    "client/src/api.generated.ts",
    "client/src/mediaImages.ts",
    "client/src/styles.css",
    "API_CONTRACT.md",
    "OPERATIONS.md",
    "config/env.example",
    "config/oss-image-styles.json",
    "scripts/build-api.mjs",
    "scripts/check-oss-image-styles.mjs",
    "scripts/check-public-ingress.mjs",
    "scripts/content-export.mjs",
    "scripts/oss-credentials.mjs",
    "scripts/oss-media-worker.mjs",
    "scripts/start-api.mjs",
    "scripts/wxr-preflight.py",
    "scripts/wxr-transfer-media.mjs",
    "src/api/pluginRoutes.vj",
    "src/services/ossMediaStorage.vj",
}

FORBIDDEN_PREFIXES = (
    "client/node_modules/",
    "client/dist/",
    "client/.vite/",
    ".tmp/",
    "data/",
    "content/",
    "media/uploads/",
    "media/derived/",
)


def fail(message: str) -> int:
    print(f"[FAIL] {message}", file=sys.stderr)
    return 1


def main() -> int:
    result = subprocess.run(
        ["npm", "pack", "--dry-run", "--json"],
        cwd=PACKAGE_ROOT,
        check=False,
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        return fail(result.stderr.strip() or "npm pack --dry-run failed")

    try:
        reports = json.loads(result.stdout)
        files = {entry["path"] for entry in reports[0]["files"]}
    except (ValueError, KeyError, IndexError, TypeError) as error:
        return fail(f"npm pack returned an unreadable file inventory: {error}")

    missing = sorted(REQUIRED - files)
    if missing:
        return fail(f"package is missing required starter files: {', '.join(missing)}")

    forbidden = sorted(
        path for path in files if any(path.startswith(prefix) for prefix in FORBIDDEN_PREFIXES)
    )
    if forbidden:
        return fail(f"package contains runtime/build output: {', '.join(forbidden)}")

    if any(path.endswith(".db") or path.endswith(".sqlite") for path in files):
        return fail("package contains a database artifact")

    env_example = (PACKAGE_ROOT / "config/env.example").read_text()
    readme = (PACKAGE_ROOT / "README.md").read_text()
    operations = (PACKAGE_ROOT / "OPERATIONS.md").read_text()
    for path, text in (("config/env.example", env_example), ("README.md", readme), ("OPERATIONS.md", operations)):
        for variable in (
            "VJBLOG_JWT_ALGORITHM",
            "VJBLOG_JWT_PRIVATE_KEY_HEX",
            "VJBLOG_JWT_PUBLIC_KEY_HEX",
            "VJBLOG_JWT_ALLOW_EPHEMERAL",
        ):
            if variable not in text:
                return fail(f"{path} omits required JWT deployment variable: {variable}")
    if "preserving cookie credentials" in readme or "X-CSRF-Token" in readme:
        return fail("README still describes cookie/CSRF transport as the React deployment contract")

    package_manifest = json.loads((PACKAGE_ROOT / "package.json").read_text())
    scripts = package_manifest.get("scripts", {})
    if scripts.get("build:api") != "node scripts/build-api.mjs":
        return fail("package.json must expose the explicit npm build:api contract")
    if scripts.get("start") != "node scripts/start-api.mjs":
        return fail("package.json must expose the checked-package npm start contract")
    if scripts.get("check:oss-image-styles") != "node scripts/check-oss-image-styles.mjs":
        return fail("package.json must expose the OSS image style diagnostic")
    start_launcher = (PACKAGE_ROOT / "scripts/start-api.mjs").read_text(encoding="utf-8")
    if '["run", apiBinary' not in start_launcher or "VJ_BIN" not in start_launcher:
        return fail("npm start must execute the checked package through the ordinary vj run path")

    print(f"[PASS] npm package inventory contains {len(files)} source files")
    print("[PASS] server and client lockfiles, React source, and OSS style configuration are included")
    print("[PASS] runtime data, node_modules, and client build output are excluded")
    print("[PASS] npm starter docs and environment template require explicit JWT keys")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
