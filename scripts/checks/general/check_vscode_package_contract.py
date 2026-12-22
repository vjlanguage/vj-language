#!/usr/bin/env python3
"""Check the VSIX source/package boundary for optional native tooling."""

from __future__ import annotations

import argparse
import json
import sys
import zipfile
from xml.etree import ElementTree
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
EXTENSION = ROOT / "vscode-vj"


def fail(message: str) -> None:
    print(f"VS Code package contract: FAIL: {message}", file=sys.stderr)
    raise SystemExit(1)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", nargs="?", type=Path)
    parser.add_argument("--target", help="expected VSIX target platform")
    args = parser.parse_args()
    if args.target and not args.archive:
        parser.error("--target requires an archive")
    package = json.loads((EXTENSION / "package.json").read_text(encoding="utf-8"))
    properties = package["contributes"]["configuration"]["properties"]
    if properties["vj.vjlsPath"]["default"] != "":
        fail("vj.vjlsPath must default to an empty optional path")
    if properties["vj.format.vjfmtPath"]["default"] != "":
        fail("vj.format.vjfmtPath must default to an empty optional path")

    prepare = (ROOT / "scripts/build/tooling/prepare_vscode_vjls_bundle.sh").read_text(encoding="utf-8")
    if "with standalone vjfmt" not in prepare:
        fail("prepare script does not stage the standalone formatter")

    vscodeignore = (EXTENSION / ".vscodeignore").read_text(encoding="utf-8")
    if "bin/**" not in vscodeignore or "lib/**" not in vscodeignore:
        fail(".vscodeignore must exclude native executable and library directories")
    if "!bin/vjls" in vscodeignore or "!bin/vjfmt" not in vscodeignore:
        fail(".vscodeignore must include vjfmt and exclude vjls")

    for relative in ("bin/vjls", "bin/vjls.exe", "lib/libvj_core.dylib", "lib/libvj_core.so"):
        if (EXTENSION / relative).exists():
            fail(f"native payload remains in extension tree: {relative}")

    if args.archive:
        archive = args.archive
        if not archive.is_file():
            fail(f"VSIX does not exist: {archive}")
        with zipfile.ZipFile(archive) as package_zip:
            names = package_zip.namelist()
            identity = ElementTree.fromstring(package_zip.read("extension.vsixmanifest")).find(".//{*}Identity")
            target = None if identity is None else identity.get("TargetPlatform")
            if target not in {"darwin-arm64", "darwin-x64", "linux-arm64", "linux-x64"}:
                fail("VSIX with a native formatter must declare a supported platform")
            if args.target and target != args.target:
                fail(f"VSIX platform {target} does not match {args.target}")
            bundled = json.loads(package_zip.read("extension/package.json"))
            if any(bundled[key] != package[key] for key in ("publisher", "name", "version")):
                fail("VSIX extension identity does not match source package metadata")
            if "extension/bin/vjfmt" not in names:
                fail("VSIX is missing its standalone formatter")
            if not (package_zip.getinfo("extension/bin/vjfmt").external_attr >> 16) & 0o111:
                fail("VSIX formatter is not executable")
        forbidden = tuple(
            name
            for name in names
            if (name.startswith("extension/bin/") and name != "extension/bin/vjfmt")
            or "/libvj_core." in name
        )
        if forbidden:
            fail("native tools leaked into VSIX: " + ", ".join(forbidden))

    print("VS Code package contract: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
