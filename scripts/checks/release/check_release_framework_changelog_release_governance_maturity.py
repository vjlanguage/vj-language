#!/usr/bin/env python3
"""
Lock the shared maturity/identity story across framework docs, changelog, and
release-governance owners.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-framework-changelog-release-governance-maturity-policy:",
    "\t@python3 scripts/checks/release/check_release_framework_changelog_release_governance_maturity.py",
    "check-release-framework-changelog-release-governance-maturity:",
    "\t@$(MAKE) check-release-stage-express-maturity",
    "\t@$(MAKE) check-release-changelog-notes-maturity",
    "\t@$(MAKE) check-release-public-maturity-wording",
    "\t@python3 scripts/checks/release/check_release_framework_changelog_release_governance_maturity.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Framework Changelog Release-Governance Maturity Proof",
    "Use this section as the single owner for the Stage 9 product child `framework, changelog, and release-governance docs reuse the same Alpha / early Beta maturity wording and current release identity`.",
    "The canonical closure proof for that child is `make check-release-framework-changelog-release-governance-maturity`.",
    "That aggregate lane must rerun `make check-release-stage-express-maturity`, `make check-release-changelog-notes-maturity`, and `make check-release-public-maturity-wording` together so the framework-doc lane, the checked-in changelog/release-notes lane, and the release-governance maturity/identity lane keep the same current prerelease identity, the same Alpha / early Beta maturity boundary, and the same canonical owner wording on one maintained Stage 9 proof lane instead of drifting apart through separate closure notes.",
    "Run `make check-release-framework-changelog-release-governance-maturity` after editing `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `VERSION-NOTES.md`, `docs/project/RELEASE.md`, `docs/project/VERSIONING.md`, `docs/stages/stage9-product-release-todo.md`, or this section so the shared framework/changelog/release-governance maturity lane stays executable.",
    "This lane closes the framework/changelog/release-governance maturity story itself; the broader release-line identity lane for binaries, tags, docs, and notes remains a separate Stage 9 child.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-framework-changelog-release-governance-maturity` after editing `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `VERSION-NOTES.md`, `docs/project/RELEASE.md`, `docs/project/VERSIONING.md`, `docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about the shared framework/changelog/release-governance maturity story.",
    "- Treat `docs/project/RELEASE.md#canonical-framework-changelog-release-governance-maturity-proof` as the canonical owner for the Stage 9 product child `framework, changelog, and release-governance docs reuse the same Alpha / early Beta maturity wording and current release identity`: the framework-doc lane, the checked-in changelog/release-notes lane, and the release-governance maturity/identity lane must keep the same current prerelease identity, the same Alpha / early Beta maturity boundary, and the same canonical owner wording before that child is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] documentation consistently describes the same maturity level",
    "  - [x] framework, changelog, and release-governance docs reuse the same Alpha / early Beta maturity wording and current release identity",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the checked-in source-layer release identity already remained `v1.0.0-beta.1` on the shipped CLI lane, while the framework-doc lane (`docs/express/vj-express-framework.md`, `stdlib/express/README.md`), the checked-in changelog/release-notes lane (`CHANGELOG.md`, `VERSION-NOTES.md`), and the release-governance maturity/identity lane (`docs/project/RELEASE.md`, `docs/project/VERSIONING.md`) were already green in isolation on the maintained owner surface.",
    "    - The remaining blocker was only stale Stage 9 queue ownership: this exact documentation-maturity child still had no single maintained proof lane tying those framework, changelog, and release-governance owners together, so the product queue still left the shared `Alpha / early Beta` maturity wording and current `v1.0.0-beta.1` release identity implied across separate closure notes.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Framework Changelog Release-Governance Maturity Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-framework-changelog-release-governance-maturity`, and new focused checker `scripts/checks/release/check_release_framework_changelog_release_governance_maturity.py` now keeps `make check-release-stage-express-maturity`, `make check-release-changelog-notes-maturity`, and `make check-release-public-maturity-wording` green together so this child cannot drift behind the already-maintained framework/changelog/release-governance maturity lanes.",
    "    - Focused verification `make check-release-framework-changelog-release-governance-maturity` passed on the current commit, which closes this child, closes the parent `documentation consistently describes the same maturity level`, and leaves the next focused-closable unchecked Stage 9 item in document order as `no open P0/P1 release blockers remain`.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(
                f"missing Makefile framework/changelog/release-governance maturity line: {line}"
            )

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(
                f"missing release framework/changelog/release-governance maturity line: {line}"
            )

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(
                f"missing contributing framework/changelog/release-governance maturity line: {line}"
            )

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(
                f"missing product todo framework/changelog/release-governance maturity line: {line}"
            )

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
