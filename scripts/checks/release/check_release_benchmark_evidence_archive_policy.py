#!/usr/bin/env python3
"""
Lock the Stage 9 benchmark evidence archive to one canonical doc path and the
named benchmark-owner lanes that currently count as tracked release evidence.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-benchmark-evidence-archive:",
    "\t@python3 scripts/checks/release/check_release_benchmark_evidence_archive_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Stage 9 Benchmark Evidence Archive",
    "For Stage 9, the canonical benchmark evidence archive path is `docs/completed/stage9-benchmark-evidence.md`.",
    "- `zig build bench-parser -- --generated -f json -o <local-comparison.json> --baseline benchmarks/benchmark_parser_cpp20.json`",
    "- `zig build bench-runtime -- --throughput -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_cpp20.json`",
    "- `zig build bench-runtime -- --startup -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_startup_cpp20.json`",
    "- `zig build -Dmimalloc=true bench-memory -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_memory_cpp20.json`",
    "- `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json`",
    "Do not substitute `scripts/loop/stage9-loop-state.md`, PR comments, local shell history, `benchmarks/results/`, `benchmarks/express_performance_manifest.json`, or other ad-hoc notes for this archive when updating Stage 9 benchmark evidence; those may still aid maintainer work, but they do not replace the canonical archive unless the same change updates this section, the archive doc, and the focused checker together.",
    "Run `make check-release-benchmark-evidence-archive` after editing this section, `docs/completed/stage9-benchmark-evidence.md`, or the named benchmark-evidence commands so the tracked evidence archive stays synchronized with the owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-benchmark-evidence-archive` after editing Stage 9 benchmark-evidence docs, the canonical archive doc, or the named benchmark evidence commands.",
    "- Treat `docs/project/RELEASE.md#stage-9-benchmark-evidence-archive` as the canonical owner for the Stage 9 benchmark evidence archive: use `docs/completed/stage9-benchmark-evidence.md` as the stable archive path, keep the required evidence lanes on the named parser/runtime/memory/Express comparison commands with their checked-in baseline artifacts, and do not silently replace that archive with loop notes, local shell history, `benchmarks/results/`, or perf-lab manifests.",
)

REQUIRED_ARCHIVE_LINES: tuple[str, ...] = (
    "# Stage 9 Benchmark Evidence Archive",
    "This document is the stable archive path for the benchmark-owner commands that currently count as tracked Stage 9 benchmark evidence.",
    "| Parser/front-end compile latency | `zig build bench-parser -- --generated -f json -o <local-comparison.json> --baseline benchmarks/benchmark_parser_cpp20.json` | `benchmarks/benchmark_parser_cpp20.json` | Published Stage 9 baseline target and C++20 migration comparison |",
    "| Runtime throughput | `zig build bench-runtime -- --throughput -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_cpp20.json` | `benchmarks/benchmark_runtime_cpp20.json` | Published Stage 9 baseline target and C++20 migration comparison |",
    "| Runtime startup overhead | `zig build bench-runtime -- --startup -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_startup_cpp20.json` | `benchmarks/benchmark_runtime_startup_cpp20.json` | Published Stage 9 baseline target and C++20 migration comparison |",
    "| Memory usage | `zig build -Dmimalloc=true bench-memory -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_memory_cpp20.json` | `benchmarks/benchmark_memory_cpp20.json` | Published Stage 9 baseline target and C++20 migration comparison |",
    "| Express/web slow-path comparison | `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` | `benchmarks/benchmark_express_cpp20.json` | Internal-only Express/web slow-path release evidence |",
    "- Do not replace this archive with `scripts/loop/stage9-loop-state.md`, PR descriptions, local shell history, `benchmarks/results/`, or perf-lab manifests such as `benchmarks/express_performance_manifest.json`.",
)

REQUIRED_ARCHIVE_SNAPSHOT_LINES: tuple[str, ...] = (
    "## Current Snapshot",
    "Snapshot date:",
    "### Parser/front-end compile latency",
    "### Runtime throughput",
    "### Runtime startup overhead",
    "### Memory usage",
    "### Express/web slow-path comparison",
    "Canonical command:",
    "Snapshot status:",
    "Current comparison summary:",
)

REQUIRED_STAGE9C_CANDIDATE_LINES: tuple[str, ...] = (
    "## Performance Evidence Boundary",
    "RC/GA-facing performance evidence for the current Stage 9 candidate must cite the canonical benchmark archive or one explicitly named benchmark-owner lane, not perf-lab manifests, loop notes, or ad-hoc local timing summaries.",
    "- Canonical archive: `docs/completed/stage9-benchmark-evidence.md`",
    "- Canonical owner section: `docs/project/RELEASE.md#stage-9-benchmark-evidence-archive`",
    "- Internal-only Express/web claim boundary: `docs/project/RELEASE.md#public-express-web-and-perf-lab-performance-claims`",
    "- `zig build bench-parser -- --generated -f json -o <local-comparison.json> --baseline benchmarks/benchmark_parser_cpp20.json`",
    "- `zig build bench-runtime -- --throughput -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_cpp20.json`",
    "- `zig build bench-runtime -- --startup -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_startup_cpp20.json`",
    "- `zig build -Dmimalloc=true bench-memory -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_memory_cpp20.json`",
    "- `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json`",
    "Use the archive above for the current snapshot, baseline artifacts, and lane roles. Do not cite `scripts/benchmarks/express_perf.sh`, `benchmarks/express_performance_manifest.json`, `scripts/loop/stage9-loop-state.md`, PR comments, or local shell history as RC/GA-facing performance evidence in this candidate archive.",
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
    archive_path = repo_root / "docs/completed/stage9-benchmark-evidence.md"
    stage9c_candidate_path = repo_root / "docs/completed/stage9c-express-candidate-evidence.md"

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile benchmark evidence archive line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release benchmark evidence archive line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing benchmark evidence archive line: {line}")

    print(f"required_file={archive_path.relative_to(repo_root)}")
    if not archive_path.is_file():
        failures.append("missing benchmark evidence archive doc: docs/completed/stage9-benchmark-evidence.md")
    else:
        archive_text = archive_path.read_text(encoding="utf-8", errors="ignore")
        for line in REQUIRED_ARCHIVE_LINES:
            print(f"required_archive={line}")
            if line not in archive_text:
                failures.append(f"missing benchmark evidence archive content: {line}")
        for line in REQUIRED_ARCHIVE_SNAPSHOT_LINES:
            print(f"required_archive_snapshot={line}")
            if line not in archive_text:
                failures.append(f"missing benchmark evidence archive snapshot content: {line}")

    print(f"required_file={stage9c_candidate_path.relative_to(repo_root)}")
    if not stage9c_candidate_path.is_file():
        failures.append("missing Stage 9C candidate evidence doc: docs/completed/stage9c-express-candidate-evidence.md")
    else:
        stage9c_candidate_text = stage9c_candidate_path.read_text(encoding="utf-8", errors="ignore")
        for line in REQUIRED_STAGE9C_CANDIDATE_LINES:
            print(f"required_stage9c_candidate={line}")
            if line not in stage9c_candidate_text:
                failures.append(f"missing Stage 9C candidate benchmark-evidence line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
