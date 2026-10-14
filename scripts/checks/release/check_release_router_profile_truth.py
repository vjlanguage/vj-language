#!/usr/bin/env python3
"""
Lock the current Stage 9 release-truth decision for the historical router/profile lane.

This check keeps the current product item tied to:
- the quick/long Week 15 C++ harness exclusion for `_profile.vj` paths
- the canonical `bench-express` router-profile benchmark owner
- release and contributor wording that names the lane as benchmark-owned today
- the Stage 9 product queue split for the current router-profile decision
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-router-profile-truth:",
    "\t@python3 scripts/checks/release/check_release_router_profile_truth.py",
)

REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'run_bench_express.addFileArg(b.path("benchmarks/express/routerProfileBench.vj"));',
    'const bench_express_step = b.step("bench-express",',
)

REQUIRED_HARNESS_LINES: tuple[str, ...] = (
    'return strstr(path, "_profile.vj") != nullptr;',
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Historical `benchmarks/express/routerProfileBench.vj` is not a silent quick-lane exclusion and is not unnamed skipped residue. Its current Stage 9 release-truth owner is `benchmarks/express/routerProfileBench.vj` on the canonical `zig build bench-express` C++ benchmark lane, where it appears as the named comparison workload `express/run_router_profile_matrix` and remains an explicit perf-lab watchpoint until a later owner promotes it.",
    "On the current release line, this historical router/profile follow-up does not participate in `zig build test-w15-backend` or `zig build test-w15-backend-long`: `_profile.vj` paths stay outside the quick/long Week 15 correctness collectors, and the maintained runnable owner remains `benchmarks/express/routerProfileBench.vj` on `zig build bench-express`.",
    "On the current release line, this router/profile lane is not RC/GA-blocking release-only validation: only `express/run_small_prod_app_cycle` and `express/run_nested_router_error_cycle` currently use the canonical Express comparison lane as release evidence, while `express/run_router_profile_matrix` stays a non-blocking perf-lab watchpoint until a later owner promotes it.",
    "If a later owner promotes `express/run_router_profile_matrix` into release-only validation, the same change must update this release owner, `docs/CONTRIBUTING.md`, and the focused `make check-release-router-profile-truth` evidence lane together before the promotion is claimed.",
    "Run `make check-release-router-profile-truth` after editing the router/profile release-truth wording, the quick/long Week 15 `_profile.vj` exclusion policy, or the canonical `bench-express` router-profile owner so the current quick-vs-perf decision stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-router-profile-truth` after editing router/profile release-truth wording, `tests/integration/test_w15_backend_run_batch.cpp` `_profile.vj` ownership, `build.zig` `bench-express` router-profile ownership, or contributor-facing guidance about whether this lane is quick, perf, or release-only.",
    "- On the current release line, do not move the historical router/profile follow-up back into `zig build test-w15-backend` or `zig build test-w15-backend-long`: `_profile.vj` paths stay outside the Week 15 quick/long correctness collectors, and the maintained runnable owner remains `benchmarks/express/routerProfileBench.vj` on `zig build bench-express` until a later owner promotes that lane.",
    "- Keep the current release boundary explicit: `express/run_router_profile_matrix` is not RC/GA-blocking release-only validation on the current line, and only `express/run_small_prod_app_cycle` plus `express/run_nested_router_error_cycle` currently use the canonical Express comparison lane as release evidence until a later owner promotes the router/profile watchpoint.",
    "- If a later owner promotes `express/run_router_profile_matrix` into release-only validation, do it in the same change that updates `docs/project/RELEASE.md`, this contributor guidance, and the focused `make check-release-router-profile-truth` evidence lane together.",
)

REQUIRED_BENCH_LINES: tuple[str, ...] = (
    "// Keep router/profile on the current perf-lab watchpoint lane until a",
    "// later owner promotes it through the same change that updates the release",
    "// owner docs, contributor guidance, and focused checker evidence together.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Decide how `testRouter_profile.vj` participates in release truth: quick suite, perf suite, or release-only validation",
    "  - [x] historical router/profile follow-up is explicitly benchmark-owned on the current release line instead of participating in quick/long Week 15 correctness suites",
    "  - [x] current router/profile lane remains a perf-lab watchpoint rather than RC/GA-blocking release-only validation on the current release line",
    "  - [x] any later promotion of the router/profile lane into release-only validation requires the same change to update release owners, contributor guidance, and focused checker evidence together",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    build_text = (repo_root / "build.zig").read_text(encoding="utf-8", errors="ignore")
    bench_text = (repo_root / "benchmarks/bench_express.cpp").read_text(
        encoding="utf-8", errors="ignore"
    )
    harness_text = (repo_root / "tests/integration/test_w15_backend_run_batch.cpp").read_text(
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

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile router-profile truth line: {line}")

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig router-profile truth line: {line}")

    for line in REQUIRED_BENCH_LINES:
        print(f"required_bench={line}")
        if line not in bench_text:
            failures.append(f"missing bench_express router-profile promotion line: {line}")

    for line in REQUIRED_HARNESS_LINES:
        print(f"required_harness={line}")
        if line not in harness_text:
            failures.append(f"missing Week 15 harness router-profile exclusion line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release router-profile truth line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing router-profile truth line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 router-profile truth queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
