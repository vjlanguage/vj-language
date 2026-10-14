#!/usr/bin/env python3
"""
Lock the representative Express/web benchmark suite to one canonical benchmark lane.

This Stage 9 check keeps the Express/web benchmark suite tied to:
- the canonical `build.zig` `bench-express` step
- the compile-and-run benchmark owner behind `benchmarks/bench_express.cpp`
- the internal-only public-claims boundary for unsupported Express/web performance wording
"""

from __future__ import annotations

from pathlib import Path
import subprocess
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const bench_express_exe = b.addExecutable(.{',
    '.name = "bench_express",',
    '"benchmarks/bench_express.cpp",',
    'run_bench_express.addFileArg(b.path("benchmarks/express/routerProfileBench.vj"));',
    'run_bench_express.addFileArg(b.path("benchmarks/express/smallProdAppBench.vj"));',
    'run_bench_express.addFileArg(b.path("benchmarks/express/nestedRouterErrorBench.vj"));',
    'const bench_express_step = b.step("bench-express",',
    'bench_express_step.dependOn(&run_bench_express.step);',
    'bench_step.dependOn(&run_bench_express.step);',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "bench-express:",
    "\t@$(ZIG) build bench-express",
    "check-release-express-benchmark-suite:",
    "\t@$(ZIG) build bench-express -- -i 1 -q",
    "\t@python3 scripts/archive/refactor/archive_express_benchmark_baseline.py --check",
    "\t@python3 scripts/checks/release/check_release_express_benchmark_suite_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Representative Express/Web Benchmark Suite",
    "For Stage 9, the representative Express/web benchmark suite on the canonical benchmark lane is `zig build bench-express`.",
    "Treat this suite as the owned Express/web evidence slice under the default `zig build bench` graph: `build.zig` wires `bench-express` through `benchmarks/bench_express.cpp`, and the suite measures `express/run_router_profile_matrix`, `express/run_small_prod_app_cycle`, and `express/run_nested_router_error_cycle` against the checked-in `benchmarks/express/routerProfileBench.vj`, `benchmarks/express/smallProdAppBench.vj`, and `benchmarks/express/nestedRouterErrorBench.vj` workloads that mirror current router-dispatch, small production-style app, and nested error-path behavior on the VJ Language C++ source layer.",
    "Do not substitute `scripts/benchmarks/express_perf.sh`, `benchmarks/express_performance_manifest.json`, ad-hoc shell timing, or public performance wording for this representative Express/web suite; those may remain perf-lab or policy aids, but they do not close the Stage 9 Express/web benchmark checkbox unless the same change updates this section, the canonical `bench-express` step, and the focused checker together.",
    "Use `make bench-express` only as a thin convenience wrapper around `zig build bench-express`; the build step itself remains the owner, and maintainer-facing Express/web benchmark wording must point at that owned lane instead of a secondary script wrapper or perf-lab manifest.",
    "This representative suite does not promote a public Express/web performance claim by itself: the public claim boundary remains the internal-only contract in `Public Express, Web, And Perf-Lab Performance Claims` until archived release evidence explicitly promotes one exact lane.",
    "The checked-in `benchmarks/benchmark_express_cpp20.json` baseline is valid only when `python3 scripts/archive/refactor/archive_express_benchmark_baseline.py --check` confirms the canonical workload hashes, benchmark-owner hash, command, build mode, host identity, toolchain version, source commit, and collection time. Refresh it only by capturing the exact canonical workload with at least five measured iterations and two warmups, then archiving that raw JSON through `scripts/archive/refactor/archive_express_benchmark_baseline.py`; never hand-edit timing or provenance fields.",
    "Run `make check-release-express-benchmark-suite` after editing this section, `build.zig` benchmark ownership, `benchmarks/bench_express.cpp`, or the owned Express/web workloads so the representative Express/web suite stays tied to one canonical benchmark lane.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-express-benchmark-suite` after editing Express/web benchmark docs, `build.zig` benchmark ownership, `benchmarks/bench_express.cpp`, or the owned Express/web workloads.",
    "- Refresh `benchmarks/benchmark_express_cpp20.json` only with `zig build bench-express -- -i 5 -f json -o <baseline-raw.json>` followed by `python3 scripts/archive/refactor/archive_express_benchmark_baseline.py --input <baseline-raw.json>`; the checker rejects hand-edited or fixture-mismatched timing snapshots.",
    "- Treat `docs/project/RELEASE.md#representative-expressweb-benchmark-suite` as the canonical owner for the Stage 9 representative Express/web benchmark suite: use `zig build bench-express` on the canonical benchmark lane, keep the owned workloads on `express/run_router_profile_matrix`, `express/run_small_prod_app_cycle`, and `express/run_nested_router_error_cycle`, and do not silently swap that suite to perf-lab scripts, shell wrappers, or unrelated benchmark helpers.",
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
            failures.append(f"missing build.zig Express benchmark anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile Express benchmark line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release Express benchmark line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing Express benchmark line: {line}")

    if failures:
        return fail(failures)

    result = subprocess.run(
        [sys.executable, "scripts/archive/refactor/archive_express_benchmark_baseline.py", "--check"],
        cwd=repo_root,
        check=False,
    )
    if result.returncode != 0:
        return fail(["Express benchmark baseline provenance validation failed"])

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
