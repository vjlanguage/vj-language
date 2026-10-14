#!/usr/bin/env python3
"""
Lock the Stage 9 no-public-registry / no-public-distribution-lane GA-blocker
decision for `vjpm`.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-vjpm-ga-blocked-without-public-registry:",
    "\t@python3 scripts/checks/release/check_release_vjpm_ga_blocked_without_public_registry.py",
)

REQUIRED_VJPM_LINES: tuple[str, ...] = (
    'printf("  Without a shipped public package-distribution lane, GA package-distribution onboarding remains blocked;\\n");',
    'printf("  the current interim ship story is still release-bundle public onboarding plus Beta/manual vjpm dependency work.\\n");',
)

REQUIRED_RELEASE_LINE_GROUPS: tuple[tuple[str, ...], ...] = (
    (
        "Without a shipped public registry, GA package-distribution onboarding remains blocked on purpose.",
        "Without a shipped public package-distribution lane, GA package-distribution onboarding remains blocked on purpose.",
    ),
    (
        "The current interim ship story is narrower: public prerelease/Beta users still onboard through the",
    ),
    (
        "unpacked release bundle `bin/vj` or `bin/vj.exe` path, while `vjpm` stays limited to Beta/manual",
    ),
    (
        "source/dev-install dependency work plus focused `VJPM_REGISTRY=file://...` validation.",
    ),
)

REQUIRED_PACKAGE_DOC_LINE_GROUPS: tuple[tuple[str, ...], ...] = (
    (
        "Without a shipped public registry, GA package-distribution onboarding remains blocked on purpose.",
        "Without a shipped public package-distribution lane, GA package-distribution onboarding remains blocked on purpose.",
        "Without a shipped public package-distribution lane, GA package-distribution onboarding remains\nblocked on purpose.",
    ),
    (
        "The current interim ship story is narrower: public prerelease/Beta users still onboard through the",
    ),
    (
        "release bundle `bin/vj` path, while `vjpm` stays limited to Beta/manual source/dev-install",
    ),
    (
        "dependency work plus focused `VJPM_REGISTRY=file://...` validation.",
    ),
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] define whether GA is blocked on a public registry or can ship with an interim story",
    "`make check-release-vjpm-ga-blocked-without-public-registry` now keep the same exact rule aligned:",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-vjpm-ga-blocked-without-public-registry` after editing `src/package/vjpm.cpp`, package-manager GA-blocker wording, or contributor-facing claims about the current no-public-registry interim ship story.",
    "- Treat `docs/project/RELEASE.md#package-manager-install-mode-decision` as the canonical owner for the Stage 9 package-manager child `define whether GA is blocked on a public registry or can ship with an interim story`: keep the no-public-registry GA-blocked decision aligned with the owner `vjpm` help surface, the package docs, the product queue wording, and the explicit interim ship story of release-bundle onboarding plus Beta/manual `vjpm` dependency work.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def require_any(
    *,
    text: str,
    groups: tuple[tuple[str, ...], ...],
    label: str,
    failures: list[str],
) -> None:
    for group in groups:
        for line in group:
            print(f"{label}={line}")
        if not any(line in text for line in group):
            failures.append(f"missing {label} line: one of {group}")


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    vjpm_text = (repo_root / "src/package/vjpm.cpp").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    package_doc_text = (repo_root / "docs/features/package-manager.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile GA-blocker line: {line}")

    for line in REQUIRED_VJPM_LINES:
        print(f"required_vjpm={line}")
        if line not in vjpm_text:
            failures.append(f"missing vjpm GA-blocker line: {line}")

    require_any(
        text=release_text,
        groups=REQUIRED_RELEASE_LINE_GROUPS,
        label="required_release",
        failures=failures,
    )

    require_any(
        text=package_doc_text,
        groups=REQUIRED_PACKAGE_DOC_LINE_GROUPS,
        label="required_package_doc",
        failures=failures,
    )

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product-todo GA-blocker line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing CONTRIBUTING GA-blocker line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
