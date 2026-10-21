#!/usr/bin/env python3
"""
Lock the shipped release-artifact basename and directory-layout contract.

This focused Stage 9 checker keeps the release-line `vj` output shape honest by
verifying that the documented basename/layout rules still match the real
`install-vj-release` wiring in the owning runtime and options Modules.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_DOC_LINES: tuple[str, ...] = (
    "## Release Artifact Naming And Layout",
    "The shipped release-line artifact is always the canonical `vj` executable, with `vj.exe` only on Windows targets.",
    "Default native installs without `-Drelease_subpath` land at `$VJ_ARTIFACT_ROOT/bin/vj` or `$VJ_ARTIFACT_ROOT/bin/vj.exe`, where `VJ_ARTIFACT_ROOT` is the complete target/configuration-owned namespace printed by the build.",
    "Every shipped `release-*` wrapper must install exactly one release-line executable to the selected artifact namespace's `bin/vj` or `bin/vj.exe`.",
    "Shipped release wrappers must not add an additional nested `bin/` directory, alternate basename, or auxiliary-tool executable below that canonical namespace.",
    "Run `make check-release-artifact-layout` after editing this section, `build.zig`, or release-wrapper assumptions so shipped artifact naming/layout stays locked to the real install path.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-artifact-layout` after editing release artifact layout docs, `build.zig`, or `install-vj-release` wrapper assumptions.",
    "- Treat `docs/project/RELEASE.md#release-artifact-naming-and-layout` as the canonical owner for the shipped `vj[.exe]` basename and selected artifact namespace `bin/` directory contract.",
)

REQUIRED_BUILD_LINES: tuple[object, ...] = (
    (
        'const release_subpath = b.option([]const u8, "release_subpath",',
        'const release_subpath = b.option(',
    ),
    ('const vj_exe_name = if (target.result.os.tag == .windows) "vj.exe" else "vj";',
     'const command_name = if (target.result.os.tag == .windows) "vj.exe" else "vj";'),
    '.dest_dir = .{ .override = .prefix },',
    ('.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, vj_exe_name }),',
     'b.fmt("{s}/bin/{s}", .{ sub, command_name })'),
    'const install_vj_release_step = b.step("install-vj-release",',
    '"Install vj executable below the isolated artifact prefix"',
)

FORBIDDEN_BUILD_LINES: tuple[str, ...] = (
    '.dest_sub_path = b.fmt("{s}/{s}", .{ sub, vj_exe_name }),',
    '.dest_sub_path = b.fmt("{s}/{s}", .{ sub, "vjc" }),',
    '.dest_sub_path = b.fmt("{s}/{s}", .{ sub, "vjpm" }),',
)


def fail(items: list[str]) -> int:
    print("status=FAILED")
    for item in items:
        print(item)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_sources = (
        repo_root / "build/options.zig",
        repo_root / "build/runtime.zig",
    )
    build_text = "\n".join(path.read_text(encoding="utf-8", errors="ignore") for path in build_sources)
    release_doc_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    missing: list[str] = []

    for line in REQUIRED_RELEASE_DOC_LINES:
        print(f"required_release_doc={line}")
        if line not in release_doc_text:
            missing.append(f"missing release layout doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            missing.append(f"missing contributing release-layout note: {line}")

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if isinstance(line, tuple):
            found = any(option in build_text for option in line)
        else:
            found = line in build_text
        if not found:
            missing.append(f"missing release-layout anchor: {line}")

    for line in FORBIDDEN_BUILD_LINES:
        print(f"forbidden_build={line}")
        if line in build_text:
            missing.append(f"forbidden build.zig release-layout drift detected: {line}")

    if missing:
        return fail(missing)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
