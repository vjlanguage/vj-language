#!/usr/bin/env python3
"""Lock candidate bundle docs/release-notes payload presence to one exact owner lane."""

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
    "## Stage 9 Candidate Bundle Docs And Release Notes Presence",
    "Use this section as the single release-governance owner for the Stage 9 product child `verify docs/changelog/version notes are bundled or linked as declared`.",
    "Before a candidate build, tag, or GitHub release draft is treated as ready, the current candidate bundle proof must show the declared bundle-root documentation payload itself on the same candidate commit: the bundled `docs/` subtree plus the root `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md` files that `Release Artifact Layout` already declares as part of every published `<release-identity>/` bundle.",
    "Do not treat repo-relative browsing, a single copied setup guide, GitHub release-draft notes, or checked-in files that never enter the staged bundle as substitute proof for this child. The candidate staging lane itself must carry the exact docs/changelog/version/version-notes payload that the published bundle contract promises.",
    "1. `make check-release-candidate-bundle-docs`",
    "2. `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md` exist as the checked-in bundle payload inputs on the same candidate commit.",
    "3. `scripts/build/tooling/release_validate.sh` stages those exact paths into the temporary `<release-identity>/` bundle root before smoke validation runs.",
    "4. The packaging example under `Release Artifact Layout` stages those same paths into `release/${release_id}/` so the documented published-asset flow matches the native-host validation lane.",
    "The focused proof for this checklist child is `make check-release-candidate-bundle-docs`; keep that checker aligned to this owner block, the contributor guidance, `Release Artifact Layout`, `Current Release Notes Truth Surface`, `Canonical Release Validation Entry Point`, and the actual staging lines in `scripts/build/tooling/release_validate.sh` whenever the bundle payload contract changes.",
    "Treat `Release Artifact Layout`, `Current Release Notes Truth Surface`, `Canonical Release Validation Entry Point`, and `Checksums` as downstream consumers of this owner. This section fixes the candidate proof that the declared docs/changelog/version/version-notes payload is actually staged with the bundle; it does not replace the separate binary-presence child, the broader native-host smoke lane, or the checksum-manifest closure item.",
    "Run `make check-release-candidate-bundle-docs` after editing this section, the release packaging examples, `scripts/build/tooling/release_validate.sh`, contributor-facing wording about candidate bundle payload contents, or the declared docs/changelog/version/version-notes bundle contract for the current release line.",
    'rsync -a --exclude=plan/evidence/ docs/ "release/${release_id}/docs/"',
    'cp CHANGELOG.md "release/${release_id}/CHANGELOG.md"',
    'cp VERSION "release/${release_id}/VERSION"',
    'cp VERSION-NOTES.md "release/${release_id}/VERSION-NOTES.md"',
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-candidate-bundle-docs` after editing Stage 9 release-governance docs, the release packaging examples, `scripts/build/tooling/release_validate.sh`, contributor-facing wording about candidate bundle docs/changelog/version payloads, or the declared bundle-root docs/release-notes contract.",
    "- Treat `docs/project/RELEASE.md#stage-9-candidate-bundle-docs-and-release-notes-presence` as the canonical owner for the Stage 9 child `verify docs/changelog/version notes are bundled or linked as declared`: rerun `make check-release-candidate-bundle-docs` on the same candidate commit, keep `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md` staged into the temporary `<release-identity>/` bundle root in `scripts/build/tooling/release_validate.sh`, and keep the published packaging example aligned to that same payload.",
)

REQUIRED_MAKE_LINES = (
    "check-release-candidate-bundle-docs:",
    "\t@$(MAKE) check-release-bundle-layout",
    "\t@$(MAKE) check-release-changelog-notes-maturity",
    "\t@python3 scripts/checks/release/check_release_candidate_bundle_docs.py",
)

REQUIRED_STAGE9_LINES = (
    "- [x] verify docs/changelog/version notes are bundled or linked as declared",
    "`VJ Language C++ source-layer root cause` was checked first again on the maintained release-wrapper and native-host validation lanes and ruled out because the remaining blocker was not another compiler/runtime defect: `Release Artifact Layout` already declared `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md` as bundle-root payload, but the maintained candidate staging paths still only carried the binary/stdlib lane plus a single copied guide instead of the full declared docs/release-notes payload.",
    "`scripts/build/tooling/release_validate.sh` now stages `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md` into the temporary `<release-identity>/` bundle root before smoke validation, `docs/project/RELEASE.md` now adds `Stage 9 Candidate Bundle Docs And Release Notes Presence`, the packaging example now stages the same payload for published release assets, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-candidate-bundle-docs`, and new focused checker `scripts/checks/release/check_release_candidate_bundle_docs.py` now keeps the owner docs, the release packaging example, the release-validation staging lane, and the checked-in payload inputs aligned on one executable proof lane.",
    "Focused verification `make check-release-candidate-bundle-docs` passed on the current commit, which closes the child `verify docs/changelog/version notes are bundled or linked as declared` and leaves the next active child in document order as `verify checksums and artifact manifest match the shipped files exactly`.",
)

REQUIRED_VALIDATION_LINES = (
    'bundle_docs_dir="${bundle_root}/docs"',
    'bundle_changelog="${bundle_root}/CHANGELOG.md"',
    'bundle_version_file="${bundle_root}/VERSION"',
    'bundle_version_notes="${bundle_root}/VERSION-NOTES.md"',
    'run_cmd mkdir -p "${bundle_docs_dir}"',
    "run_cmd rsync -a --exclude='plan/evidence/' docs/ \"${bundle_docs_dir}/\"",
    'run_cmd cp CHANGELOG.md "${bundle_changelog}"',
    'run_cmd cp VERSION "${bundle_version_file}"',
    'run_cmd cp VERSION-NOTES.md "${bundle_version_notes}"',
)

REQUIRED_PAYLOAD_PATHS = (
    ROOT / "docs",
    ROOT / "CHANGELOG.md",
    ROOT / "VERSION",
    ROOT / "VERSION-NOTES.md",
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

    for path in REQUIRED_PAYLOAD_PATHS:
        if not path.exists():
            failures.append(f"missing candidate bundle payload path: {path}")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 candidate bundle docs/release-notes payload stays aligned to the declared bundle contract.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
