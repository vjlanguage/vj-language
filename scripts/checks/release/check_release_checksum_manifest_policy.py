#!/usr/bin/env python3
"""
Lock the published release checksum-manifest contract.

This focused Stage 9 checker keeps `SHA256SUMS` ownership honest by verifying
that the docs define one canonical manifest filename and one exact published
asset scope for release checksum publication, that verification covers only the
published archives rather than unpacked bundle payloads, plus the exact
pre-upload generation and verification commands maintainers must run.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Checksums",
    "The canonical published checksum manifest filename is `SHA256SUMS`.",
    "Publish exactly one `SHA256SUMS` file beside the staged or uploaded `vj-<version>-<target>.<ext>` release assets for that release version; do not rename it per target, per platform, or per archive extension.",
    "`SHA256SUMS` covers only the published target-specific archives that belong to that release publication set: `vj-<version>-<target>.tar.gz` for non-Windows targets and `vj-<version>-<target>.zip` for Windows.",
    "Do not add unpacked `<release-identity>/` bundle contents, standalone `CHANGELOG.md` / `VERSION` / `VERSION-NOTES.md` files, unpublished staging helpers, or auxiliary-tool binaries to the published `SHA256SUMS` contract for this item.",
    "Run `make check-release-checksum-manifest` after editing this section, release-upload checksum examples, or published-asset-scope assumptions so the `SHA256SUMS` owner contract stays locked to the real shipped archive set.",
    "Before upload, run the checksum generation and verification commands only against the canonical staged release asset set in `release/`: the four non-Windows `vj-<version>-<target>.tar.gz` archives plus the one Windows `vj-<version>-<target>.zip` archive that will be published for that release.",
    "For this Stage 9 checksum contract, verification covers only those published archives named in `SHA256SUMS`.",
    "Do not treat unpacked `<release-identity>/` bundle payload verification as part of `shasum -a 256 -c SHA256SUMS`; if maintainers inspect extracted bundle contents locally, that is a separate spot check outside the published checksum-manifest contract for this item.",
    "RELEASE_VERSION=<release-identity>",
    '  "vj-${RELEASE_VERSION}-linux-x86_64.tar.gz" \\',
    '  "vj-${RELEASE_VERSION}-linux-aarch64.tar.gz" \\',
    '  "vj-${RELEASE_VERSION}-macos-x86_64.tar.gz" \\',
    '  "vj-${RELEASE_VERSION}-macos-aarch64.tar.gz" \\',
    '  "vj-${RELEASE_VERSION}-windows-x86_64.zip" > SHA256SUMS',
    "shasum -a 256 -c SHA256SUMS",
    "release/SHA256SUMS \\",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-checksum-manifest` after editing release checksum docs, checksum upload examples, published-asset-scope assumptions, or checksum verification-scope wording.",
    "- Treat `docs/project/RELEASE.md#checksums` as the canonical owner for the `SHA256SUMS` manifest filename, the exact published release assets that checksum publication must cover, the fact that checksum verification covers only those published archives, and the pre-upload checksum generation and verification commands maintainers must run.",
)

REQUIRED_STAGE9_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] Add checksum generation to the release process",
)

FORBIDDEN_RELEASE_LINES: tuple[str, ...] = (
    "SHA256SUMS-linux-x86_64",
    "SHA256SUMS-macos-x86_64",
    "SHA256SUMS-windows-x86_64",
    "Each target-specific bundle should ship its own SHA256SUMS file.",
    "Include unpacked bundle contents in SHA256SUMS so archive and extracted payload verification share one manifest.",
    "Verify extracted `<release-identity>/` bundle contents with `shasum -a 256 -c SHA256SUMS`.",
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
    stage9_product_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    version = (repo_root / "VERSION").read_text(encoding="utf-8", errors="ignore").strip()

    failures: list[str] = []

    required_make_line = "check-release-checksum-manifest:"
    print(f"required_make={required_make_line}")
    if required_make_line not in makefile_text or "\t@python3 scripts/checks/release/check_release_checksum_manifest_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-checksum-manifest")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release checksum-manifest line: {line}")

    dynamic_release_lines = (
        f"abc123... vj-{version}-linux-x86_64.tar.gz",
        f"def456... vj-{version}-linux-aarch64.tar.gz",
        f"ghi789... vj-{version}-macos-x86_64.tar.gz",
        f"jkl012... vj-{version}-macos-aarch64.tar.gz",
        f"mno345... vj-{version}-windows-x86_64.zip",
    )

    for line in dynamic_release_lines:
        print(f"required_release_dynamic={line}")
        if line not in release_text:
            failures.append(f"missing release checksum-manifest line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing checksum-manifest line: {line}")

    for line in REQUIRED_STAGE9_PRODUCT_LINES:
        print(f"required_stage9_product={line}")
        if line not in stage9_product_text:
            failures.append(f"missing Stage 9 product checksum-manifest line: {line}")

    for line in FORBIDDEN_RELEASE_LINES:
        print(f"forbidden_release={line}")
        if line in release_text:
            failures.append(f"stale release checksum-manifest scope still present: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
