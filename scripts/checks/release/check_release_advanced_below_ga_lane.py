#!/usr/bin/env python3
"""
Lock the public advanced lane to an explicit below-GA label.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-advanced-below-ga-lane:",
    "\t@python3 scripts/checks/release/check_release_advanced_below_ga_lane.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Public Advanced Below-GA Lane",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `examples/advanced/**` is explicitly labeled below-GA while remaining snake_case callable names stay outside GA onboarding claims`.",
    "The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker for this child is public advanced-lane presentation rather than another compiler/runtime/linter defect.",
    "This lane is intentionally limited to the public advanced entrypoints that currently route readers into `examples/advanced/**`: `examples/README.md` and `examples/advanced/README.md`. Until a later rename pass closes the advanced naming residue itself, those entrypoints must both say clearly that advanced examples are below-GA reference material and not the default GA onboarding path.",
    "Run `make check-release-advanced-below-ga-lane` after editing `examples/README.md`, `examples/advanced/README.md`, or this section so the advanced-lane demotion stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-advanced-below-ga-lane` after editing `examples/README.md`, `examples/advanced/README.md`, or contributor-facing guidance for the public advanced demotion lane.",
    "- Treat `docs/project/RELEASE.md#public-advanced-below-ga-lane` as the canonical owner for the Stage 9 child `examples/advanced/**` is explicitly labeled below-GA while remaining snake_case callable names stay outside GA onboarding claims`.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "      - [x] `examples/demos/**` is explicitly labeled below-GA while remaining snake_case callable names stay outside GA onboarding claims",
    "      - [x] `examples/advanced/**` is explicitly labeled below-GA while remaining snake_case callable names stay outside GA onboarding claims",
)

REQUIRED_EXAMPLES_LINES: tuple[str, ...] = (
    "├── advanced/               # Below-GA advanced/reference lane",
    "This lane is below-GA reference material while its public examples still preserve historical `snake_case` callable names, so do not treat it as the default GA onboarding path for the current release line.",
    "# Start a below-GA advanced/reference lane example",
)

REQUIRED_ADVANCED_LINES: tuple[str, ...] = (
    "**Truth-Source Status**: Below-GA public advanced/reference lane.",
    "These advanced examples remain public reference material and must not be treated as the default GA onboarding path for the current release line while they still preserve historical `snake_case` callable names in runnable examples.",
    "- `examples/tutorial/**` for the canonical language-learning path",
    "- `examples/express/**` for the GA Express onboarding set",
    "- `docs/project/RELEASE.md` for the release-owned public maturity and support contract",
    "- Treat `examples/advanced/**` as below-GA public reference material until a later rename pass removes the remaining `snake_case` callable residue from this lane.",
)


def check_required(text: str, lines: tuple[str, ...], label: str, failures: list[str]) -> None:
    for line in lines:
        print(f"required_{label}={line}")
        if line not in text:
            failures.append(f"missing {label} line: {line}")


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    failures: list[str] = []

    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    examples_text = (repo_root / "examples/README.md").read_text(encoding="utf-8", errors="ignore")
    advanced_text = (repo_root / "examples/advanced/README.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    check_required(makefile_text, REQUIRED_MAKEFILE_LINES, "makefile", failures)
    check_required(release_text, REQUIRED_RELEASE_LINES, "release", failures)
    check_required(contributing_text, REQUIRED_CONTRIBUTING_LINES, "contributing", failures)
    check_required(stage9_text, REQUIRED_STAGE9_LINES, "stage9", failures)
    check_required(examples_text, REQUIRED_EXAMPLES_LINES, "examples", failures)
    check_required(advanced_text, REQUIRED_ADVANCED_LINES, "advanced", failures)

    if failures:
        print("status=FAILED")
        for failure in failures:
            print(failure)
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
