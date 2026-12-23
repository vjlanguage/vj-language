#!/usr/bin/env python3
"""Keep legacy staged paths and declared v1 workspace paths distinct."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
REQUIRED = {
    "Makefile": (
        "check-release-vjpm-local-path-source:",
        "scripts/checks/release/check_release_vjpm_local_path_source.py",
    ),
    "src/package/vjpm.cpp": (
        "Legacy unversioned manifests install from vj_packages/<name>",
        "A v1 workspace root can run install or install --frozen with declared members",
        "Workspace dependencies must point to listed members",
    ),
    "tests/package/test_vjpm.cpp": (
        "TEST(vjpm_install_cli_locks_workspace_members_and_path_edges)",
        "TEST(vjpm_install_cli_rejects_unlisted_and_mismatched_workspace_paths)",
        "TEST(vjpm_install_frozen_cli_rejects_workspace_version_path_and_edge_drift)",
    ),
    "docs/features/package-manager.md": (
        "## Local package sources",
        "Legacy unversioned `vj.json` manifests",
        "A schema-marked v1 workspace root supports `vjpm install`",
        "Standalone manifest path dependencies",
    ),
    "docs/project/RELEASE.md": (
        "`vjpm` currently supports staged and",
        "`file://` package sources plus declared local v1 workspaces",
    ),
}


def main() -> int:
    failures = []
    for name, snippets in REQUIRED.items():
        source = (ROOT / name).read_text(encoding="utf-8")
        for snippet in snippets:
            if snippet not in source:
                failures.append(f"{name}: missing {snippet!r}")
    if failures:
        print("\n".join(failures), file=sys.stderr)
        return 1
    print("vjpm local path contract matches legacy and workspace sources")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
