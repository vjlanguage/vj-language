#!/usr/bin/env python3
"""Keep local package sources and the remote-registry boundary aligned."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
REQUIRED = {
    "Makefile": (
        "check-release-vjpm-source-contract:",
        "scripts/checks/release/check_release_vjpm_source_contract.py",
    ),
    "scripts/build/tooling/release_validate.sh": (
        '"check-release-vjpm-source-contract"',
    ),
    "src/package/vjpm.cpp": (
        'strncmp(registry_url, "file://", 7) != 0',
        "Online registry installation and third-party publishing are not supported yet.",
    ),
    "tests/package/test_vjpm.cpp": (
        "TEST(vjpm_install_cli_rejects_non_file_registry_env)",
        "TEST(vjpm_install_cli_honors_registry_env_for_focused_validation)",
    ),
    "docs/features/package-manager.md": (
        "Legacy unversioned `vj.json` manifests install packages staged under",
        "remote registry installs are not supported",
    ),
    "docs/project/RELEASE.md": (
        "the stage does",
        "not imply a public online registry",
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
    print("vjpm package source contract matches local and remote boundaries")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
