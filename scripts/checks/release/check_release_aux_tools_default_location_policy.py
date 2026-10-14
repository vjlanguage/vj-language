#!/usr/bin/env python3
"""
Lock the Stage 9 auxiliary-tool default install location and discovery contract.

This focused checker keeps the opt-in maintainer/developer auxiliary-tool lane
on one explicit default install location (`$VJ_ARTIFACT_ROOT/bin/`) and one explicit
discovery mechanism (direct path execution from that directory), without
promoting PATH-based discovery or public install claims.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Auxiliary Tool Default Install Location And Discovery",
    "At Stage 9, the opt-in maintainer/developer auxiliary-tool lane installs `vjc`, `vjpm`, `vjbuild`, `vjfmt`, and `vjdoc` into `$VJ_ARTIFACT_ROOT/bin/` on the current native maintainer machine.",
    "The canonical discovery mechanism for that lane is direct execution by explicit path from the repository root (`$VJ_ARTIFACT_ROOT/bin/vjpm`, `$VJ_ARTIFACT_ROOT/bin/vjc`, `$VJ_ARTIFACT_ROOT/bin/vjbuild`, `$VJ_ARTIFACT_ROOT/bin/vjfmt`, and `$VJ_ARTIFACT_ROOT/bin/vjdoc`), not PATH mutation and not public bundle discovery.",
    "Treat temporary PATH exports for those tools as maintainer convenience only; they are not part of the Stage 9 supported install/discovery contract and must not replace the explicit `$VJ_ARTIFACT_ROOT/bin/` proof path in docs or validation.",
    "If a future change moves any auxiliary tool out of `$VJ_ARTIFACT_ROOT/bin/` or changes its discovery mechanism, update `build.zig`, `scripts/build/tooling/release_aux_tools_validate.sh`, this section, and the focused checker in the same change before claiming that new contract.",
    "Run `make check-release-aux-tools-default-location` after editing this section, `build.zig`, or `scripts/build/tooling/release_aux_tools_validate.sh` so the Stage 9 auxiliary-tool location/discovery contract stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-aux-tools-default-location` after editing auxiliary-tool install/discovery docs, `build.zig`, or `scripts/build/tooling/release_aux_tools_validate.sh`.",
    "- Treat `docs/project/RELEASE.md#auxiliary-tool-default-install-location-and-discovery` as the canonical owner for the current Stage 9 auxiliary-tool default install/discovery rule: the opt-in maintainer lane installs `vjc`, `vjpm`, `vjbuild`, `vjfmt`, and `vjdoc` into `$VJ_ARTIFACT_ROOT/bin/`, and the canonical proof/discovery path is direct execution from that directory rather than PATH mutation or public bundle discovery.",
)

REQUIRED_BUILD_LINES: tuple[tuple[str, tuple[str, ...]], ...] = (
    (
        "vpm install anchor",
        (
            "if (install_aux_tools) b.installArtifact(vjpm_exe);",
            "if (install_aux_tools) b.getInstallStep().dependOn(&install_vjpm_artifact.step);",
        ),
    ),
    (
        "vjc install anchor",
        (
            "if (install_aux_tools) b.installArtifact(vjc_exe);",
            "if (install_aux_tools) b.getInstallStep().dependOn(&install_vjc_artifact.step);",
        ),
    ),
    (
        "vjbuild install anchor",
        (
            "if (install_aux_tools) b.installArtifact(vjbuild_exe);",
            "if (install_aux_tools) b.getInstallStep().dependOn(&install_vjbuild_artifact.step);",
        ),
    ),
    (
        "vjfmt install anchor",
        (
            "if (install_aux_tools) b.installArtifact(vjfmt_exe);",
            "if (install_aux_tools) b.getInstallStep().dependOn(&install_vjfmt_artifact.step);",
        ),
    ),
    (
        "vjdoc install anchor",
        (
            "if (install_aux_tools) b.installArtifact(vjdoc_exe);",
            "if (install_aux_tools) b.getInstallStep().dependOn(&install_vjdoc_artifact.step);",
        ),
    ),
)


def _has_any_anchor(text: str, lines: tuple[str, ...]) -> bool:
    return any(line in text for line in lines)

REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    '"check-release-aux-tools-default-location"',
    'aux_tools_bin_dir="$VJ_ARTIFACT_ROOT/bin"',
    'echo "aux_tools_bin_dir=${aux_tools_bin_dir}"',
    'require_file "$(tool_path "vjpm")"',
    'require_file "$(tool_path "vjc")"',
    'require_file "$(tool_path "vjbuild")"',
    'require_file "$(tool_path "vjfmt")"',
    'require_file "$(tool_path "vjdoc")"',
    'run_cmd "$(tool_path "vjpm")" --version',
    'run_cmd "$(tool_path "vjc")" --help',
    'run_cmd "$(tool_path "vjbuild")" --version',
    'run_cmd "$(tool_path "vjfmt")" --help',
    'run_cmd "$(tool_path "vjdoc")" --version',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-aux-tools-default-location:",
    "\t@python3 scripts/checks/release/check_release_aux_tools_default_location_policy.py",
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
    validate_text = (repo_root / "scripts/build/tooling/release_aux_tools_validate.sh").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing auxiliary-tool default-location release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing auxiliary-tool default-location contributing line: {line}")

    for label, lines in REQUIRED_BUILD_LINES:
        print(f"required_build={label}")
        if not _has_any_anchor(build_text, lines):
            failures.append(f"missing build.zig auxiliary-tool install anchor: {label}")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in validate_text:
            failures.append(f"missing release_aux_tools_validate.sh default-location line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile auxiliary-tool default-location line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
