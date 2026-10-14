#!/usr/bin/env python3
"""
Lock the Stage 9 auxiliary-tool release-bundle boundary.

This focused checker ensures the release contract stays explicit that shipped
`release-*` bundles contain only the canonical `vj` artifact, while auxiliary
tools remain outside that bundle line on the opt-in maintainer install lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Auxiliary Tool Release-Bundle Policy",
    "Stage 9 target-specific release bundles intentionally exclude auxiliary tool binaries.",
    "Published `vj-<version>-<target>` archives and the underlying `zig-out/<target>/` release outputs ship only the canonical `vj` or `vj.exe` release-line executable, plus the already-documented bundle-root docs and metadata files.",
    "Do not add `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, or the test runner to `install-vj-release`, any `release-*` wrapper, any published `vj-<version>-<target>` archive, or any target bundle root.",
    "`zig build -Dinstall_aux_tools=true` remains an opt-in maintainer/developer install lane for dedicated tool entrypoints outside the release line; it is not release-bundle evidence and does not widen the GA shipped-bundle contract.",
    "This section fixes only the Stage 9 bundle-inclusion decision. The separate public install/discovery contract for auxiliary tools remains tracked under `docs/stages/stage9-product-release-todo.md`.",
    "Run `make check-release-aux-tools` after editing this section, `build.zig`, or contributor-facing release-bundle claims so the auxiliary-tool boundary stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-aux-tools` after editing release-bundle auxiliary-tool docs, `build.zig`, or contributor-facing claims about which binaries ship in GA release archives.",
    "- Treat `docs/project/RELEASE.md#auxiliary-tool-release-bundle-policy` as the canonical owner for whether `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, and the test runner are shipped inside Stage 9 target bundles or intentionally excluded from them.",
    "- Treat `-Dinstall_aux_tools=true` as a maintainer/developer install lane only; it must not silently promote auxiliary tools into `install-vj-release`, `release-*`, published `vj-<version>-<target>` archives, or target bundle-root contracts.",
)

REQUIRED_BUILD_LINES: tuple[tuple[str, tuple[str, ...]], ...] = (
    (
        "install_aux_tools option",
        (
            'const install_aux_tools = b.option(bool, "install_aux_tools",',
            '"Install opt-in vjpm/vjc/vjbuild/vjfmt/vjdoc tool binaries on default zig build") orelse false;',
        ),
    ),
    (
        "release install step",
        ('const install_vj_release_step = b.step("install-vj-release",',),
    ),
    (
        "vjpm install anchor",
        (
            'if (install_aux_tools) b.installArtifact(vjpm_exe);',
            'if (install_aux_tools) b.getInstallStep().dependOn(&install_vjpm_artifact.step);',
        ),
    ),
    (
        "vjc install anchor",
        (
            'if (install_aux_tools) b.installArtifact(vjc_exe);',
            'if (install_aux_tools) b.getInstallStep().dependOn(&install_vjc_artifact.step);',
        ),
    ),
    (
        "vjbuild install anchor",
        (
            'if (install_aux_tools) b.installArtifact(vjbuild_exe);',
            'if (install_aux_tools) b.getInstallStep().dependOn(&install_vjbuild_artifact.step);',
        ),
    ),
    (
        "vjfmt install anchor",
        (
            'if (install_aux_tools) b.installArtifact(vjfmt_exe);',
            'if (install_aux_tools) b.getInstallStep().dependOn(&install_vjfmt_artifact.step);',
        ),
    ),
    (
        "vjdoc install anchor",
        (
            'if (install_aux_tools) b.installArtifact(vjdoc_exe);',
            'if (install_aux_tools) b.getInstallStep().dependOn(&install_vjdoc_artifact.step);',
        ),
    ),
)


def _has_any_anchor(text: str, lines: tuple[str, ...]) -> bool:
    return any(line in text for line in lines)

FORBIDDEN_BUILD_LINES: tuple[str, ...] = (
    '.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, "vjc" }),',
    '.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, "vjpm" }),',
    '.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, "vjbuild" }),',
    '.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, "vjfmt" }),',
    '.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, "vjdoc" }),',
    '.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, "test_runner" }),',
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    build_text = (repo_root / "build.zig").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    if "check-release-aux-tools:" not in makefile_text or "\t@python3 scripts/checks/release/check_release_aux_tools_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-aux-tools")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing release aux-tools line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing contributing aux-tools line: {line}")

    for label, lines in REQUIRED_BUILD_LINES:
        print(f"required_build_label={label}")
        if not _has_any_anchor(build_text, lines):
            failures.append(f"missing build.zig aux-tools anchor for: {label}")

    for line in FORBIDDEN_BUILD_LINES:
        print(f"forbidden_build={line}")
        if line in build_text:
            failures.append(f"forbidden release-subpath aux-tool install detected: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
