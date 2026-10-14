#!/usr/bin/env python3
"""
Close the Stage 9 build-target source audit lane on one focused proof command.

This checker ties the product parent item to one aggregate owner so the release
and dev/test stale-secondary-source audits stay executable together instead of
living as two disconnected child checks plus stale queue text.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-build-target-source-audit:",
    "\t@$(MAKE) check-release-target-sources",
    "\t@$(MAKE) check-dev-target-sources",
    "\t@python3 scripts/checks/release/check_release_build_target_source_audit_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Build Target Source Audit Closure Lane",
    "At Stage 9, treat `Audit build targets for accidental use of stale/secondary sources` as closed only when one focused proof lane keeps both the shipped release-line target-source audit and the dev/test target-source audit green together.",
    "The aggregate build-target-source-audit lane is `make check-release-build-target-source-audit`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat stale/secondary target-source drift as closed:",
    "- `make check-release-target-sources`",
    "- `make check-dev-target-sources`",
    "Treat this section together with `Release Target Inventory`, `Release Target Driver Ownership`, `Shipped Artifact Smoke Commands`, and `Canonical Release Validation Entry Point` as the canonical owner for the Stage 9 build-target source audit lane.",
    "Run `make check-release-build-target-source-audit` after editing `build.zig`, release wrappers, dev/test entrypoints, auxiliary-tool entrypoint ownership, or contributor-facing build-target source-of-truth wording so the Stage 9 build-target source audit lane stays executable instead of depending on two separate child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-build-target-source-audit` after editing `build.zig`, release wrappers, dev/test entrypoints, auxiliary-tool entrypoint ownership, or contributor-facing build-target source-of-truth wording.",
    "- Treat `docs/project/RELEASE.md#build-target-source-audit-closure-lane` as the canonical owner for the Stage 9 build-target source audit lane: keep both `make check-release-target-sources` and `make check-dev-target-sources` green together before treating accidental stale/secondary build-target source drift as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Audit build targets for accidental use of stale/secondary sources",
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
            failures.append(f"missing Makefile build-target-source aggregate line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release build-target-source aggregate line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(
                f"missing contributing build-target-source aggregate line: {line}"
            )

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 build-target-source queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
