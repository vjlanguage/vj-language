#!/usr/bin/env python3
"""
Lock the canonical Stage 9 pre-GA stability surface policy to one owner.

This focused checker keeps the set of surfaces that must already remain stable
before GA tied to one governance block in docs/project/RELEASE.md instead of
leaving GA-stability scope implicit, contradictory, or split across release docs.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Pre-GA Stability Surfaces",
    "Use this block as the single release-governance owner for which surfaces must already remain stable before the current public line may claim GA readiness.",
    "- GA-labeled language and stdlib contract surfaces must already be stable before GA: any syntax, semantics, stdlib API, or C API that the owner docs present as `GA` must keep its names, defaults, and compatibility promises stable across the candidate line unless the same change also carries an explicit migration note or demotion.",
    "- GA-labeled tooling and artifact contract surfaces must already be stable before GA: the shipped `vj[.exe]` release identity, archive/layout/install contract, upgrade/uninstall guidance, `VERSION` / `CHANGELOG.md` / `VERSION-NOTES.md` truth surfaces, and any package metadata or lockfile behavior already presented as release-grade must not keep changing under the same nominal candidate line.",
    "- GA-labeled framework and support surfaces must already be stable before GA: any Express, CLI, package-manager, or release-validation surface already presented as supported must keep the same owning docs, focused regression or validation commands, and support-tier meaning long enough that release approval can cite them without caveats, hidden rewrites, or prerelease-only escape hatches.",
    "For the current Stage 9 line, any surface that still expects prerelease churn must stay explicitly `Alpha`, `Beta`, `experimental`, `internal`, or unsupported in the owner docs instead of being implied as already stable enough for GA.",
    "Public release-governance docs should either quote this pre-GA stability policy directly or link back to this section as the canonical owner for which surfaces must already remain stable before GA.",
    "Run `make check-release-stage-stable-surfaces` after editing this section or contributor-facing pre-GA stability wording so the must-already-be-stable surface boundary stays tied to one owner.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage-stable-surfaces` after editing Stage 9 release-governance docs or contributor-facing pre-GA stability wording.",
    "- Treat `docs/project/RELEASE.md#canonical-pre-ga-stability-surfaces` as the canonical owner for which language, stdlib, tooling/artifact, framework, and proof surfaces must already remain stable before GA; do not present a surface as GA-ready while it still expects prerelease churn in names, defaults, install contract, support tier, or validation lane.",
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
        "check-release-stage-stable-surfaces:",
        "\t@python3 scripts/checks/release/check_release_stage_stable_surfaces.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-stage-stable-surfaces line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical pre-ga-stability line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing pre-ga-stability line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
