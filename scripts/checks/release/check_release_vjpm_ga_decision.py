#!/usr/bin/env python3
"""
Lock the final Stage 9 GA decision for `vjpm` and package distribution.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Final Stage 9 GA decision for package distribution: public onboarding stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` path, and the first shipped public package-distribution lane may be an explicit npm-style transition path. A VJ-owned public registry remains later ecosystem work, not a first-GA requirement.",
)

REQUIRED_VJPM_LINES: tuple[str, ...] = (
    'printf("  Final Stage 9 GA decision: public onboarding stays on the release bundle path, and the first\\n");',
    'printf("  shipped public package-distribution lane may be an explicit npm-style transition path.\\n");',
    'printf("  A VJ-owned public registry remains later ecosystem work, not a first-GA requirement.\\n");',
)

REQUIRED_PACKAGE_DOC_LINES: tuple[str, ...] = (
    "Final Stage 9 GA decision: public onboarding stays on the release bundle path, and the first",
    "shipped public package-distribution lane may be an explicit npm-style transition path. A VJ-owned",
    "public registry remains later ecosystem work, not a first-GA requirement.",
)

REQUIRED_README_LINES: tuple[str, ...] = (
    "Final Stage 9 GA decision: public onboarding stays on that release bundle path, and the first",
    "shipped public package-distribution lane may be an explicit npm-style transition path. A",
    "VJ-owned public registry remains later ecosystem work, not a first-GA requirement.",
)

REQUIRED_FAQ_LINES: tuple[str, ...] = (
    "Final Stage 9 GA decision: public onboarding still stays on that release bundle path for first",
    "GA, while any shipped package-distribution lane would be a separately owned follow-on surface",
    "rather than the default install story.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-vjpm-ga-decision` after editing the final Stage 9 `vjpm`/registry decision wording, release-bundle onboarding claims, or contributor-facing package-distribution guidance.",
    "- Treat the final Stage 9 `vjpm`/registry decision as explicit: public onboarding stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` path, and the first shipped public package-distribution lane may be an explicit npm-style transition path. A VJ-owned public registry remains later ecosystem work, not a first-GA requirement.",
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-vjpm-ga-decision:",
    "\t@python3 scripts/checks/release/check_release_vjpm_ga_decision.py",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-vjpm-ga-decision"',
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    vjpm_text = (repo_root / "src/package/vjpm.cpp").read_text(encoding="utf-8", errors="ignore")
    package_doc_text = (repo_root / "docs/features/package-manager.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    readme_text = (repo_root / "README.md").read_text(encoding="utf-8", errors="ignore")
    faq_text = (repo_root / "docs/guides/FAQ.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(
        encoding="utf-8", errors="ignore"
    )

    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing release doc GA decision line: {line}")

    for line in REQUIRED_VJPM_LINES:
        print(f"required_vjpm={line}")
        if line not in vjpm_text:
            failures.append(f"missing vjpm GA decision line: {line}")

    for line in REQUIRED_PACKAGE_DOC_LINES:
        print(f"required_package_doc={line}")
        if line not in package_doc_text:
            failures.append(f"missing package doc GA decision line: {line}")

    for line in REQUIRED_README_LINES:
        print(f"required_readme={line}")
        if line not in readme_text:
            failures.append(f"missing README GA decision line: {line}")

    for line in REQUIRED_FAQ_LINES:
        print(f"required_faq={line}")
        if line not in faq_text:
            failures.append(f"missing FAQ GA decision line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing CONTRIBUTING GA decision line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile GA decision line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh GA decision line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
