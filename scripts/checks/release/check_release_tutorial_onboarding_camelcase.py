#!/usr/bin/env python3
"""
Lock the top-level GA tutorial entrypoints to camelCase helper names.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


FUNC_PATTERN = re.compile(r"\b(?:export\s+)?func\s+([A-Za-z][A-Za-z0-9_]*)\b")

TUTORIAL_FILES: tuple[str, ...] = (
    "examples/tutorial/05Functions.vj",
    "examples/tutorial/08EnumsDemo.vj",
    "examples/tutorial/08EnumsMatch.vj",
    "examples/tutorial/08EnumsSimple.vj",
    "examples/tutorial/09ErrorHandling.vj",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## GA Tutorial CamelCase Lane",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `top-level GA tutorial entrypoints in `examples/tutorial/**` stop teaching `snake_case` helper names as the default VJ shape`.",
    "The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker for this child was the GA tutorial presentation itself rather than another compiler/runtime/linter defect.",
    "This lane is intentionally limited to the current top-level tutorial entrypoints that still taught snake_case callable names in runnable code. The broader demo/advanced/public presentation lanes remain tracked by the surrounding inventory until later rename-or-demotion passes reach them.",
    "Run `make check-release-tutorial-onboarding-camelcase` after editing the listed tutorial entrypoints, `examples/tutorial/README.md`, or this section so the GA tutorial naming lane stays executable.",
    "| `examples/tutorial/05Functions.vj` | `examples/tutorial/08EnumsDemo.vj` | `examples/tutorial/08EnumsMatch.vj` | `examples/tutorial/08EnumsSimple.vj` | `examples/tutorial/09ErrorHandling.vj` |",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-tutorial-onboarding-camelcase` after editing the listed top-level tutorial entrypoints in `examples/tutorial/**`, `examples/tutorial/README.md`, or contributor-facing guidance for that tutorial naming lane.",
    "- Treat `docs/project/RELEASE.md#ga-tutorial-camelcase-lane` as the canonical owner for the Stage 9 child `top-level GA tutorial entrypoints in `examples/tutorial/**` stop teaching `snake_case` helper names as the default VJ shape`.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "      - [x] top-level GA tutorial entrypoints in `examples/tutorial/**` stop teaching `snake_case` helper names as the default VJ shape",
    "        - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out again for this child because the executable launch-stdlib camelCase gate was already green (`python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations`), so the remaining blocker for this child was the GA tutorial presentation itself rather than another compiler/runtime defect. The remaining top-level tutorial entrypoints that still taught snake_case callable names in runnable code now keep camelCase helper names across the full current blocker set: `05Functions.vj`, `08EnumsDemo.vj`, `08EnumsMatch.vj`, `08EnumsSimple.vj`, and `09ErrorHandling.vj` were renamed onto camelCase callable names, `docs/project/RELEASE.md` and `docs/CONTRIBUTING.md` now point to the exact tutorial owner, and new focused checker `scripts/checks/release/check_release_tutorial_onboarding_camelcase.py` plus `Makefile` target `check-release-tutorial-onboarding-camelcase` now keep that tutorial lane executable. Focused verification `make check-release-tutorial-onboarding-camelcase` passed on the current commit, which closes this child checkbox; the next active child in document order is `public demo/advanced example lanes are either camelCase-first or explicitly labeled below-GA before release claims`.",
)


def scan_file(path: Path) -> list[str]:
    text = path.read_text(encoding="utf-8", errors="ignore")
    return [match.group(1) for match in FUNC_PATTERN.finditer(text) if "_" in match.group(1)]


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
    launch_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-tutorial-onboarding-camelcase:",
        "\t@python3 scripts/checks/release/check_release_tutorial_onboarding_camelcase.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile tutorial onboarding camelCase line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release tutorial onboarding line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing tutorial onboarding line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in launch_gate_text:
            failures.append(f"missing Stage 9 tutorial onboarding line: {line}")

    for relative_path in TUTORIAL_FILES:
        path = repo_root / relative_path
        snake_funcs = scan_file(path)
        print(
            "actual_file="
            f"{relative_path}|snake_funcs={len(snake_funcs)}|names={','.join(snake_funcs)}"
        )
        if snake_funcs:
            failures.append(
                f"GA tutorial example still exports snake_case callable names: {relative_path} -> {snake_funcs}"
            )

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
