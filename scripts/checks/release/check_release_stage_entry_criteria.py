#!/usr/bin/env python3
"""
Lock the canonical Stage 9 release-stage entry criteria to one owner.

This focused checker keeps Alpha/Beta/RC/GA promotion-entry policy tied to one
governance block in docs/project/RELEASE.md instead of leaving stage entry
requirements implicit, contradictory, or split across release docs.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Stage Entry Criteria",
    "Use this block as the single release-governance owner for when the current public line may enter each named Stage 9 release stage.",
    "- `Alpha` entry criteria: a canonical release identity exists, the Stage 9 release-readiness owner is published, the launch-blocking queues are visible, and public wording still treats the line as implementation-validation prerelease rather than release-ready product.",
    "- `Beta` entry criteria: the intended public surface and support tiers are documented, the active version series and release-train owners are explicit, and focused regression evidence exists for the currently supported line even though launch-blocking work still remains open.",
    "- `RC` entry criteria: the remaining work is reduced to explicit launch-candidate closure tasks, candidate branch/tag procedure plus evidence-bundle requirements are documented, and no known blocker still depends on hidden workarounds, contradictory maturity wording, or unaudited release identity drift.",
    "- `GA` entry criteria: the Stage 9 launch-blocking queues are closed, the required release evidence is archived and reviewable, and the supported contract is the same one named by the current release-owner docs, artifact policy, and approval checklist.",
    "For the current Stage 9 line, public status must stay `Alpha / early Beta` until the entry criteria for a later stage are explicitly met and the release-owner docs plus evidence move together.",
    "Public release-governance docs should either quote these entry criteria directly or link back to this section as the canonical owner for Stage 9 release-stage entry policy.",
    "Run `make check-release-stage-entry-criteria` after editing this section or contributor-facing Stage 9 promotion-entry wording so Alpha/Beta/RC/GA entry policy stays tied to one owner.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage-entry-criteria` after editing Stage 9 release-governance docs or contributor-facing release-stage promotion-entry wording.",
    "- Treat `docs/project/RELEASE.md#canonical-release-stage-entry-criteria` as the canonical owner for the current Stage 9 entry criteria for `Alpha`, `Beta`, `RC`, and `GA`; do not promote the public line past `Alpha / early Beta` until that owner and the supporting evidence move together.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-stage-entry-criteria:",
        "\t@python3 scripts/checks/release/check_release_stage_entry_criteria.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-stage-entry line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical release-stage-entry line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing release-stage-entry line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
