#!/usr/bin/env python3
"""
Lock the public stage overview to the current Stage 9 release truth.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


REQUIRED_STAGE_LINES: tuple[str, ...] = (
    "vjlanguage is a high-performance script programming language implemented in C++20 with Zig as the build system, designed for game development, web development, and other performance-critical scenarios.",
    "**Criteria**: Stage 9 launch-blocking work is closed, release evidence is archived, and the public GA tag is justified by the release owner docs",
    "| 9 Productization & GA release | In progress; current launch-blocking execution stage |",
    "**Language maturity**: Alpha / early Beta — not GA.",
    "Stages 1-8 describe implementation breadth and historical completion, not public release certification.",
    "Stage 9 is the active release-readiness and GA-closing stage for the current public line.",
    "Treat [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owner for public maturity-model wording.",
)

FORBIDDEN_STAGE_LINES: tuple[str, ...] = (
    "vjlanguage is a high-performance script programming language based on C, C++, and Zig, designed for game development, web development, and other performance-critical scenarios.",
    "**Criteria**: Production-ready, documented, stable",
    "| 9 Productization & GA release | **New execution stage** — not started |",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Release Identity Consistency",
    "The current Stage 9 release identity is `v1.0.0-beta.1`.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    stage_text = (repo_root / "docs/stages/README.md").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-stage-overview-maturity:",
        "\t@python3 scripts/checks/release/check_release_stage_overview_maturity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile stage-overview maturity line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release stage-overview anchor: {line}")

    identity_match = re.search(
        r"The current Stage 9 release identity is `([^`]+)`\.",
        release_text,
    )
    if not identity_match:
        failures.append("could not extract current release identity from docs/project/RELEASE.md")
    else:
        current_identity = identity_match.group(1)
        stage_identity_line = f"**Current release identity**: `{current_identity}` prerelease."
        print(f"release_identity={current_identity}")
        print(f"required_stage_identity={stage_identity_line}")
        if stage_identity_line not in stage_text:
            failures.append("stage README release identity drifted from docs/project/RELEASE.md")

    for line in REQUIRED_STAGE_LINES:
        print(f"required_stage={line}")
        if line not in stage_text:
            failures.append(f"missing stage overview maturity line: {line}")

    for line in FORBIDDEN_STAGE_LINES:
        print(f"forbidden_stage={line}")
        if line in stage_text:
            failures.append(f"forbidden stale stage overview line still present: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
