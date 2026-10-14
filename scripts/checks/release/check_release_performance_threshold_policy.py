#!/usr/bin/env python3
"""
Lock the centralized Stage 9 RC/GA performance-threshold owner to the
canonical benchmark lanes that already emit baseline-aware regression status.

This check keeps RC/GA threshold wording tied to:
- the canonical parser, runtime, memory, and Express benchmark owners
- the centralized release-owner section that says which workloads block RC/GA
- the contributor guidance that routes edits back to that release owner
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const bench_parser_step = b.step("bench-parser",',
    'const bench_runtime_step = b.step("bench-runtime",',
    'const bench_memory_step = b.step("bench-memory",',
    'const bench_express_step = b.step("bench-express",',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-performance-thresholds:",
    "\t@python3 scripts/checks/release/check_release_performance_threshold_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Stage 9 RC/GA Performance Regression Thresholds",
    "For Stage 9, RC/GA performance is blocked when any RC/GA-blocking workload on the canonical benchmark-owner lanes crosses its documented threshold on a same-host-class refresh.",
    "Treat this section as the single release-owner summary for threshold decisions across the existing parser/runtime/memory/Express benchmark lanes: the per-lane commands, baseline artifacts, and current snapshots still live in the named owner sections above plus `docs/completed/stage9-benchmark-evidence.md`, but the RC/GA block decision itself must stay centralized here instead of being reconstructed from scattered notes.",
    "- Parser/front-end compile latency: `parser/1000_declarations` and `parser/500_calls` must stay within the existing 5% regression guard from `benchmarks/benchmark_parser_cpp20.json`; a worse `status` on either mean latency or throughput blocks RC/GA.",
    "- Runtime throughput: `Nursery allocation (64 bytes)`, `Small alloc (32 bytes)`, `Property lookup`, and `Push/Pop throughput` must stay within the existing 5% regression guard from `benchmarks/benchmark_runtime_cpp20.json`; a regressed throughput status on any of those workloads blocks RC/GA.",
    "- Runtime startup overhead: `Runtime core bootstrap` must stay within the existing 5% regression guard from `benchmarks/benchmark_runtime_startup_cpp20.json`; a regressed startup status blocks RC/GA.",
    "- Memory usage: `large(64KB)`, `mixed(8B-64KB)`, and `frag(interleaved-32B)` must stay within the existing 5% regression guard from `benchmarks/benchmark_memory_cpp20.json`; a regressed workload-end RSS status on any of those workloads blocks RC/GA.",
    "- Express/web slow-path evidence: `express/run_small_prod_app_cycle` and `express/run_nested_router_error_cycle` must stay `ok` on the canonical `benchmarks/benchmark_express_cpp20.json` comparison lane before RC/GA evidence is claimed; `express/run_router_profile_matrix` remains a perf-lab-only watchpoint and does not block RC/GA by itself on the current release lane.",
    "Use the comparison `status` emitted by the canonical benchmark owners as the gate input, not raw one-off timings or hand-read percentage math from local runs.",
    "Do not substitute `scripts/loop/stage9-loop-state.md`, PR comments, local shell history, ad-hoc spreadsheets, or perf-lab manifests for this threshold owner; if the RC/GA block rule changes, update this section, the matching benchmark-owner section, and the focused checker together.",
    "Run `make check-release-performance-thresholds` after editing this section, the named benchmark-threshold wording in the owner sections above, or contributor-facing RC/GA performance gate wording so the centralized Stage 9 threshold contract stays synchronized with the owned benchmark lanes.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-performance-thresholds` after editing Stage 9 RC/GA performance-threshold docs, the named benchmark-owner threshold wording, or contributor-facing RC/GA performance gate claims.",
    "- Treat `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` as the canonical owner for the centralized Stage 9 RC/GA performance gate: parser `parser/1000_declarations` plus `parser/500_calls`, runtime throughput `Nursery allocation (64 bytes)` plus `Small alloc (32 bytes)` plus `Property lookup` plus `Push/Pop throughput`, startup `Runtime core bootstrap`, memory `large(64KB)` plus `mixed(8B-64KB)` plus `frag(interleaved-32B)`, and Express `express/run_small_prod_app_cycle` plus `express/run_nested_router_error_cycle` stay on the owned benchmark comparison lanes, while `express/run_router_profile_matrix` remains a non-blocking perf-lab watchpoint on the current release lane.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Define what performance regression threshold blocks RC and GA",
    "  - [x] publish the canonical RC/GA-blocking threshold matrix on the owned parser/runtime/memory/Express benchmark lanes",
    "  - [x] record which current benchmark statuses actually block RC/GA versus remain watchpoints in the canonical archive",
    "  - [x] require candidate/launch docs to cite the centralized Stage 9 RC/GA performance-threshold owner instead of restating ad-hoc gate rules",
)

REQUIRED_ARCHIVE_LINES: tuple[str, ...] = (
    "- Current RC/GA gate status: clear, because the RC/GA-blocking workloads `parser/1000_declarations` and `parser/500_calls` are both currently green.",
    "- Current watchpoints: `parser/nested_50`, `parser/binary_chain_100`, and `parser/comparisons_50` are currently green; these parser watchpoints stay archived here but do not add a second independent RC/GA gate beyond the centralized threshold owner.",
    "- Current RC/GA gate status: clear, because all RC/GA-blocking runtime throughput workloads are currently green.",
    "- Current watchpoints: none outside the centralized RC/GA threshold owner on this lane; `Nursery allocation (64 bytes)`, `Small alloc (32 bytes)`, and `Property lookup` are `ok`, and `Push/Pop throughput` is `improved`.",
    "- Current RC/GA gate status: clear, because the only RC/GA-blocking workload `Runtime core bootstrap` is currently green.",
    "- Current watchpoints: none on this lane; the startup lane is a single-workload RC/GA gate today.",
    "- Current RC/GA gate status: clear, because the RC/GA-blocking workloads `large(64KB)`, `mixed(8B-64KB)`, and `frag(interleaved-32B)` are all currently `ok`.",
    "- Current watchpoints: `small(32B)`, `medium(1KB)`, `calloc(64B)`, and `realloc(grow-32B->256B)` also remain `ok`; they stay archived as benchmark context but do not block RC/GA on the current threshold owner.",
    "- Current RC/GA gate status: clear for this Express performance lane, because `express/run_small_prod_app_cycle` and `express/run_nested_router_error_cycle` stayed green in `make check-release-express-slow-path-comparison`. This does not clear unrelated Express release requirements.",
    "- Current watchpoints: `express/run_router_profile_matrix` is green on the internal-only perf-lab watchpoint lane and does not block RC/GA by itself on the current release contract.",
)

REQUIRED_CANDIDATE_LINES: tuple[str, ...] = (
    "- any RC/GA-facing performance decision in this candidate review cites `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` plus the current snapshot in `docs/completed/stage9-benchmark-evidence.md`",
    "This candidate archive does not restate the lane-local RC/GA threshold rules. Use `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` as the single threshold owner and `docs/completed/stage9-benchmark-evidence.md` for the current blocking-versus-watchpoint snapshot.",
    "- Centralized threshold owner: `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds`",
)

REQUIRED_RELEASE_CHECKLIST_LINES: tuple[str, ...] = (
    "- [ ] Stage 9 RC/GA performance gate is reviewed through `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` plus the current snapshot in `docs/completed/stage9-benchmark-evidence.md`, not from ad-hoc local benchmark summaries",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    # Benchmark ownership is split between the general benchmark module and
    # the runtime test/benchmark module. Keep this release policy anchored to
    # both actual owners rather than the thin root build entrypoint.
    build_text = "\n".join(
        (
            (repo_root / "build/benchmarks.zig").read_text(encoding="utf-8", errors="ignore"),
            (repo_root / "build/tests/midend_backend_runtime.zig").read_text(
                encoding="utf-8", errors="ignore"
            ),
        )
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    archive_text = (repo_root / "docs/completed/stage9-benchmark-evidence.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    candidate_text = (repo_root / "docs/completed/stage9c-express-candidate-evidence.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build benchmark threshold anchor: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile performance-threshold line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release performance-threshold line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing performance-threshold line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 threshold queue line: {line}")

    for line in REQUIRED_ARCHIVE_LINES:
        print(f"required_archive={line}")
        if line not in archive_text:
            failures.append(f"missing benchmark archive threshold-status line: {line}")

    for line in REQUIRED_CANDIDATE_LINES:
        print(f"required_candidate={line}")
        if line not in candidate_text:
            failures.append(f"missing candidate threshold-owner citation line: {line}")

    for line in REQUIRED_RELEASE_CHECKLIST_LINES:
        print(f"required_release_checklist={line}")
        if line not in release_text:
            failures.append(f"missing release checklist threshold-owner line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
