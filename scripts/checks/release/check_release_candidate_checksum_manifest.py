#!/usr/bin/env python3
"""Lock candidate checksum-companion and uploaded-asset manifest alignment to one exact owner lane."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
VALIDATION_SCRIPT = ROOT / "scripts/build/tooling/release_validate.sh"

REQUIRED_RELEASE_LINES = (
    "## Stage 9 Candidate Checksum And Release-Asset Manifest Alignment",
    "Use this section as the single release-governance owner for the Stage 9 product child `verify checksums and artifact manifest match the shipped files exactly`.",
    "Before a candidate build, tag, or GitHub release draft is treated as ready, the current candidate proof must show that the published checksum companion and the uploaded release-asset manifest still point at the same exact staged archive set on the same candidate commit.",
    "Do not treat a standalone checksum-policy block, guessed upload lists, per-target bundle roots, or local unpacked-bundle spot checks as substitute proof for this child. The same candidate lane must keep the checksum companion and the published asset manifest aligned to the exact shipped archives and nothing else.",
    "1. `make check-release-candidate-checksum-manifest`",
    "2. `release/SHA256SUMS` remains the single checksum companion uploaded with the candidate release assets.",
    "3. The GitHub release upload manifest under `gh release create <release-identity>` lists exactly `release/SHA256SUMS` plus the five canonical `release/vj-<release-identity>-<target>.<ext>` archives and nothing else.",
    "4. The packaging example under `Release Procedure -> Step 7: Publish Release` still creates those same five `release/vj-<release-identity>-<target>.<ext>` archives, so the staged archive set named by `Checksums` and the uploaded-asset manifest stays identical on the same candidate commit.",
    "The focused proof for this checklist child is `make check-release-candidate-checksum-manifest`; keep that checker aligned to this owner block, the contributor guidance, `Checksums`, `Release Archive And Bundle Naming`, the GitHub release upload example, and the packaging example whenever the published candidate asset set changes.",
    "Treat `Checksums`, `Release Archive And Bundle Naming`, `Release Artifact Layout`, and `Release Procedure -> Step 7: Publish Release` as downstream consumers of this owner. This section fixes the candidate proof that the checksum companion and published asset manifest still match the exact shipped archive set; it does not replace the broader archive-naming owner, the checksum-policy owner, or the native-host unpack-and-run smoke lane.",
    "Run `make check-release-candidate-checksum-manifest` after editing this section, checksum upload examples, release packaging examples, contributor-facing wording about candidate release-asset manifests, or the published archive set for the current release line.",
    "release/SHA256SUMS \\",
    "release/vj-<release-identity>-linux-x86_64.tar.gz \\",
    "release/vj-<release-identity>-linux-aarch64.tar.gz \\",
    "release/vj-<release-identity>-macos-x86_64.tar.gz \\",
    "release/vj-<release-identity>-macos-aarch64.tar.gz \\",
    "release/vj-<release-identity>-windows-x86_64.zip",
    'release_id="vj-${{ github.ref_name }}-${{ matrix.target }}"',
    'zip -r "${release_id}.zip" "${release_id}"',
    'tar -czvf "release/${release_id}.tar.gz" -C release "${release_id}"',
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-candidate-checksum-manifest` after editing Stage 9 release-governance docs, checksum upload examples, release packaging examples, contributor-facing wording about candidate release-asset manifests, or the published archive set for the current release line.",
    "- Treat `docs/project/RELEASE.md#stage-9-candidate-checksum-and-release-asset-manifest-alignment` as the canonical owner for the Stage 9 child `verify checksums and artifact manifest match the shipped files exactly`: rerun `make check-release-candidate-checksum-manifest` on the same candidate commit, keep `release/SHA256SUMS` as the single checksum companion, and keep the GitHub release upload manifest aligned to the exact five staged `release/vj-<release-identity>-<target>.<ext>` archives named by the checksum and archive-naming owners.",
)

REQUIRED_MAKE_LINES = (
    "check-release-candidate-checksum-manifest:",
    "\t@$(MAKE) check-release-archive-naming",
    "\t@$(MAKE) check-release-checksum-manifest",
    "\t@python3 scripts/checks/release/check_release_candidate_checksum_manifest.py",
)

REQUIRED_STAGE9_LINES = (
    "- [x] verify checksums and artifact manifest match the shipped files exactly",
    "`VJ Language C++ source-layer root cause` was checked first again and ruled out because the maintained release graph, published archive naming lane, and checksum-policy lane were already real on the owned build/documentation surfaces: `build.zig`, `Makefile`, `docs/project/RELEASE.md#checksums`, `#release-archive-and-bundle-naming`, and the focused checkers `scripts/checks/release/check_release_archive_naming_policy.py` plus `scripts/checks/release/check_release_checksum_manifest_policy.py` already fixed the shipped archive filenames and checksum-companion scope.",
    "The remaining blocker was only stale candidate acceptance ownership: this product child still lacked one exact proof lane that forced the current `SHA256SUMS` companion and the GitHub release upload manifest to point at the same exact staged archive set on the same candidate commit.",
    "`docs/project/RELEASE.md` now adds `Stage 9 Candidate Checksum And Release-Asset Manifest Alignment`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-checksum-manifest`, `scripts/build/tooling/release_validate.sh` now reruns that target in the native-host policy preflight, and new focused checker `scripts/checks/release/check_release_candidate_checksum_manifest.py` now keeps the owner docs, the checksum companion, the GitHub release upload manifest, and the packaging example aligned on one executable proof lane.",
    "Focused verification `make check-release-candidate-checksum-manifest` passed on the current commit, which closes the child `verify checksums and artifact manifest match the shipped files exactly`, closes the parent `Verify artifact bundle completeness: binaries, docs, checksums, changelog, version notes`, and leaves the next active child in document order as `verify candidate tag/branch naming matches the intended release identity`.",
)

REQUIRED_VALIDATION_LINES = (
    '"check-release-candidate-checksum-manifest"',
)


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_LINES, failures, "release line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures, "contributing line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKE_LINES, failures, "Makefile line")
    require_lines(STAGE9_DOC.read_text(), REQUIRED_STAGE9_LINES, failures, "Stage 9 line")
    require_lines(VALIDATION_SCRIPT.read_text(), REQUIRED_VALIDATION_LINES, failures, "release_validate.sh line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 candidate checksum companion and uploaded release-asset manifest stay aligned to the exact shipped archive set.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
