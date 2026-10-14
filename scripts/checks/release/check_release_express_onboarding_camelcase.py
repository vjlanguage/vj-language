#!/usr/bin/env python3
"""
Lock the GA onboarding Express examples to camelCase handler/helper names.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


FUNC_PATTERN = re.compile(r"\b(?:export\s+)?func\s+([A-Za-z][A-Za-z0-9_]*)\b")

ONBOARDING_FILES: tuple[str, ...] = (
    "examples/express/hello.vj",
    "examples/express/restApi.vj",
    "examples/express/staticServer.vj",
    "examples/express/middleware.vj",
    "examples/express/routeMiddlewareTutorial.vj",
    "examples/express/bodyParserExample.vj",
    "examples/express/todoApi.vj",
    "examples/express/negativePathExample.vj",
    "examples/express/mountedRouterApp.vj",
    "examples/express/healthReadiness.vj",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Express GA Onboarding CamelCase Lane",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `remaining GA onboarding Express examples in `examples/express/**` stop teaching `snake_case` handler/helper names as the default VJ shape`.",
    "The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker for this child was the public onboarding example presentation itself rather than another compiler/runtime/linter defect.",
    "This lane is intentionally limited to the GA onboarding file list published in `examples/express/README.md`. Perf-lab, diagnostic, and experimental example probes in `examples/express/**` remain tracked by the broader public presentation inventory until a later rename-or-demotion pass reaches them.",
    "Run `make check-release-express-onboarding-camelcase` after editing the listed onboarding examples, `examples/express/README.md`, or this section so the Express GA onboarding naming lane stays executable.",
    "| `examples/express/hello.vj` | `examples/express/restApi.vj` | `examples/express/staticServer.vj` | `examples/express/middleware.vj` | `examples/express/routeMiddlewareTutorial.vj` | `examples/express/bodyParserExample.vj` | `examples/express/todoApi.vj` | `examples/express/negativePathExample.vj` | `examples/express/mountedRouterApp.vj` | `examples/express/healthReadiness.vj` |",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-express-onboarding-camelcase` after editing the GA onboarding file list in `examples/express/README.md`, any of the listed `examples/express/*.vj` onboarding entrypoints, or contributor-facing guidance for that onboarding naming lane.",
    "- Treat `docs/project/RELEASE.md#express-ga-onboarding-camelcase-lane` as the canonical owner for the Stage 9 child `remaining GA onboarding Express examples in `examples/express/**` stop teaching `snake_case` handler/helper names as the default VJ shape`.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "      - [x] remaining GA onboarding Express examples in `examples/express/**` stop teaching `snake_case` handler/helper names as the default VJ shape",
    "        - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out again for this child because the executable launch-stdlib camelCase gate was already green (`python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations`), so the remaining blocker for this child was the public onboarding example presentation itself rather than another compiler/runtime defect. The remaining GA onboarding files in `examples/express/**` now keep camelCase handler/helper names across the full published onboarding set: `restApi.vj`, `staticServer.vj`, `middleware.vj`, `routeMiddlewareTutorial.vj`, `bodyParserExample.vj`, `todoApi.vj`, `negativePathExample.vj`, `mountedRouterApp.vj`, and `healthReadiness.vj` were renamed onto camelCase helper/handler names, `examples/express/README.md` now records that the GA onboarding tier is camelCase-first, `docs/project/RELEASE.md` and `docs/CONTRIBUTING.md` now point to the exact onboarding owner, and new focused checker `scripts/checks/release/check_release_express_onboarding_camelcase.py` plus `Makefile` target `check-release-express-onboarding-camelcase` now keep that onboarding lane executable. Focused verification `make check-release-express-onboarding-camelcase` passed on the current commit, which closes this child checkbox; the next active child in document order is `top-level GA tutorial entrypoints in `examples/tutorial/**` stop teaching `snake_case` helper names as the default VJ shape`.",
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
        "check-release-express-onboarding-camelcase:",
        "\t@python3 scripts/checks/release/check_release_express_onboarding_camelcase.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile express onboarding camelCase line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release express onboarding line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing express onboarding line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in launch_gate_text:
            failures.append(f"missing Stage 9 express onboarding line: {line}")

    for relative_path in ONBOARDING_FILES:
        path = repo_root / relative_path
        snake_funcs = scan_file(path)
        print(
            "actual_file="
            f"{relative_path}|snake_funcs={len(snake_funcs)}|names={','.join(snake_funcs)}"
        )
        if snake_funcs:
            failures.append(
                f"GA onboarding example still exports snake_case callable names: {relative_path} -> {snake_funcs}"
            )

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
