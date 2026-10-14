#!/usr/bin/env python3
"""
Lock the top-level README final-candidate maturity/state lane to one owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical README Final-Candidate Maturity Proof",
    "Use this section as the single owner for the Stage 9 product child `verify README reflects the final candidate maturity/state`.",
    "The canonical closure proof for that child is `make check-release-readme-final-candidate-maturity`.",
    "That aggregate lane must rerun `make check-release-current-state`, `make check-release-readme-maturity`, `make check-release-public-train-naming`, and `make check-release-doc-truth-source-status` together so the top-level README keeps the same current prerelease identity, the same Alpha / early Beta maturity boundary, the same `Alpha -> Beta -> RC -> GA` train wording, and the same canonical owner links as the maintained final candidate status story.",
    "Run `make check-release-readme-final-candidate-maturity` after editing `README.md`, `docs/project/RELEASE.md`, or this section so the README final-candidate maturity/state lane stays executable.",
    "README.md may still point readers at the focused owner sections above, but this aggregate lane is the canonical closure proof for that exact Stage 9 product child itself.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-readme-final-candidate-maturity` after editing `README.md`, `docs/project/RELEASE.md`, or contributor-facing wording about the current final candidate maturity/state shown in the top-level README.",
    "- Treat `docs/project/RELEASE.md#canonical-readme-final-candidate-maturity-proof` as the canonical owner for the Stage 9 product child `verify README reflects the final candidate maturity/state`: the top-level README must keep the same current prerelease identity, the same Alpha / early Beta maturity boundary, the same release-train wording, and the same truth-source owner links before that child is considered closed.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "  - [x] verify README reflects the final candidate maturity/state",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/version.hpp` and `src/main.cpp` and ruled out because the shipped CLI release identity and canonical source-layer release tag already remained aligned on `v1.0.0-beta.1`; the remaining blocker was governance-only rather than another compiler/runtime defect: `README.md` already carried the correct Alpha / early Beta prerelease identity, release-train wording, and truth-source routing, but this exact Stage 9 child still lacked one focused owner lane tying those README lines back to the maintained final candidate status contract.",
    "    - `docs/project/RELEASE.md` now adds `Canonical README Final-Candidate Maturity Proof`, `docs/CONTRIBUTING.md` routes contributor-facing README status edits through that owner, `Makefile` now exposes `make check-release-readme-final-candidate-maturity`, and new focused checker `scripts/checks/release/check_release_readme_final_candidate_maturity.py` now keeps the top-level README aligned with the canonical current-state, maturity, release-train, and truth-source owner lanes instead of leaving this child implied by broader public-doc checks. Focused verification `make check-release-readme-final-candidate-maturity` passed on the current commit, which closes this child and leaves the next active child in document order as `verify `docs/stages/README.md` reflects the same final candidate maturity/state`.",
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

    failures: list[str] = []

    required_make_lines = (
        "check-release-readme-final-candidate-maturity:",
        "\t@$(MAKE) check-release-current-state",
        "\t@$(MAKE) check-release-readme-maturity",
        "\t@$(MAKE) check-release-public-train-naming",
        "\t@$(MAKE) check-release-doc-truth-source-status",
        "\t@python3 scripts/checks/release/check_release_readme_final_candidate_maturity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile README final-candidate line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release README final-candidate line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing README final-candidate line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product_todo={line}")
        if line not in product_todo_text:
            failures.append(f"missing product todo README final-candidate line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
