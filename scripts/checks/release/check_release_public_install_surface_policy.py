#!/usr/bin/env python3
"""
Close the Stage 9 public-release-install acceptance lane on one focused proof lane.

This checker keeps one aggregate owner tied to the maintained release-install
surfaces for:
- unpack-and-run public installation
- shipped public-binary inventory
- package-manager install exclusions
- shipped artifact smoke coverage
- fresh-machine native release validation
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-public-install-surface:",
    "\t@$(MAKE) check-release-unpack-and-run",
    "\t@$(MAKE) check-release-install-binary-inventory",
    "\t@$(MAKE) check-release-package-manager-install",
    "\t@$(MAKE) check-release-shipped-artifact-smoke",
    "\t@$(MAKE) check-release-validation-sequence",
    "\t@python3 scripts/checks/release/check_release_public_install_surface_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Public Release Install Closure Lane",
    "At Stage 9, treat `a user can install VJ from release artifacts without repo-specific knowledge` as closed only when one focused proof lane keeps the supported unpack-and-run lane, shipped public-binary inventory, package-manager install exclusions, shipped smoke coverage, and fresh-machine release validation green together.",
    "The aggregate public-release-install lane is `make check-release-public-install-surface`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat release-artifact installation as closed:",
    "- `make check-release-unpack-and-run`",
    "- `make check-release-install-binary-inventory`",
    "- `make check-release-package-manager-install`",
    "- `make check-release-shipped-artifact-smoke`",
    "- `make check-release-validation-sequence`",
    "Treat this section together with `Unpack-And-Run Install Mode Decision`, `Public Install Binary Inventory`, `Package-Manager Install Mode Decision`, `Shipped Artifact Smoke Closure Lane`, and `Canonical Native-Host Release Validation Sequence` as the canonical owner for the Stage 9 public-release-install acceptance lane.",
    "Run `make check-release-public-install-surface` after editing public release-install docs, unpack-and-run claims, install-binary inventory, package-manager install exclusions, shipped smoke wording, or the native release validation entrypoint so the Stage 9 public-release-install lane stays executable instead of depending on scattered install-policy checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-public-install-surface` after editing public release-install docs, unpack-and-run claims, install-binary inventory, package-manager install exclusions, shipped smoke wording, or the native release validation entrypoint.",
    "- Treat `docs/project/RELEASE.md#public-release-install-closure-lane` as the canonical owner for the Stage 9 public-release-install acceptance lane: keep unpack-and-run ownership, shipped public-binary inventory, package-manager install exclusions, shipped smoke coverage, and fresh-machine release validation green together before treating release-artifact installation as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] a user can install VJ from release artifacts without repo-specific knowledge",
    "  - [x] the Stage 9 acceptance lane names the aggregate public-release-install owner for unpack-and-run, shipped-binary inventory, package-manager exclusion, shipped smoke, and fresh-machine release validation",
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
            failures.append(f"missing Makefile public-release-install line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release public-release-install line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing public-release-install line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 public-release-install line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
