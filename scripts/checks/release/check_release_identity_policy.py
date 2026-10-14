#!/usr/bin/env python3
"""
Lock the Stage 9 release identity across tag, changelog, metadata files, and
published artifact naming.

This focused checker keeps the current release identity tied to one owner:
`include/vj/version.hpp` defines the exact current tag/version, while
`CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, and release-publication naming
must all agree with that same identity.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def extract_macro(text: str, name: str) -> str | None:
    match = re.search(rf'^#define\s+{re.escape(name)}\s+"([^"]+)"\s*$', text, re.MULTILINE)
    return match.group(1) if match else None


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile = repo_root / "Makefile"
    version_header = repo_root / "include/vj/version.hpp"
    changelog = repo_root / "CHANGELOG.md"
    version_file = repo_root / "VERSION"
    version_notes = repo_root / "VERSION-NOTES.md"
    release_doc = repo_root / "docs/project/RELEASE.md"
    contributing_doc = repo_root / "docs/CONTRIBUTING.md"

    makefile_text = makefile.read_text(encoding="utf-8", errors="ignore")
    version_text = version_header.read_text(encoding="utf-8", errors="ignore")
    changelog_text = changelog.read_text(encoding="utf-8", errors="ignore")
    version_file_text = version_file.read_text(encoding="utf-8", errors="ignore").strip()
    version_notes_text = version_notes.read_text(encoding="utf-8", errors="ignore")
    release_text = release_doc.read_text(encoding="utf-8", errors="ignore")
    contributing_text = contributing_doc.read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_line = "check-release-identity:"
    print(f"required_make={required_make_line}")
    if required_make_line not in makefile_text or "\t@python3 scripts/checks/release/check_release_identity_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-identity")

    version_string = extract_macro(version_text, "VJ_VERSION_STRING")
    release_tag = extract_macro(version_text, "VJ_RELEASE_TAG")
    cli_line = extract_macro(version_text, "VJ_CLI_VERSION_LINE")

    if version_string != "1.0.0-beta.1":
        failures.append("include/vj/version.hpp must define VJ_VERSION_STRING as 1.0.0-beta.1")
    if release_tag != "v1.0.0-beta.1":
        failures.append("include/vj/version.hpp must define VJ_RELEASE_TAG as v1.0.0-beta.1")
    if cli_line != "vjlanguage v1.0.0-beta.1":
        failures.append("include/vj/version.hpp must define VJ_CLI_VERSION_LINE as vjlanguage v1.0.0-beta.1")

    print("required_changelog=## [v1.0.0-beta.1] - 2026-08-23")
    if "## [v1.0.0-beta.1] - 2026-08-23" not in changelog_text:
        failures.append("CHANGELOG.md must carry the current release heading `## [v1.0.0-beta.1] - 2026-08-23`")
    print(f"required_version_file={version_file_text}")
    if version_file_text != "v1.0.0-beta.1":
        failures.append("VERSION must contain exactly v1.0.0-beta.1")

    required_version_notes_lines = (
        "# Version Notes: v1.0.0-beta.1",
        "- Release tag: `v1.0.0-beta.1`",
        "- Release identity stem: `vj-v1.0.0-beta.1-<target>`",
    )
    for line in required_version_notes_lines:
        print(f"required_version_notes={line}")
        if line not in version_notes_text:
            failures.append(f"missing VERSION-NOTES.md release-identity line: {line}")

    required_release_lines = (
        "## Release Identity Consistency",
        "The current Stage 9 release identity is `v1.0.0-beta.1`.",
        "Treat `include/vj/version.hpp` as the canonical owner for the exact current release tag string, version string, and CLI version line.",
        "`CHANGELOG.md` must carry the matching current release heading `## [v1.0.0-beta.1] - 2026-08-23` instead of leaving that identity only under `Unreleased`.",
        "`VERSION` must contain exactly `v1.0.0-beta.1`, and `VERSION-NOTES.md` must name that same release identity at the top of the file.",
        "Published artifact naming must reuse that same release tag through the canonical `vj-<version>-<target>` identity, so `v1.0.0-beta.1` maps to staged or uploaded assets like `vj-v1.0.0-beta.1-macos-aarch64.tar.gz`.",
        "Run `make check-release-identity` after editing `include/vj/version.hpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, or release-identity wording so tag/changelog/artifact naming stay on one owner contract.",
    )
    for line in required_release_lines:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release identity-consistency line: {line}")

    required_contributing_lines = (
        "- Run `make check-release-identity` after editing `include/vj/version.hpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, or contributor-facing claims about the current release identity.",
        "- Treat `docs/project/RELEASE.md#release-identity-consistency` as the canonical owner for keeping the current Stage 9 tag string, changelog heading, `VERSION`, `VERSION-NOTES.md`, and published `vj-<version>-<target>` artifact naming on the same release identity.",
    )
    for line in required_contributing_lines:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing release-identity line: {line}")

    if "v2.0.0-cpp20" in changelog_text or "v2.0.0-cpp20" in version_notes_text or "v2.0.0-cpp20" in release_text:
        failures.append("stale unrelated release tag `v2.0.0-cpp20` must not appear in current release-identity owner files")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
