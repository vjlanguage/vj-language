#!/usr/bin/env python3
"""
Lock the published release bundle-root layout contract.

This focused Stage 9 checker keeps the target-specific bundle shape honest by
verifying that the docs define one canonical split between bundle-root files,
the `bin/` executable path, the bundled `docs/` subtree, and the release-level
checksum companion that stays outside each per-target bundle.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "### Release Artifact Layout",
    "Every published `<release-identity>/` bundle root must expose the same public paths: `bin/`, `lib/`, `stdlib/`, `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md`.",
    "The shipped `vj` executable lives only under `bin/`; it must not be duplicated at the bundle root, hidden under an extra target-named subdirectory, or wrapped in a second nested archive root.",
    "The bundled `docs/` directory is the only public documentation subtree inside each target-specific archive.",
    "`SHA256SUMS` is a release-publication companion file that lives beside the published `vj-<version>-<target>.<ext>` assets, not inside every target-specific bundle root.",
    "The required shipped executable is `vj` on Unix-like targets and `vj.exe` on Windows targets.",
    "| `bin/vj` (or `bin/vj.exe`) | Required shipped executable path inside the target-specific bundle |",
    "| `docs/` | Required bundled documentation subtree; do not create parallel target-specific doc roots elsewhere in the archive |",
    "| `CHANGELOG.md` | Required release-line changelog copy at the bundle root |",
    "| `VERSION` | Required exact release version string at the bundle root |",
    "| `VERSION-NOTES.md` | Required release-specific notes at the bundle root, including supported targets and explicit exclusions |",
    "| `SHA256SUMS` | Publish beside the archived release assets as a release-level companion; do not duplicate it inside every target-specific bundle root |",
    "run: zig build -Doptimize=ReleaseFast -Drelease_subpath=${{ matrix.target }} -Dtarget=${{ matrix.zig_target }} install-vj-release",
    'mkdir -p "release/${release_id}/bin" "release/${release_id}/docs"',
    'cp zig-out/${{ matrix.target }}/bin/* "release/${release_id}/bin/"',
    'rsync -a --exclude=plan/evidence/ docs/ "release/${release_id}/docs/"',
    'cp CHANGELOG.md "release/${release_id}/CHANGELOG.md"',
    'cp VERSION "release/${release_id}/VERSION"',
    'cp VERSION-NOTES.md "release/${release_id}/VERSION-NOTES.md"',
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-bundle-layout` after editing release bundle-root docs, release packaging examples, or bundle-content assumptions.",
    "- Treat `docs/project/RELEASE.md#release-artifact-layout` as the canonical owner for which files must live at the published bundle root versus inside `bin/` and `docs/`.",
)

FORBIDDEN_RELEASE_LINES: tuple[str, ...] = (
    "| `bin/` | Shipped executables such as `vj` and any intentionally included companion tools |",
    "| `SHA256SUMS` | Checksum manifest for every release archive and shipped binary |",
    "cp $VJ_ARTIFACT_ROOT/bin/vj* \"release/${release_id}/bin/\"",
    "            target: x86_64-linux",
    "            target: x86_64-macos",
    "            target: aarch64-macos",
    "            target: x86_64-windows",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_line = "check-release-bundle-layout:"
    print(f"required_make={required_make_line}")
    if required_make_line not in makefile_text or "\t@python3 scripts/checks/release/check_release_bundle_layout_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-bundle-layout")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release bundle-layout line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing bundle-layout line: {line}")

    for line in FORBIDDEN_RELEASE_LINES:
        print(f"forbidden_release={line}")
        if line in release_text:
            failures.append(f"stale release bundle-layout line still present: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
