#!/usr/bin/env python3
"""
Lock the Stage 9 `vjpm` package-source contract across the owner help surface
and the remaining high-traffic truth surfaces.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_VJPM_LINES: tuple[str, ...] = (
    'printf("  install/add/update only read from those shipped sources; there is no authenticated\\n");',
    'printf("  remote/private package-source CLI path yet.\\n");',
)

REQUIRED_PACKAGE_DOC_LINES: tuple[str, ...] = (
    "- `vjpm add` and `vjpm update` reuse that same shipped source contract; they do not introduce an",
    "  authenticated remote/private package-source path beyond those staged local or `file://...`",
    "  inputs",
)

REQUIRED_README_LINES: tuple[str, ...] = (
    "Its shipped package-source contract is still narrow: `install`, `add`, and `update` only use",
    "already staged `vj_packages/<name>/` content or `VJPM_REGISTRY=file://...` for focused",
    "validation, while authenticated remote/private registry flows remain future work.",
)

REQUIRED_FAQ_LINES: tuple[str, ...] = (
    "Its shipped package-source contract is still limited to already staged `vj_packages/<name>/`",
    "content or `VJPM_REGISTRY=file://...` for focused validation; authenticated remote/private",
    "registry flows remain future work.",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "The shipped Stage 9 package-source contract is equally narrow: `vjpm install`, `vjpm add`, and `vjpm update` may only consume dependencies that are already staged under `vj_packages/<name>/` or exposed through `VJPM_REGISTRY=file://...` for focused validation. Authenticated remote/private registry flows remain future work until the real CLI dispatches and verifies them.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-vjpm-source-contract` after editing `vjpm` package-source wording, staged-vs-file-backed registry guidance, or contributor-facing claims about remote/private package sources.",
    "- Treat the shipped Stage 9 `vjpm` package-source contract as explicit: `install`, `add`, and `update` may only consume already staged `vj_packages/<name>/` content or `VJPM_REGISTRY=file://...` for focused validation, while authenticated remote/private registry flows remain future work until the real CLI ships them.",
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-vjpm-source-contract:",
    "\t@python3 scripts/checks/release/check_release_vjpm_source_contract.py",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-vjpm-source-contract"',
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    vjpm_text = (repo_root / "src/package/vjpm.cpp").read_text(encoding="utf-8", errors="ignore")
    package_doc_text = (repo_root / "docs/features/package-manager.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    readme_text = (repo_root / "README.md").read_text(encoding="utf-8", errors="ignore")
    faq_text = (repo_root / "docs/guides/FAQ.md").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(
        encoding="utf-8", errors="ignore"
    )

    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_VJPM_LINES:
        print(f"required_vjpm={line}")
        if line not in vjpm_text:
            failures.append(f"missing vjpm package-source line: {line}")

    for line in REQUIRED_PACKAGE_DOC_LINES:
        print(f"required_package_doc={line}")
        if line not in package_doc_text:
            failures.append(f"missing package doc package-source line: {line}")

    for line in REQUIRED_README_LINES:
        print(f"required_readme={line}")
        if line not in readme_text:
            failures.append(f"missing README package-source line: {line}")

    for line in REQUIRED_FAQ_LINES:
        print(f"required_faq={line}")
        if line not in faq_text:
            failures.append(f"missing FAQ package-source line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing release package-source line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing CONTRIBUTING package-source line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile package-source line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh package-source line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
