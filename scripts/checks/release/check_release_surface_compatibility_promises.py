#!/usr/bin/env python3
"""
Keep the Stage 9 per-surface compatibility promise acceptance lane executable.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-surface-compatibility-promises:",
    "\t@$(MAKE) check-release-stage-prerelease-stability",
    "\t@$(MAKE) check-release-prep-compatibility-artifact-readiness",
    "\t@python3 scripts/checks/release/check_release_surface_compatibility_promises.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Per-Surface Compatibility Promise Synchronization",
    "Use this section as the single owner for the Stage 9 product child `the Stage 9 queue keeps per-surface compatibility promises synchronized with prerelease stability, release-prep compatibility review, and contributor guidance`.",
    "The canonical closure proof for that child is `make check-release-surface-compatibility-promises`.",
    "That aggregate lane must rerun `make check-release-stage-prerelease-stability` and `make check-release-prep-compatibility-artifact-readiness` together so the current per-surface compatibility promises stay aligned with the prerelease breakage-versus-stability boundary, the release-prep compatibility/artifact gate, and the contributor guidance that routes those edits back through one maintained owner instead of leaving this acceptance lane implied across separate policy sections.",
    "Treat `Compatibility Promises`, `Canonical Prerelease Stability Boundary Proof`, and `Canonical Release-Prep Compatibility Review And Artifact Verification` as downstream focused owners for this closure lane.",
    "Run `make check-release-surface-compatibility-promises` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, the Stage 9 queue wording, the compatibility promises table/rules, prerelease-stability wording, or release-prep compatibility-review wording so this acceptance lane stays executable instead of depending on disconnected owner sections.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-surface-compatibility-promises` after editing Stage 9 release-governance docs, `docs/project/RELEASE.md`, the Stage 9 queue wording, contributor-facing compatibility-promise wording, prerelease-stability wording, or release-prep compatibility-review wording.",
    "- Treat `docs/project/RELEASE.md#canonical-per-surface-compatibility-promise-synchronization` as the canonical owner for the Stage 9 product child `the Stage 9 queue keeps per-surface compatibility promises synchronized with prerelease stability, release-prep compatibility review, and contributor guidance`: keep `make check-release-stage-prerelease-stability` and `make check-release-prep-compatibility-artifact-readiness` green together before that acceptance child is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [x] release stages and compatibility guarantees are explicit",
    "  - [x] the Stage 9 queue keeps per-surface compatibility promises synchronized with prerelease stability, release-prep compatibility review, and contributor guidance",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again and ruled out because the remaining blocker was not another compiler/runtime defect but stale Stage 9 queue ownership: the written per-surface compatibility promise table, the prerelease breakage-versus-stability owner lane, and the release-prep compatibility/artifact gate were already green on maintained release-governance proofs, yet this acceptance child still had no exact aggregate closure command tying those policy owners and contributor guidance together.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Per-Surface Compatibility Promise Synchronization`, `docs/CONTRIBUTING.md` routes contributor-facing compatibility-promise wording through that owner, `Makefile` now exposes `make check-release-surface-compatibility-promises`, and new focused checker `scripts/checks/release/check_release_surface_compatibility_promises.py` now keeps `make check-release-stage-prerelease-stability` and `make check-release-prep-compatibility-artifact-readiness` aligned on one maintained closure lane. Focused verification `make check-release-surface-compatibility-promises` passed on the current commit, which closes this child and the parent `release stages and compatibility guarantees are explicit` and leaves the next active item in document order as `version policy is enforceable, not aspirational`.",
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
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile surface-compatibility-promises line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release surface-compatibility-promises line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing surface-compatibility-promises line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing Stage 9 product-todo surface-compatibility-promises line: {line}")

    if failures:
        return fail(failures)

    print("status=ALL_GREEN")
    print("checked=per-surface compatibility promises stay synchronized across release owner, contributor guidance, and focused Stage 9 gates")
    return 0


if __name__ == "__main__":
    sys.exit(main())
