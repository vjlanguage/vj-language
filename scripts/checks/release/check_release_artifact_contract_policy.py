#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 release-artifact-and-checksum contract.

This focused checker turns the Stage 9 product release-artifact acceptance item
into one executable proof lane by requiring a single Makefile entrypoint plus
the release/contributing owner text that ties basename/layout, public binary
inventory, auxiliary-tool exclusions, archive naming, and checksum scope
together.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Shipped Artifact Contract Closure Lane",
    "At Stage 9, treat `release naming/layout/checksums are consistent` as closed only when one focused proof lane keeps artifact naming/layout, bundle repeatability, public install binary inventory, auxiliary-tool public-install boundary, auxiliary-tool Stage 9 distribution decision, archive naming, and checksum publication scope green together.",
    "The aggregate artifact-contract lane is `make check-release-artifact-contract`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat the release-artifact-and-checksum child as closed:",
    "- `make check-release-artifact-layout`",
    "- `make check-release-install-binary-inventory`",
    "- `make check-release-aux-tools-public-install-contract`",
    "- `make check-release-aux-tools-stage9-disposition`",
    "- `make check-release-artifact-bundle-repeatability`",
    "- `make check-release-archive-naming`",
    "- `make check-release-checksum-manifest`",
    "Treat this section together with `Release Artifact Naming And Layout`, `Public Install Binary Inventory`, `Artifact Bundle Structure Repeatability`, `Auxiliary Tool Public Install Contract`, `Auxiliary Tool Stage 9 Distribution Decision`, `Release Archive And Bundle Naming`, and `Checksums` as the canonical owner for the Stage 9 release-artifact-and-checksum acceptance lane.",
    "Run `make check-release-artifact-contract` after editing release artifact docs, `build.zig`, auxiliary-tool distribution claims, archive/checksum publication assumptions, or the native release validation entrypoint so the Stage 9 release-artifact-and-checksum lane stays executable instead of depending on scattered release-policy checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-artifact-contract` after editing release artifact docs, `build.zig`, auxiliary-tool distribution claims, archive/checksum publication assumptions, or the native release validation entrypoint.",
    "- Treat `docs/project/RELEASE.md#shipped-artifact-contract-closure-lane` as the canonical owner for the Stage 9 release-artifact-and-checksum acceptance lane: keep artifact naming/layout, bundle repeatability, public install binary inventory, auxiliary-tool exclusions, archive naming, and checksum publication scope green together before treating `release naming/layout/checksums are consistent` as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Ensure all release artifacts use consistent output naming and directory layout",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-artifact-contract:",
    "\t@$(MAKE) check-release-artifact-layout",
    "\t@$(MAKE) check-release-install-binary-inventory",
    "\t@$(MAKE) check-release-aux-tools-public-install-contract",
    "\t@$(MAKE) check-release-aux-tools-stage9-disposition",
    "\t@$(MAKE) check-release-artifact-bundle-repeatability",
    "\t@$(MAKE) check-release-archive-naming",
    "\t@$(MAKE) check-release-checksum-manifest",
    "\t@python3 scripts/checks/release/check_release_artifact_contract_policy.py",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-artifact-contract"',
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release artifact-contract line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing artifact-contract line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 release artifact-contract line: {line}")

    for line in REQUIRED_MAKE_LINES:
        print(f"required_make={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile artifact-contract line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh artifact-contract line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
