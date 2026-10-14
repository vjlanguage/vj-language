#!/usr/bin/env python3
"""
Lock the Stage 9 compatibility/artifact-prep checklist gate to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Prep Compatibility Review And Artifact Verification",
    "Use this block as the single release-governance owner for compatibility review and artifact verification on the Stage 9 release-prep checklist.",
    "Before a candidate build, tag, or GitHub release draft is treated as ready, maintainers must complete a compatibility review against the current `<release-identity>` and the same candidate artifact must already have a recorded native-host artifact verification run. Compatibility review means the candidate still matches the current Stage 9 supported-surface and pre-GA stability promises instead of slipping in undocumented breakage, hidden tier changes, or release-surface rewrites. Artifact verification means the staged shipped bundle for that same candidate identity has already been rebuilt and smoke-checked through the canonical native-host release-validation lane instead of being trusted from an unchecked raw build output.",
    "The release-prep checklist must treat compatibility review and artifact verification as one explicit gate, not as an approver-side guess after tagging starts or as a post-publish cleanup note.",
    "The focused proof for this checklist child is `make check-release-stage-stable-surfaces` plus `make check-release-validation-sequence`; both must stay green before this compatibility/artifact-prep lane counts as ready, and the checklist itself must require a recorded `make release-validate` run against the current candidate identity before tagging proceeds.",
    "Treat `Canonical Pre-GA Stability Surfaces`, `Canonical Release Validation Entry Point`, and the approval-facing release checklist below as downstream consumers of this owner, not as alternate definitions of when compatibility review or artifact verification is complete.",
    "Run `make check-release-prep-compatibility-artifact-readiness` after editing this section, the release-prep checklist bullets, contributor-facing release-prep wording, compatibility promises, or the native-host release-validation owner so this Stage 9 gate stays explicit.",
    "- [ ] Compatibility review is complete for the current `<release-identity>` before candidate build/tagging, `make check-release-stage-stable-surfaces` and `make check-release-validation-sequence` are green, and the same candidate identity has a recorded `make release-validate` artifact verification run",
    "make check-release-stage-stable-surfaces",
    "make check-release-validation-sequence",
    "make release-validate",
    "make check-release-prep-compatibility-artifact-readiness",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-prep-compatibility-artifact-readiness` after editing the release-prep checklist bullets, contributor-facing release-prep wording, compatibility promises, or the native-host release-validation owner.",
    "- Treat `docs/project/RELEASE.md#canonical-release-prep-compatibility-review-and-artifact-verification` as the canonical owner for the current Stage 9 compatibility/artifact-prep gate: before candidate build/tagging starts, compatibility review must stay aligned to the current supported-surface promises, `make check-release-stage-stable-surfaces` and `make check-release-validation-sequence` must stay green, and the same candidate identity must already have a recorded `make release-validate` artifact verification run.",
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

    failures: list[str] = []

    required_make_lines = (
        "check-release-prep-compatibility-artifact-readiness:",
        "\t@$(MAKE) check-release-stage-stable-surfaces",
        "\t@$(MAKE) check-release-validation-sequence",
        "\t@python3 scripts/checks/release/check_release_prep_compatibility_artifact_readiness.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile compatibility-artifact-readiness line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release compatibility-artifact-readiness line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing compatibility-artifact-readiness line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
