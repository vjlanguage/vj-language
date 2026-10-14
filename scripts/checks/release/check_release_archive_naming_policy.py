#!/usr/bin/env python3
"""
Lock the shipped release archive and bundle naming contract.

This focused Stage 9 checker keeps release publication naming honest by
verifying that the docs use one canonical `<project>-<version>-<target>` stem
for staged archives, uploaded release assets, checksum examples, and bundle
root naming.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Release Archive And Bundle Naming",
    "Each published release asset must package exactly one target-specific bundle for one shipped `release-*` artifact.",
    "The canonical published release identity is `vj-<version>-<target>`, where `<version>` is the exact release tag string such as `v0.2.0` or `v0.2.0-rc.1`, and `<target>` is one of `linux-x86_64`, `linux-aarch64`, `windows-x86_64`, `macos-x86_64`, or `macos-aarch64`.",
    "Non-Windows published release assets must use `<release-identity>.tar.gz`.",
    "The Windows published release asset must use `<release-identity>.zip`.",
    "The archive root directory inside each published release asset must be the same `<release-identity>/` directory.",
    "When staging local release assets before upload, place them at `release/<release-identity>.<ext>` so the staged filename matches the published GitHub release asset name exactly.",
    "Run `make check-release-archive-naming` after editing this section, release-upload examples, checksum examples, or bundle-publication assumptions so shipped archive naming stays locked to one contract.",
    'release_id="vj-${{ github.ref_name }}-${{ matrix.target }}"',
    'release/vj-${{ github.ref_name }}-${{ matrix.target }}*',
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-archive-naming` after editing release archive naming docs, release-upload examples, checksum examples, or bundle-publication assumptions.",
    "- Treat `docs/project/RELEASE.md#release-archive-and-bundle-naming` as the canonical owner for published `vj-<version>-<target>` archive stems, archive extensions, and bundle-root naming.",
)

FORBIDDEN_RELEASE_LINES: tuple[str, ...] = (
    "release/vj-linux-x86_64.tar.gz",
    "release/vj-macos-x86_64.tar.gz",
    "release/vj-macos-aarch64.tar.gz",
    "release/vj-windows-x86_64.zip",
    "vj-${{ matrix.target }}.tar.gz",
    "vj-x86_64-linux/vj-x86_64-linux.tar.gz",
    "vj-x86_64-macos/vj-x86_64-macos.tar.gz",
    "vj-aarch64-macos/vj-aarch64-macos.tar.gz",
    "vj-x86_64-windows/vj-x86_64-windows.tar.gz",
    "abc123... vj-x86_64-linux.tar.gz",
    "def456... vj-x86_64-macos.tar.gz",
    "ghi789... vj-aarch64-macos.tar.gz",
    "jkl012... vj-x86_64-windows.zip",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile = repo_root / "Makefile"
    release_doc = repo_root / "docs/project/RELEASE.md"
    contributing_doc = repo_root / "docs/CONTRIBUTING.md"
    version = (repo_root / "VERSION").read_text(encoding="utf-8", errors="ignore").strip()

    makefile_text = makefile.read_text(encoding="utf-8", errors="ignore")
    release_text = release_doc.read_text(encoding="utf-8", errors="ignore")
    contributing_text = contributing_doc.read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_line = "check-release-archive-naming:"
    print(f"required_make={required_make_line}")
    if required_make_line not in makefile_text or "\t@python3 scripts/checks/release/check_release_archive_naming_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-archive-naming")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release archive-naming line: {line}")

    dynamic_release_lines = (
        f"release/vj-{version}-linux-x86_64.tar.gz",
        f"release/vj-{version}-linux-aarch64.tar.gz",
        f"release/vj-{version}-macos-x86_64.tar.gz",
        f"release/vj-{version}-macos-aarch64.tar.gz",
        f"release/vj-{version}-windows-x86_64.zip",
        f"abc123... vj-{version}-linux-x86_64.tar.gz",
        f"def456... vj-{version}-linux-aarch64.tar.gz",
        f"ghi789... vj-{version}-macos-x86_64.tar.gz",
        f"jkl012... vj-{version}-macos-aarch64.tar.gz",
        f"mno345... vj-{version}-windows-x86_64.zip",
    )

    for line in dynamic_release_lines:
        print(f"required_release_dynamic={line}")
        if line not in release_text:
            failures.append(f"missing release archive-naming line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing archive-naming line: {line}")

    for line in FORBIDDEN_RELEASE_LINES:
        print(f"forbidden_release={line}")
        if line in release_text:
            failures.append(f"stale release archive naming still present: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
