#!/usr/bin/env python3
"""
Lock the Stage 9 auxiliary-tool version surface to the canonical release identity.
"""

from __future__ import annotations

import os
from pathlib import Path
import re
import subprocess
import sys


EXPECTED_TOOLS: tuple[tuple[str, str, str], ...] = (
    ("vjc", "src/tools/vjc.cpp", "vjc v1.0.0-beta.1"),
    ("vjbuild", "src/tools/vjbuild.cpp", "vjbuild v1.0.0-beta.1"),
    ("vjfmt", "src/tools/vjfmt.cpp", "vjfmt v1.0.0-beta.1"),
    ("vjpm", "src/package/vjpm.cpp", "vjpm v1.0.0-beta.1"),
    ("vjdoc", "src/docgen/docgen_main.cpp", "vjdoc v1.0.0-beta.1"),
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
    version_text = (repo_root / "include/vj/version.hpp").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    release_tag = extract_macro(version_text, "VJ_RELEASE_TAG")
    if release_tag != "v1.0.0-beta.1":
        failures.append("include/vj/version.hpp must define VJ_RELEASE_TAG as v1.0.0-beta.1")

    required_make_lines = (
        "check-release-aux-tool-version-identity:",
        "\t@$(VJ_BUILD) vjc vjbuild vjfmt vjpm vjdoc",
        "\t@python3 scripts/checks/release/check_release_aux_tool_version_identity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile aux-tool version-identity line: {line}")

    required_release_lines = (
        "## Auxiliary Tool Version Identity",
        "The current Stage 9 release identity for shipped and maintainer-built binaries stays on the same canonical owner: `include/vj/version.hpp`.",
        "For the current release family, `$VJ_ARTIFACT_ROOT/bin/vjc --version`, `$VJ_ARTIFACT_ROOT/bin/vjbuild --version`, `$VJ_ARTIFACT_ROOT/bin/vjfmt --version`, `$VJ_ARTIFACT_ROOT/bin/vjpm --version`, and `$VJ_ARTIFACT_ROOT/bin/vjdoc --version` must each print the same `v1.0.0-beta.1` release tag on their first line instead of carrying tool-local hardcoded version numbers.",
        "Run `make check-release-aux-tool-version-identity` after editing `include/vj/version.hpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, or release-identity wording so the maintainer-built auxiliary binaries stay synchronized with the current Stage 9 release identity.",
    )
    for line in required_release_lines:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release aux-tool version-identity line: {line}")

    required_contributing_lines = (
        "- Run `make check-release-aux-tool-version-identity` after editing `include/vj/version.hpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, or contributor-facing claims about auxiliary-tool release identity.",
        "- Treat `docs/project/RELEASE.md#auxiliary-tool-version-identity` as the canonical owner for the current Stage 9 auxiliary-tool binary version identity: `vjc`, `vjbuild`, `vjfmt`, `vjpm`, and `vjdoc` must consume `include/vj/version.hpp` and print the same current `VJ_RELEASE_TAG` on their first `--version` line instead of shipping tool-local hardcoded version strings.",
    )
    for line in required_contributing_lines:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing aux-tool version-identity line: {line}")

    for tool_name, relative_source, expected_first_line in EXPECTED_TOOLS:
        source_text = (repo_root / relative_source).read_text(encoding="utf-8", errors="ignore")
        for snippet in ('#include "vj/version.hpp"', "VJ_RELEASE_TAG"):
            print(f"required_source={tool_name}:{snippet}")
            if snippet not in source_text:
                failures.append(f"missing {relative_source} aux-tool version owner line: {snippet}")

        binary_path = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin" / tool_name
        if not binary_path.exists():
            failures.append(f"missing built auxiliary binary for version-identity check: {binary_path}")
            continue

        result = subprocess.run(
            [str(binary_path), "--version"],
            cwd=repo_root,
            capture_output=True,
            text=True,
            check=False,
        )
        print(f"{tool_name}_exit={result.returncode}")
        if result.returncode != 0:
            failures.append(f"{tool_name} failed `--version` during release-identity check")
            continue

        first_line = result.stdout.splitlines()[0] if result.stdout.splitlines() else ""
        print(f"{tool_name}_first_line={first_line}")
        if first_line != expected_first_line:
            failures.append(
                f"{tool_name} first version line mismatch: expected '{expected_first_line}', got '{first_line}'"
            )

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
