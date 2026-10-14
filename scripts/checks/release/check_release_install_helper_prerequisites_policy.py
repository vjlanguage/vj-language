#!/usr/bin/env python3
"""
Lock repo-dev install-helper prerequisite checks and actionable failure text.

This focused checker keeps the Stage 9 install-helper lane honest by requiring
the repo-dev helper scripts to verify the checkout-built binary before they
mutate PATH links, and by keeping the same prerequisite/repair guidance in the
release and contributor docs.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Before either repo-dev helper mutates a PATH link, it must verify that the checkout-built `$VJ_ARTIFACT_ROOT/bin/vj` binary exists, is executable, and can answer `--version` successfully.",
    "Before either repo-dev helper reports success, it must also verify that the helper-owned installed path answers `--version` and that the first version line exactly matches the checkout-built `$VJ_ARTIFACT_ROOT/bin/vj` version line.",
    "If that prerequisite check fails, the helper must stop with actionable source-checkout repair text that tells the maintainer to install Zig `0.16.0+` when `zig` is missing or to rebuild the checkout with `zig build` when the binary is missing or broken.",
    "If `PATH` still resolves `vj` to a different command after helper install, the helper must say which command won, keep the direct helper-owned `INSTALL_PATH --version` proof visible, and avoid claiming that the helper-installed link is already the active shell command.",
    "Run `make check-release-install-helper-prerequisites` after editing `scripts/distribution/install.sh`, `scripts/distribution/install-local.sh`, or repo-dev install-helper prerequisite/failure wording so these helper checks stay exact.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-install-helper-prerequisites` after editing `scripts/distribution/install.sh`, `scripts/distribution/install-local.sh`, or repo-dev install-helper prerequisite/failure wording.",
    "- Treat the repo-dev install helpers as requiring one preflight before they mutate PATH links: `$VJ_ARTIFACT_ROOT/bin/vj` must exist, be executable, and answer `--version`; otherwise stop and tell the maintainer to install Zig `0.16.0+` when `zig` is missing or to rebuild with `zig build` when the checkout-built binary is missing or broken.",
    "- Treat the repo-dev install helpers as requiring both a preflight and a post-link version proof: `$VJ_ARTIFACT_ROOT/bin/vj` must exist, be executable, and answer `--version` before link creation, and the helper-owned installed path must answer the same first `--version` line before the helper reports success.",
    "- If `PATH` still resolves `vj` to another command after helper install, the helper must print that winning path and keep the direct helper-owned `INSTALL_PATH --version` proof visible instead of claiming the checkout helper already owns the active shell command.",
)

REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    "set -euo pipefail",
    "fail_prereq() {",
    "Error: repo-dev helper prerequisite failed.",
    "Missing checkout-built binary at $VJ_BIN, and Zig is not available on PATH. Install Zig 0.16.0+ and then run: zig build",
    "Missing checkout-built binary at $VJ_BIN. Build this checkout first with: zig build",
    "Checkout-built binary exists but is not executable: $VJ_BIN. Rebuild this checkout with: zig build",
    "Checkout-built binary failed the required '--version' smoke check at $VJ_BIN. Rebuild this checkout with: zig build",
    'if ! version_output="$("$VJ_BIN" --version)"; then',
    'echo "Verified checkout-built binary: $version_line"',
    'verify_installed_helper_binary() {',
    'Installed helper target at $INSTALL_PATH failed \'--version\' after link creation.',
    'Installed helper target at $INSTALL_PATH reported version',
    'echo "Verified helper-owned install target: $installed_version_line"',
    'Direct helper-owned version check succeeded: $INSTALL_PATH --version -> $EXPECTED_VERSION_LINE',
    'PATH resolves \'vj\' to a different command:',
    'PATH resolves vj to the helper-owned link: $resolved_vj',
    'Verified PATH command version: $path_version_line',
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    install_local_text = (repo_root / "scripts/distribution/install-local.sh").read_text(encoding="utf-8", errors="ignore")
    install_system_text = (repo_root / "scripts/distribution/install.sh").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    if "check-release-install-helper-prerequisites:" not in makefile_text or "\t@python3 scripts/checks/release/check_release_install_helper_prerequisites_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-install-helper-prerequisites")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing install-helper prerequisite release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing install-helper prerequisite contributing line: {line}")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in install_local_text:
            failures.append(f"missing install-local.sh prerequisite line: {line}")
        if line not in install_system_text:
            failures.append(f"missing install.sh prerequisite line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
