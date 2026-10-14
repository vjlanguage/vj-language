#!/usr/bin/env python3
"""
Lock the canonical Stage 9 prerelease-breakage policy to one owner.

This focused checker keeps Alpha/Beta/RC breakage tolerance tied to one
governance block in docs/project/RELEASE.md instead of leaving prerelease
drift implicit, contradictory, or split across release docs.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Allowed Prerelease Breakage",
    "Use this block as the single release-governance owner for what may still break within the current Stage 9 prerelease stages before GA.",
    "- `Alpha` allowed breakage: language syntax, stdlib, CLI behavior, package-manager flows, install steps, and framework APIs may still change while the line is in implementation-validation mode, but every such change must move the owner docs, examples, and release notes together instead of leaving an old public promise behind.",
    "- `Beta` allowed breakage: explicitly Beta, experimental, internal, or unsupported surfaces may still change, be renamed, or be demoted, but the active release identity, canonical owner docs, declared focused-regression commands, and any surface already presented as supported must not silently break without an explicit migration note or same-change demotion.",
    "- `RC` allowed breakage: only candidate-closing fixes for release-blocking defects may still change behavior, and each such change must carry an approver-visible note, refreshed candidate evidence, and the synchronized owner-doc update that explains exactly what moved before the line can promote again.",
    "GA is outside this prerelease-breakage allowance: once the line is promoted to GA, compatibility is governed by the per-surface promises, release approval policy, and hotfix policy instead of by implicit stage-level breakage tolerance.",
    "For the current Stage 9 line, public status must stay `Alpha / early Beta` until any still-allowed prerelease breakage is explicitly confined to the stage named here and does not leak into supported-GA wording.",
    "Public release-governance docs should either quote this prerelease-breakage policy directly or link back to this section as the canonical owner for Alpha/Beta/RC breakage tolerance.",
    "Run `make check-release-stage-allowed-breakage` after editing this section or contributor-facing Stage 9 prerelease-breakage wording so the allowed Alpha/Beta/RC breakage boundary stays tied to one owner.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-stage-allowed-breakage` after editing Stage 9 release-governance docs or contributor-facing prerelease-breakage wording.",
    "- Treat `docs/project/RELEASE.md#canonical-allowed-prerelease-breakage` as the canonical owner for what may still break within `Alpha`, `Beta`, and `RC`; do not treat prerelease drift as acceptable once a surface is already presented as supported without also updating migration or demotion wording in the same change.",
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
        "check-release-stage-allowed-breakage:",
        "\t@python3 scripts/checks/release/check_release_stage_allowed_breakage.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-stage-allowed-breakage line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical prerelease-breakage line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing prerelease-breakage line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
