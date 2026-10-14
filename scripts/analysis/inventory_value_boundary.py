#!/usr/bin/env python3
"""Inventory direct raw-value declarations in shipped VJ headers.

This is a syntax inventory, not an ABI or ownership classifier. Release
staging currently ships every header below include/vj, including impl headers.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import platform
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[2]
INCLUDE_ROOT = ROOT / "include" / "vj"
VALUE_TYPES = (
    "VjValue",
    "VjArray",
    "VjObject",
    "VjString",
    "VjFunction",
    "VjClosure",
)
DECLARATION_KINDS = {
    "FunctionDecl",
    "CXXMethodDecl",
    "CXXConstructorDecl",
    "FieldDecl",
    "TypedefDecl",
    "TypeAliasDecl",
}


def direct_declarations(node: object, header: Path) -> list[dict[str, object]]:
    declarations: list[dict[str, object]] = []
    pending = [node]
    while pending:
        current = pending.pop()
        if isinstance(current, list):
            pending.extend(reversed(current))
            continue
        if not isinstance(current, dict):
            continue
        pending.extend(reversed(current.get("inner", [])))
        if current.get("kind") not in DECLARATION_KINDS:
            continue
        location = current.get("loc") or {}
        if not location.get("line") or location.get("includedFrom"):
            continue
        source_file = location.get("file")
        if source_file and Path(source_file).name != header.name:
            continue
        spelling = (current.get("type") or {}).get("qualType", "")
        if not any(value_type in spelling for value_type in VALUE_TYPES):
            continue
        declarations.append(
            {
                "header": str(header.relative_to(ROOT)),
                "line": location["line"],
                "kind": current["kind"],
                "name": current.get("name", ""),
                "type": spelling,
            }
        )
    return declarations


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--clang", default="clang++")
    parser.add_argument(
        "--check", action="store_true",
        help="Verify that the existing output matches the current headers and archive",
    )
    parser.add_argument(
        "--archive", type=Path,
        help="Optional built application-runtime archive for exact C-link symbol evidence",
    )
    arguments = parser.parse_args()

    headers = sorted(INCLUDE_ROOT.rglob("*.hpp"))
    candidates = [
        header
        for header in headers
        if any(value_type in header.read_text(encoding="utf-8")
               for value_type in VALUE_TYPES)
    ]
    declarations: list[dict[str, object]] = []
    errors: list[dict[str, str]] = []
    for header in candidates:
        command = [
            arguments.clang, "-std=c++20", "-Iinclude", "-fsyntax-only",
            "-Xclang", "-ast-dump=json", "-x", "c++", str(header.relative_to(ROOT)),
        ]
        result = subprocess.run(
            command, cwd=ROOT, capture_output=True, text=True, check=False
        )
        if result.returncode:
            errors.append({
                "header": str(header.relative_to(ROOT)),
                "error": result.stderr.strip(),
            })
            continue
        declarations.extend(direct_declarations(json.loads(result.stdout), header))

    declarations.sort(
        key=lambda item: (item["header"], item["line"], item["kind"], item["name"])
    )
    header_digest = hashlib.sha256()
    for header in headers:
        header_digest.update(str(header.relative_to(ROOT)).encode("utf-8"))
        header_digest.update(b"\0")
        header_digest.update(header.read_bytes())
        header_digest.update(b"\0")
    archive_identity = None
    archive_digest = None
    if arguments.archive:
        archive = arguments.archive.resolve()
        nm_flags = ["-gU"] if platform.system() == "Darwin" else ["-g", "--defined-only"]
        symbols = subprocess.run(
            ["nm", *nm_flags, str(archive)], cwd=ROOT,
            capture_output=True, text=True, check=True,
        )
        exact_c_symbols = {
            line.split()[-1]
            for line in symbols.stdout.splitlines()
            if len(line.split()) >= 3 and line.split()[-2] in {"T", "S", "D"}
        }
        for declaration in declarations:
            if declaration["kind"] == "FunctionDecl":
                declaration["exactCLinkSymbolInArchive"] = (
                    ("_" if platform.system() == "Darwin" else "")
                    + str(declaration["name"]) in exact_c_symbols
                )
        archive_identity = str(archive.relative_to(ROOT)) if archive.is_relative_to(ROOT) else str(archive)
        archive_digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    report = {
        "schema": "vj-raw-value-header-declarations-v1",
        "scope": "Direct type spellings in headers physically shipped by release staging",
        "authority": "Clang C++20 AST plus scripts/build/release/stage_artifacts.sh",
        "limitations": (
            "This does not prove supported ABI, symbol export, actual callers, "
            "root lifetime, or declarations using type aliases. A false exact "
            "C-link symbol result does not exclude a C++ mangled symbol."
        ),
        "archive": archive_identity,
        "archiveSha256": archive_digest,
        "headerTreeSha256": header_digest.hexdigest(),
        "headersScanned": len(headers),
        "candidateHeaders": len(candidates),
        "declarations": declarations,
        "errors": errors,
    }
    output = arguments.output.resolve()
    rendered = json.dumps(report, indent=2) + "\n"
    if arguments.check:
        if not output.is_file() or output.read_text(encoding="utf-8") != rendered:
            print(f"Value boundary inventory is stale: {output}", file=sys.stderr)
            return 1
    else:
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(rendered, encoding="utf-8")
    print(
        f"Scanned {len(headers)} shipped headers; "
        f"{len(candidates)} direct-value candidates; "
        f"{len(declarations)} declarations; {len(errors)} parse errors."
    )
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
