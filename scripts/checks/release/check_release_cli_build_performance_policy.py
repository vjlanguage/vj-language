#!/usr/bin/env python3
"""
Lock the current public CLI/build performance claim boundary to the canonical
ReleaseFast CLI and benchmark graph.

This Stage 9 check keeps public CLI/build performance wording tied to:
- the canonical `src/main.cpp` release-line driver
- the ReleaseFast `release-*` / `install-vj-release` wrappers in `build.zig`
- the default `zig build bench` benchmark graph and explicitly scoped `bench-*`
  sub-benchmarks

It prevents public docs from quietly promoting maintainer-only or perf-lab
helpers such as `bench-cpp`, shell benchmark wrappers, or benchmark-tool
install toggles into product-facing performance claims before release evidence
exists.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const canonical_release_cli_driver = "src/main.cpp";',
    'const use_google_benchmark = b.option(bool, "google-benchmark",',
    'const install_bench_tools = b.option(bool, "install_bench_tools",',
    'const bench_step = b.step("bench",',
    'const bench_parser_step = b.step("bench-parser",',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "benchmark:",
    "\t@$(ZIG) build bench",
    "check-release-cli-build-performance-claims:",
    "\t@python3 scripts/checks/release/check_release_cli_build_performance_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Public CLI And Build Performance Claims",
    "For Stage 9, the public CLI/build performance contract is intentionally narrow until named baseline targets and archived release evidence exist.",
    "The current public claim surface includes only three maintained lanes: the shipped `vj` / `release-*` wrappers build the canonical `src/main.cpp` CLI through `-Doptimize=ReleaseFast`; `zig build bench` is the default maintainer proof lane for overall CLI/build performance evidence from a source checkout; and `zig build bench-parser` or another `bench-*` command is public only when the surrounding claim stays explicitly scoped to that named subsystem benchmark.",
    "Do not turn those lanes into unscoped numeric promises yet: no public doc or release note may claim build latency, startup speed, parser speed, or whole-product throughput figures unless the exact statement points at recorded evidence from the matching owned benchmark lane.",
    "Treat `zig build bench-cpp -Dgoogle-benchmark=true`, `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, `scripts/benchmarks/express_perf.sh`, and `-Dinstall_bench_tools=true` as maintainer or perf-lab tooling only; they do not define public CLI/build performance claims until a future change promotes them together with release evidence and an explicit support statement.",
    "If a public-facing document needs one concrete CLI/build performance example before broader baselines exist, point at `zig build bench` first or at one explicitly named `bench-*` sub-benchmark whose scope matches the claim exactly.",
    "Run `make check-release-cli-build-performance-claims` after editing this section, `build.zig` benchmark ownership, the default `benchmark` Makefile entrypoint, or public CLI/build performance wording so the claim boundary stays tied to the real canonical benchmark graph.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-cli-build-performance-claims` after editing public CLI/build performance docs, `build.zig` benchmark ownership, the default `benchmark` Makefile entrypoint, or contributor-facing performance-claim wording.",
    "- Treat `docs/project/RELEASE.md#public-cli-and-build-performance-claims` as the canonical owner for the current Stage 9 public CLI/build performance boundary: the public claim surface is limited to the ReleaseFast `src/main.cpp` release wrappers, `zig build bench`, and explicitly scoped `bench-*` claims, while `bench-cpp`, shell benchmark helpers, perf-lab scripts, and `-Dinstall_bench_tools=true` remain internal-only until promoted with release evidence.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_text = (repo_root / "build.zig").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig CLI/build performance anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile CLI/build performance line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release CLI/build performance line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing CLI/build performance line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
