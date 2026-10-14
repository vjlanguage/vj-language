#!/usr/bin/env python3
"""Verify product entrypoints and project source-list ownership.

This is the B1 source-map gate. Inventory mode proves that the declared product
entrypoints exist and reports project-owned source-list extensions in build
files. Strict mode becomes a release gate after the C++20 source purge is
complete.
"""

from __future__ import annotations

import argparse
from pathlib import Path
import re
import sys


ENTRYPOINTS = {
    "docgen": "src/docgen/docgen_main.cpp",
    "package_manager": "src/package/vjpm.cpp",
    "standalone_compiler": "src/tools/vjc.cpp",
    "project_builder": "src/tools/vjbuild.cpp",
    "formatter": "src/tools/vjfmt.cpp",
    "language_server": "src/lsp/vjls_main.cpp",
    "test_runner": "src/tools/test_runner.cpp",
}
BUILD_ROOTS = (Path("build"), Path("build.zig"))
CANONICAL_ENTRYPOINTS_FILE = Path("build/context.zig")
PROJECT_SOURCE_REFERENCE = re.compile(r'(?:"|`)(src/[^"`]+\.(?:c|h|cc|cpp|cxx|hpp))(?:"|`)')
EXCLUDED_REFERENCE_PARTS = ("/vendor/", "/third_party/")
CPP_SOURCE_SUFFIXES = (".cc", ".cpp", ".cxx", ".hpp")
CONTEXT_ENTRYPOINT = re.compile(
    r"\.(?P<name>[a-z_]+)\s*=\s*\"(?P<path>src/[^\"]+)\""
)


def read_build_text(repo_root: Path) -> str:
    chunks: list[str] = []
    for root in BUILD_ROOTS:
        path = repo_root / root
        if path.is_file():
            chunks.append(path.read_text(encoding="utf-8", errors="ignore"))
        elif path.is_dir():
            chunks.extend(
                candidate.read_text(encoding="utf-8", errors="ignore")
                for candidate in sorted(path.rglob("*.zig"))
            )
    return "\n".join(chunks)


def source_references(build_text: str, repo_root: Path) -> list[str]:
    references = {
        match.group(1)
        for match in PROJECT_SOURCE_REFERENCE.finditer(build_text)
        if not any(part in match.group(1) for part in EXCLUDED_REFERENCE_PARTS)
        and (repo_root / match.group(1)).is_file()
    }
    return sorted(references)


def canonical_entrypoints(repo_root: Path) -> dict[str, str]:
    context_path = repo_root / CANONICAL_ENTRYPOINTS_FILE
    if not context_path.is_file():
        return {}
    context_text = context_path.read_text(encoding="utf-8", errors="ignore")
    return {
        match.group("name"): match.group("path")
        for match in CONTEXT_ENTRYPOINT.finditer(context_text)
        if match.group("name") in ENTRYPOINTS
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--strict",
        action="store_true",
        help="fail when build files still reference project-owned C headers/sources",
    )
    args = parser.parse_args()

    repo_root = Path(__file__).resolve().parents[3]
    build_text = read_build_text(repo_root)
    missing_entrypoints = [
        f"{name}={path}"
        for name, path in ENTRYPOINTS.items()
        if not (repo_root / path).is_file()
    ]
    canonical = canonical_entrypoints(repo_root)
    canonical_mismatches = [
        f"{name}: expected={path} actual={canonical.get(name, '<missing>')}"
        for name, path in ENTRYPOINTS.items()
        if canonical.get(name) != path
    ]
    references = source_references(build_text, repo_root)
    c_references = [path for path in references if path.endswith((".c", ".h"))]
    cpp_references = [
        path for path in references if path.endswith(CPP_SOURCE_SUFFIXES)
    ]
    non_cpp_references = [
        path for path in references if path not in cpp_references
    ]

    print(f"entrypoint_count={len(ENTRYPOINTS)}")
    print(f"missing_entrypoint_count={len(missing_entrypoints)}")
    print(f"canonical_entrypoint_count={len(canonical)}")
    print(f"canonical_entrypoint_mismatch_count={len(canonical_mismatches)}")
    print(f"project_source_reference_count={len(references)}")
    print(f"project_cpp_reference_count={len(cpp_references)}")
    print(f"project_non_cpp_reference_count={len(non_cpp_references)}")
    print(f"project_c_reference_count={len(c_references)}")
    for item in missing_entrypoints:
        print(f"missing_entrypoint={item}")
    for mismatch in canonical_mismatches:
        print(f"canonical_entrypoint_mismatch={mismatch}")
    for path in c_references:
        print(f"project_c_reference={path}")
    for path in non_cpp_references:
        print(f"project_non_cpp_reference={path}")

    if args.strict and (missing_entrypoints or canonical_mismatches or c_references):
        print("status=FAILED")
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
