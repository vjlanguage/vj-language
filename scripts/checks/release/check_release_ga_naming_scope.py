#!/usr/bin/env python3
"""
Lock the Stage 9 GA naming-scope owner to one release-governance block.

This focused checker keeps the current launch-gate naming scope explicit:
which VJ language/API surfaces must already be camelCase-first for GA, and
which surfaces stay outside this child until the later inventory/classification
work closes them deliberately.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical GA Naming Scope",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `GA-facing language/API naming targets are explicitly scoped`.",
    "The current GA naming scope is intentionally narrow and explicit:",
    "- `docs/standards/vj-style-guide.md` owns the product naming rule itself: GA-facing VJ source stays camelCase-first for files, modules, functions, fields, variables, and public stdlib entrypoints, while `PascalCase` stays the rule for types and `UPPER_CASE` remains reserved for true constants.",
    "- `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is the executable GA naming gate for launch-critical stdlib exports under `engine/vj/cpp/std` and `stdlib/express`.",
    "- GA docs/examples/tutorials must teach camelCase as the canonical VJ naming style and must not present `snake_case` as the equal-first-class public product style for the current release line.",
    "- New launch-scope `.vj` files or exported declarations added on the GA path must follow the camelCase-first rule immediately instead of relying on a later compatibility alias or naming-cleanup pass.",
    "This child only scopes the GA naming target surfaces. It does not, by itself, close the later launch-gate children `remaining `snake_case`-dominant public surfaces are inventoried and classified` or `rename, quarantine, or demote non-GA naming surfaces before GA claims are made`.",
    "Treat remaining compatibility aliases, experimental/internal helpers, and broader repo-wide naming debt as downstream inventory/classification work unless they are already inside the explicit GA naming scope above.",
    "Run `make check-release-ga-naming-scope` after editing this section, `docs/standards/vj-style-guide.md`, contributor-facing GA naming guidance, or the launch-stdlib camelCase gate contract so the Stage 9 naming scope stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-ga-naming-scope` after editing Stage 9 GA naming-scope docs, `docs/standards/vj-style-guide.md`, contributor-facing VJ naming guidance, or the launch-stdlib camelCase gate contract.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-naming-scope` as the canonical owner for which VJ language/API naming surfaces already count as GA-facing: launch-scope stdlib exports, GA docs/examples/tutorials, and new launch-path `.vj` declarations must stay camelCase-first, while broader compatibility-tail inventory/classification stays on the downstream launch-gate children until explicitly closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] GA-facing language/API naming targets are explicitly scoped",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect but the release owner still lacked one executable definition of which naming surfaces already count as GA-facing for the current launch gate. `docs/project/RELEASE.md` now adds `Canonical GA Naming Scope`, explicitly binding this child to the product naming rule in `docs/standards/vj-style-guide.md`, the launch-stdlib camelCase gate (`python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations`), and the GA docs/examples/tutorial lane while keeping broader compatibility-tail inventory/classification on the later naming children. `docs/CONTRIBUTING.md`, new focused checker `scripts/checks/release/check_release_ga_naming_scope.py`, and `Makefile` target `check-release-ga-naming-scope` now keep that scope executable. Focused verification `make check-release-ga-naming-scope` passed on the current commit, which closes this child checkbox; the next active child in document order is `remaining `snake_case`-dominant public surfaces are inventoried and classified`.",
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
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    launch_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-ga-naming-scope:",
        "\t@python3 scripts/checks/release/check_release_ga_naming_scope.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-ga-naming-scope line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical GA naming-scope line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing GA naming-scope line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in launch_gate_text:
            failures.append(f"missing Stage 9 GA naming-scope line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
