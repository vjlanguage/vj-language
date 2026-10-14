#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 proof for shipped artifact bundle repeatability.

This checker keeps the GA launch-gate item executable by requiring one focused
owner section plus one aggregate Makefile entrypoint that keeps the public
binary inventory, bundle layout, and auxiliary-tool distribution boundaries
green together.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Artifact Bundle Structure Repeatability",
    "At Stage 9, treat the shipped artifact bundle structure as fixed and repeatable only when one focused proof lane keeps the public-binary inventory, target-bundle layout, auxiliary-tool public-install boundary, and auxiliary-tool no-separate-artifact decision green together.",
    "The aggregate repeatability lane is `make check-release-artifact-bundle-repeatability`.",
    "That aggregate lane must keep these four focused checks green together before the GA gate may treat bundle structure repeatability as closed:",
    "- `make check-release-install-binary-inventory`",
    "- `make check-release-bundle-layout`",
    "- `make check-release-aux-tools-public-install-contract`",
    "- `make check-release-aux-tools-stage9-disposition`",
    "Treat this section together with `Public Install Binary Inventory`, `Release Artifact Layout`, `Auxiliary Tool Public Install Contract`, and `Auxiliary Tool Stage 9 Distribution Decision` as the canonical owner for the Stage 9 bundle repeatability claim.",
    "Run `make check-release-artifact-bundle-repeatability` after editing release bundle/install docs, `build.zig`, auxiliary-tool distribution claims, or the native release validation entrypoint so the Stage 9 artifact bundle repeatability lane stays executable instead of depending on scattered child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-artifact-bundle-repeatability` after editing release bundle/install docs, `build.zig`, auxiliary-tool distribution claims, or the native release validation entrypoint.",
    "- Treat `docs/project/RELEASE.md#artifact-bundle-structure-repeatability` as the canonical owner for the Stage 9 aggregate bundle-repeatability lane: keep the public install binary inventory, bundle layout, auxiliary-tool public-install boundary, and auxiliary-tool no-separate-artifact decision green together before treating shipped bundle structure as closed.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-artifact-bundle-repeatability:",
    "\t@python3 scripts/checks/release/check_release_artifact_bundle_repeatability_policy.py",
    "\t@$(MAKE) check-release-install-binary-inventory",
    "\t@$(MAKE) check-release-bundle-layout",
    "\t@$(MAKE) check-release-aux-tools-public-install-contract",
    "\t@$(MAKE) check-release-aux-tools-stage9-disposition",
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

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release bundle-repeatability line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing bundle-repeatability line: {line}")

    for line in REQUIRED_MAKE_LINES:
        print(f"required_make={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile bundle-repeatability line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
