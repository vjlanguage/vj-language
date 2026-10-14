#!/usr/bin/env python3
"""
Lock the Stage 9 local-user install disposition.

This focused checker keeps the current decision explicit that ~/.local/bin
helper flows are repo-dev-only source-checkout helpers, not supported public
release install modes.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Local User Install Mode Decision",
    "At Stage 9, local user install into `~/.local/bin` is not a supported public release installation mode.",
    "`make install-user` and `scripts/distribution/install-local.sh` symlink the checkout-built `$VJ_ARTIFACT_ROOT/bin/vj` artifact into a user PATH directory, so they remain repo-dev-only helper paths for a source checkout.",
    "Do not present those helper flows as release-artifact installation, fresh-machine public setup, uninstall/upgrade proof, or GA user onboarding.",
    "Public installation claims must stay on documented release-artifact modes once those modes are explicitly closed elsewhere in this Stage 9 checklist.",
    "Run `make check-release-local-user-install` after editing this section, `make install-user`, `scripts/distribution/install-local.sh`, or contributor-facing claims about `~/.local/bin` installation so this Stage 9 disposition stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-local-user-install` after editing local-user install docs, `make install-user`, `scripts/distribution/install-local.sh`, or contributor-facing claims about `~/.local/bin` installation.",
    "- Treat `docs/project/RELEASE.md#local-user-install-mode-decision` as the canonical owner for the current Stage 9 local-user install decision: `make install-user` and `scripts/distribution/install-local.sh` symlink the checkout-built `$VJ_ARTIFACT_ROOT/bin/vj` into a user PATH directory as repo-dev-only helper flows, not as supported public release installers.",
)

REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    'echo "=== VJ Language Repo-Local Helper (Not Public Release Installer) ==="',
    'echo "This helper only symlinks the checkout-built $VJ_ARTIFACT_ROOT/bin/vj into ~/.local/bin."',
    'echo "This remains a source-checkout helper, not a public release install mode."',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "install-user:",
    '@echo "Installing repo-local vj helper to ~/.local/bin from this checkout..."',
    "\t@bash scripts/distribution/install-local.sh",
    '@echo "Not a public release installer; see docs/project/RELEASE.md#local-user-install-mode-decision"',
    "check-release-local-user-install:",
    "\t@python3 scripts/checks/release/check_release_local_user_install_policy.py",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    script_text = (repo_root / "scripts/distribution/install-local.sh").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing local-user install release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing local-user install contributing line: {line}")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in script_text:
            failures.append(f"missing install-local.sh line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile local-user install line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
