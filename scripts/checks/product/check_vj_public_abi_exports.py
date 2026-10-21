#!/usr/bin/env python3
"""Inventory current Mach-O global symbols against the declared public VJ ABI."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
from typing import Any


ROOT = Path(__file__).resolve().parents[3]
DEFAULT_MANIFEST = ROOT / "docs/design/vj-public-abi-exports-2026-10-21.txt"
PUBLIC_HEADERS = tuple(ROOT / "include/vj" / name for name in
                       ("vm.hpp", "gc.hpp", "async.hpp", "event_loop.hpp", "ffi.hpp", "runtime.hpp", "workflow.hpp"))
DECLARATION = re.compile(r"\b(vj_[A-Za-z0-9_]+)\s*\(")
MANIFEST_SYMBOL = re.compile(r"vj_[A-Za-z0-9_]+\Z")


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--manifest", type=Path, default=DEFAULT_MANIFEST)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    declared: set[str] = set()
    for header in PUBLIC_HEADERS:
        declared.update(DECLARATION.findall(header.read_text(encoding="utf-8")))
    manifest = args.manifest.resolve(strict=True)
    manifest_names = [line.strip() for line in manifest.read_text(encoding="utf-8").splitlines()
                      if line.strip() and not line.lstrip().startswith("#")]
    manifest_valid = (
        len(manifest_names) == len(set(manifest_names))
        and manifest_names == sorted(manifest_names)
        and all(MANIFEST_SYMBOL.fullmatch(name) for name in manifest_names)
        and set(manifest_names) == declared
    )
    try:
        nm = subprocess.run(["nm", "-gU", str(binary)], capture_output=True, text=True, check=True)
    except (OSError, subprocess.CalledProcessError) as error:
        raise SystemExit(f"unable to inspect global symbols with nm: {error}") from error
    symbols = []
    for line in nm.stdout.splitlines():
        fields = line.split()
        if len(fields) >= 3:
            symbols.append(fields[-1])
    vj_exports = sorted({symbol[1:] for symbol in symbols if symbol.startswith("_vj_")})
    mangled_count = sum(symbol.startswith("__Z") for symbol in symbols)
    sqlite_count = sum(symbol.startswith("_sqlite") for symbol in symbols)
    file_type = subprocess.run(["file", "-b", str(binary)], capture_output=True,
                               text=True, check=True).stdout.strip()
    static_executable = "Mach-O 64-bit executable" in file_type
    shared_library = "Mach-O 64-bit dynamically linked shared library" in file_type
    if not static_executable and not shared_library:
        raise SystemExit(f"unsupported ABI artifact kind: {file_type}")
    release_inventory = ("not-applicable-static-product" if static_executable
                         else "required-shared-library-map")
    audit_status = "passed-scoped" if manifest_valid and static_executable else "audit-open"
    result: dict[str, Any] = {
        "schema": "vj.public-abi-export-inventory.v1",
        "status": audit_status,
        "scope": "current macOS ReleaseSafe executable global-symbol inventory; this is not a release shared-library export map",
        "producer": {"path": str(binary), "sha256": digest(binary)},
        "headers": [str(path.relative_to(ROOT)) for path in PUBLIC_HEADERS],
        "manifest": {"path": str(manifest.relative_to(ROOT)) if manifest.is_relative_to(ROOT) else str(manifest),
                     "sha256": digest(manifest), "entryPointCount": len(manifest_names),
                     "matchesDeclaredHeaders": manifest_valid},
        "declaredVjEntryPoints": len(declared),
        "globalSymbolCount": len(symbols),
        "vjExportCount": len(vj_exports),
        "artifactKind": "static-executable" if static_executable else "shared-library",
        "fileType": file_type,
        "mangledCppGlobalCount": mangled_count,
        "sqliteGlobalCount": sqlite_count,
        "vjExportsNotDeclared": sorted(set(vj_exports) - declared),
        "declaredNotExportedByExecutable": sorted(declared - set(vj_exports)),
        "exportAllowlistPresent": manifest_valid,
        "releaseSharedLibraryInventory": release_inventory,
        "rootCause": (None if static_executable else
                      "shared-library artifact has not been audited against its derived platform map"),
        "nodeComparisons": "not run",
        "performanceAcceptance": "unknown",
    }
    if args.output:
        output = args.output.resolve()
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({key: result[key] for key in ("status", "declaredVjEntryPoints", "vjExportCount",
                                                    "mangledCppGlobalCount", "sqliteGlobalCount",
                                                    "exportAllowlistPresent", "releaseSharedLibraryInventory")},
                     sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
