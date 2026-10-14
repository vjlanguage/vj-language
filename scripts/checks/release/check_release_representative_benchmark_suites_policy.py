#!/usr/bin/env python3
"""
Close the Stage 9 representative-benchmark-suite acceptance lane on one focused proof lane.

This checker keeps the aggregate owner tied to the four owned benchmark suites:
- representative CLI benchmark suite
- representative module-heavy benchmark suite
- representative JSON-heavy stdlib benchmark suite
- representative Express/web benchmark suite
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-representative-benchmark-suites:",
    "\t@$(MAKE) check-release-cli-benchmark-suite",
    "\t@$(MAKE) check-release-module-benchmark-suite",
    "\t@$(MAKE) check-release-json-benchmark-suite",
    "\t@$(MAKE) check-release-express-benchmark-suite",
    "\t@python3 scripts/checks/release/check_release_representative_benchmark_suites_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Run `make check-release-representative-benchmark-suites` after editing any of the four representative benchmark-suite sections below, their benchmark-owner commands, or maintainer-facing wording about which real product-like Stage 9 scenarios stay on the canonical benchmark lane.",
    "Treat `make check-release-representative-benchmark-suites` as the aggregate closure lane for `Representative CLI Benchmark Suite`, `Representative Module-Heavy Benchmark Suite`, `Representative JSON-Heavy Stdlib Benchmark Suite`, and `Representative Express/Web Benchmark Suite`: all four owned suites must stay green together before the Stage 9 representative-benchmark umbrella can be treated as closed.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-representative-benchmark-suites` after editing representative benchmark-suite docs, any of the four benchmark-owner commands, or contributor-facing wording about which real product-like Stage 9 scenarios stay on the canonical benchmark lane.",
    "- Treat `make check-release-representative-benchmark-suites` as the aggregate owner for the Stage 9 representative-benchmark umbrella: the CLI, module-heavy, JSON-heavy stdlib, and Express/web suites must stay green together before that parent item is treated as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] benchmark suite includes real product-like scenarios, not only microbenchmarks",
    "  - [x] the Stage 9 acceptance lane names the aggregate representative-benchmark-suite owner for CLI, module-heavy, JSON-heavy stdlib, and Express/web scenarios",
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
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile representative-benchmark aggregate line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release representative-benchmark aggregate line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(
                f"missing contributing representative-benchmark aggregate line: {line}"
            )

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 representative-benchmark queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
