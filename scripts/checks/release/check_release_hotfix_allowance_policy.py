#!/usr/bin/env python3
"""
Lock the Stage 9 post-GA hotfix entry boundary to one canonical owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Post-GA Hotfix Allowance",
    "Use this block as the single release-governance owner for when a post-GA hotfix release is allowed on the current Stage 9 line.",
    "A post-GA hotfix is allowed only after the affected line has already been promoted to GA and only when the shipped GA line has a release-blocking defect on a supported GA surface that should not wait for the next planned release train.",
    "Allowed post-GA hotfix triggers are limited to: security defects, correctness regressions, data-loss or upgrade-breakage defects, install/uninstall/rollback failures on the supported release path, or supported-surface availability failures that leave GA users without a truthful supported path.",
    "A post-GA hotfix is not allowed for prerelease-only churn, Beta or experimental surface changes, roadmap features, routine refactors, benchmark-only tuning, doc-only fixes, or issues that already have a truthful supported workaround within the current GA contract and can wait for the next planned release.",
    "Before maintainers declare that a post-GA hotfix is allowed, the triggering defect must be written down against the current supported surface and explicitly judged severe enough that deferring it to the normal release train would leave the GA contract misleading or broken.",
    "Treat `Canonical Release-Stage Promotion Evidence Bundle`, `Canonical Tag Approval Authority`, `Canonical Tag Approval Review Evidence`, and the `Hotfix Process` section below as downstream consumers of this owner; this section fixes when a hotfix is allowed, not the full evidence, tagging, or communication steps that follow.",
    "Run `make check-release-hotfix-allowance` after editing this section or contributor-facing wording about when a post-GA hotfix is allowed so the Stage 9 hotfix-entry boundary stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-hotfix-allowance` after editing Stage 9 release-governance docs or contributor-facing wording about when a post-GA hotfix is allowed.",
    "- Treat `docs/project/RELEASE.md#canonical-post-ga-hotfix-allowance` as the canonical owner for the current Stage 9 post-GA hotfix entry boundary: hotfixes are allowed only for already-GA lines with supported-surface release-blocking defects severe enough that waiting for the normal release train would leave the GA contract misleading or broken.",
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
        "check-release-hotfix-allowance:",
        "\t@python3 scripts/checks/release/check_release_hotfix_allowance_policy.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile hotfix-allowance line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing canonical hotfix-allowance line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing hotfix-allowance line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
