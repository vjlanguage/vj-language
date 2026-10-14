#!/usr/bin/env python3
"""Lock the Stage 9 product proof for the stable candidate evidence archive path."""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Candidate Evidence Archive Location Proof",
    "Use this section as the single release-governance owner for the Stage 9 product child `choose the stable archive location for release evidence`.",
    "The canonical closure proof for that child is `make check-release-candidate-evidence-archive-location`.",
    "That aggregate lane must rerun `make check-release-candidate-evidence-bundle` and keep the same stable archive path `docs/completed/stage9-release-candidate-evidence.md` explicit in the owner docs so release-facing evidence stays on one versioned, checked-in candidate archive instead of drifting into loop notes, chat summaries, unpublished local files, ad-hoc shell history, or per-machine scratch paths.",
    "Treat `Canonical Candidate Evidence Bundle Archive` as the downstream focused owner for the exact same-candidate bundle contents and archive template. This aggregate lane closes only the stable archive-location child itself; it does not replace the separate child that records which exact files/logs/artifacts must be archived there.",
    "Run `make check-release-candidate-evidence-archive-location` after editing Stage 9 release-governance wording about the stable candidate evidence archive path, `docs/completed/stage9-release-candidate-evidence.md`, or contributor-facing claims about where release evidence must live for the current candidate.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-candidate-evidence-archive-location` after editing Stage 9 release-governance wording about the stable candidate evidence archive path, `docs/completed/stage9-release-candidate-evidence.md`, or contributor-facing claims about where release evidence must live for the current candidate.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-evidence-archive-location-proof` as the canonical owner for the Stage 9 product child `choose the stable archive location for release evidence`: rerun `make check-release-candidate-evidence-archive-location`, keep `docs/completed/stage9-release-candidate-evidence.md` as the one stable checked-in archive path for the current candidate evidence bundle, and do not replace that path with loop notes, chat summaries, unpublished local files, ad-hoc shell history, or machine-local scratch outputs.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] choose the stable archive location for release evidence",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the remaining blocker was governance-only: the current candidate evidence owner already fixed the bundle contents and archive template, but this product child still lacked one exact closure lane proving that release-facing evidence must live at one stable checked-in archive path instead of drifting back into loop notes, chat summaries, unpublished local files, ad-hoc shell history, or machine-local scratch outputs.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Candidate Evidence Archive Location Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-evidence-archive-location`, and new focused checker `scripts/checks/release/check_release_candidate_evidence_archive_location.py` now keeps `make check-release-candidate-evidence-bundle` plus the stable checked-in archive path `docs/completed/stage9-release-candidate-evidence.md` aligned on one maintained proof lane.",
    "    - Focused verification `make check-release-candidate-evidence-archive-location` passed on the current commit, which closes this child and leaves the next active child in document order as `record which files/logs/artifacts must be archived there`.",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    archive_text = (repo_root / "docs/completed/stage9-release-candidate-evidence.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-candidate-evidence-archive-location:",
        "\t@$(MAKE) check-release-candidate-evidence-bundle",
        "\t@python3 scripts/checks/release/check_release_candidate_evidence_archive_location.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate-evidence-archive-location line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release candidate-evidence-archive-location line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing candidate-evidence-archive-location line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 candidate-evidence-archive-location line: {line}")

    required_archive_lines = (
        "# Stage 9 Release Candidate Evidence Archive",
        "This document is the stable archive path for the exact candidate evidence bundle that must be reviewed before a Stage 9 candidate `<release-identity>` is tagged or promoted.",
    )
    for line in required_archive_lines:
        print(f"required_archive={line}")
        if line not in archive_text:
            failures.append(f"missing candidate evidence archive line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
