#!/usr/bin/env python3
"""
Keep the aggregate Stage 9 public performance-claim map tied to the current
benchmark archive and the narrower public claim-owner sections.

This check closes the acceptance lane that says public performance claims must
map back to current benchmark evidence instead of drifting across README/FAQ
wording, perf-lab notes, or loop-local summaries.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-public-performance-claims-map:",
    "\t@python3 scripts/checks/release/check_release_public_performance_claims_map.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Stage 9 Public Performance Claims To Benchmark Evidence Map",
    "For Stage 9, every public performance-facing claim family must map to one current benchmark-evidence owner before public docs, release notes, or candidate reviews use it as product truth.",
    "Use this section as the aggregate release-owner map for that boundary: the narrower public-claim sections above still own their exact wording, but those sections must route through the current benchmark archive and named benchmark-owner lanes below instead of standing alone.",
    "| CLI/build performance claims | `docs/project/RELEASE.md#public-cli-and-build-performance-claims` | `zig build bench` for the default CLI/build lane, plus one explicitly scoped `zig build bench-parser` or other `bench-*` command when the claim stays on that exact subsystem lane | `docs/completed/stage9-benchmark-evidence.md` plus `docs/project/RELEASE.md#stage-9-benchmark-evidence-archive` |",
    "| Runtime/stdlib throughput, startup, and memory claims | `docs/project/RELEASE.md#public-runtime-and-stdlib-performance-claims` | `zig build bench-runtime`, `zig build -Dmimalloc=true bench-memory`, or one explicitly named stdlib-heavy benchmark command when the claim stays scoped to that exact lane | `docs/completed/stage9-benchmark-evidence.md` plus `docs/project/RELEASE.md#stage-9-benchmark-evidence-archive` |",
    "| Express/web performance positioning | `docs/project/RELEASE.md#public-express-web-and-perf-lab-performance-claims` | No public Express/web benchmark lane is promoted yet; `zig build bench-express` remains internal-only until one exact release lane is promoted with archived evidence | `docs/completed/stage9-benchmark-evidence.md` plus `docs/project/RELEASE.md#stage-9-performance-requirements-versus-optimization-wishlist` |",
    "| Node/Go-class competitiveness wording | `docs/project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary` | No broad competitiveness lane is promoted yet; any future public competitiveness claim must cite the exact owned benchmark lane promoted for that same scope | `docs/completed/stage9-benchmark-evidence.md` plus `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` |",
    "When a public claim also implies RC/GA significance, cite the centralized gate owner `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` together with the current snapshot in `docs/completed/stage9-benchmark-evidence.md` instead of restating lane-local blocker logic in public-facing docs.",
    "Do not substitute `scripts/loop/stage9-loop-state.md`, PR comments, local shell history, perf-lab manifests, or ad-hoc spreadsheets for this aggregate map; if a public claim family changes scope, update this section, the matching narrower owner section, the current archive/gate owner, and the focused checker together.",
    "Run `make check-release-public-performance-claims-map` after editing this section, any of the narrower public performance-claim owner sections above, `docs/completed/stage9-benchmark-evidence.md`, or contributor-facing wording about public performance evidence so the aggregate map stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-public-performance-claims-map` after editing the aggregate public performance-evidence map, any narrower public performance-claim owner section, `docs/completed/stage9-benchmark-evidence.md`, or contributor-facing wording about which benchmark lane backs a public performance claim.",
    "- Treat `docs/project/RELEASE.md#stage-9-public-performance-claims-to-benchmark-evidence-map` as the aggregate owner for the current Stage 9 public performance-evidence boundary: CLI/build claims map only to `zig build bench` plus explicitly scoped `bench-*` lanes, runtime/stdlib claims map only to `zig build bench-runtime`, `zig build -Dmimalloc=true bench-memory`, or explicitly scoped stdlib-heavy benchmark lanes, Express/web claims still have no promoted public benchmark lane, and Node/Go-class competitiveness wording still has no broad promoted benchmark lane. Route public performance wording back through that map plus `docs/completed/stage9-benchmark-evidence.md` instead of inferring support from loop notes, perf-lab manifests, or ad-hoc local timing.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] public performance claims map to current benchmark evidence",
    "  - [x] define the aggregate release-owner map that ties public performance claim families back to current benchmark archive and named benchmark-owner lanes",
)

REQUIRED_ARCHIVE_LINES: tuple[str, ...] = (
    "# Stage 9 Benchmark Evidence Archive",
    "### Parser/front-end compile latency",
    "### Runtime throughput",
    "### Runtime startup overhead",
    "### Memory usage",
    "### Express/web slow-path comparison",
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
    archive_text = (repo_root / "docs/completed/stage9-benchmark-evidence.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile public-performance-map line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release public-performance-map line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing public-performance-map line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 public-performance-map queue line: {line}")

    for line in REQUIRED_ARCHIVE_LINES:
        print(f"required_archive={line}")
        if line not in archive_text:
            failures.append(f"missing benchmark archive anchor for public-performance-map: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
