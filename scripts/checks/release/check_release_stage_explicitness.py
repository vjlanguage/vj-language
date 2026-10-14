#!/usr/bin/env python3
"""
Keep the Stage 9 release-stage explicitness acceptance lane executable.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-stage-explicitness:",
    "\t@$(MAKE) check-release-train-order",
    "\t@$(MAKE) check-release-stage-governance",
    "\t@$(MAKE) check-release-stage-prerelease-stability",
    "\t@python3 scripts/checks/release/check_release_stage_explicitness.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Stage Explicitness Proof",
    "Use this section as the single owner for the Stage 9 product child `the Stage 9 queue keeps release-train order, stage-governance criteria, and prerelease stability boundaries on one explicit closure lane`.",
    "The canonical closure proof for that child is `make check-release-stage-explicitness`.",
    "That aggregate lane must rerun `make check-release-train-order`, `make check-release-stage-governance`, and `make check-release-stage-prerelease-stability` together so the current Stage 9 queue keeps the ordered `Alpha -> Beta -> RC -> GA` train, the Alpha/Beta/RC/GA entry-exit-promotion governance lane, and the prerelease breakage-versus-stability boundary on one maintained explicitness proof instead of leaving the acceptance lane implied across separate owner sections.",
    "Treat `Canonical Release-Train Order`, `Canonical Release-Stage Governance Proof`, and `Canonical Prerelease Stability Boundary Proof` as downstream focused owners for this closure lane.",
    "Run `make check-release-stage-explicitness` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, or the Stage 9 queue wording for release-stage explicitness so this acceptance lane stays executable instead of depending on three disconnected governance proofs.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage-explicitness` after editing Stage 9 release-governance docs, `docs/project/RELEASE.md`, or contributor-facing wording about release-stage explicitness.",
    "- Treat `docs/project/RELEASE.md#canonical-release-stage-explicitness-proof` as the canonical owner for the Stage 9 product child `the Stage 9 queue keeps release-train order, stage-governance criteria, and prerelease stability boundaries on one explicit closure lane`: keep `make check-release-train-order`, `make check-release-stage-governance`, and `make check-release-stage-prerelease-stability` green together before that acceptance child is considered closed.",
)

REQUIRED_PRODUCT_TODO_LINES: tuple[str, ...] = (
    "- [ ] release stages and compatibility guarantees are explicit",
    "  - [x] the Stage 9 queue keeps release-train order, stage-governance criteria, and prerelease stability boundaries on one explicit closure lane",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again and ruled out because the remaining blocker was not another compiler/runtime defect but stale Stage 9 queue ownership: the ordered release train, the Alpha/Beta/RC/GA governance owner lane, and the prerelease stability boundary were already green on maintained proof lanes, yet this acceptance item still had no exact child checkbox or aggregate closure command tying those release-stage owners together.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Release-Stage Explicitness Proof`, `docs/CONTRIBUTING.md` routes contributor-facing release-stage explicitness wording through that owner, `Makefile` now exposes `make check-release-stage-explicitness`, and new focused checker `scripts/checks/release/check_release_stage_explicitness.py` now keeps `make check-release-train-order`, `make check-release-stage-governance`, and `make check-release-stage-prerelease-stability` aligned on one maintained closure lane. Focused verification `make check-release-stage-explicitness` passed on the current commit, which closes this child and leaves the next active child in document order as `the Stage 9 queue keeps per-surface compatibility promises synchronized with prerelease stability, release-prep compatibility review, and contributor guidance`.",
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
            failures.append(f"missing Makefile release-stage-explicitness line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release release-stage-explicitness line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing release-stage-explicitness line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing Stage 9 product-todo release-stage-explicitness line: {line}")

    if failures:
        return fail(failures)

    print("status=ALL_GREEN")
    print("checked=release-stage explicitness acceptance lane stays executable on the current Stage 9 queue")
    return 0


if __name__ == "__main__":
    sys.exit(main())
