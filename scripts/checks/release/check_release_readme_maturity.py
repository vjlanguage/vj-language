#!/usr/bin/env python3
"""
Lock README maturity/version wording to the current Stage 9 release truth.

This focused Stage 9 check keeps README.md aligned to the canonical release
owner docs instead of drifting back to older stage-percent, C11, or
production-certified wording.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


REQUIRED_README_LINES: tuple[str, ...] = (
    "**Current Milestone**: Stage 9 productization & GA release — not yet public GA",
    "VJ Language is a modern scripting language implemented in **C++20** with **Zig** as the build system.",
    "- Stages 1-8 describe implementation breadth and historical completion, not public release certification.",
    "- Stage 9 is the active release-readiness and GA-closing stage for the current public line.",
    "- The current public line remains **Alpha / early Beta** until the launch-blocking work in [docs/stages/stage9-ga-launch-gate.md](docs/stages/stage9-ga-launch-gate.md) and [docs/stages/stage9-product-release-todo.md](docs/stages/stage9-product-release-todo.md) is closed.",
    "- Treat [docs/project/RELEASE.md#current-public-maturity-model](docs/project/RELEASE.md#current-public-maturity-model) as the canonical owner for public maturity-model wording.",
)

FORBIDDEN_README_LINES: tuple[str, ...] = (
    "VJ Language is a modern scripting language implemented in **C11** with **Zig** as the build system.",
    "**Overall Progress**: 85-90% Complete (7 of 8 major stages)",
    "Complete production certification",
    "**Remaining Work (Estimated 2-3 weeks)**:",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Current Public Maturity Model",
    "Stages 1-8 describe implementation breadth and historical completion, not public release certification.",
    "Stage 9 is the active release-readiness and GA-closing stage for the current public line.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    readme_text = (repo_root / "README.md").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release maturity anchor: {line}")

    identity_match = re.search(
        r"The current Stage 9 release identity is `([^`]+)`\.",
        release_text,
    )
    if not identity_match:
        failures.append("could not extract current release identity from docs/project/RELEASE.md")
        current_identity = None
    else:
        current_identity = identity_match.group(1)
        print(f"release_identity={current_identity}")

    required_make_lines = (
        "check-release-readme-maturity:",
        "\t@python3 scripts/checks/release/check_release_readme_maturity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile README maturity line: {line}")

    for line in REQUIRED_README_LINES:
        print(f"required_readme={line}")
        if line not in readme_text:
            failures.append(f"missing README maturity line: {line}")

    if current_identity is not None:
        readme_identity_line = (
            f"**Current Release Identity**: `{current_identity}` prerelease — see "
            "[docs/project/RELEASE.md#release-identity-consistency]"
            "(docs/project/RELEASE.md#release-identity-consistency)"
        )
        print(f"required_readme_identity={readme_identity_line}")
        if readme_identity_line not in readme_text:
            failures.append(
                "README current release identity drifted from docs/project/RELEASE.md"
            )

    for line in FORBIDDEN_README_LINES:
        print(f"forbidden_readme={line}")
        if line in readme_text:
            failures.append(f"forbidden stale README maturity line still present: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
