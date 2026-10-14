#!/usr/bin/env python3
"""
Verify the repository's generator-owned surface policy stays explicit.

This keeps generated outputs from drifting into hand-edited "parallel source of
truth" territory by asserting that each known generated surface still points
back to one canonical generator and one documented regeneration path.
"""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import re
import sys


@dataclass(frozen=True)
class EvidenceCheck:
    path: str
    needle: str


@dataclass(frozen=True)
class GeneratedSurface:
    surface: str
    canonical_owner: str
    regeneration_path: str
    evidence: tuple[EvidenceCheck, ...]


SURFACES: tuple[GeneratedSurface, ...] = (
    GeneratedSurface(
        surface="docs/generated/**",
        canonical_owner="tools/generate_docs.sh + Doxyfile",
        regeneration_path="make docs",
        evidence=(
            EvidenceCheck(".gitignore", "docs/generated/"),
            EvidenceCheck("tools/generate_docs.sh", 'OUTPUT_DIR="$PROJECT_ROOT/docs/generated"'),
            EvidenceCheck("docs/guides/DOCUMENTATION.md", "The `docs/generated/` directory is git-ignored."),
        ),
    ),
    GeneratedSurface(
        surface="scripts/checks/language/data/vj_camelcase_launch_baseline.txt",
        canonical_owner="scripts/checks/language/check_vj_camelcase.py",
        regeneration_path=(
            "python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib "
            "--write-baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt"
        ),
        evidence=(
            EvidenceCheck(
                "scripts/checks/language/check_vj_camelcase.py",
                "# Auto-generated launch-scope camelCase baseline.",
            ),
            EvidenceCheck(
                "scripts/checks/language/data/vj_camelcase_launch_baseline.txt",
                "# Auto-generated launch-scope camelCase baseline.",
            ),
            EvidenceCheck("build.zig", "scripts/checks/language/data/vj_camelcase_launch_baseline.txt"),
        ),
    ),
    GeneratedSurface(
        surface="vj.lock",
        canonical_owner="src/package/package.cpp",
        regeneration_path="vjpm install / vjpm add / vjpm update",
        evidence=(
            EvidenceCheck("src/package/package.cpp", "# This file is auto-generated. Do not edit manually."),
            EvidenceCheck("docs/features/package-manager.md", "# This file is auto-generated. Do not edit manually."),
            EvidenceCheck("docs/features/package-manager.md", "## Lock File (vj.lock)"),
        ),
    ),
)

GENERATED_DOC_EXAMPLE_DIRS: tuple[str, ...] = (
    "examples/tutorial",
    "examples/express",
    "examples/demos",
    "examples/advanced",
    "examples/tests",
)

LEGACY_EXAMPLE_PATH_RE = re.compile(r"examples/[A-Za-z0-9./-]*_[A-Za-z0-9./-]*\.vj")
DOC_SOURCE_SUFFIXES = {".md", ".c", ".cpp", ".h", ".hpp"}
DOC_SOURCE_ROOTS = (
    Path("README.md"),
    Path("docs/guides"),
    Path("src"),
    Path("include"),
)
DOC_SOURCE_SKIP_PARTS = {"vendor", "third_party", "generated", ".git", ".stage11-tmp"}


def iter_generated_doc_inputs(repo_root: Path) -> list[Path]:
    paths: list[Path] = []
    for rel_path in DOC_SOURCE_ROOTS:
        abs_path = repo_root / rel_path
        if abs_path.is_file():
            paths.append(abs_path)
            continue
        if not abs_path.is_dir():
            continue
        for candidate in abs_path.rglob("*"):
            if not candidate.is_file():
                continue
            if candidate.suffix not in DOC_SOURCE_SUFFIXES:
                continue
            rel_parts = set(candidate.relative_to(repo_root).parts)
            if rel_parts & DOC_SOURCE_SKIP_PARTS:
                continue
            paths.append(candidate)
    return paths


def check_generated_doc_example_scope(repo_root: Path, missing: list[str]) -> None:
    doxyfile = (repo_root / "Doxyfile").read_text(encoding="utf-8", errors="ignore")
    for example_dir in GENERATED_DOC_EXAMPLE_DIRS:
        if example_dir not in doxyfile:
            missing.append(f"missing Doxyfile example scope entry: {example_dir}")

    raw_example_scope = "EXAMPLE_PATH           = examples\n"
    if raw_example_scope in doxyfile:
        missing.append("Doxyfile example scope drifted back to the whole examples/ tree")

    for example_dir in GENERATED_DOC_EXAMPLE_DIRS:
        for candidate in (repo_root / example_dir).rglob("*.vj"):
            if "_" in candidate.name:
                rel_path = candidate.relative_to(repo_root)
                missing.append(
                    f"generated doc example scope contains underscore filename: {rel_path}"
                )

    for candidate in iter_generated_doc_inputs(repo_root):
        rel_path = candidate.relative_to(repo_root)
        text = candidate.read_text(encoding="utf-8", errors="ignore")
        for line_no, line in enumerate(text.splitlines(), start=1):
            if LEGACY_EXAMPLE_PATH_RE.search(line):
                missing.append(
                    f"legacy underscore example path in generated-doc input: {rel_path}:{line_no}"
                )


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    missing: list[str] = []

    print("generated_surface_count=%d" % len(SURFACES))

    for surface in SURFACES:
        print(f"surface={surface.surface}")
        print(f"canonical_owner={surface.canonical_owner}")
        print(f"regeneration_path={surface.regeneration_path}")

        for evidence in surface.evidence:
            file_path = repo_root / evidence.path
            if not file_path.is_file():
                missing.append(f"missing file: {evidence.path}")
                continue

            text = file_path.read_text(encoding="utf-8", errors="ignore")
            if evidence.needle not in text:
                missing.append(f"missing evidence: {evidence.path} -> {evidence.needle}")

    print("generated_doc_example_scope_count=%d" % len(GENERATED_DOC_EXAMPLE_DIRS))
    check_generated_doc_example_scope(repo_root, missing)

    if missing:
        print("status=FAILED")
        for item in missing:
            print(item)
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
