#!/usr/bin/env python3
"""
Lock public examples/readmes away from inventory-listed non-GA snake_case paths.

This Stage 9 checker proves that the root README plus public example/readme
surfaces do not point at the classified non-GA fixture/helper modules from the
remaining snake_case inventory as if they were GA example entrypoints.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-public-non-ga-snake-case-paths:",
    "\t@python3 scripts/checks/release/check_release_public_non_ga_snake_case_paths.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Public examples/readmes must not point at any path in the inventory table below as if it were a GA example or onboarding module surface.",
    "Run `make check-release-public-non-ga-snake-case-paths` after editing the root README, public example/readme surfaces, this inventory, or contributor-facing guidance for the downstream public-example demotion lane.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "Public examples/readmes must not point at any inventory-listed path below as if it were a GA example or onboarding module surface.",
    "- Run `make check-release-public-non-ga-snake-case-paths` after editing the root README, public example/readme surfaces, the remaining non-GA snake_case inventory, or contributor-facing public-example guidance.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "      - [x] remaining public examples/readmes do not point at inventory-listed non-GA snake_case helper/module paths as if they were GA example surfaces",
    "  - [x] rename, quarantine, or demote non-GA naming surfaces before GA claims are made",
)

INVENTORY_PATHS: tuple[str, ...] = (
    "tests/bugs/funcArrayCrossModuleLib.vj",
    "tests/bugs/structSizes.vj",
    "tests/bugs/callHandlerImportedExportHelperLib.vj",
    "tests/bugs/testCallHandlerPrivateFunctionGate.vj",
    "tests/express/responseHeadersCrossModuleHelper.vj",
)

PUBLIC_SCAN_GLOBS: tuple[str, ...] = (
    "README.md",
    "examples/README.md",
    "examples/tutorial/**/*.md",
    "examples/tutorial/**/*.vj",
    "examples/advanced/**/*.md",
    "examples/advanced/**/*.vj",
    "examples/demos/**/*.md",
    "examples/demos/**/*.vj",
    "examples/express/**/*.md",
    "examples/express/**/*.vj",
    "examples/modules/**/*.md",
    "examples/modules/**/*.vj",
)


def iter_public_files(repo_root: Path) -> list[Path]:
    seen: set[Path] = set()
    files: list[Path] = []
    for pattern in PUBLIC_SCAN_GLOBS:
        for path in repo_root.glob(pattern):
            if path.is_file() and path not in seen:
                seen.add(path)
                files.append(path)
    return sorted(files)


def build_forbidden_patterns() -> dict[str, re.Pattern[str]]:
    patterns: dict[str, re.Pattern[str]] = {}
    for rel_path in INVENTORY_PATHS:
        stem = Path(rel_path).stem
        patterns[rel_path] = re.compile(
            rf'(?:"|\')(?:(?:\.\.?/|[^"\']*/)?{re.escape(stem)}(?:\.vj)?)["\']|{re.escape(rel_path)}'
        )
    return patterns


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    failures: list[str] = []

    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release owner line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing guidance line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 line: {line}")

    forbidden_patterns = build_forbidden_patterns()
    for path in iter_public_files(repo_root):
        rel_path = path.relative_to(repo_root).as_posix()
        print(f"checked_public={rel_path}")
        text = path.read_text(encoding="utf-8", errors="ignore")
        for inventory_path, pattern in forbidden_patterns.items():
            if pattern.search(text):
                failures.append(
                    f"public example/readme still points at inventory-listed non-GA path {inventory_path}: {rel_path}"
                )

    if failures:
        print("status=FAILED")
        for failure in failures:
            print(failure)
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
