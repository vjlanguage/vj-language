#!/usr/bin/env python3
"""
Lock the Stage 9 auxiliary-tool public install contract.

This focused checker keeps the current decision explicit that no auxiliary tool
is part of the supported Stage 9 public install contract, even though some of
them remain available on the separate maintainer/developer install lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Auxiliary Tool Public Install Contract",
    "At Stage 9, no auxiliary tool is part of the supported public install contract.",
    "Public install/discovery claims stop at the shipped `vj` or `vj.exe` bundle path; do not tell users to expect `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, or the test runner on PATH, inside unpacked target bundles, or inside any supported public install flow.",
    "Those auxiliary tools remain maintainer/developer-only surfaces on the separate repo-backed install lane (`zig build -Dinstall_aux_tools=true` and `make release-aux-tools-validate`), which is not a public install contract and does not widen the supported Stage 9 user-facing install/discovery promise.",
    "If a future change promotes any auxiliary tool into the public install contract, close that tool's shipped-artifact, install-location, discovery, upgrade, uninstall, and verification rules in the same change before claiming public support.",
    "Run `make check-release-aux-tools-public-install-contract` after editing this section, `build.zig`, auxiliary-tool install/discovery docs, or the native release validation entrypoint so the Stage 9 public install contract stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-aux-tools-public-install-contract` after editing auxiliary-tool public install/discovery docs, `build.zig`, or the native release validation entrypoint.",
    "- Treat `docs/project/RELEASE.md#auxiliary-tool-public-install-contract` as the canonical owner for the current Stage 9 auxiliary-tool public install decision: no auxiliary tool is part of the supported public install contract, and the repo-backed `-Dinstall_aux_tools=true` / `make release-aux-tools-validate` lane remains maintainer/developer-only.",
)

REQUIRED_BUILD_LINES: tuple[object, ...] = (
    'b.option(bool, "install_aux_tools",',
    (
        '"Install opt-in vjpm/vjc/vjbuild/vjfmt/vjdoc tool binaries on default zig build") orelse false;',
        '"Install opt-in vjpm/vjc/vjbuild/vjfmt/vjdoc tool binaries on default zig build") orelse false,',
    ),
    'const install_vj_release_step = b.step("install-vj-release",',
)

REQUIRED_VALIDATION_SCRIPT_LINES: tuple[str, ...] = (
    '"check-release-aux-tools-public-install-contract"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-aux-tools-public-install-contract:",
    "\t@python3 scripts/checks/release/check_release_aux_tools_public_install_contract_policy.py",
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
            failures.append(f"missing auxiliary-tool public install release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing auxiliary-tool public install contributing line: {line}")

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if isinstance(line, tuple):
            found = any(option in build_text for option in line)
        else:
            found = line in build_text
        if not found:
            failures.append(f"missing auxiliary-tool public install anchor: {line}")

    for line in REQUIRED_VALIDATION_SCRIPT_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh auxiliary-tool public install line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile auxiliary-tool public install line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
