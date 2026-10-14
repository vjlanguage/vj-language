#!/usr/bin/env python3
"""
Lock the public demo lane to an explicit below-GA label.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-demo-below-ga-lane:",
    "\t@python3 scripts/checks/release/check_release_demo_below_ga_lane.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Public Demo Below-GA Lane",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `examples/demos/**` is explicitly labeled below-GA while remaining snake_case callable names stay outside GA onboarding claims`.",
    "The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker for this child is public demo-lane presentation rather than another compiler/runtime/linter defect.",
    "This lane is intentionally limited to the public demo entrypoints that currently route readers into `examples/demos/**`: `examples/README.md`, `examples/demos/README.md`, and the Express example index in `examples/express/README.md`. Even after the runnable demo lane moved to camelCase-first filenames and local helper names, those entrypoints must still say clearly that demos are below-GA reference material and not the default GA onboarding path.",
    "Run `make check-release-demo-below-ga-lane` after editing `examples/README.md`, `examples/demos/README.md`, `examples/express/README.md`, or this section so the demo-lane demotion stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-demo-below-ga-lane` after editing `examples/README.md`, `examples/demos/README.md`, `examples/express/README.md`, or contributor-facing guidance for the public demo demotion lane.",
    "- Treat `docs/project/RELEASE.md#public-demo-below-ga-lane` as the canonical owner for the Stage 9 child `examples/demos/**` is explicitly labeled below-GA while remaining snake_case callable names stay outside GA onboarding claims`.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "      - [x] `examples/demos/**` is explicitly labeled below-GA while remaining snake_case callable names stay outside GA onboarding claims",
    "      - [x] `examples/advanced/**` is explicitly labeled below-GA while remaining snake_case callable names stay outside GA onboarding claims",
)

REQUIRED_EXAMPLES_LINES: tuple[str, ...] = (
    "This lane is below-GA reference material because it is not the maintained onboarding path for the current release line, even though its runnable demo files and local helper names are now camelCase-first.",
    "# Start a below-GA demo lane example",
)

REQUIRED_DEMOS_LINES: tuple[str, ...] = (
    "**Truth-Source Status**: Below-GA public demo lane.",
    "These demos remain public reference material and must not be treated as the default GA onboarding path for the current release line even though the runnable demo files and local helper names are now camelCase-first.",
    "- `examples/express/**` for the GA Express onboarding set",
    "- `expressDemo.vj` - original Express demo kept outside the GA onboarding path",
)

REQUIRED_EXPRESS_LINES: tuple[str, ...] = (
    "| GA onboarding examples | `hello.vj`, `restApi.vj`, `staticServer.vj`, `middleware.vj`, `routeMiddlewareTutorial.vj`, `bodyParserExample.vj`, `todoApi.vj`, `negativePathExample.vj`, `mountedRouterApp.vj`, `healthReadiness.vj` | Preferred public entrypoints. These use `express/mod`, direct function handlers, `listen()`, and mounted-router flows; request helpers come from their owning modules when needed and are covered by Stage 9C regressions. The `examples/express/*.vj` onboarding file set is camelCase-first for handler/helper names. |",
    "- [examples/demos/expressDemo.vj](../demos/expressDemo.vj) - Original demo kept on the below-GA public demo lane, not a preferred GA onboarding entrypoint",
)

FORBIDDEN_EXPRESS_LINES: tuple[str, ...] = (
    "`../demos/expressDemo.vj` | Preferred public entrypoints.",
    "`hello.vj`, `restApi.vj`, `staticServer.vj`, `middleware.vj`, `todoApi.vj`, `negativePathExample.vj`, `mountedRouterApp.vj`, `healthReadiness.vj`, and `../demos/expressDemo.vj` now reflect that preferred onboarding shape.",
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
    demos_text = (repo_root / "examples/demos/README.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    express_text = (repo_root / "examples/express/README.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    check_required(makefile_text, REQUIRED_MAKEFILE_LINES, "makefile", failures)
    check_required(release_text, REQUIRED_RELEASE_LINES, "release", failures)
    check_required(contributing_text, REQUIRED_CONTRIBUTING_LINES, "contributing", failures)
    check_required(stage9_text, REQUIRED_STAGE9_LINES, "stage9", failures)
    check_required(examples_text, REQUIRED_EXAMPLES_LINES, "examples", failures)
    check_required(demos_text, REQUIRED_DEMOS_LINES, "demos", failures)
    check_required(express_text, REQUIRED_EXPRESS_LINES, "express", failures)

    for line in FORBIDDEN_EXPRESS_LINES:
        print(f"forbidden_express={line}")
        if line in express_text:
            failures.append(f"forbidden express onboarding line still present: {line}")

    if failures:
        print("status=FAILED")
        for failure in failures:
            print(failure)
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
