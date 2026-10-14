#!/usr/bin/env python3
"""
Lock the Stage 9 current-version owner to one canonical source plus audited mirrors.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Version Source Set",
    "Use this block as the single release-governance owner for where the current Stage 9 version values come from.",
    "- `include/vj/version.hpp` is the canonical compiled source for the current release family: `VJ_VERSION_MAJOR`, `VJ_VERSION_MINOR`, `VJ_VERSION_PATCH`, `VJ_VERSION_PRERELEASE`, `VJ_VERSION_STRING`, `VJ_RELEASE_TAG`, and `VJ_CLI_VERSION_LINE`.",
    "- `VERSION` is the audited checked-in mirror for the exact current release tag string that release bundles and release-prep commands surface at the repository root.",
    "- `CHANGELOG.md` and `VERSION-NOTES.md` are the audited checked-in mirrors for the same current release identity on the active release-notes lane.",
    "- `docs/project/RELEASE.md` and `docs/project/VERSIONING.md` may explain policy, rules, and examples, but they are not independent current-version owners and must not hardcode a competing checked-in release identity.",
    "- If the current release identity changes, update the canonical source and every audited mirror in the same change instead of introducing a second hardcoded current-version source in `build.zig`, `src/main.cpp`, `src/repl/repl.cpp`, docs, or release scripts.",
    "Run `make check-release-version-sources` after editing `include/vj/version.hpp`, `VERSION`, `CHANGELOG.md`, `VERSION-NOTES.md`, or contributor-facing claims about where the current Stage 9 version values come from.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-version-sources` after editing `include/vj/version.hpp`, `VERSION`, `CHANGELOG.md`, `VERSION-NOTES.md`, or contributor-facing claims about where the current Stage 9 version values come from.",
    "- Treat `docs/project/RELEASE.md#canonical-version-source-set` as the canonical owner for the current Stage 9 version-source set: `include/vj/version.hpp` is the compiled source, while `VERSION`, `CHANGELOG.md`, and `VERSION-NOTES.md` are audited mirrors of that same checked-in release identity.",
)

REQUIRED_VERSIONING_LINES: tuple[str, ...] = (
    "The current checked-in Stage 9 release identity is not owned by this file.",
    "Treat `docs/project/RELEASE.md#canonical-version-source-set` as the canonical owner for the live version-source set, and treat the examples below as illustrative policy examples rather than the current checked-in release value.",
)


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
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    versioning_text = (repo_root / "docs/project/VERSIONING.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    version_header_text = (repo_root / "include/vj/version.hpp").read_text(encoding="utf-8", errors="ignore")
    version_file_text = (repo_root / "VERSION").read_text(encoding="utf-8", errors="ignore").strip()
    changelog_text = (repo_root / "CHANGELOG.md").read_text(encoding="utf-8", errors="ignore")
    version_notes_text = (repo_root / "VERSION-NOTES.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release version-source line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing version-source line: {line}")

    for line in REQUIRED_VERSIONING_LINES:
        print(f"required_versioning={line}")
        if line not in versioning_text:
            failures.append(f"missing VERSIONING version-source line: {line}")

    if "check-release-version-sources:" not in makefile_text or "\t@python3 scripts/checks/release/check_release_version_source_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-version-sources")

    version_string = extract_macro(version_header_text, "VJ_VERSION_STRING")
    release_tag = extract_macro(version_header_text, "VJ_RELEASE_TAG")
    cli_line = extract_macro(version_header_text, "VJ_CLI_VERSION_LINE")

    print(f"version_string={version_string}")
    print(f"release_tag={release_tag}")
    print(f"cli_line={cli_line}")

    if not version_string:
        failures.append("include/vj/version.hpp must define VJ_VERSION_STRING for the canonical compiled source")
    if not release_tag:
        failures.append("include/vj/version.hpp must define VJ_RELEASE_TAG for the canonical compiled source")
    if not cli_line:
        failures.append("include/vj/version.hpp must define VJ_CLI_VERSION_LINE for the canonical compiled source")

    if not version_file_text:
        failures.append("VERSION must exist and carry the audited release tag mirror")
    if "## [" not in changelog_text:
        failures.append("CHANGELOG.md must exist and carry an audited release heading")
    if "# Version Notes:" not in version_notes_text:
        failures.append("VERSION-NOTES.md must exist and carry the audited release-notes heading")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
