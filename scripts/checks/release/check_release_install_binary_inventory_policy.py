#!/usr/bin/env python3
"""
Lock the Stage 9 public install binary inventory.

This focused checker keeps the current decision explicit that supported public
install/discovery claims include exactly one shipped executable, `vj[.exe]`,
while auxiliary tools remain outside the public install inventory.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Public Install Binary Inventory",
    "At Stage 9, the complete user-facing binary list for supported public install flows is exactly one executable: `vj` on Unix-like targets and `vj.exe` on Windows targets.",
    "The canonical unpack-and-run public install lane must place that one executable at `<release-identity>/bin/vj` or `<release-identity>/bin/vj.exe`, and no supported public install mode may claim any additional user-facing binary until the same change also closes its shipped-artifact, discovery, upgrade, uninstall, and verification rules.",
    "`vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, and the test runner are not part of the current public install binary inventory because they remain outside `install-vj-release`, outside published `release-*` bundle roots, and outside the supported Stage 9 public install contract.",
    "Treat this section together with `Release Artifact Naming And Layout`, `Unpack-And-Run Install Mode Decision`, `Auxiliary Tool Release-Bundle Policy`, and `Auxiliary Tool Stage 9 Distribution Decision` as one contract: Stage 9 public install/discovery claims must describe only the shipped `vj[.exe]` binary until a future change explicitly widens that inventory.",
    "Run `make check-release-install-binary-inventory` after editing this section, `build.zig`, release bundle/install docs, auxiliary-tool distribution claims, or the native release validation entrypoint so the Stage 9 public install binary inventory stays exact.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-install-binary-inventory` after editing release install-binary docs, `build.zig`, auxiliary-tool distribution claims, or the native release validation entrypoint.",
    "- Treat `docs/project/RELEASE.md#public-install-binary-inventory` as the canonical owner for the current Stage 9 public install binary list: supported public install/discovery claims include only `vj` or `vj.exe`, while `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, and the test runner remain outside that public install inventory.",
)

REQUIRED_BUILD_LINES: tuple[object, ...] = (
    'default_canonical_release_cli_driver = "src/main.cpp"',
    'b.option(bool, "install_aux_tools",',
    (
        '"Install opt-in vjpm/vjc/vjbuild/vjfmt/vjdoc tool binaries on default zig build") orelse false;',
        '"Install opt-in vjpm/vjc/vjbuild/vjfmt/vjdoc tool binaries on default zig build") orelse false,',
    ),
    'const install_vj_release_step = b.step("install-vj-release",',
    ('.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, vj_exe_name }),',
     'b.fmt("{s}/bin/{s}", .{ sub, command_name })'),
)

REQUIRED_VALIDATION_SCRIPT_LINES: tuple[str, ...] = (
    '"check-release-install-binary-inventory"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-install-binary-inventory:",
    "\t@python3 scripts/checks/release/check_release_install_binary_inventory_policy.py",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    build_sources = (
        repo_root / "build/options.zig",
        repo_root / "build/context.zig",
        repo_root / "build/runtime.zig",
    )
    build_text = "\n".join(path.read_text(encoding="utf-8", errors="ignore") for path in build_sources)
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing install-binary inventory release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing install-binary inventory contributing line: {line}")

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if isinstance(line, tuple):
            found = any(option in build_text for option in line)
        else:
            found = line in build_text
        if not found:
            failures.append(f"missing install-binary inventory anchor: {line}")

    for line in REQUIRED_VALIDATION_SCRIPT_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh install-binary inventory line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile install-binary inventory line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
