#!/usr/bin/env python3
"""Keep the bundled vjpm local-source contract distinct from online registry claims."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
REQUIRED = {
    "Makefile": (
        "check-release-vjpm-interim-story:",
        "scripts/checks/release/check_release_vjpm_interim_story.py",
    ),
    "scripts/build/release/stage_manifest.sh": (
        "release_tools=(vj vjpm)",
    ),
    "src/package/vjpm.cpp": (
        "vjpm is bundled with the VJ release for local package and workspace installation.",
        "Online registry installation and third-party publishing are not supported yet.",
        "file://",
    ),
    "docs/features/package-manager.md": (
        "Legacy unversioned `vj.json` manifests",
        "A schema-marked v1 workspace root supports `vjpm install`",
        "remote registry installs are not supported",
    ),
    "docs/project/RELEASE.md": (
        "The next formal portable-release stage carries `bin/vj` and `bin/vjpm`",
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
    print("bundled vjpm local-source contract matches release, help, and package docs")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
