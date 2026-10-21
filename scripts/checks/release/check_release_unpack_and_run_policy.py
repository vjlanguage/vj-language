#!/usr/bin/env python3
"""
Lock the Stage 9 unpack-and-run public install decision.

This focused checker keeps the current decision explicit that published
target-specific release bundles are the first-class public install/use lane,
with one unpacked bundle root and one canonical `bin/vj[.exe]` executable path.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Unpack-And-Run Install Mode Decision",
    "At Stage 9, unpack-and-run from the published `vj-<version>-<target>` release bundle is the supported first-class public installation mode on every GA target.",
    "The canonical public install flow is: download the target-specific archive, extract the `<release-identity>/` bundle root, and run `bin/vj` or `bin/vj.exe` directly from that unpacked bundle without requiring a repo checkout, symlink helper, or machine-wide installer.",
    "This public install mode is owned by the documented release bundle contract: `Release Artifact Layout`, `Release Archive And Bundle Naming`, and the shipped smoke commands must continue to describe the same unpacked bundle root and executable path.",
    "Do not widen unpack-and-run into implicit PATH mutation, system install, package-manager ownership, or auxiliary-tool inclusion unless those contracts are explicitly closed in the same change.",
    "Fresh-machine public setup, first-time release onboarding, and shipped-artifact smoke proof should treat this unpacked bundle flow as the canonical Stage 9 install lane until another supported public mode is explicitly added.",
    "`make release-validate` must stage a temporary unpacked bundle with both `<release-identity>/bin/vj` or `<release-identity>/bin/vj.exe` and the sibling `stdlib/` tree from the rebuilt native `install-vj-release` artifact, then run the shipped smoke behavior from a clean temporary home directory and clean temporary working directory before any public install claim is treated as proven.",
    "Run `make check-release-unpack-and-run` after editing this section, `build.zig`, release bundle docs, the native release validation entrypoint, or contributor-facing unpack-and-run claims so this Stage 9 public install mode stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-unpack-and-run` after editing unpack-and-run install docs, `build.zig`, release bundle contracts, the native release validation entrypoint, or contributor-facing unpack-and-run claims.",
    "- Treat `docs/project/RELEASE.md#unpack-and-run-install-mode-decision` as the canonical owner for the current Stage 9 unpack-and-run decision: published `vj-<version>-<target>` release archives unpack to one `<release-identity>/` bundle root, and `bin/vj` or `bin/vj.exe` inside that bundle is the supported first-class public install/use path without a repo checkout.",
)

REQUIRED_BUILD_LINES: tuple[str, ...] = (
    'const install_cpp_entry = b.addInstallFile(product.output, if (release_subpath) |sub|',
    'b.fmt("{s}/bin/{s}", .{ sub, command_name })',
    'const install_vj_release_step = b.step("install-vj-release",',
    'b.step("install-vj-release", "Install vj executable below the isolated artifact prefix")',
)

REQUIRED_VALIDATION_SCRIPT_LINES: tuple[str, ...] = (
    '"check-release-unpack-and-run"',
    'bundle_binary="${bundle_root}/bin/${release_exe_name}"',
    'bundle_stdlib_dir="${bundle_root}/stdlib"',
    'smoke_home_dir="${bundle_stage_dir}/home"',
    'clean_smoke_path="/usr/bin:/bin:/usr/sbin:/sbin:/usr/local/bin"',
    'run_cmd cp -R "${release_stdlib_dir}" "${bundle_stdlib_dir}"',
    'run_cmd mkdir -p "${smoke_home_dir}"',
    'run_cmd env HOME="${smoke_home_dir}" PATH="${clean_smoke_path}" "${bundle_binary}" --version',
    'run_cmd_in_dir "${smoke_work_dir}" env HOME="${smoke_home_dir}" PATH="${clean_smoke_path}" "${bundle_binary}" run "${hello_smoke}"',
    'run_cmd_in_dir "${smoke_work_dir}" env HOME="${smoke_home_dir}" PATH="${clean_smoke_path}" "${bundle_binary}" run "${module_import_smoke}"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-unpack-and-run:",
    "\t@python3 scripts/checks/release/check_release_unpack_and_run_policy.py",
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
        for path in ("build.zig", "build/release.zig", "build/runtime.zig")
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
            failures.append(f"missing unpack-and-run release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing unpack-and-run contributing line: {line}")

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if line not in build_text:
            failures.append(f"missing build.zig unpack-and-run line: {line}")

    for line in REQUIRED_VALIDATION_SCRIPT_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh unpack-and-run line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile unpack-and-run line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
