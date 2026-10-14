#!/usr/bin/env python3
"""
Lock the Stage 9 system-install disposition.

This focused checker keeps the current decision explicit that machine-wide PATH
helper flows are repo-dev-only source-checkout helpers, not supported public
release install modes.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## System Install Mode Decision",
    "At Stage 9, system install into `/usr/local/bin`, `/usr/bin`, or any platform-equivalent machine-wide PATH location is not a supported public release installation mode on any GA platform.",
    "`make install` and `scripts/distribution/install.sh` symlink the checkout-built `$VJ_ARTIFACT_ROOT/bin/vj` artifact into `/usr/local/bin`, so they remain Unix-like repo-dev-only helper paths for a source checkout rather than release-artifact installers.",
    "No supported Stage 9 Windows system-wide installer, MSI, or `Program Files` install flow exists yet.",
    "Do not present those helper flows as release-artifact installation, fresh-machine public setup, uninstall/upgrade proof, enterprise fleet rollout, or GA user onboarding.",
    "Public system-install claims must stay disabled until a future change adds release-artifact-based installer inputs, per-platform privilege/elevation rules, uninstall/rollback semantics, and focused verification for each claimed platform.",
    "Run `make check-release-system-install` after editing this section, `make install`, `scripts/distribution/install.sh`, or contributor-facing claims about machine-wide installation so this Stage 9 disposition stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-system-install` after editing system-install docs, `make install`, `scripts/distribution/install.sh`, or contributor-facing claims about machine-wide installation.",
    "- Treat `docs/project/RELEASE.md#system-install-mode-decision` as the canonical owner for the current Stage 9 system-install decision: `make install` and `scripts/distribution/install.sh` symlink the checkout-built `$VJ_ARTIFACT_ROOT/bin/vj` into `/usr/local/bin` as Unix-like repo-dev-only helper flows, not as supported public release installers, and no Windows system-wide install mode is supported yet.",
)

REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    'echo "=== VJ Language Repo-Local System Helper (Not Public Release Installer) ==="',
    'echo "This helper only symlinks the checkout-built $VJ_ARTIFACT_ROOT/bin/vj into /usr/local/bin on Unix-like hosts."',
    'echo "This remains a source-checkout helper, not a public Stage 9 system install mode."',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "install:",
    '@echo "Installing repo-local vj helper to /usr/local/bin from this checkout..."',
    "\t@bash scripts/distribution/install.sh",
    '@echo "Not a public release installer; see docs/project/RELEASE.md#system-install-mode-decision"',
    "check-release-system-install:",
    "\t@python3 scripts/checks/release/check_release_system_install_policy.py",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    script_text = (repo_root / "scripts/distribution/install.sh").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing system-install release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing system-install contributing line: {line}")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in script_text:
            failures.append(f"missing install.sh line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile system-install line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
