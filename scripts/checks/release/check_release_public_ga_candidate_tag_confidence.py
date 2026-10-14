#!/usr/bin/env python3
"""
Lock the Stage 9 public-GA candidate tag-confidence child to one exact
aggregate owner lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-public-ga-candidate-tag-confidence:",
    "\t@$(MAKE) check-release-candidate-branch-tag-procedure",
    "\t@$(MAKE) check-release-full-pre-tag-checklist",
    "\t@$(MAKE) check-release-candidate-evidence-reviewable",
    "\t@python3 scripts/checks/release/check_release_public_ga_candidate_tag_confidence.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Public GA Candidate Tag-Confidence Proof",
    "Use this block as the single release-governance owner for the Stage 9 product child `a public GA candidate can be tagged with confidence`.",
    "For Stage 9, this child is closed only when the same candidate lane keeps the branch/tag source procedure, the full pre-tag checklist, and the evidence-reviewability lane green together instead of leaving tag confidence implied across separate governance notes or older loop history.",
    "1. `make check-release-candidate-branch-tag-procedure`",
    "2. `make check-release-full-pre-tag-checklist`",
    "3. `make check-release-candidate-evidence-reviewable`",
    "Treat `Canonical Candidate Branch And Tag Procedure End-To-End`, `Canonical Full Candidate Pre-Tag Checklist Proof`, and `Canonical Candidate Evidence Bundle Reviewability Proof` as the downstream focused owners for those prerequisite lanes. This aggregate proof closes only the exact Stage 9 product child that the current public GA candidate may be tagged with confidence; it does not replace the separate supported-platform, workaround-free, or release-driver exit-criterion lanes.",
    "Run `make check-release-public-ga-candidate-tag-confidence` after editing this section, candidate branch/tag procedure wording, full pre-tag checklist wording, candidate evidence reviewability wording, or contributor-facing guidance about when the current public GA candidate may be tagged with confidence.",
    "make check-release-public-ga-candidate-tag-confidence",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-public-ga-candidate-tag-confidence` after editing Stage 9 release-governance docs, candidate branch/tag procedure wording, full pre-tag checklist wording, candidate evidence reviewability wording, or contributor-facing guidance about when the current public GA candidate may be tagged with confidence.",
    "- Treat `docs/project/RELEASE.md#canonical-public-ga-candidate-tag-confidence-proof` as the canonical owner for the Stage 9 product child `a public GA candidate can be tagged with confidence`: keep `make check-release-candidate-branch-tag-procedure`, `make check-release-full-pre-tag-checklist`, and `make check-release-candidate-evidence-reviewable` green together on the same candidate lane before treating that child or its parent governance umbrella as closed.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] release governance and GA checklist are operational, not aspirational",
    "  - [x] a public GA candidate can be tagged with confidence",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, and the maintained candidate-governance owner lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the end-to-end candidate branch/tag lane, the same-candidate full pre-tag checklist lane, and the reviewed candidate-evidence lane were already green on the same maintained release-governance surface, but this exact product child still had no aggregate proof tying those current candidate prerequisites together.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Public GA Candidate Tag-Confidence Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-public-ga-candidate-tag-confidence`, and new focused checker `scripts/checks/release/check_release_public_ga_candidate_tag_confidence.py` now keeps `make check-release-candidate-branch-tag-procedure`, `make check-release-full-pre-tag-checklist`, and `make check-release-candidate-evidence-reviewable` green together so this child and parent cannot drift behind the already-maintained candidate-governance lanes.",
    "    - Focused verification `make check-release-public-ga-candidate-tag-confidence` passed on the current commit, which closes this child and the parent `release governance and GA checklist are operational, not aspirational`.",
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
    product_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile public-ga-candidate-tag-confidence line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release public-ga-candidate-tag-confidence line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing public-ga-candidate-tag-confidence line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product={line}")
        if line not in product_text:
            failures.append(f"missing product public-ga-candidate-tag-confidence line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
