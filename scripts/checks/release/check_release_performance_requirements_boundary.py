#!/usr/bin/env python3
"""
Lock the Stage 9 split between hard product-performance requirements and
non-blocking optimization wishlist/watchpoint lanes.

This check keeps release-facing performance prioritization tied to:
- the canonical release-owner section in docs/project/RELEASE.md
- the benchmark evidence archive wording that distinguishes blockers from
  watchpoints
- contributor guidance that routes updates back to the same owner
- the candidate evidence archive wording that must not relabel watchpoints as
  release blockers
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-performance-requirements-boundary:",
    "\t@python3 scripts/checks/release/check_release_performance_requirements_boundary.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Stage 9 Performance Requirements Versus Optimization Wishlist",
    "Use this section as the canonical release-owner split between hard Stage 9 product-performance requirements and non-blocking optimization wishlist items.",
    "The benchmark owners still emit the same measured comparison output underneath this policy, but release decisions and public status wording must not treat every archived benchmark delta as an RC/GA blocker by default.",
    "| Hard Stage 9 product-performance requirements | `parser/1000_declarations`, `parser/500_calls`; `Nursery allocation (64 bytes)`, `Small alloc (32 bytes)`, `Property lookup`, `Push/Pop throughput`; `Runtime core bootstrap`; `large(64KB)`, `mixed(8B-64KB)`, `frag(interleaved-32B)`; `express/run_small_prod_app_cycle`, `express/run_nested_router_error_cycle` | These workloads are the current RC/GA blockers. Their comparison `status` on the canonical owner lanes feeds the centralized threshold section above and may block candidate or launch approval. |",
    "| Non-blocking optimization wishlist / watchpoint lanes | `parser/nested_50`, `parser/binary_chain_100`, `parser/comparisons_50`; memory context lanes `small(32B)`, `medium(1KB)`, `calloc(64B)`, `realloc(grow-32B->256B)`; `express/run_router_profile_matrix`; any future perf-lab-only lane not explicitly promoted into the blocking set above | These lanes still matter for tuning, triage, and future release promotion, but they do not block RC/GA by themselves on the current Stage 9 release line unless this section and the centralized threshold owner are updated together. |",
    "When a current snapshot shows a non-blocking watchpoint regressed, archive it in `docs/completed/stage9-benchmark-evidence.md` and track the repair work, but do not restate it as a launch-blocking product requirement unless the same change explicitly promotes that lane into the hard-requirement set above.",
    'When a current snapshot shows a blocking workload regressed, route the decision through `Stage 9 RC/GA Performance Regression Thresholds` above and the current archive snapshot; do not downgrade that blocker into a mere "wishlist" note in release docs, candidate reviews, or contributor guidance.',
    "Contributor-facing performance updates must route back to this section plus `docs/completed/stage9-benchmark-evidence.md`: when editing `docs/CONTRIBUTING.md`, candidate evidence, release notes, or similar guidance, cite the canonical blocker-versus-wishlist owner instead of re-labeling a watchpoint as a release blocker or downgrading a blocker into a tuning-only note.",
    "Run `make check-release-performance-requirements-boundary` after editing this section, the benchmark archive's blocker-vs-watchpoint wording, or release-facing performance status text so the hard-requirement versus wishlist split stays synchronized with the current Stage 9 owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-performance-requirements-boundary` after editing Stage 9 performance-status docs, the benchmark archive's blocker-versus-watchpoint wording, or contributor-facing performance prioritization text.",
    "- Treat `docs/project/RELEASE.md#stage-9-performance-requirements-versus-optimization-wishlist` as the canonical owner for the current Stage 9 blocker-versus-wishlist split: only the named RC/GA blocker workloads there count as hard product-performance requirements on the current release line, while parser watchpoints, memory context lanes, `express/run_router_profile_matrix`, and future perf-lab-only lanes remain non-blocking optimization wishlist items until that owner and the centralized threshold section promote them together.",
    "- When writing contributor-facing performance updates in `docs/CONTRIBUTING.md`, candidate evidence, release notes, or similar guidance, cite `docs/project/RELEASE.md#stage-9-performance-requirements-versus-optimization-wishlist` plus `docs/completed/stage9-benchmark-evidence.md` instead of re-labeling a watchpoint as a release blocker or downgrading a blocker into a tuning-only note.",
)

REQUIRED_ARCHIVE_LINES: tuple[str, ...] = (
    "- Current watchpoints: `parser/nested_50` and `parser/comparisons_50` are also currently `regressed`, while `parser/binary_chain_100` remains `ok`; these parser watchpoints stay archived here but do not add a second independent RC/GA gate beyond the centralized threshold owner.",
    "- Current watchpoints: `small(32B)`, `medium(1KB)`, `calloc(64B)`, and `realloc(grow-32B->256B)` also remain `ok`; they stay archived as benchmark context but do not block RC/GA on the current threshold owner.",
    "- Current watchpoints: `express/run_router_profile_matrix` is `improved` on the internal-only perf-lab watchpoint lane and does not block RC/GA by itself on the current release contract.",
)

REQUIRED_CANDIDATE_LINES: tuple[str, ...] = (
    "This candidate archive also does not promote optimization wishlist/watchpoint lanes into release blockers. Use `docs/project/RELEASE.md#stage-9-performance-requirements-versus-optimization-wishlist` as the canonical blocker-versus-wishlist owner so only the named RC/GA-blocking workloads count as hard product-performance requirements on the current release line.",
    "- Blocker-versus-wishlist owner: `docs/project/RELEASE.md#stage-9-performance-requirements-versus-optimization-wishlist`",
    "Treat `express/run_router_profile_matrix` and the other current watchpoint lanes as non-blocking optimization wishlist evidence in this candidate archive unless the canonical blocker-versus-wishlist owner and the centralized threshold owner promote them together in the same change.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Separate optimization wishlist items from hard product-performance requirements",
    "  - [x] publish one canonical Stage 9 owner table that separates RC/GA-blocking performance requirements from non-blocking optimization wishlist/watchpoint lanes",
    "  - [x] route contributor-facing performance updates back to that owner instead of mixing release blockers with non-blocking tuning goals",
    "  - [x] keep the blocker-vs-wishlist split executable with a focused checker",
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
    archive_text = (repo_root / "docs/completed/stage9-benchmark-evidence.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    candidate_text = (repo_root / "docs/completed/stage9c-express-candidate-evidence.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile performance requirements boundary line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release performance requirements boundary line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing performance requirements boundary line: {line}")

    for line in REQUIRED_ARCHIVE_LINES:
        print(f"required_archive={line}")
        if line not in archive_text:
            failures.append(f"missing benchmark archive watchpoint line: {line}")

    for line in REQUIRED_CANDIDATE_LINES:
        print(f"required_candidate={line}")
        if line not in candidate_text:
            failures.append(f"missing candidate performance requirements boundary line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 performance requirements queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
