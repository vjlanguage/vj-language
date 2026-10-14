#!/usr/bin/env python3
"""
Close the Stage 9 rollback/downgrade parent on one focused proof lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-rollback-expectations:",
    "\t@$(MAKE) check-release-rollback-policy",
    "\t@$(MAKE) check-release-rollback-state",
    "\t@python3 scripts/checks/release/check_release_rollback_expectations_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Rollback Expectations Closure Lane",
    "At Stage 9, treat `Validate downgrade / rollback expectations or explicitly declare them unsupported` as closed only when one focused proof lane keeps the rollback/downgrade support decision and the unsupported rollback-state boundary green together.",
    "The aggregate rollback-expectations lane is `make check-release-rollback-expectations`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat rollback/downgrade expectations as closed:",
    "- `make check-release-rollback-policy`",
    "- `make check-release-rollback-state`",
    "Treat this section together with `Rollback And Downgrade Support Decision` as the canonical owner for the Stage 9 product parent `Validate downgrade / rollback expectations or explicitly declare them unsupported`.",
    "Run `make check-release-rollback-expectations` after editing rollback/downgrade docs, preserved/discarded rollback-state wording, install-mode state-transition claims, `scripts/build/tooling/release_validate.sh`, or contributor-facing rollback guidance so this Stage 9 parent stays executable instead of depending on scattered child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-rollback-expectations` after editing rollback/downgrade docs, preserved/discarded rollback-state wording, install-mode state-transition claims, `scripts/build/tooling/release_validate.sh`, or contributor-facing rollback guidance.",
    "- Treat `docs/project/RELEASE.md#rollback-expectations-closure-lane` as the canonical owner for the Stage 9 product parent `Validate downgrade / rollback expectations or explicitly declare them unsupported`: keep the rollback/downgrade support decision and unsupported rollback-state boundary green together before treating rollback expectations as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Validate downgrade / rollback expectations or explicitly declare them unsupported",
    "  - [x] test one rollback/downgrade path or explicitly mark rollback unsupported",
    "  - [x] document what user data/config/package state is preserved or not preserved during rollback",
    "  - Verification: `make check-release-rollback-expectations`",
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
            failures.append(f"missing Makefile rollback-expectations line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release rollback-expectations line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing rollback-expectations line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 rollback-expectations line: {line}")

    if failures:
        return fail(failures)

    print("status=ALL_GREEN")
    print("checked=rollback expectations parent stays closed on one focused unsupported-rollback lane")
    return 0


if __name__ == "__main__":
    sys.exit(main())
