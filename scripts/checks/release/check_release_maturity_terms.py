#!/usr/bin/env python3
"""
Lock the canonical Alpha/Beta/RC/GA wording block for Stage 9.

This focused checker keeps public release-maturity terminology tied to one
owner section in docs/project/RELEASE.md instead of leaving Alpha/Beta/RC/GA
definitions implicit or contradictory across release-facing docs such as
docs/project/VERSIONING.md.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release-Maturity Terms",
    "Use this block as the single public wording owner for release-maturity labels:",
    "- `Alpha`: early public prerelease for implementation validation; major gaps can still exist, APIs/docs may still change, and the line is not presented as release-ready or production-ready.",
    "- `Beta`: broader prerelease for real-user testing; the intended product surface is mostly defined, but launch-blocking work and final support commitments can still change before RC/GA.",
    "- `RC`: release candidate prerelease for final launch validation; the line is close to GA, but it is still not GA until the remaining launch-blocking checklist and evidence are explicitly closed.",
    "- `GA`: public general-availability release; the launch-blocking checklist is closed, the release evidence is archived, and the supported contract is the one described by the current release-owner docs.",
    "For the current Stage 9 line, public wording must stay on `Alpha / early Beta` unless the release-owner docs are updated together with the actual gate status and evidence.",
    "Public docs that mention Alpha, Beta, RC, or GA should either quote these term definitions directly or link back to this section as the canonical owner for release-maturity terminology. That includes `docs/project/VERSIONING.md` and other contributor-facing release docs that define prerelease labels.",
    "Run `make check-release-maturity-terms` after editing this section or contributor-facing release-maturity wording so the canonical Alpha/Beta/RC/GA language stays tied to one owner.",
)

REQUIRED_VERSIONING_LINES: tuple[str, ...] = (
    "Treat [docs/project/RELEASE.md#canonical-release-maturity-terms](RELEASE.md#canonical-release-maturity-terms) as the canonical owner for public Alpha/Beta/RC/GA wording on the current Stage 9 line.",
    "Early public prerelease for implementation validation:",
    "- Major gaps can still exist",
    "- APIs and docs may still change",
    "- Not presented as release-ready or production-ready",
    "Broader prerelease for real-user testing:",
    "- The intended product surface is mostly defined",
    "- Launch-blocking work can still change before RC/GA",
    "- Final support commitments can still change before RC/GA",
    "- Not yet public GA",
    "Release-candidate prerelease for final launch validation:",
    "- The line is close to GA",
    "- Remaining launch-blocking checklist and evidence must still close explicitly",
    "- Final validation is still in progress",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    versioning_text = (repo_root / "docs/project/VERSIONING.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_lines = (
        "check-release-maturity-terms:",
        "\t@python3 scripts/checks/release/check_release_maturity_terms.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-maturity line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical release-maturity line: {line}")

    for line in REQUIRED_VERSIONING_LINES:
        print(f"required_versioning={line}")
        if line not in versioning_text:
            failures.append(f"missing versioning release-maturity line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
