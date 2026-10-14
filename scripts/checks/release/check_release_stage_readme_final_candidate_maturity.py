#!/usr/bin/env python3
"""
Lock the stage overview final-candidate maturity/state lane to one owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Stage Overview Final-Candidate Maturity Proof",
    "Use this section as the single owner for the Stage 9 product child `verify `docs/stages/README.md` reflects the same final candidate maturity/state`.",
    "The canonical closure proof for that child is `make check-release-stage-readme-final-candidate-maturity`.",
    "That aggregate lane must rerun `make check-release-current-state`, `make check-release-stage-overview-maturity`, `make check-release-public-train-naming`, and `make check-release-doc-truth-source-status` together so `docs/stages/README.md` keeps the same current prerelease identity, the same Alpha / early Beta maturity boundary, the same `Alpha -> Beta -> RC -> GA` train wording, and the same canonical owner links as the maintained final candidate status story.",
    "Run `make check-release-stage-readme-final-candidate-maturity` after editing `docs/stages/README.md`, `docs/project/RELEASE.md`, or this section so the stage-overview final-candidate maturity/state lane stays executable.",
    "`docs/stages/README.md` may still point readers at the focused owner sections above, but this aggregate lane is the canonical closure proof for that exact Stage 9 product child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage-readme-final-candidate-maturity` after editing `docs/stages/README.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the current final candidate maturity/state shown in the stage overview.",
    "- Treat `docs/project/RELEASE.md#canonical-stage-overview-final-candidate-maturity-proof` as the canonical owner for the Stage 9 product child `verify `docs/stages/README.md` reflects the same final candidate maturity/state`: the stage overview must keep the same current prerelease identity, the same Alpha / early Beta maturity boundary, the same release-train wording, and the same truth-source owner links before that child is considered closed.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "  - [x] verify `docs/stages/README.md` reflects the same final candidate maturity/state",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the shipped CLI release identity and canonical source-layer release tag already remained aligned on `v1.0.0-beta.1`; the remaining blocker was governance-only rather than another compiler/runtime defect: the top half of `docs/stages/README.md` already carried the correct Stage 9 Alpha / early Beta prerelease identity, but the file still ended with stale historical footer lines claiming `Planning Phase`, `Current Stage: Not Started`, and `Next Milestone: Complete Stage 1`, so this exact child still lacked one focused owner lane tying the stage overview's final-candidate status text back to the maintained release truth.",
    "    - `docs/stages/README.md` now removes that stale planning footer in favor of current Stage 9 status lines, `docs/project/RELEASE.md` now adds `Canonical Stage Overview Final-Candidate Maturity Proof`, `docs/CONTRIBUTING.md` routes contributor-facing stage-overview status edits through that owner, `Makefile` now exposes `make check-release-stage-readme-final-candidate-maturity`, and new focused checker `scripts/checks/release/check_release_stage_readme_final_candidate_maturity.py` now keeps the stage overview aligned with the canonical current-state, maturity, release-train, and truth-source owner lanes instead of letting stale footer text slip past the broader stage-overview maturity check. Focused verification `make check-release-stage-readme-final-candidate-maturity` passed on the current commit, which closes this child, closes the parent `Verify README and `docs/stages/README.md` are consistent with the final candidate status`, and leaves the next active child in document order as `verify canonical CLI driver docs point to `src/main.cpp``.",
)

REQUIRED_STAGE_LINES: tuple[str, ...] = (
    "**Truth-Source Status**: Historical/current roadmap index only. Treat stage completion here as implementation breadth/history, and use [docs/project/RELEASE.md](../project/RELEASE.md) as the canonical owner for current Stage 9 release-readiness truth.",
    "**Language maturity**: Alpha / early Beta — not GA.",
    "**Current release identity**: `v1.0.0-beta.1` prerelease.",
    "Stage 9 is the active release-readiness and GA-closing stage for the current public line.",
    "Treat [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owner for public maturity-model wording.",
    "**Last Updated**: July 2, 2026  ",
    "**Status**: Historical/current roadmap index  ",
    "**Current Stage**: Stage 9 productization & GA release (in progress)  ",
    "**Next Milestone**: Close the remaining Stage 9 launch-blocking and product-release items before public GA",
)

FORBIDDEN_STAGE_LINES: tuple[str, ...] = (
    "**Status**: Planning Phase",
    "**Current Stage**: Not Started",
    "**Next Milestone**: Complete Stage 1",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    product_todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage_text = (repo_root / "docs/stages/README.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-stage-readme-final-candidate-maturity:",
        "\t@$(MAKE) check-release-current-state",
        "\t@$(MAKE) check-release-stage-overview-maturity",
        "\t@$(MAKE) check-release-public-train-naming",
        "\t@$(MAKE) check-release-doc-truth-source-status",
        "\t@python3 scripts/checks/release/check_release_stage_readme_final_candidate_maturity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile stage-overview final-candidate line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release stage-overview final-candidate line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing stage-overview final-candidate line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo stage-overview final-candidate line: {line}")

    for line in REQUIRED_STAGE_LINES:
        print(f"required_stage={line}")
        if line not in stage_text:
            failures.append(f"missing stage overview final-candidate line: {line}")

    for line in FORBIDDEN_STAGE_LINES:
        print(f"forbidden_stage={line}")
        if line in stage_text:
            failures.append(f"forbidden stale stage overview line still present: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
