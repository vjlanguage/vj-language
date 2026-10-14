#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 changelog-credibility proof lane.

This keeps the product-queue closure for changelog credibility bound to one
executable owner instead of leaving the parent checkbox open after its focused
child lanes already landed.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-changelog-structure-credible:",
    "\t@$(MAKE) check-release-changelog-notes-maturity",
    "\t@$(MAKE) check-release-changelog-unreleased",
    "\t@python3 scripts/checks/release/check_release_changelog_structure_credible.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Changelog Credibility Proof",
    "Use this section as the single owner for the Stage 9 product checkbox `changelog structure is credible for public release consumption`.",
    "The canonical closure proof for that checkbox is `make check-release-changelog-structure-credible`.",
    "That aggregate lane must rerun `make check-release-changelog-notes-maturity` and `make check-release-changelog-unreleased` together so the current checked-in release-notes pair and the active `Unreleased` boundary stay credible on one maintained Stage 9 changelog lane.",
    "Run `make check-release-changelog-structure-credible` after editing `CHANGELOG.md`, `VERSION-NOTES.md`, `docs/project/CHANGELOG.md`, `docs/project/RELEASE.md`, or the Stage 9 queue wording for changelog credibility so this parent closure lane stays executable.",
    "The focused child proofs above remain the owning lanes for release-notes identity and `Unreleased` hygiene, but this aggregate lane is the canonical closure proof for the product-queue changelog-credibility checkbox itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-changelog-structure-credible` after editing `CHANGELOG.md`, `VERSION-NOTES.md`, `docs/project/CHANGELOG.md`, `docs/project/RELEASE.md`, `docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about Stage 9 changelog credibility.",
    "- Treat `docs/project/RELEASE.md#canonical-changelog-credibility-proof` as the canonical owner for the Stage 9 product checkbox `changelog structure is credible for public release consumption`: keep the checked-in current release-notes pair and the active `Unreleased`/archive boundary green together before that product checkbox is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] Normalize the changelog so `Unreleased` is coherent and not a mix of unrelated historical entries",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and `src/repl/repl.cpp` and ruled out because the checked-in source-layer release identity and shipped CLI identity already remained `v1.0.0-beta.1`, while the maintained `Unreleased` boundary lane was already green on the same source/build owner path. The remaining blocker was not another compiler/runtime defect but stale Stage 9 queue ownership: this older changelog-normalization parent still remained unchecked even though its two written child lanes were already closed and the same changelog governance surface was already maintained by the aggregate proof lane. `scripts/checks/release/check_release_changelog_structure_credible.py` now also requires this exact checked parent line and its closure note, so `make check-release-changelog-structure-credible` closes the earlier `Normalize the changelog so \\`Unreleased\\` is coherent and not a mix of unrelated historical entries` umbrella on the same maintained changelog-credibility owner instead of leaving it stale beside the later acceptance item. Focused verification `make check-release-changelog-structure-credible` passed on the current commit, which closes this parent checkbox and leaves the next active checkbox in document order as `Add automation or scripts to validate version consistency before tagging`.",
    "- [x] changelog structure is credible for public release consumption",
    "  - [x] active `Unreleased` lane stays separate from archival backfill and secondary changelog mirrors",
    "  - [x] current release entry and `VERSION-NOTES.md` stay reusable as the checked-in release-notes pair for the same prerelease identity",
    "  - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the checked-in source-layer release identity and shipped CLI identity already remained `v1.0.0-beta.1`, while both focused changelog child lanes were already green on the maintained source lane. The remaining blocker was not another compiler/runtime defect but stale Stage 9 queue ownership: this parent checkbox still had no aggregate owner proving changelog credibility itself after the `Unreleased` boundary and checked-in release-notes pair children were already closed independently.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Changelog Credibility Proof`, `docs/CONTRIBUTING.md` routes contributor-facing changelog-credibility edits through that owner, `Makefile` now exposes `make check-release-changelog-structure-credible`, and new focused checker `scripts/checks/release/check_release_changelog_structure_credible.py` now keeps `make check-release-changelog-notes-maturity` plus `make check-release-changelog-unreleased` aligned on one maintained closure lane. Focused verification `make check-release-changelog-structure-credible` passed on the current commit, which closes this parent checkbox and leaves the next active checkbox in document order as `Define entry/exit criteria for Alpha, Beta, RC, and GA in one release-governance doc`.",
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
            failures.append(f"missing Makefile changelog-credibility line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release changelog-credibility line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing changelog-credibility line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo changelog-credibility line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
