#!/usr/bin/env python3
"""
Close the Stage 9 aggregate source-checkout install-helper acceptance lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-install-helper-contract:",
    "\t@$(MAKE) check-release-local-user-install",
    "\t@$(MAKE) check-release-system-install",
    "\t@$(MAKE) check-release-install-helper-prerequisites",
    "\t@$(MAKE) check-release-install-helper-boundary",
    "\t@$(MAKE) check-release-source-checkout-validation-sequence",
    "\t@python3 scripts/checks/release/check_release_install_helper_contract_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Source-Checkout Install Helper Closure Lane",
    "At Stage 9, treat `install scripts and docs agree on what gets installed` as closed only when one focused proof lane keeps the repo-dev local-user helper scope, repo-dev system-helper scope, helper prerequisite proofs, helper failure boundary, and documented source-checkout validation sequence green together.",
    "The aggregate source-checkout install-helper lane is `make check-release-install-helper-contract`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat install-script ownership and helper documentation as closed:",
    "- `make check-release-local-user-install`",
    "- `make check-release-system-install`",
    "- `make check-release-install-helper-prerequisites`",
    "- `make check-release-install-helper-boundary`",
    "- `make check-release-source-checkout-validation-sequence`",
    "Treat this section together with `Local User Install Mode Decision`, `System Install Mode Decision`, and `Canonical Source-Checkout Helper Validation Lane` as the canonical owner for the Stage 9 source-checkout install-helper acceptance lane.",
    "Run `make check-release-install-helper-contract` after editing install-helper docs, `make install`, `make install-user`, `scripts/distribution/install.sh`, `scripts/distribution/install-local.sh`, `scripts/distribution/source_checkout_validate.sh`, or contributor-facing claims about source-checkout helper setup so the Stage 9 install-helper lane stays executable instead of depending on scattered child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-install-helper-contract` after editing install-helper docs, `make install`, `make install-user`, `scripts/distribution/install.sh`, `scripts/distribution/install-local.sh`, `scripts/distribution/source_checkout_validate.sh`, or contributor-facing claims about source-checkout helper setup.",
    "- Treat `docs/project/RELEASE.md#source-checkout-install-helper-closure-lane` as the canonical owner for the Stage 9 source-checkout install-helper acceptance lane: keep local-user helper scope, system-helper scope, helper prerequisite proofs, helper failure boundary, and the documented source-checkout validation sequence green together before treating install-script ownership and helper documentation as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] install scripts and docs agree on what gets installed",
    "  - [x] the Stage 9 acceptance lane names the aggregate source-checkout-helper-install owner for local-user helper scope, system-helper scope, helper prerequisite proofs, helper failure boundary, and documented source-checkout validation",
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
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile install-helper-contract line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release install-helper-contract line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing install-helper-contract line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 install-helper-contract line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
