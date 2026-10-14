#!/usr/bin/env python3
"""
Close the Stage 9 C++20 migration-comparison umbrella on one focused proof lane.

This checker aggregates the four owned comparison lanes:
- parser/front-end compile latency
- runtime throughput
- runtime startup
- memory usage
"""

from __future__ import annotations

from pathlib import Path
import subprocess
import sys


CHILD_CHECKS: tuple[tuple[str, str], ...] = (
    ("compile-latency-comparison", "scripts/checks/release/check_release_compile_latency_comparison.py"),
    ("runtime-throughput-comparison", "scripts/checks/release/check_release_runtime_throughput_comparison.py"),
    ("runtime-startup-comparison", "scripts/checks/release/check_release_runtime_startup_comparison.py"),
    ("memory-usage-comparison", "scripts/checks/release/check_release_memory_usage_comparison.py"),
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Run `make check-release-cpp20-migration-comparisons` after editing any of the four Stage 9 C++20 migration comparison lanes below, their benchmark-owner commands, checked-in baseline artifacts, or public comparison wording.",
    "Treat `make check-release-cpp20-migration-comparisons` as the aggregate closure lane for the parser/front-end compile-latency, runtime-throughput, startup-overhead, and memory-usage C++20 migration comparisons: all four owned comparison lanes must stay green together before the Stage 9 C++20 migration-comparison umbrella can be treated as closed.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-cpp20-migration-comparisons` after editing any Stage 9 C++20 migration comparison docs, the corresponding benchmark-owner commands, checked-in baseline artifacts, or contributor-facing comparison wording.",
    "- Treat `make check-release-cpp20-migration-comparisons` as the aggregate owner for the Stage 9 C++20 migration-comparison umbrella: the parser/front-end compile-latency, runtime-throughput, startup-overhead, and memory-usage comparison lanes must stay green together before that parent item is treated as closed.",
)

REQUIRED_TODO_LINE = "- [x] Re-run or generate baseline comparisons for C++20 migration where product claims depend on parity or improvement"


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
    todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    if (
        "check-release-cpp20-migration-comparisons:" not in makefile_text
        or "\t@python3 scripts/checks/release/check_release_cpp20_migration_comparisons_policy.py" not in makefile_text
    ):
        failures.append("missing Makefile target: check-release-cpp20-migration-comparisons")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release cpp20-migration aggregate line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing cpp20-migration aggregate line: {line}")

    print(f"required_todo={REQUIRED_TODO_LINE}")
    if REQUIRED_TODO_LINE not in todo_text:
        failures.append("stage9 product todo must mark the C++20 migration-comparison umbrella as checked")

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
