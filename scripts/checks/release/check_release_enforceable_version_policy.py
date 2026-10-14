#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 enforceable-version-policy proof lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-enforceable-version-policy:",
    "\t@$(MAKE) check-release-version-consistency",
    "\t@$(MAKE) check-release-pre-tag-evidence-sync",
    "\t@python3 scripts/checks/release/check_release_enforceable_version_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Enforceable Version Policy Proof",
    "Use this section as the single owner for the Stage 9 product parent `version policy is enforceable, not aspirational`.",
    "The canonical closure proof for that parent is `make check-release-enforceable-version-policy`.",
    "That aggregate lane must rerun `make check-release-version-consistency` and `make check-release-pre-tag-evidence-sync` together so the current release identity, audited version mirrors, public maturity/version wording, maintainer pre-tag evidence requirements, candidate evidence archive, and final GA review handoff all stay executable on one maintained Stage 9 version-policy lane.",
    "Treat `Canonical Version Consistency Checks` and `Canonical Maintainer Pre-Tag Evidence Synchronization` as the focused child owners for the compiled/mirrored release-identity lane and the maintainer proof-and-handoff lane. This aggregate lane closes only the product parent itself; it does not replace those more focused owners.",
    "Run `make check-release-enforceable-version-policy` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `Makefile`, Stage 9 queue wording for version policy, or contributor-facing wording about how release-version policy is enforced before tagging.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-enforceable-version-policy` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `Makefile`, `docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about how Stage 9 version policy is enforced before tagging.",
    "- Treat `docs/project/RELEASE.md#canonical-enforceable-version-policy-proof` as the canonical owner for the Stage 9 product parent `version policy is enforceable, not aspirational`: keep `make check-release-version-consistency` and `make check-release-pre-tag-evidence-sync` green together before that parent is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] version policy is enforceable, not aspirational",
    "  - [x] version strings and release docs stay in sync",
    "  - [x] maintainers know what evidence is required before tagging",
    "  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, and the maintained pre-tag evidence lanes and ruled out because the compiled version source, audited release mirrors, public maturity/version wording, and maintainer pre-tag evidence handoff were already green on their focused owners. The remaining blocker was only stale Stage 9 queue ownership: the product parent still had no aggregate owner proving that version policy itself stays enforceable instead of being implied by separate version-consistency and pre-tag evidence notes.",
    "  - `docs/project/RELEASE.md` now adds `Canonical Enforceable Version Policy Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-enforceable-version-policy`, and new focused checker `scripts/checks/release/check_release_enforceable_version_policy.py` now keeps `make check-release-version-consistency` and `make check-release-pre-tag-evidence-sync` green together so this parent cannot drift behind the already-closed child lanes. Focused verification `make check-release-enforceable-version-policy` passed on the current commit, which closes this parent and leaves the next active item in document order as `Create a candidate release branch procedure for Beta, RC, and GA`.",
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
            failures.append(f"missing Makefile enforceable-version-policy line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release enforceable-version-policy line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing enforceable-version-policy line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo enforceable-version-policy line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
