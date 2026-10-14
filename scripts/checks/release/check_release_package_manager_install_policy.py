#!/usr/bin/env python3
"""
Lock the Stage 9 package-manager install disposition.

This focused checker keeps the current decision explicit that package-manager-
based OS installation is out of scope for the Stage 9 public install contract.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Package-Manager Install Mode Decision",
    "At Stage 9, package-manager-based installation is out of scope for the supported public release contract, not GA and not Beta.",
    "No official Homebrew formula, apt repository, dnf/yum repository, pacman package, winget manifest, Chocolatey package, Scoop bucket, or equivalent OS package-manager distribution is currently owned, published, or verified as part of the Stage 9 release line.",
    "The current package-manager surface in this repository is `vjpm`, which is a source/dev-install-only auxiliary tool for VJ project dependencies; it is not an OS-level public installer for the shipped `vj` release artifact and it remains outside `install-vj-release`, `release-*`, and published target bundle roots.",
    "Do not present package-manager installation as fresh-machine public setup, upgrade/rollback proof, enterprise rollout, or GA/Beta user onboarding until a future change also adds the exact package-manager owners, published manifests/formulas, target-to-artifact mapping, uninstall/upgrade semantics, and focused verification for each claimed manager.",
    "Until that future closure exists, public installation claims must stay on the unpack-and-run release bundle lane and package-manager wording must stay limited to future work or explicitly unsupported distribution.",
    "Run `make check-release-package-manager-install` after editing this section, auxiliary-tool distribution docs, release-install claims, or contributor-facing package-manager wording so this Stage 9 install decision stays explicit.",
    "At Stage 9 there are no supported public package-manager update steps, because package-manager-based installation is out of scope for the current release contract.",
    "Do not treat Homebrew, apt/dnf/yum, pacman, winget, Chocolatey, Scoop, or similar manager metadata as required release-publication work until those managers are explicitly added to the supported install contract.",
    "If a future release adds official package-manager distribution, record the exact owner repository, artifact mapping, update command sequence, verification commands, and rollback/uninstall expectations in the same change that changes `Package-Manager Install Mode Decision`.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-package-manager-install` after editing package-manager install docs, auxiliary-tool distribution docs, or contributor-facing claims about Homebrew/apt/winget/other package-manager installation.",
    "- Treat `docs/project/RELEASE.md#package-manager-install-mode-decision` as the canonical owner for the current Stage 9 package-manager install decision: OS package-manager distribution is out of scope, and `vjpm` remains a source/dev-install-only auxiliary tool instead of a public release installer.",
)

REQUIRED_BUILD_LINES: tuple[str, ...] = (
    '.install_aux_tools = b.option(bool, "install_aux_tools",',
    '"Install opt-in vjpm/vjc/vjbuild/vjfmt/vjdoc tool binaries on default zig build") orelse false,',
    'const install_vj_release_step = b.step("install-vj-release",',
    'const install_vjpm_artifact = b.addInstallArtifact(vjpm_exe, .{});',
    'if (install_aux_tools) b.getInstallStep().dependOn(&install_vjpm_artifact.step);',
)

REQUIRED_VALIDATION_SCRIPT_LINES: tuple[str, ...] = (
    '"check-release-package-manager-install"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-package-manager-install:",
    "\t@python3 scripts/checks/release/check_release_package_manager_install_policy.py",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    build_text = "\n".join(
        (repo_root / path).read_text(encoding="utf-8", errors="ignore")
        for path in (
            "build.zig",
            "build/options.zig",
            "build/runtime.zig",
            "build/tests/semantic.zig",
        )
    )
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing package-manager install release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing package-manager install contributing line: {line}")

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig package-manager install anchor: {line}")

    for line in REQUIRED_VALIDATION_SCRIPT_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh package-manager install line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile package-manager install line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
