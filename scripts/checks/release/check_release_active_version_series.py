#!/usr/bin/env python3
"""
Lock the current Stage 9 active version series to one governance owner.

This focused checker keeps the public release line pinned to the explicit
`1.x` series owner in docs/project/RELEASE.md instead of letting docs or
code/build identity files drift toward a different public series by accident.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Active Version Series",
    "Use this block as the single release-governance owner for the current Stage 9 active version series.",
    "The active public version series is `1.x`, and the checked-in current release identity remains the prerelease `v1.0.0-beta.1`.",
    "For the current release line, follow-up prerelease promotions stay inside the `1.0.0` family (`v1.0.0-beta.N`, `v1.0.0-rc.N`, then `v1.0.0`) unless the release-owner docs, code/build identity files, and gate evidence are all updated together.",
    "Do not silently jump the active public version series to `2.x` or any other line in docs, binaries, release notes, branch naming, or artifact naming while this owner still declares `1.x`.",
    "Public release-governance docs should either quote this active version-series decision directly or link back to this section as the canonical owner for the current Stage 9 release line.",
    "Run `make check-release-active-version-series` after editing this section, `include/vj/version.hpp`, `VERSION`, or contributor-facing version-series wording so the current Stage 9 series stays explicit.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-active-version-series` after editing `docs/project/RELEASE.md`, `include/vj/version.hpp`, `VERSION`, or contributor-facing version-series wording.",
    "- Treat `docs/project/RELEASE.md#active-version-series` as the canonical owner for the current Stage 9 active version series: the public line stays on `1.x`, with `v1.0.0-beta.1` as the checked-in prerelease identity, until the release-owner docs, code/build identity files, and gate evidence all move together.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Decide the actual version series and make docs/build outputs consistent",
    "  - [x] the active public version series stays explicit as `1.x` across current source/build identity owners",
    "    - Progress (2026-08-23): the C++20-only public API migration is a breaking change, so the release owner now advances the active source/build identity to the `1.x` series rather than retaining the pre-migration `0.2.x` line.",
    "    - `docs/project/RELEASE.md` and `scripts/checks/release/check_release_active_version_series.py` now make `1.x` the canonical active series, with `v1.0.0-beta.1` as the checked-in prerelease identity; the current source, CLI, tools, and mirrors are synchronized on that decision.",
    "    - Focused verification `make check-release-active-version-series` now keeps the `1.x` public series, the checked-in `v1.0.0-beta.1` source/build identity, and this exact GA child aligned on one maintained proof lane.",
    "    - Focused verification `make check-release-active-version-series` passed on the current commit, which closes this child and leaves the next active child in document order as `build outputs and checked-in release identity mirrors stay on the same current `v1.0.0-beta.1` line`.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def extract_macro(text: str, name: str) -> str | None:
    match = re.search(rf'^#define\s+{re.escape(name)}\s+"?([^"\n]+)"?\s*$', text, re.MULTILINE)
    return match.group(1) if match else None


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    version_header_text = (repo_root / "include/vj/version.hpp").read_text(encoding="utf-8", errors="ignore")
    version_file_text = (repo_root / "VERSION").read_text(encoding="utf-8", errors="ignore").strip()
    stage9_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    required_make_lines = (
        "check-release-active-version-series:",
        "\t@python3 scripts/checks/release/check_release_active_version_series.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile active-version-series line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing active version-series owner line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing active version-series line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 active version-series line: {line}")

    major = extract_macro(version_header_text, "VJ_VERSION_MAJOR")
    minor = extract_macro(version_header_text, "VJ_VERSION_MINOR")
    patch = extract_macro(version_header_text, "VJ_VERSION_PATCH")
    prerelease = extract_macro(version_header_text, "VJ_VERSION_PRERELEASE")
    version_string = extract_macro(version_header_text, "VJ_VERSION_STRING")
    release_tag = extract_macro(version_header_text, "VJ_RELEASE_TAG")

    print("required_version_header=VJ_VERSION_MAJOR 1")
    if major != "1":
        failures.append("include/vj/version.hpp must define VJ_VERSION_MAJOR as 1 for the C++20 migration line")
    print("required_version_header=VJ_VERSION_MINOR 0")
    if minor != "0":
        failures.append("include/vj/version.hpp must define VJ_VERSION_MINOR as 0 for the 1.0.0 prerelease family")
    print("required_version_header=VJ_VERSION_PATCH 0")
    if patch != "0":
        failures.append("include/vj/version.hpp must keep VJ_VERSION_PATCH at 0 for the current 1.0.0 prerelease family")
    print("required_version_header=VJ_VERSION_PRERELEASE beta.1")
    if prerelease != "beta.1":
        failures.append("include/vj/version.hpp must define VJ_VERSION_PRERELEASE as beta.1 for the current checked-in line")
    print("required_version_header=VJ_VERSION_STRING 1.0.0-beta.1")
    if version_string != "1.0.0-beta.1":
        failures.append("include/vj/version.hpp must keep VJ_VERSION_STRING on the current 1.x prerelease line")
    print("required_version_header=VJ_RELEASE_TAG v1.0.0-beta.1")
    if release_tag != "v1.0.0-beta.1":
        failures.append("include/vj/version.hpp must keep VJ_RELEASE_TAG on the current 1.x prerelease line")

    print("required_version_file=v1.0.0-beta.1")
    if version_file_text != "v1.0.0-beta.1":
        failures.append("VERSION must keep the checked-in release tag on the active 1.x series")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
