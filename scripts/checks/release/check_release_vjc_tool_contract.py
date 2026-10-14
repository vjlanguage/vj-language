#!/usr/bin/env python3
"""
Lock the Stage 9 `vjc` user-facing tool contract.

This focused checker keeps the current `vjc` decision executable:
- `vjc` is a dedicated auxiliary tool lane, not a shipped release-line binary
- `zig build vjc` is the dedicated build lane for the tool itself
- the maintainer proof path remains direct execution of `$VJ_ARTIFACT_ROOT/bin/vjc --help`
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_GA_LINES: tuple[str, ...] = (
    "- [x] `vjc`",
    "- [x] Execution note (2026-07-01, dedicated `vjc` auxiliary-tool contract closure):",
    "- `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the blocker was not another compiler/runtime defect: `vjc` already belongs to the dedicated auxiliary-tool lane rather than the shipped `install-vj-release` bundle, but the GA gate itself still lacked one exact closure note tying the tool-specific build/proof path back to the existing Stage 9 release/install contract.",
    "- `build.zig` continues to keep `vjc` on its own dedicated `zig build vjc` lane plus the opt-in `-Dinstall_aux_tools=true` maintainer install path, while `docs/project/RELEASE.md` and `docs/CONTRIBUTING.md` now serve as the canonical owner for the same tool-specific rule: `vjc` is source/dev-install-only at Stage 9, excluded from shipped `release-*` bundles and the public install contract, and proven through direct-path execution of `$VJ_ARTIFACT_ROOT/bin/vjc --help` instead of PATH or unpacked-release discovery.",
    "- Focused verification:",
    "- `zig build vjc`",
    "- `$VJ_ARTIFACT_ROOT/bin/vjc --help`",
    "- `make check-release-vjc-tool-contract`",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Do not add `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, or the test runner to `install-vj-release`, any `release-*` wrapper, any published `vj-<version>-<target>` archive, or any target bundle root.",
    "Public install/discovery claims stop at the shipped `vj` or `vj.exe` bundle path; do not tell users to expect `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, or the test runner on PATH, inside unpacked target bundles, or inside any supported public install flow.",
    "The canonical discovery mechanism for that lane is direct execution by explicit path from the repository root (`$VJ_ARTIFACT_ROOT/bin/vjpm`, `$VJ_ARTIFACT_ROOT/bin/vjc`, `$VJ_ARTIFACT_ROOT/bin/vjbuild`, `$VJ_ARTIFACT_ROOT/bin/vjfmt`, and `$VJ_ARTIFACT_ROOT/bin/vjdoc`), not PATH mutation and not public bundle discovery.",
    "5. `$VJ_ARTIFACT_ROOT/bin/vjc --help`.",
    "`vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, and the test runner all remain source/dev-install-only surfaces for this stage.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Treat `zig build vjc`, `zig build vjbuild`, `zig build vjfmt`, `zig build doc`, `zig build test-vjpm`, and `zig build test-test-runner` as dedicated tool/test-only lanes. They may exercise their own owning tool entrypoints or implementation cores, but they must not be counted as release-line proof for shipped `vj` behavior.",
    "- Treat `docs/project/RELEASE.md#auxiliary-tool-default-install-location-and-discovery` as the canonical owner for the current Stage 9 auxiliary-tool default install/discovery rule: the opt-in maintainer lane installs `vjc`, `vjpm`, `vjbuild`, `vjfmt`, and `vjdoc` into `$VJ_ARTIFACT_ROOT/bin/`, and the canonical proof/discovery path is direct execution from that directory rather than PATH mutation or public bundle discovery.",
    "- Treat `docs/project/RELEASE.md#auxiliary-tool-public-install-contract` as the canonical owner for the current Stage 9 auxiliary-tool public install decision: no auxiliary tool is part of the supported public install contract, and the repo-backed `-Dinstall_aux_tools=true` / `make release-aux-tools-validate` lane remains maintainer/developer-only.",
)

REQUIRED_BUILD_LINES: tuple[tuple[str, tuple[str, ...]], ...] = (
    'const vjc_exe = b.addExecutable(.{',
    (
        'if (install_aux_tools) b.installArtifact(vjc_exe);',
        'if (install_aux_tools) b.getInstallStep().dependOn(&install_vjc_artifact.step);',
    ),
    'const vjc_run_step = b.step("vjc",',
    'const vjc_run_cmd = b.addRunArtifact(vjc_exe);',
)

FORBIDDEN_BUILD_LINES: tuple[str, ...] = (
    'const release_vjc_step = b.step("release-vjc",',
    '.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, "vjc" }),',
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
        "check-release-vjc-tool-contract:" not in makefile_text
        or "\t@python3 scripts/checks/release/check_release_vjc_tool_contract.py" not in makefile_text
    ):
        failures.append("missing Makefile target: check-release-vjc-tool-contract")

    for line in REQUIRED_GA_LINES:
        print(f"required_ga={line}")
        if line not in ga_lines:
            failures.append(f"missing GA gate vjc line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing release doc vjc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing contributing vjc line: {line}")

    for line in REQUIRED_BUILD_LINES:
        if isinstance(line, tuple):
            label = "vjc install anchor"
            print(f"required_build={label}")
            if not any(alt in build_text for alt in line):
                failures.append("missing build.zig vjc anchor for vjc")
        else:
            print(f"required_build={line}")
            if line not in build_text:
                failures.append(f"missing build.zig vjc anchor: {line}")

    for line in FORBIDDEN_BUILD_LINES:
        print(f"forbidden_build={line}")
        if line in build_text:
            failures.append(f"unexpected shipped-release vjc artifact detected: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
