#!/usr/bin/env python3
"""
Lock the Stage 9 auxiliary-tool distribution disposition.

This focused checker keeps the current decision explicit that intentionally
excluded auxiliary tools have no separate shipped artifact at Stage 9 and stay
on source/dev-install-only lanes until a fuller release contract is added.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Auxiliary Tool Stage 9 Distribution Decision",
    "At Stage 9, none of the intentionally excluded auxiliary tools currently qualifies for a separate shipped artifact.",
    "`vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, and the test runner all remain source/dev-install-only surfaces for this stage.",
    "The only supported Stage 9 proof lane for those tools is the repo-backed maintainer/developer install flow documented above (`zig build -Dinstall_aux_tools=true` and the dedicated dev/test build steps); do not present any of those tools as downloadable target-specific release archives, installer payloads, standalone checksum-manifest entries, or public unpack-and-run bundle roots yet.",
    "If any auxiliary tool later needs a separate shipped artifact, add its target matrix, artifact naming/layout, checksum scope, smoke commands, and install/upgrade contract in the same change before claiming public distribution.",
    "Run `make check-release-aux-tools-stage9-disposition` after editing this section, release/install docs, or contributor-facing claims about separate auxiliary-tool distribution so the Stage 9 no-separate-artifact decision stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-aux-tools-stage9-disposition` after editing auxiliary-tool distribution docs, release/install claims, or contributor-facing statements about separate auxiliary-tool artifacts.",
    "- Treat `docs/project/RELEASE.md#auxiliary-tool-stage-9-distribution-decision` as the canonical owner for the current Stage 9 public-distribution decision: `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, and the test runner have no separate shipped artifact yet and remain source/dev-install-only until a future change also adds target matrix, artifact naming/layout, checksum scope, smoke commands, and install/upgrade rules for that tool.",
)

REQUIRED_BUILD_LINES: tuple[object, ...] = (
    'b.option(bool, "install_aux_tools",',
    (
        '"Install opt-in vjpm/vjc/vjbuild/vjfmt/vjdoc tool binaries on default zig build") orelse false;',
        '"Install opt-in vjpm/vjc/vjbuild/vjfmt/vjdoc tool binaries on default zig build") orelse false,',
    ),
    'const install_vj_release_step = b.step("install-vj-release",',
)

FORBIDDEN_BUILD_LINES: tuple[str, ...] = (
    'const release_vjpm_step = b.step("release-vjpm",',
    'const release_vjc_step = b.step("release-vjc",',
    'const release_vjbuild_step = b.step("release-vjbuild",',
    'const release_vjfmt_step = b.step("release-vjfmt",',
    'const release_vjdoc_step = b.step("release-vjdoc",',
    'const release_test_runner_step = b.step("release-test-runner",',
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
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    if (
        "check-release-aux-tools-stage9-disposition:" not in makefile_text
        or "\t@python3 scripts/checks/release/check_release_aux_tools_stage9_disposition.py" not in makefile_text
    ):
        failures.append("missing Makefile target: check-release-aux-tools-stage9-disposition")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing auxiliary-tool Stage 9 disposition doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing contributing auxiliary-tool disposition line: {line}")

    for line in REQUIRED_BUILD_LINES:
        print(f"required_build={line}")
        if isinstance(line, tuple):
            found = any(option in build_text for option in line)
        else:
            found = line in build_text
        if not found:
            failures.append(f"missing aux-tool disposition anchor: {line}")

    for line in FORBIDDEN_BUILD_LINES:
        print(f"forbidden_build={line}")
        if line in build_text:
            failures.append(f"unexpected separate auxiliary-tool release step detected: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
