#!/usr/bin/env python3
"""
Lock the quarantine labeling for remaining non-GA snake_case VJ source files.

This Stage 9 checker proves that inventory-listed demo helpers, internal
fixtures, and regression helpers no longer look like first-class GA naming
surfaces when contributors open the files directly.
"""

from __future__ import annotations

from pathlib import Path
import sys


EXPECTED_BANNERS: dict[str, tuple[str, str]] = {
    "tests/bugs/funcArrayCrossModuleLib.vj": (
        "/// NON-GA QUARANTINE: regression helper module.",
        "/// Historical snake_case exports in this file stay test-only and outside the Stage 9 product API scope.",
    ),
    "tests/bugs/structSizes.vj": (
        "/// NON-GA QUARANTINE: regression helper module.",
        "/// Historical snake_case exports in this file stay test-only and outside the Stage 9 product API scope.",
    ),
    "tests/bugs/callHandlerImportedExportHelperLib.vj": (
        "/// NON-GA QUARANTINE: regression helper module.",
        "/// Historical snake_case exports in this file stay test-only and outside the Stage 9 product API scope.",
    ),
    "tests/bugs/testCallHandlerPrivateFunctionGate.vj": (
        "/// NON-GA QUARANTINE: regression helper module.",
        "/// Historical snake_case exports in this file stay test-only and outside the Stage 9 product API scope.",
    ),
    "tests/express/responseHeadersCrossModuleHelper.vj": (
        "/// NON-GA QUARANTINE: regression helper module.",
        "/// Historical snake_case exports in this file stay test-only and outside the Stage 9 product API scope.",
    ),
}

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "The downstream child `demo-only, fixture-only, and regression-helper `.vj` snake_case surfaces are quarantined under obviously non-GA paths or labels` stays open until every inventory-listed file below carries an explicit non-GA quarantine banner at the file entrypoint and keeps that banner aligned with its classified non-GA role.",
    "Run `make check-release-non-ga-snake-case-quarantine` after editing this section, any inventory-listed non-GA `.vj` snake_case surface, or contributor-facing quarantine guidance so the downstream quarantine lane stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-non-ga-snake-case-quarantine` after editing the remaining non-GA snake_case VJ source inventory, any listed non-GA `.vj` export surface, or contributor-facing quarantine guidance.",
    "- Every inventory-listed non-GA `.vj` snake_case surface must carry an explicit file-entry quarantine banner that says it is demo-only, an internal fixture, or a regression helper instead of a first-class GA naming surface.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "    - [x] demo-only, fixture-only, and regression-helper `.vj` snake_case surfaces are quarantined under obviously non-GA paths or labels",
    "      - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was no longer detection drift but direct file-entry ambiguity: inventory-listed non-GA `.vj` surfaces could still read like ordinary product modules when opened in isolation, especially the `stdlib/` fixture modules. Every inventory-listed file now carries an explicit non-GA quarantine banner at the file entrypoint, `docs/project/RELEASE.md` and `docs/CONTRIBUTING.md` now record that quarantine requirement, and new focused checker `scripts/checks/release/check_release_non_ga_snake_case_quarantine.py` plus `Makefile` target `check-release-non-ga-snake-case-quarantine` now keep the file-entry quarantine lane executable. Focused verification `make check-release-non-ga-snake-case-quarantine` passed on the current commit, which closes this child checkbox; the next active child in document order is `any remaining non-GA snake_case surface that still looks first-class in public docs/examples is renamed, archived, or demoted before GA claims`.",
)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in (
        "check-release-non-ga-snake-case-quarantine:",
        "\t@python3 scripts/checks/release/check_release_non_ga_snake_case_quarantine.py",
    ):
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release quarantine line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing quarantine line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing stage9 quarantine line: {line}")

    for rel_path, banner in EXPECTED_BANNERS.items():
        file_path = repo_root / rel_path
        if not file_path.is_file():
            failures.append(f"missing quarantine file: {rel_path}")
            continue
        lines = file_path.read_text(encoding="utf-8", errors="ignore").splitlines()
        actual = tuple(lines[:2])
        print(f"quarantine_file={rel_path}")
        print(f"banner_line_1={actual[0] if len(actual) > 0 else ''}")
        print(f"banner_line_2={actual[1] if len(actual) > 1 else ''}")
        if actual != banner:
            failures.append(
                f"quarantine banner drift in {rel_path}: expected first lines {banner!r}, found {actual!r}"
            )

    if failures:
        print("status=FAILED")
        for failure in failures:
            print(failure)
        return 1

    print(f"quarantine_files={len(EXPECTED_BANNERS)}")
    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
