#!/usr/bin/env python3
"""
Lock the Stage 9 aggregate no-public-registry `vjpm` strategy parent to the
two focused owner lanes that already prove its children.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-vjpm-no-public-registry-strategy:",
    "\t@$(MAKE) check-release-vjpm-interim-story",
    "\t@$(MAKE) check-release-vjpm-ga-blocked-without-public-registry",
    "\t@python3 scripts/checks/release/check_release_vjpm_no_public_registry_strategy.py",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] If no public registry exists yet, define an interim registry strategy for Beta and GA",
    "- [x] define the Beta registry/distribution story if no public registry is available",
    "- [x] define whether GA is blocked on a public registry or can ship with an interim story",
    "`make check-release-vjpm-no-public-registry-strategy` passed on the current commit",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-vjpm-no-public-registry-strategy` after editing `src/package/vjpm.cpp`, `docs/features/package-manager.md`, `docs/project/RELEASE.md`, `docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about the aggregate Stage 9 no-public-registry interim strategy.",
    "- Treat `docs/project/RELEASE.md#package-manager-install-mode-decision` as the canonical owner for the Stage 9 package-manager parent `If no public registry exists yet, define an interim registry strategy for Beta and GA`: keep the Beta/manual interim-story owner and the no-public-registry GA-blocked owner green together before treating that aggregate parent as closed.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def require_lines(label: str, text: str, lines: tuple[str, ...], failures: list[str]) -> None:
    for line in lines:
        print(f"required_{label}={line}")
        if line not in text:
            failures.append(f"missing {label} line: {line}")


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []
    require_lines("makefile", makefile_text, REQUIRED_MAKEFILE_LINES, failures)
    require_lines("product_todo", product_todo_text, REQUIRED_PRODUCT_TODO_LINES, failures)
    require_lines("contributing", contributing_text, REQUIRED_CONTRIBUTING_LINES, failures)

    if failures:
        return fail(failures)

    print("status=OK")
    print("vjpm no-public-registry strategy parent stays aligned with its focused owner lanes.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
