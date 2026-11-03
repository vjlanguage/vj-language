#!/usr/bin/env python3
"""
Lock the Stage 9 version sync chain from the canonical header source through
the built CLI, audited mirrors, and release publication naming surfaces.
"""

from __future__ import annotations

import os
from pathlib import Path
import re
import subprocess
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Version Sync Flow",
    "Use this block as the single release-governance owner for how the current Stage 9 release identity propagates from the canonical source into binaries, docs, tags, and published artifacts.",
    "1. Update `include/vj/version.hpp` first: `VJ_VERSION_STRING`, `VJ_RELEASE_TAG`, and `VJ_CLI_VERSION_LINE` are the source values that every downstream surface must follow.",
    "2. Re-sync the compiled binary surfaces in the same change: `src/main.cpp` and `src/repl/repl.cpp` must keep consuming `vj/version.hpp`, and `$VJ_ARTIFACT_ROOT/bin/vj --version` must emit the same first-line identity as `VJ_CLI_VERSION_LINE`.",
    "3. Re-sync the audited checked-in mirrors in the same change: `VERSION` must equal `VJ_RELEASE_TAG`, `CHANGELOG.md` must carry the matching current release heading, and `VERSION-NOTES.md` must name that same release identity at the top of the file.",
    "4. Re-sync the tag and publication surfaces in the same change: the release branch name, annotated git tag, GitHub release target, and published `vj-<version>-<target>` archive names must all reuse that same `<release-identity>` string instead of inventing a parallel manual tag.",
    "5. Do not update changelog, release notes, branch/tag examples, archive names, or checksum-publication examples from an ad-hoc string that bypasses `include/vj/version.hpp`; if the source identity changes, every downstream mirror and publication surface above must move together in that same change.",
    "Run `make check-release-version-sync` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `VERSION`, `CHANGELOG.md`, `VERSION-NOTES.md`, or release-procedure wording about branch/tag/archive naming so the Stage 9 version-sync chain stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-version-sync` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `VERSION`, `CHANGELOG.md`, `VERSION-NOTES.md`, or contributor-facing claims about branch/tag/archive naming for the current release identity.",
    "- Treat `docs/project/RELEASE.md#canonical-version-sync-flow` as the canonical owner for the current Stage 9 version-sync chain: `include/vj/version.hpp` changes first, the built CLI plus `VERSION`/`CHANGELOG.md`/`VERSION-NOTES.md` mirror it in the same change, and release branch/tag/archive naming must reuse that same release identity instead of inventing a parallel string.",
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
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    version_header_text = (repo_root / "include/vj/version.hpp").read_text(encoding="utf-8", errors="ignore")
    main_cpp_text = (repo_root / "src/main.cpp").read_text(encoding="utf-8", errors="ignore")
    version_file_text = (repo_root / "VERSION").read_text(encoding="utf-8", errors="ignore").strip()
    changelog_text = (repo_root / "CHANGELOG.md").read_text(encoding="utf-8", errors="ignore")
    version_notes_text = (repo_root / "VERSION-NOTES.md").read_text(encoding="utf-8", errors="ignore")
    cli_binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release version-sync line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing version-sync line: {line}")

    if "check-release-version-sync:" not in makefile_text or "\t@python3 scripts/checks/release/check_release_version_sync_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-version-sync")

    version_string = extract_macro(version_header_text, "VJ_VERSION_STRING")
    release_tag = extract_macro(version_header_text, "VJ_RELEASE_TAG")
    cli_line = extract_macro(version_header_text, "VJ_CLI_VERSION_LINE")

    print(f"version_string={version_string}")
    print(f"release_tag={release_tag}")
    print(f"cli_line={cli_line}")

    # The header is the canonical source; check its macros agree with each
    # other instead of pinning one release literal here.
    numeric = [
        re.search(rf"^#define\s+VJ_VERSION_{part}\s+(\d+)\s*$", version_header_text, re.MULTILINE)
        for part in ("MAJOR", "MINOR", "PATCH")
    ]
    prerelease = extract_macro(version_header_text, "VJ_VERSION_PRERELEASE")
    if any(match is None for match in numeric):
        failures.append("include/vj/version.hpp must define numeric VJ_VERSION_MAJOR/MINOR/PATCH")
    else:
        expected_string = ".".join(match.group(1) for match in numeric)
        if prerelease:
            expected_string += f"-{prerelease}"
        if version_string != expected_string:
            failures.append(f"VJ_VERSION_STRING must be {expected_string} from the numeric and prerelease macros")
    if release_tag != f"v{version_string}":
        failures.append("VJ_RELEASE_TAG must be 'v' followed by VJ_VERSION_STRING")
    if cli_line != f"vjlanguage {release_tag}":
        failures.append("VJ_CLI_VERSION_LINE must be 'vjlanguage ' followed by VJ_RELEASE_TAG")

    required_main_lines = ('#include "vj/version.hpp"', "VJ_CLI_VERSION_LINE")
    for line in required_main_lines:
        print(f"required_main={line}")
        if line not in main_cpp_text:
            failures.append(f"missing src/main.cpp version-sync line: {line}")

    if version_file_text != release_tag:
        failures.append("VERSION must stay synchronized with VJ_RELEASE_TAG")

    required_changelog_heading = f"## [{release_tag}] - "
    print(f"required_changelog_heading={required_changelog_heading}")
    first_release_heading = next((line for line in changelog_text.splitlines() if line.startswith("## [")), "")
    if not re.fullmatch(rf"{re.escape(required_changelog_heading)}\d{{4}}-\d{{2}}-\d{{2}}", first_release_heading):
        failures.append("CHANGELOG.md current release heading must stay synchronized with VJ_RELEASE_TAG")

    required_version_notes_heading = f"# Version Notes: {release_tag}"
    required_version_notes_tag = f"- Release tag: `{release_tag}`"
    required_version_notes_stem = f"- Release identity stem: `vj-{release_tag}-<target>`"
    for line in (
        required_version_notes_heading,
        required_version_notes_tag,
        required_version_notes_stem,
    ):
        print(f"required_version_notes={line}")
        if line not in version_notes_text:
            failures.append(f"missing VERSION-NOTES synchronized release-identity line: {line}")

    required_release_example_lines = (
        "git checkout -b release/<release-identity>",
        "git tag -a <release-identity> -m \"Release <release-identity>\"",
        "gh release create <release-identity> \\",
        "  release/vj-<release-identity>-linux-x86_64.tar.gz \\",
        "  release/vj-<release-identity>-linux-aarch64.tar.gz \\",
    )
    for line in required_release_example_lines:
        print(f"required_release_example={line}")
        if line not in release_text:
            failures.append(f"missing release sync example line: {line}")

    if not cli_binary.exists():
        failures.append("missing built CLI for version-sync check: $VJ_ARTIFACT_ROOT/bin/vj")
    else:
        result = subprocess.run(
            [str(cli_binary), "--version"],
            cwd=repo_root,
            capture_output=True,
            text=True,
            check=False,
        )
        print(f"binary_exit={result.returncode}")
        if result.returncode != 0:
            failures.append("built CLI failed `--version` during release version-sync check")
        else:
            first_line = result.stdout.splitlines()[0] if result.stdout.splitlines() else ""
            print(f"binary_first_line={first_line}")
            if first_line != cli_line:
                failures.append(
                    f"built CLI first version line mismatch: expected '{cli_line}', got '{first_line}'"
                )

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
