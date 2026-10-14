#!/usr/bin/env python3
"""
Lock the Stage 9 `vjpm` user-facing tool contract.

This focused checker keeps the current `vjpm` decision executable:
- `vjpm` is a dedicated auxiliary tool lane, not a shipped release-line binary
- `zig build vjpm` is the dedicated build lane for the tool itself
- the maintainer proof path remains direct execution of `$VJ_ARTIFACT_ROOT/bin/vjpm --version`
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_GA_LINES: tuple[str, ...] = (
    "- [x] `vjpm`",
    "- [x] Execution note (2026-07-02, dedicated `vjpm` auxiliary-tool contract closure):",
    "- `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect: `src/package/vjpm.cpp` already owns the dedicated package-manager auxiliary-tool entrypoint, but the GA gate still lacked one exact closure note tying that tool-specific build/proof lane back to the existing Stage 9 release/install contract.",
    "- `build.zig` continues to keep `vjpm` on its own dedicated `zig build vjpm` lane plus the opt-in `-Dinstall_aux_tools=true` maintainer install path, while `docs/project/RELEASE.md` and `docs/CONTRIBUTING.md` remain the canonical owner for the same tool-specific rule: `vjpm` is source/dev-install-only at Stage 9, excluded from shipped `release-*` bundles and the public install contract, and proven through direct-path execution of `$VJ_ARTIFACT_ROOT/bin/vjpm --version` instead of PATH or unpacked-release discovery.",
    "- Focused verification:",
    "- `zig build vjpm`",
    "- `$VJ_ARTIFACT_ROOT/bin/vjpm --version`",
    "- `make check-release-vjpm-tool-contract`",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Do not add `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, or the test runner to `install-vj-release`, any `release-*` wrapper, any published `vj-<version>-<target>` archive, or any target bundle root.",
    "Public install/discovery claims stop at the shipped `vj` or `vj.exe` bundle path; do not tell users to expect `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, or the test runner on PATH, inside unpacked target bundles, or inside any supported public install flow.",
    "The canonical discovery mechanism for that lane is direct execution by explicit path from the repository root (`$VJ_ARTIFACT_ROOT/bin/vjpm`, `$VJ_ARTIFACT_ROOT/bin/vjc`, `$VJ_ARTIFACT_ROOT/bin/vjbuild`, `$VJ_ARTIFACT_ROOT/bin/vjfmt`, and `$VJ_ARTIFACT_ROOT/bin/vjdoc`), not PATH mutation and not public bundle discovery.",
    "4. `$VJ_ARTIFACT_ROOT/bin/vjpm --version`.",
    "`vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, and the test runner all remain source/dev-install-only surfaces for this stage.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-vjpm-tool-contract` after editing `src/package/vjpm.cpp`, auxiliary-tool install/discovery docs, or contributor-facing claims about the dedicated Stage 9 `vjpm` tool contract.",
    "- Treat `zig build vjc`, `zig build vjbuild`, `zig build vjfmt`, `zig build vjpm`, `zig build doc`, and `zig build test-test-runner` as dedicated tool-only lanes. They may exercise their own owning tool entrypoints or implementation cores, but they must not be counted as release-line proof for shipped `vj` behavior.",
    "- Treat `docs/project/RELEASE.md#auxiliary-tool-default-install-location-and-discovery` as the canonical owner for the current Stage 9 auxiliary-tool default install/discovery rule: the opt-in maintainer lane installs `vjc`, `vjpm`, `vjbuild`, `vjfmt`, and `vjdoc` into `$VJ_ARTIFACT_ROOT/bin/`, and the canonical proof/discovery path is direct execution from that directory rather than PATH mutation or public bundle discovery.",
    "- Treat `docs/project/RELEASE.md#auxiliary-tool-public-install-contract` as the canonical owner for the current Stage 9 auxiliary-tool public install decision: no auxiliary tool is part of the supported public install contract, and the repo-backed `-Dinstall_aux_tools=true` / `make release-aux-tools-validate` lane remains maintainer/developer-only.",
)

REQUIRED_BUILD_LINES: tuple[tuple[str, tuple[str, ...]], ...] = (
    ('const vjpm_exe = b.addExecutable(.{',),
    (
        'if (install_aux_tools) b.installArtifact(vjpm_exe);',
        'if (install_aux_tools) b.getInstallStep().dependOn(&install_vjpm_artifact.step);',
    ),
    ('const vjpm_run_step = b.step("vjpm",',),
    ('const vjpm_run_cmd = b.addRunArtifact(vjpm_exe);',),
)

FORBIDDEN_BUILD_LINES: tuple[str, ...] = (
    'const release_vjpm_step = b.step("release-vjpm",',
    '.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, "vjpm" }),',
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
    ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")

    ga_lines = {line.strip() for line in ga_text.splitlines()}
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    if (
        "check-release-vjpm-tool-contract:" not in makefile_text
        or "\t@python3 scripts/checks/release/check_release_vjpm_tool_contract.py" not in makefile_text
    ):
        failures.append("missing Makefile target: check-release-vjpm-tool-contract")

    for line in REQUIRED_GA_LINES:
        print(f"required_ga={line}")
        if line not in ga_lines:
            failures.append(f"missing GA gate vjpm line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing release doc vjpm line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing contributing vjpm line: {line}")

    for line_group in REQUIRED_BUILD_LINES:
        if len(line_group) == 1:
            line = line_group[0]
            print(f"required_build={line}")
            if line not in build_text:
                failures.append(f"missing build.zig vjpm anchor: {line}")
        else:
            print("required_build=vjpm install anchor")
            if not any(alt in build_text for alt in line_group):
                failures.append("missing build.zig vjpm install anchor")

    for line in FORBIDDEN_BUILD_LINES:
        print(f"forbidden_build={line}")
        if line in build_text:
            failures.append(f"unexpected shipped-release vjpm artifact detected: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
