#!/usr/bin/env python3
"""
Lock the Stage 9 RC/GA stress checklist to one product-owned release lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-stress-checklist:",
    "\t@$(MAKE) check-release-flake-policy",
    "\t@$(MAKE) check-release-candidate-evidence-bundle",
    "\t@python3 scripts/checks/release/check_release_stress_checklist.py",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] Add a release-only stress checklist that must pass before tagging RC or GA",
    "- Verification: `make check-release-stress-checklist`",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Only Stress Checklist",
    "Use this block as the single release-governance owner for the exact stress-only checklist that must pass before a Stage 9 RC or GA tag may be created.",
    "Before `Release Procedure -> Step 6: Create Tag` may create either an RC prerelease tag or the final stable `<release-identity>` tag, run this release-only stress checklist on the same candidate commit:",
    "make check-release-flake-policy",
    "zig build test-release-stress-suite",
    "make check-release-candidate-evidence-bundle",
    "Record the exact stress command results on that same candidate identity in `docs/completed/stage9-release-candidate-evidence.md`; do not substitute one-off shell loops, older repeat-run notes, or unstaged local reruns for this release-only checklist.",
    "This checklist is intentionally release-only: it is not part of the default focused-regression loop and should not be claimed as ordinary per-turn proof unless the current turn explicitly authorizes stress or the release process is preparing an RC/GA tag.",
    "Run `make check-release-stress-checklist` after editing this section, the Stage 9 product stress-checklist child, the RC/GA release-procedure stress block, or contributor-facing wording about which stress lanes must pass before tagging.",
    "Before RC or GA tagging continues, complete the explicit release-only stress checklist on the same candidate commit:",
    "make check-release-stress-checklist",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stress-checklist` after editing the Stage 9 release-only stress owner, the RC/GA release-procedure stress block, the product stress-checklist child, or contributor-facing wording about which stress lanes must pass before tagging.",
    "- Treat `docs/project/RELEASE.md#canonical-release-only-stress-checklist` as the canonical owner for the current Stage 9 RC/GA stress lane: before an RC or GA tag is created, the same candidate commit must keep `make check-release-flake-policy`, `zig build test-release-stress-suite`, and `make check-release-candidate-evidence-bundle` aligned on one release-only checklist instead of relying on old repeat-run notes or ad-hoc shell loops.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    product_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile stress-checklist line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product={line}")
        if line not in product_text:
            failures.append(f"missing Stage 9 product stress-checklist line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release stress-checklist line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing stress-checklist line: {line}")

    if failures:
        return fail(failures)

    print("status=ALL_GREEN")
    print("checked=Stage 9 RC/GA stress checklist stays aligned across product queue, release owner, and contributor guidance")
    return 0


if __name__ == "__main__":
    sys.exit(main())
