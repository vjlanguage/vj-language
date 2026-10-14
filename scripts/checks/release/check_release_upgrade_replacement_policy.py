#!/usr/bin/env python3
"""
Lock the Stage 9 safe replacement contract for install/upgrade helper paths.

This focused checker keeps the current upgrade-replacement rule explicit:
public unpack-and-run upgrades move to a new bundle root, while repo-dev
helpers may only replace the symlink they already own for this checkout.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Upgrade Replacement Safety Policy",
    "At Stage 9, upgrade/replacement semantics must stay inside the install mode that already owns the existing path instead of silently deleting unrelated binaries or broadening the supported public install contract.",
    "For the supported public unpack-and-run lane, upgrade by unpacking the newer `vj-<version>-<target>` archive into its own `<release-identity>/` bundle root and then using that new `bin/vj` or `bin/vj.exe` path; do not treat Stage 9 public upgrade as an in-place overwrite of an older bundle root.",
    "For the repo-dev helper lanes, in-place replacement of `~/.local/bin/vj` or `/usr/local/bin/vj` is supported only when that existing path is already the symlink owned by this checkout's helper and already points to this checkout-built `$VJ_ARTIFACT_ROOT/bin/vj`.",
    "If a repo-dev helper finds an existing non-symlink `vj` binary or a symlink that points anywhere else, it must fail closed and require manual inspection/removal instead of silently deleting that path while claiming a safe upgrade.",
    "Treat unknown existing PATH entries as incompatible leftovers until a later install-mode change explicitly adds broader detection/cleanup ownership and focused verification for them.",
    "Run `make check-release-upgrade-replacement` after editing this section, repo-dev install helpers, install-mode upgrade wording, or contributor-facing replacement claims so Stage 9 safe replacement semantics stay exact.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-upgrade-replacement` after editing install-mode upgrade docs, repo-dev install helpers, or contributor-facing replacement wording.",
    "- Treat `docs/project/RELEASE.md#upgrade-replacement-safety-policy` as the canonical owner for the current Stage 9 safe-replacement decision: unpack-and-run upgrades move to a new `<release-identity>/bin/vj[.exe]` bundle path, while repo-dev helpers may only replace `~/.local/bin/vj` or `/usr/local/bin/vj` when that path is already the symlink owned by this checkout's helper to `$VJ_ARTIFACT_ROOT/bin/vj`.",
    "- Treat repo-dev helper replacement as fail-closed unless the existing PATH entry is already the helper-owned symlink to this checkout-built `$VJ_ARTIFACT_ROOT/bin/vj`; do not silently delete foreign symlinks or standalone binaries while claiming Stage 9 upgrade safety.",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-upgrade-replacement"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-upgrade-replacement:",
    "\t@python3 scripts/checks/release/check_release_upgrade_replacement_policy.py",
)

REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    "check_existing_install_owner() {",
    'if [ ! -e "$INSTALL_PATH" ] && [ ! -L "$INSTALL_PATH" ]; then',
    'if [ -L "$INSTALL_PATH" ]; then',
    'existing_target="$(readlink "$INSTALL_PATH")"',
    'if [ "$existing_target" = "$VJ_BIN" ]; then',
    'echo "Replacing existing repo-dev helper symlink: $INSTALL_PATH -> $existing_target"',
    'Refusing to replace existing symlink at $INSTALL_PATH because it points to $existing_target instead of this checkout-built binary $VJ_BIN. Treat that path as an incompatible prerelease leftover and remove or rename it manually before re-running this repo-dev helper.',
    'Refusing to replace existing non-symlink at $INSTALL_PATH. This repo-dev helper only upgrades the symlink it already owns to $VJ_BIN; treat the existing path as an incompatible prerelease leftover, inspect it, and remove or rename it manually before re-running.',
    "check_existing_install_owner",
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
    install_local_text = (repo_root / "scripts/distribution/install-local.sh").read_text(encoding="utf-8", errors="ignore")
    install_system_text = (repo_root / "scripts/distribution/install.sh").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing upgrade-replacement release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing upgrade-replacement contributing line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh upgrade-replacement line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile upgrade-replacement line: {line}")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in install_local_text:
            failures.append(f"missing install-local.sh upgrade-replacement line: {line}")
        if line not in install_system_text:
            failures.append(f"missing install.sh upgrade-replacement line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
