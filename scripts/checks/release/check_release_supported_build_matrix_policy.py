#!/usr/bin/env python3
"""
Close the Stage 9 supported-build-matrix acceptance lane on one focused proof lane.

This checker keeps the aggregate owner tied to the five owned build-matrix lanes:
- release target inventory
- release target driver ownership
- supported GA platform matrix
- release verification ownership
- release combination support tiers
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-supported-build-matrix:",
    "\t@$(MAKE) check-release-target-inventory",
    "\t@$(MAKE) check-release-target-drivers",
    "\t@$(MAKE) check-release-platform-matrix",
    "\t@$(MAKE) check-release-target-verification",
    "\t@$(MAKE) check-release-support-tiers",
    "\t@python3 scripts/checks/release/check_release_supported_build_matrix_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Supported Build Matrix Closure Lane",
    "At Stage 9, treat `supported build matrix is documented` as closed only when one focused proof lane keeps the release target inventory, canonical release driver ownership, public GA platform matrix, native-vs-cross verification split, and current validation-host support tiers green together.",
    "The aggregate supported-build-matrix lane is `make check-release-supported-build-matrix`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat the supported build matrix as documented:",
    "- `make check-release-target-inventory`",
    "- `make check-release-target-drivers`",
    "- `make check-release-platform-matrix`",
    "- `make check-release-target-verification`",
    "- `make check-release-support-tiers`",
    "Treat this section together with `Release Target Inventory`, `Release Target Driver Ownership`, `Supported GA Platform Matrix`, `Release Verification Ownership`, `Release Combination Support Tiers`, and `Current Validation-Host Support Tier Classification` as the canonical owner for the Stage 9 supported-build-matrix acceptance lane.",
    "Run `make check-release-supported-build-matrix` after editing release-target inventory/docs, release-driver ownership, GA platform matrix claims, host verification classification, support-tier wording, or the `build.zig` release wrapper graph so the Stage 9 supported-build-matrix lane stays executable instead of depending on scattered child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-supported-build-matrix` after editing release-target inventory/docs, release-driver ownership, GA platform matrix claims, host verification classification, support-tier wording, or the `build.zig` release wrapper graph.",
    "- Treat `docs/project/RELEASE.md#supported-build-matrix-closure-lane` as the canonical owner for the Stage 9 supported-build-matrix acceptance lane: keep the release target inventory, canonical release driver ownership, public GA platform matrix, native-vs-cross verification split, and current validation-host support tiers green together before treating that acceptance item as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] supported build matrix is documented",
    "  - [x] the Stage 9 acceptance lane names the aggregate supported-build-matrix owner for release inventory, canonical driver, GA matrix, native-vs-cross verification, and support-tier classification",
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
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile supported-build-matrix aggregate line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release supported-build-matrix aggregate line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(
                f"missing contributing supported-build-matrix aggregate line: {line}"
            )

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 supported-build-matrix queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
