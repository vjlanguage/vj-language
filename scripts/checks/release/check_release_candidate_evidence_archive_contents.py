#!/usr/bin/env python3
"""Lock the exact archived file/log/artifact set for the Stage 9 candidate archive."""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Candidate Evidence Archive Contents Proof",
    "Use this section as the single release-governance owner for the Stage 9 product child `record which files/logs/artifacts must be archived there`.",
    "The canonical closure proof for that child is `make check-release-candidate-evidence-archive-contents`.",
    "For the current candidate `<release-identity>`, the stable archive path `docs/completed/stage9-release-candidate-evidence.md` must record one exact archived file/log/artifact set instead of leaving approvers to infer it from shell history or scattered local outputs.",
    "That exact archived set must stay explicit as: the candidate identity record (`<release-identity>`, `<candidate-stage>`, `<candidate-branch-or-source-lane>`, `<git-commit>`); the required gate command record (`zig build test`, `zig build test-w15-backend`, `zig build test -Dasan=true -Dubsan=true`, `make release-validate`, and any current candidate-specific commands); the exact artifact/checksum references; the exact release-notes or migration-note references; and the exact validation-log or approver-review-note references for that same candidate identity.",
    "Treat `Canonical Candidate Evidence Bundle Archive` as the downstream owner for the same archive template and `Canonical Final Public Tag Evidence Attachment` as the downstream owner for the final tag handoff. This aggregate lane closes only the exact archive-contents child itself; it does not replace the later GA review-step or tag-attachment children.",
    "Run `make check-release-candidate-evidence-archive-contents` after editing this section, `docs/completed/stage9-release-candidate-evidence.md`, or contributor-facing wording about which exact files/logs/artifacts the current candidate archive must contain.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-candidate-evidence-archive-contents` after editing Stage 9 release-governance docs, `docs/completed/stage9-release-candidate-evidence.md`, or contributor-facing wording about which exact files/logs/artifacts the current candidate archive must contain.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-evidence-archive-contents-proof` as the canonical owner for the Stage 9 product child `record which files/logs/artifacts must be archived there`: rerun `make check-release-candidate-evidence-archive-contents`, keep the current candidate identity record, gate-command record, artifact/checksum references, release-notes or migration-note references, and validation-log or approver-review-note references explicit in `docs/completed/stage9-release-candidate-evidence.md`, and do not leave those archive contents implicit in shell history, chat summaries, or unstaged local files.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Archive the release evidence in a stable location",
    "  - [x] record which files/logs/artifacts must be archived there",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the remaining blocker was governance-only: the current release/build owner lanes already produced the candidate identity, gate commands, artifact/checksum references, release-note references, and validation-log outputs, but this product child still lacked one exact closure lane that forced those same files/logs/artifacts to be recorded together in the stable checked-in archive instead of being inferred from shell history or scattered local outputs.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Candidate Evidence Archive Contents Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-evidence-archive-contents`, `docs/completed/stage9-release-candidate-evidence.md` now lists the exact required archived file/log/artifact set for the current candidate template, and new focused checker `scripts/checks/release/check_release_candidate_evidence_archive_contents.py` now keeps that owner lane explicit on one maintained proof path.",
    "    - Focused verification `make check-release-candidate-evidence-archive-contents` passed on the current commit, which closes this child, closes the parent `Archive the release evidence in a stable location`, and leaves the next active child in document order as `define the review step that must happen before a public GA tag is allowed`.",
)

REQUIRED_ARCHIVE_LINES: tuple[str, ...] = (
    "## Exact Archived File/Log/Artifact Set",
    "- Candidate identity record: `Release identity`, `Candidate stage`, `Candidate source lane`, and `Candidate commit` above must all be filled for the same current candidate.",
    "- Required gate-command record: `zig build test`, `zig build test-w15-backend`, `zig build test -Dasan=true -Dubsan=true`, `make release-validate`, and any current `Additional stage-specific commands` entry used by this candidate.",
    "- Artifact/checksum references: `Artifact filenames` plus `Checksum companion` below.",
    "- Release-notes or migration-note references: `Release notes / migration-note references` below.",
    "- Validation-log or approver-review-note references: `Validation logs / approver review notes` below, plus any candidate-specific log path such as the realistic application flow log when that lane is required by the same candidate.",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    archive_text = (repo_root / "docs/completed/stage9-release-candidate-evidence.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-candidate-evidence-archive-contents:",
        "\t@$(MAKE) check-release-candidate-evidence-bundle",
        "\t@python3 scripts/checks/release/check_release_candidate_evidence_archive_contents.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate-evidence-archive-contents line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release candidate-evidence-archive-contents line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing candidate-evidence-archive-contents line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 candidate-evidence-archive-contents line: {line}")

    for line in REQUIRED_ARCHIVE_LINES:
        print(f"required_archive={line}")
        if line not in archive_text:
            failures.append(f"missing candidate evidence archive-contents line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
