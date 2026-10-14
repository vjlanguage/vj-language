#!/usr/bin/env python3
"""
Close the Stage 9 default execution-path acceptance lane on one focused proof lane.

This checker aggregates the four owned execution-path lanes:
- default product script run
- default contributor dev loop
- default maintainer benchmark
- default supported deployment
"""

from __future__ import annotations

from pathlib import Path
import subprocess
import sys


CHILD_CHECKS: tuple[tuple[str, str], ...] = (
    ("script-run", "scripts/checks/release/check_release_default_script_run_policy.py"),
    ("dev-loop", "scripts/checks/release/check_release_default_dev_loop_policy.py"),
    ("benchmark", "scripts/checks/release/check_release_default_benchmark_policy.py"),
    ("deployment", "scripts/checks/release/check_release_default_deployment_policy.py"),
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Run `make check-release-default-execution-paths` after editing any of the four default execution-path sections below, their `build.zig` ownership anchors, or contributor/product/deployment claims about which lane is the default Stage 9 path.",
    "Treat `make check-release-default-execution-paths` as the aggregate closure lane for `Default Product Script-Run Path`, `Default Contributor Dev Loop Path`, `Default Maintainer Benchmark Path`, and `Default Supported Deployment Path`: all four owned lanes must stay green together before the Stage 9 default-execution-path umbrella can be treated as closed.",
    "## Canonical Default Execution-Path Exit-Criterion Proof",
    "Use this block as the single release-governance owner for the Stage 9 exit criterion `canonical driver and release execution path are unambiguous`.",
    "The canonical closure proof for the current execution-path child `the Stage 9 exit criterion names the aggregate owner for default script-run, dev-loop, benchmark, and deployment paths` is `make check-release-default-execution-paths`.",
    "That aggregate lane must rerun `make check-release-default-script-run`, `make check-release-default-dev-loop`, `make check-release-default-benchmark`, and `make check-release-default-deployment` together so the final Stage 9 execution-path story keeps the default repo-checkout script-run lane, the rebuild-backed contributor dev loop, the canonical maintainer benchmark path, and the shipped bundle deployment path on one maintained proof lane instead of leaving this exit criterion implied by the earlier acceptance parent alone.",
    "Treat `Default Product Script-Run Path`, `Default Contributor Dev Loop Path`, `Default Maintainer Benchmark Path`, and `Default Supported Deployment Path` as downstream child owners of this exit-criterion lane rather than substitute closure on their own.",
    "This aggregate lane closes only the exact Stage 9 execution-path child on the current final queue; it does not replace the separate final-candidate CLI driver truth child, the GA-checklist operationalization lane, or the final tagging/review lane.",
    "Run `make check-release-default-execution-paths` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `docs/stages/stage9-product-release-todo.md`, `build.zig`, `Makefile`, or contributor/product/deployment default execution-path wording so this final execution-path child stays executable instead of spreading across older acceptance-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-default-execution-paths` after editing any default execution-path docs, the corresponding `build.zig` ownership anchors, or contributor/product/deployment claims about which Stage 9 lane is the default script-run, dev-loop, benchmark, or deployment path.",
    "- Treat `make check-release-default-execution-paths` as the aggregate owner for the default execution-path umbrella: the script-run, dev-loop, benchmark, and deployment lanes must stay green together before that Stage 9 parent item is treated as closed.",
    "- Run `make check-release-default-execution-paths` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `docs/stages/stage9-product-release-todo.md`, `build.zig`, `Makefile`, or contributor/product/deployment default execution-path wording for the final Stage 9 queue.",
    "- Treat `docs/project/RELEASE.md#canonical-default-execution-path-exit-criterion-proof` as the canonical owner for the Stage 9 exit-criterion child `the Stage 9 exit criterion names the aggregate owner for default script-run, dev-loop, benchmark, and deployment paths`: keep `make check-release-default-script-run`, `make check-release-default-dev-loop`, `make check-release-default-benchmark`, and `make check-release-default-deployment` green together so the final execution-path story stays on one maintained proof lane before that child is considered closed.",
)

REQUIRED_TODO_LINES: tuple[str, ...] = (
    "- [x] Define the product-default execution path for each user scenario: script run, dev loop, benchmark, deployment",
    "- [x] default user execution path is documented",
    "  - [x] the Stage 9 acceptance lane names the aggregate default-execution-path owner for script run, dev loop, benchmark, and deployment",
    "- [x] canonical driver and release execution path are unambiguous",
    "  - [x] the Stage 9 exit criterion names the aggregate owner for default script-run, dev-loop, benchmark, and deployment paths",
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
    todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    if (
        "check-release-default-execution-paths:" not in makefile_text
        or "\t@python3 scripts/checks/release/check_release_default_execution_paths_policy.py" not in makefile_text
    ):
        failures.append("missing Makefile target: check-release-default-execution-paths")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release execution-path aggregate line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing execution-path aggregate line: {line}")

    for line in REQUIRED_TODO_LINES:
        print(f"required_todo={line}")
        if line not in todo_text:
            failures.append(f"missing stage9 default execution-path todo line: {line}")

    if failures:
        return fail(failures)

    child_failures: list[str] = []
    for name, relative_script in CHILD_CHECKS:
        script_path = repo_root / relative_script
        print(f"child_check={name}:{relative_script}")
        result = subprocess.run(
            [sys.executable, str(script_path)],
            cwd=repo_root,
            capture_output=True,
            text=True,
        )
        if result.stdout:
            print(result.stdout, end="" if result.stdout.endswith("\n") else "\n")
        if result.stderr:
            print(result.stderr, end="" if result.stderr.endswith("\n") else "\n")
        if result.returncode != 0:
            child_failures.append(f"child check failed: {name}")

    if child_failures:
        return fail(child_failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
