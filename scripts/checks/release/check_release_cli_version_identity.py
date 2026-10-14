#!/usr/bin/env python3
"""
Lock the Stage 9 `vj --version` output to the declared release identity.

This check keeps the C++ CLI owner explicit: `include/vj/version.hpp` defines the
current release identity, `src/main.cpp` and `src/repl/repl.cpp` must consume
that same source, and the built `vj` binary must print the same first-line
identity through `--version`.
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


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    version_header = repo_root / "include/vj/version.hpp"
    main_cpp = repo_root / "src/main.cpp"
    repl_cpp = repo_root / "src/repl/repl.cpp"
    release_doc = repo_root / "docs/project/RELEASE.md"
    contributing_doc = repo_root / "docs/CONTRIBUTING.md"
    cli_binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"

    version_text = version_header.read_text(encoding="utf-8", errors="ignore")
    main_text = main_cpp.read_text(encoding="utf-8", errors="ignore")
    repl_text = repl_cpp.read_text(encoding="utf-8", errors="ignore")
    release_text = release_doc.read_text(encoding="utf-8", errors="ignore")
    contributing_text = contributing_doc.read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    version_string = extract_macro(version_text, "VJ_VERSION_STRING")
    cli_line = extract_macro(version_text, "VJ_CLI_VERSION_LINE")
    release_tag = extract_macro(version_text, "VJ_RELEASE_TAG")

    if version_string != "1.0.0-beta.1":
        failures.append("include/vj/version.hpp must define VJ_VERSION_STRING as 1.0.0-beta.1")
    if cli_line != "vjlanguage v1.0.0-beta.1":
        failures.append("include/vj/version.hpp must define VJ_CLI_VERSION_LINE as vjlanguage v1.0.0-beta.1")
    if release_tag != "v1.0.0-beta.1":
        failures.append("include/vj/version.hpp must define VJ_RELEASE_TAG as v1.0.0-beta.1")

    required_main_lines = (
        '#include "vj/version.hpp"',
        'VJ_CLI_VERSION_LINE',
    )
    for line in required_main_lines:
        print(f"required_main={line}")
        if line not in main_text:
            failures.append(f"missing src/main.cpp CLI version owner line: {line}")

    required_repl_lines = (
        '#include "vj/version.hpp"',
        'printf(VJ_CLI_VERSION_LINE "\\n");',
        'printf("   ╚╝ ╚╝╚╝  ═╩═ ╩ ╩╝╚╝╚═╝╚═╝╩ ╩╚═╝╚═╝\\\\033[0m v%s\\n", VJ_VERSION_STRING);',
    )
    for line in required_repl_lines:
        print(f"required_repl={line}")
        if line not in repl_text:
            failures.append(f"missing src/repl/repl.cpp CLI version owner line: {line}")

    required_release_lines = (
        "## CLI Version Identity",
        "The canonical Stage 9 CLI release identity lives in `include/vj/version.hpp`.",
        "For the current release family, the first line of `$VJ_ARTIFACT_ROOT/bin/vj --version` must be exactly `vjlanguage v1.0.0-beta.1`.",
        "Run `make check-release-cli-version-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, or release-identity wording so the built CLI output stays tied to one C++ owner.",
    )
    for line in required_release_lines:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release CLI version-identity line: {line}")

    required_contributing_lines = (
        "- Run `make check-release-cli-version-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, or contributor-facing claims about the shipped CLI version identity.",
        "- Treat `docs/project/RELEASE.md#cli-version-identity` as the canonical owner for the current Stage 9 `vj --version` release identity, and keep the built CLI first line synchronized with `include/vj/version.hpp` instead of hardcoding version text in `src/main.cpp` or `src/repl/repl.cpp`.",
    )
    for line in required_contributing_lines:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing CLI version-identity line: {line}")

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
            if first_line != "vjlanguage v1.0.0-beta.1":
                failures.append(
                    f"built CLI first version line mismatch: expected 'vjlanguage v1.0.0-beta.1', got '{first_line}'"
                )

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
