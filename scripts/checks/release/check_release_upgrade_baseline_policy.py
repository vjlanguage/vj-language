#!/usr/bin/env python3
"""
Lock the first prior-prerelease baseline for Stage 9 upgrade proof.

This focused checker keeps the current upgrade-proof lane executable by
requiring one explicit prerelease identity before broader upgrade claims are
documented.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Prior Prerelease Upgrade Proof Baseline",
    "At Stage 9, the first required prior-prerelease upgrade proof baseline for the current release family is `v0.2.0-beta.1`.",
    "Treat `v0.2.0-beta.1` as the minimum prior prerelease identity that the first supported upgrade proof must start from before broader prerelease upgrade matrices are claimed.",
    "Do not substitute older alpha examples, floating `latest prerelease` wording, repo-dev helper installs, or unpacked stable bundle-to-stable bundle swaps for this first baseline unless the same change updates this section, the contributor guidance, and the focused checker.",
    "The next upgrade-proof child must record the exact observed behavior when moving from an unpacked `vj-v0.2.0-beta.1-<target>/` bundle root to the newer `<release-identity>/` bundle root, including any manual leftover cleanup or migration notes required by that path.",
    "Run `make check-release-upgrade-baseline` after editing this section, prerelease-upgrade docs, or contributor-facing baseline wording so the first supported upgrade proof always starts from one explicit prerelease identity.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-upgrade-baseline` after editing prerelease-upgrade docs, release-baseline wording, or contributor-facing upgrade-proof claims.",
    "- Treat `docs/project/RELEASE.md#prior-prerelease-upgrade-proof-baseline` as the canonical owner for the first Stage 9 upgrade-proof baseline: start from `v0.2.0-beta.1` before claiming broader prerelease upgrade coverage.",
    "- Do not replace that baseline with floating `latest prerelease` wording, repo-dev helper installs, or a different prerelease identity unless the same change updates the release doc owner, contributor guidance, and focused checker together.",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-upgrade-baseline"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-upgrade-baseline:",
    "\t@python3 scripts/checks/release/check_release_upgrade_baseline_policy.py",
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
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing upgrade-baseline release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing upgrade-baseline contributing line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh upgrade-baseline line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile upgrade-baseline line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
