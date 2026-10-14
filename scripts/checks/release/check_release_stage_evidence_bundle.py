#!/usr/bin/env python3
"""
Lock the canonical Stage 9 release-stage promotion evidence bundle to one owner.

This focused checker keeps the minimum Alpha/Beta/RC/GA promotion evidence
bundle tied to one governance block in docs/project/RELEASE.md instead of
leaving promotion proof implicit, contradictory, or split across release docs.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Stage Promotion Evidence Bundle",
    "Use this block as the single release-governance owner for the minimum evidence bundle that must exist before the current public line may promote from one named Stage 9 release stage to the next.",
    "- `Alpha -> Beta` promotion evidence bundle: the current release identity, release-train owner, active version-series owner, and entry/exit criteria owners are all already aligned; the supported public surface/support-tier summary is published; and at least one focused regression command for the currently supported line is named with its current result.",
    "- `Beta -> RC` promotion evidence bundle: the candidate branch/tag procedure is documented; the candidate release identity is fixed; the supported-surface/support-tier contract is stable across the owner docs; and the remaining launch-blocking work is reduced to an explicit RC candidate checklist with named verification commands.",
    "- `RC -> GA` promotion evidence bundle: the candidate bundle/install/smoke validation evidence is attached; `make release-validate` plus the declared docs/version/changelog consistency checks are recorded against the candidate identity; the launch-blocking queues are closed or explicitly signed off; and the approver-facing review checklist names the exact artifacts, notes, and archived evidence being approved.",
    "- `GA -> post-GA hotfix` promotion evidence bundle: the triggering post-GA defect is identified; the hotfix scope, rebuilt release identity, and user-impact note are documented; the required focused regression plus artifact-consistency checks are attached; and the hotfix communication/tagging owner is named before another public release identity is published.",
    "For the current Stage 9 line, public status must stay `Alpha / early Beta` until the evidence bundle for the next promotion step exists in the same owner lanes as the release-stage criteria and release identity.",
    "Public release-governance docs should either quote this evidence-bundle policy directly or link back to this section as the canonical owner for Stage 9 promotion-evidence requirements.",
    "Run `make check-release-stage-evidence-bundle` after editing this section or contributor-facing Stage 9 promotion-evidence wording so the minimum Alpha/Beta/RC/GA promotion bundle stays tied to one owner.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage-evidence-bundle` after editing Stage 9 release-governance docs or contributor-facing release-stage promotion-evidence wording.",
    "- Treat `docs/project/RELEASE.md#canonical-release-stage-promotion-evidence-bundle` as the canonical owner for the minimum Stage 9 promotion evidence bundle for `Alpha -> Beta`, `Beta -> RC`, `RC -> GA`, and post-GA hotfix release steps; do not promote the public line until that owner and the cited evidence move together.",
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
        "check-release-stage-evidence-bundle:",
        "\t@python3 scripts/checks/release/check_release_stage_evidence_bundle.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-stage-evidence-bundle line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical release-stage-evidence-bundle line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing release-stage-evidence-bundle line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
