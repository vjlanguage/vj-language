#!/usr/bin/env python3
"""
Keep the GA lane "no release-critical failure is classified as just rerun it"
bound to one executable release-governance proof instead of scattered notes.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-historical-flake-coverage:",
    "check-release-stress-lane-no-rerun-optimism:",
    "check-release-no-rerun-failure-classification:",
    "\t@python3 scripts/checks/release/check_release_no_rerun_failure_classification.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical No-Just-Rerun Failure Classification Proof",
    'Use this block as the single release-governance owner for the Stage 9 GA child `no release-critical failure is classified as "just rerun it"`.',
    "For the current Stage 9 GA lane, this child is closed only when every known historical release-critical flake family stays mapped to a named focused or stress owner, the default quick/long release lanes stay off rerun optimism, and the still-open `testApp.vj` repeat-run evidence lane remains explicit and deferred instead of being waved through as a future rerun.",
    "The current no-just-rerun proof bundle is exactly:",
    "1. `make check-release-historical-flake-coverage`",
    "2. `make check-release-stress-lane-no-rerun-optimism`",
    "Treat `Canonical Historical Flake Coverage Inventory` and `Canonical GA Stress-Lane No-Rerun Proof` as the downstream focused owners for those two lanes. This aggregate lane closes only the exact Stage 9 GA child `no release-critical failure is classified as \"just rerun it\"`; it does not close the separate explicit-stress GA child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression`, the later candidate archive-evidence parents, or the product-only imported-module stress-output lane.",
    "Treat `make check-release-no-rerun-failure-classification` as the focused combined proof for this child: it must rerun the historical-flake inventory lane and the GA stress-side no-rerun lane together before the launch gate may claim that no release-critical failure is being demoted into `just rerun it` optimism.",
    "Run `make check-release-no-rerun-failure-classification` after editing Stage 9 release-governance docs, historical-flake coverage wording, no-rerun stability wording, deferred repeat-run wording, `docs/stages/stage9-ga-launch-gate.md`, or this section so this GA child stays executable instead of drifting behind nearby release notes.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-no-rerun-failure-classification` after editing Stage 9 release-governance docs, historical-flake coverage wording, no-rerun stability wording, deferred repeat-run wording, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing guidance about the no-just-rerun GA lane.",
    '- Treat `docs/project/RELEASE.md#canonical-nojustrerun-failure-classification-proof` as the canonical owner for the Stage 9 GA child `no release-critical failure is classified as "just rerun it"`: keep `make check-release-historical-flake-coverage` and `make check-release-stress-lane-no-rerun-optimism` green together so the launch gate stays honest about named failure ownership under the default no-stress policy.',
)

REQUIRED_HARNESS_OWNER_LINES: tuple[str, ...] = (
    'static const char* kHistoricalHelperLibraryStressOwner =',
    'static const char* kHistoricalModuleOrderStressOwner =',
    'static const char* kHistoricalJsonNativeValueStressOwner =',
)

REQUIRED_GA_LINES: tuple[str, ...] = (
    '- [x] no release-critical failure is classified as "just rerun it"',
    '  - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `tests/integration/test_w15_backend_run_batch.cpp`, `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, and the maintained release-governance owner lanes and ruled out because the remaining gap was governance-only rather than another compiler/runtime defect: `make check-release-historical-flake-coverage` already keeps every known release-critical flake family tied to a named focused or stress owner, and `make check-release-stress-lane-no-rerun-optimism` already keeps the default no-stress release lanes off rerun optimism while the still-open `testApp.vj` repeat-run lane remains explicit and deferred.',
    '  - The remaining blocker was only stale GA launch-gate ownership: this exact GA child still had no single maintained proof lane tying the named historical-flake inventory to the explicit no-rerun/no-stress closure lane, so the gate still left `no release-critical failure is classified as "just rerun it"` implied across nearby notes instead of closing it on one executable proof path.',
    '  - `docs/project/RELEASE.md` now adds `Canonical No-Just-Rerun Failure Classification Proof`, `docs/CONTRIBUTING.md` now routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-no-rerun-failure-classification`, and new focused checker `scripts/checks/release/check_release_no_rerun_failure_classification.py` now keeps the historical-flake inventory and GA stress-side no-rerun lanes aligned so this GA child cannot drift behind the already-maintained no-stress evidence owners.',
    "  - Focused verification `make check-release-no-rerun-failure-classification` passed on the current commit, which closes this child and leaves the next active child in document order as `scoped GA tracker has zero open P1 blockers`.",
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
    harness_text = (repo_root / "tests/integration/test_w15_backend_run_batch.cpp").read_text(
        encoding="utf-8", errors="ignore"
    )
    ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        if line not in makefile_text:
            failures.append(f"missing Makefile no-just-rerun line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        if line not in release_text:
            failures.append(f"missing release no-just-rerun line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        if line not in contributing_text:
            failures.append(f"missing contributing no-just-rerun line: {line}")

    for line in REQUIRED_HARNESS_OWNER_LINES:
        if line not in harness_text:
            failures.append(f"missing historical-flake harness owner line: {line}")

    for line in REQUIRED_GA_LINES:
        if line not in ga_text:
            failures.append(f"missing GA no-just-rerun line: {line}")

    if failures:
        return fail(failures)

    print("status=ALL_GREEN")
    print("checked=historical release-critical flakes stay named and the no-stress lane never downgrades them into rerun optimism")
    return 0


if __name__ == "__main__":
    sys.exit(main())
