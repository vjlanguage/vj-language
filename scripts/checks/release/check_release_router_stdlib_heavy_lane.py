#!/usr/bin/env python3
"""
Keep the current Stage 9 router stdlib-heavy lane tied to one named benchmark owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'run_bench_router_stdlib_heavy.addFileArg(b.path("benchmarks/express/routerProfileBench.vj"));',
    'const bench_router_stdlib_heavy_step = b.step(',
    '"bench-router-stdlib-heavy",',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "bench-router-stdlib-heavy:",
    "\t@$(ZIG) build bench-router-stdlib-heavy",
    "check-release-router-stdlib-heavy-lane:",
    "\t@$(ZIG) build bench-router-stdlib-heavy -- -i 1 -q",
    "\t@python3 scripts/checks/release/check_release_router_stdlib_heavy_lane.py",
)

REQUIRED_BENCH_LINES: tuple[str, ...] = (
    "express/run_router_profile_matrix",
    "Keep profile-heavy router follow-up on the current perf-lab watchpoint",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Router Stdlib-Heavy Lane",
    "Use this block as the single release-governance owner for the Stage 9 product child `router stdlib-heavy repeat-run lane is named and current`.",
    "The `VJ Language C++ source-layer root cause` was checked first in `build.zig` and `benchmarks/bench_express.cpp` and ruled out because the maintained router-heavy workload already existed on the current source/build path: `benchmarks/express/routerProfileBench.vj` already ran through the canonical C++ benchmark executable and surfaced as `express/run_router_profile_matrix` on `zig build bench-express`.",
    "The canonical closure proof for this child is `make check-release-router-stdlib-heavy-lane`.",
    "That focused proof must confirm `zig build bench-router-stdlib-heavy` stays bound to `benchmarks/express/routerProfileBench.vj` and the named workload `express/run_router_profile_matrix`, without widening this turn into a stress/repeat-run execution lane or promoting the perf-lab watchpoint into a public Express/web performance claim.",
    "Run `make check-release-router-stdlib-heavy-lane` after editing `build.zig`, `benchmarks/bench_express.cpp`, `benchmarks/express/routerProfileBench.vj`, `docs/stages/stage9-product-release-todo.md`, or this section so the named router stdlib-heavy lane stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-router-stdlib-heavy-lane` after editing `build.zig`, `benchmarks/bench_express.cpp`, `benchmarks/express/routerProfileBench.vj`, the Stage 9 router stdlib-heavy child, or contributor-facing wording about the current named router-heavy lane.",
    "- Treat `docs/project/RELEASE.md#canonical-router-stdlib-heavy-lane` as the canonical owner for the Stage 9 product child `router stdlib-heavy repeat-run lane is named and current`: keep `zig build bench-router-stdlib-heavy` bound to `benchmarks/express/routerProfileBench.vj` and the named workload `express/run_router_profile_matrix` instead of reconstructing the lane from `bench-express`, loop notes, or ad-hoc shell reruns.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] router stdlib-heavy repeat-run lane is named and current",
    "Verification: `make check-release-router-stdlib-heavy-lane`",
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
    bench_text = (repo_root / "benchmarks/bench_express.cpp").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig router stdlib-heavy line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile router stdlib-heavy line: {line}")

    for line in REQUIRED_BENCH_LINES:
        print(f"required_bench={line}")
        if line not in bench_text:
            failures.append(f"missing bench_express router stdlib-heavy line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release router stdlib-heavy line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing router stdlib-heavy line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 router stdlib-heavy line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
