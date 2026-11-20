#!/usr/bin/env python3
"""
Lock the Stage 9 `vj --version` output to the declared release identity.

This check keeps the C++ CLI owner explicit: `include/vj/version.hpp` defines the
current release identity, `VERSION` mirrors it, `src/main.cpp` consumes that
source, and the built `vj` binary prints the same first-line identity through
`--version`. Every tag at HEAD must also match that identity.
"""

from __future__ import annotations

import os
from pathlib import Path
import re
import subprocess
import sys


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def extract_macro(text: str, name: str) -> str | None:
    match = re.search(rf'^#define\s+{re.escape(name)}\s+"([^"]+)"\s*$', text, re.MULTILINE)
    return match.group(1) if match else None


def identity_failures(
    version_file: str,
    version_header: str,
    current_tags: tuple[str, ...] | list[str] = (),
    binary_line: str | None = None,
) -> list[str]:
    tag = version_file.strip()
    version = extract_macro(version_header, "VJ_VERSION_STRING")
    release_tag = extract_macro(version_header, "VJ_RELEASE_TAG")
    cli_line = extract_macro(version_header, "VJ_CLI_VERSION_LINE")
    expected_cli_line = f"vjlanguage {tag}" if tag.startswith("v") else ""
    failures: list[str] = []

    if not tag.startswith("v") or not version or tag[1:] != version:
        failures.append("VERSION must match VJ_VERSION_STRING as v<version>")
    if release_tag != tag:
        failures.append("VJ_RELEASE_TAG must match VERSION")
    if cli_line != expected_cli_line:
        failures.append("VJ_CLI_VERSION_LINE must match VERSION")
    if any(current_tag != tag for current_tag in current_tags):
        failures.append("every tag at HEAD must match VERSION and VJ_RELEASE_TAG")
    if binary_line is not None and binary_line != expected_cli_line:
        failures.append("built CLI version must match VERSION and VJ_RELEASE_TAG")
    return failures


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    version_header = repo_root / "include/vj/version.hpp"
    version_file = repo_root / "VERSION"
    main_cpp = repo_root / "src/main.cpp"
    release_doc = repo_root / "docs/project/RELEASE.md"
    contributing_doc = repo_root / "docs/CONTRIBUTING.md"
    cli_binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"

    version_text = version_header.read_text(encoding="utf-8", errors="ignore")
    version_file_text = version_file.read_text(encoding="utf-8", errors="ignore")
    main_text = main_cpp.read_text(encoding="utf-8", errors="ignore")
    release_text = release_doc.read_text(encoding="utf-8", errors="ignore")
    contributing_text = contributing_doc.read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    tag_result = subprocess.run(
        ["git", "tag", "--points-at", "HEAD"],
        cwd=repo_root,
        capture_output=True,
        text=True,
        check=False,
    )
    print(f"tag_query_exit={tag_result.returncode}")
    if tag_result.returncode != 0:
        failures.append("could not determine tags at HEAD")
    current_tags = tuple(tag_result.stdout.splitlines()) if tag_result.returncode == 0 else ()

    required_main_lines = (
        '#include "vj/version.hpp"',
        'VJ_CLI_VERSION_LINE',
    )
    for line in required_main_lines:
        print(f"required_main={line}")
        if line not in main_text:
            failures.append(f"missing src/main.cpp CLI version owner line: {line}")

    required_release_lines = (
        "## CLI Version Identity",
        "The canonical Stage 9 CLI release identity lives in `include/vj/version.hpp`.",
        "The first line of `$VJ_ARTIFACT_ROOT/bin/vj --version` must match `VJ_CLI_VERSION_LINE`; `VERSION`, `VJ_VERSION_STRING`, and `VJ_RELEASE_TAG` must identify the same release, and a tag at `HEAD` must match it.",
        "`src/main.cpp` reads the CLI identity from that header.",
        "Run `make check-release-cli-version-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, or release-identity wording so the built CLI output stays tied to one C++ owner.",
    )
    for line in required_release_lines:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release CLI version-identity line: {line}")

    required_contributing_lines = (
        "- Run `make check-release-cli-version-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, or contributor-facing claims about the shipped CLI version identity.",
        "- Treat `docs/project/RELEASE.md#cli-version-identity` as the canonical owner for the current Stage 9 `vj --version` release identity; keep `VERSION`, `include/vj/version.hpp`, the built CLI first line, and any tag at `HEAD` synchronized instead of hardcoding version text in `src/main.cpp`.",
    )
    for line in required_contributing_lines:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing CLI version-identity line: {line}")

    binary_line = None
    if not cli_binary.exists():
        failures.append("missing built CLI for version-identity check: $VJ_ARTIFACT_ROOT/bin/vj")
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
            failures.append("built CLI failed `--version` during release-identity check")
        else:
            first_line = result.stdout.splitlines()[0] if result.stdout.splitlines() else ""
            print(f"binary_first_line={first_line}")
            binary_line = first_line

    failures.extend(identity_failures(version_file_text, version_text, current_tags, binary_line))

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
