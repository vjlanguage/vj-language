#!/usr/bin/env python3
"""Check the VSIX source/package boundary for optional native tooling."""

from __future__ import annotations

import json
import sys
import zipfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
EXTENSION = ROOT / "vscode-vj"


def fail(message: str) -> None:
    print(f"VS Code package contract: FAIL: {message}", file=sys.stderr)
    raise SystemExit(1)


def main() -> int:
    package = json.loads((EXTENSION / "package.json").read_text(encoding="utf-8"))
    properties = package["contributes"]["configuration"]["properties"]
    if properties["vj.vjlsPath"]["default"] != "":
        fail("vj.vjlsPath must default to an empty optional path")
    if properties["vj.format.vjfmtPath"]["default"] != "":
        fail("vj.format.vjfmtPath must default to an empty optional path")

    prepare = (ROOT / "scripts/build/tooling/prepare_vscode_vjls_bundle.sh").read_text(encoding="utf-8")
    if "native runtime omitted" not in prepare:
        fail("prepare script does not declare the TypeScript-only VSIX boundary")

    vscodeignore = (EXTENSION / ".vscodeignore").read_text(encoding="utf-8")
    if "bin/**" not in vscodeignore or "lib/**" not in vscodeignore:
        fail(".vscodeignore must exclude native executable and library directories")
    if "!bin/vjls" in vscodeignore or "!bin/vjfmt" in vscodeignore:
        fail(".vscodeignore must not re-include native tooling")

    for relative in ("bin/vjls", "bin/vjfmt", "lib/libvj_core.dylib", "lib/libvj_core.so"):
        if (EXTENSION / relative).exists():
            fail(f"native payload remains in extension tree: {relative}")

    if len(sys.argv) == 2:
        archive = Path(sys.argv[1])
        if not archive.is_file():
            fail(f"VSIX does not exist: {archive}")
        with zipfile.ZipFile(archive) as package_zip:
            names = package_zip.namelist()
        forbidden = tuple(
            name
            for name in names
            if name.endswith(("/vjls", "/vjls.exe", "/vjfmt", "/vjfmt.exe"))
            or "/libvj_core." in name
        )
        if forbidden:
            fail("native tools leaked into VSIX: " + ", ".join(forbidden))

    print("VS Code package contract: PASS")
    return 0


if __name__ == "__main__":
    if len(sys.argv) > 2:
        raise SystemExit("usage: check_vscode_package_contract.py [package.vsix]")
    raise SystemExit(main())
