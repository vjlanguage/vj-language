#!/usr/bin/env python3
"""
Lock the canonical Stage 9 release-stage exit criteria to one owner.

This focused checker keeps Alpha/Beta/RC/GA promotion-exit policy tied to one
governance block in docs/project/RELEASE.md instead of leaving stage exit
requirements implicit, contradictory, or split across release docs.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Stage Exit Criteria",
    "Use this block as the single release-governance owner for what must be true before the current public line may leave each named Stage 9 release stage.",
    "- `Alpha` exit criteria: the intended public release train, active version series, and entry criteria owners are all explicit, the current public maturity wording is aligned across release-owner docs, and focused regression evidence exists for the line that is being described publicly.",
    "- `Beta` exit criteria: the remaining launch-blocking work is reduced to explicit RC-candidate closure items, the supported surface/support-tier contract is documented without competing truth sources, and no known blocker still depends on undocumented compatibility promises or contradictory release wording.",
    "- `RC` exit criteria: the candidate release bundle, validation commands, and promotion approvals are all documented through canonical owners, the remaining open work is limited to explicit GA signoff, and no unresolved blocker still requires a workaround or hidden operator knowledge.",
    "- `GA` exit criteria: the reviewed release identity, published artifacts, and archived evidence all match the same supported contract, the launch-blocking queues are closed, and the public release-state wording is ready to move from prerelease truth to shipped GA truth in one synchronized update.",
    "For the current Stage 9 line, public status must stay `Alpha / early Beta` until the exit criteria for the current stage and the entry criteria for the next stage are both explicitly satisfied by the same owner docs and evidence.",
    "Public release-governance docs should either quote these exit criteria directly or link back to this section as the canonical owner for Stage 9 release-stage exit policy.",
    "Run `make check-release-stage-exit-criteria` after editing this section or contributor-facing Stage 9 promotion-exit wording so Alpha/Beta/RC/GA exit policy stays tied to one owner.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage-exit-criteria` after editing Stage 9 release-governance docs or contributor-facing release-stage promotion-exit wording.",
    "- Treat `docs/project/RELEASE.md#canonical-release-stage-exit-criteria` as the canonical owner for the current Stage 9 exit criteria for `Alpha`, `Beta`, `RC`, and `GA`; do not promote the public line past `Alpha / early Beta` until that owner and the supporting evidence move together.",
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
        "check-release-stage-exit-criteria:",
        "\t@python3 scripts/checks/release/check_release_stage_exit_criteria.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-stage-exit line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical release-stage-exit line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing release-stage-exit line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
