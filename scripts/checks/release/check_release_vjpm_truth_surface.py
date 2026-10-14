#!/usr/bin/env python3
"""Lock the aggregate Stage 9 package-manager truth surface to one proof lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
VALIDATE_SH = ROOT / "scripts/build/tooling/release_validate.sh"

REQUIRED_RELEASE_LINES = [
    "## Package-Manager Truth-Surface Closure Lane",
    "Treat `make check-release-vjpm-truth-surface` as the aggregate Stage 9 proof that package-manager docs describe only implemented or explicitly downgraded user-facing features.",
    "This closure lane must keep `check-release-vjpm-command-surface`, `check-release-vjpm-support-tiers`, `check-release-vjpm-ga-decision`, `check-release-vjpm-local-path-source`, `check-release-vjpm-source-contract`, `check-release-vjpm-publish-classification`, `check-release-vjpm-search-info-classification`, `check-release-vjpm-outdated-audit-cache-classification`, `check-release-vjpm-remaining-ga-required-commands`, and `check-release-vjpm-unshipped-ecosystem` green together before the GA launch gate may treat the package-manager truth surface as closed.",
    "Run `make check-release-vjpm-truth-surface` after editing `src/package/vjpm.cpp`, `include/vj/package.hpp`, `docs/features/package-manager.md`, `README.md`, `docs/guides/FAQ.md`, package-manager release wording, or contributor-facing package-manager claims so this Stage 9 truth surface stays executable instead of depending on scattered per-doc checks.",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-truth-surface` after editing `src/package/vjpm.cpp`, `include/vj/package.hpp`, `docs/features/package-manager.md`, `README.md`, `docs/guides/FAQ.md`, package-manager release wording, or contributor-facing package-manager claims.",
]

REQUIRED_MAKEFILE_LINES = [
    "check-release-vjpm-truth-surface:",
    "\t@python3 scripts/checks/release/check_release_vjpm_truth_surface.py",
    "\t@$(MAKE) check-release-vjpm-command-surface",
    "\t@$(MAKE) check-release-vjpm-support-tiers",
    "\t@$(MAKE) check-release-vjpm-ga-decision",
    "\t@$(MAKE) check-release-vjpm-local-path-source",
    "\t@$(MAKE) check-release-vjpm-source-contract",
    "\t@$(MAKE) check-release-vjpm-publish-classification",
    "\t@$(MAKE) check-release-vjpm-search-info-classification",
    "\t@$(MAKE) check-release-vjpm-outdated-audit-cache-classification",
    "\t@$(MAKE) check-release-vjpm-remaining-ga-required-commands",
    "\t@$(MAKE) check-release-vjpm-unshipped-ecosystem",
]

REQUIRED_VALIDATION_LINES = [
    '"check-release-vjpm-truth-surface"',
]


def main() -> int:
    release_text = RELEASE_DOC.read_text(encoding="utf-8", errors="ignore")
    contributing_text = CONTRIBUTING_DOC.read_text(encoding="utf-8", errors="ignore")
    makefile_text = MAKEFILE.read_text(encoding="utf-8", errors="ignore")
    validate_text = VALIDATE_SH.read_text(encoding="utf-8", errors="ignore")

    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}
    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        if line not in release_lines:
            failures.append(f"missing release truth-surface line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        if line not in contributing_lines:
            failures.append(f"missing contributing truth-surface line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        if line not in makefile_text:
            failures.append(f"missing Makefile truth-surface wiring: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        if line not in validate_text:
            failures.append(f"missing release_validate.sh truth-surface wiring: {line}")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm Stage 9 truth surface is wired to one aggregate proof lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
