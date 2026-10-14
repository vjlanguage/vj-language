#!/usr/bin/env python3
"""
Lock the Stage 9 incompatible-prerelease-leftover detection and cleanup contract.

This focused checker keeps leftover handling explicit: supported cleanup is limited
to owned bundle roots and helper-owned symlinks, while unknown ownership stays
manual and fail-closed.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Incompatible Prerelease Leftover Detection And Cleanup",
    "At Stage 9, incompatible prerelease leftovers must be detected by install-mode ownership first instead of by best-effort deletion heuristics.",
    "For the supported public unpack-and-run lane, treat any older extracted `vj-<version>-<target>/` or equivalent `<release-identity>/` bundle root beside the currently selected bundle as a prerelease leftover owned only by that older bundle root. Cleanup is manual bundle-root deletion, and it must not mutate any unrelated PATH entry or file outside the older bundle root.",
    "For the repo-dev helper lanes, treat `~/.local/bin/vj` or `/usr/local/bin/vj` as helper-owned only when that path is the symlink created by this checkout and already resolves to this checkout's `$VJ_ARTIFACT_ROOT/bin/vj`. Any standalone binary, any symlink to a different target, or any leftover from another checkout/version is an incompatible prerelease leftover that must fail closed for manual inspection/removal instead of being auto-cleaned by the helper.",
    "Treat package-manager installs, foreign PATH shims, copied standalone binaries outside the current bundle root, and leftovers whose owner cannot be proven from the current Stage 9 install contract as incompatible prerelease leftovers outside supported automatic cleanup scope.",
    "If a future install mode wants broader leftover detection or cleanup, the same change must add the exact leftover classes, owning paths, cleanup command or script, rollback/downgrade expectations, and focused verification before claiming that broader cleanup support.",
    "Run `make check-release-prerelease-leftovers` after editing this section, repo-dev install helpers, install-mode cleanup wording, or contributor-facing prerelease-upgrade claims so incompatible-leftover handling stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-prerelease-leftovers` after editing install-mode leftover-cleanup docs, repo-dev install helpers, or contributor-facing prerelease-upgrade wording.",
    "- Treat `docs/project/RELEASE.md#incompatible-prerelease-leftover-detection-and-cleanup` as the canonical owner for the current Stage 9 leftover rule: older unpacked bundle roots are cleaned up only by deleting that older bundle root, while repo-dev helper cleanup is supported only for the helper-owned symlink to this checkout's `$VJ_ARTIFACT_ROOT/bin/vj`.",
    "- Treat any standalone binary, foreign symlink, package-manager install, copied PATH shim, or leftover whose owner cannot be proven from the current Stage 9 install contract as an incompatible prerelease leftover that must fail closed for manual inspection/removal instead of automatic cleanup.",
    "- Do not broaden prerelease-leftover cleanup support unless the same change also adds the exact leftover classes, owning paths, cleanup command or script, rollback/downgrade expectations, and focused verification for that broader lane.",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-prerelease-leftovers"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-prerelease-leftovers:",
    "\t@python3 scripts/checks/release/check_release_prerelease_leftovers_policy.py",
)

REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    "Treat that path as an incompatible prerelease leftover and remove or rename it manually before re-running this repo-dev helper.",
    "treat the existing path as an incompatible prerelease leftover, inspect it, and remove or rename it manually before re-running.",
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
            failures.append(f"missing prerelease-leftover release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing prerelease-leftover contributing line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh prerelease-leftover line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile prerelease-leftover line: {line}")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in install_local_text:
            failures.append(f"missing install-local.sh prerelease-leftover line: {line}")
        if line not in install_system_text:
            failures.append(f"missing install.sh prerelease-leftover line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
