#!/usr/bin/env python3
"""
Lock the Stage 9 candidate evidence bundle contents and versioned archive path
to one canonical owner plus one canonical archive document.
"""

from __future__ import annotations

from pathlib import Path
import re
import subprocess
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-candidate-evidence-bundle:",
    "\t@python3 scripts/checks/release/check_release_candidate_evidence_bundle.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Candidate Evidence Bundle Archive",
    "Use this block as the single release-governance owner for the exact Stage 9 candidate evidence bundle contents and the versioned archive path that must hold them before a candidate `<release-identity>` may be reviewed or tagged.",
    "For every current candidate `<release-identity>`, keep one canonical candidate evidence archive at `docs/completed/stage9-release-candidate-evidence.md`; update that archive in place for the current candidate instead of scattering release-facing evidence across loop notes, chat summaries, unpublished local files, or ad-hoc shell history.",
    "The candidate evidence archive must bind every archived entry to the same current `<release-identity>`, candidate stage, source branch/tag lane, candidate commit, and explicit release decision owner instead of mixing evidence copied from older prerelease identities.",
    "- release identity and source-lane record: the current `<release-identity>`, the current candidate stage (`Beta`, `RC`, or `GA`), the exact candidate source branch/tag lane, the exact candidate commit being reviewed, and the explicit current release decision owner",
    "- candidate test/build gate record: the current results for `zig build test`, `zig build test-w15-backend`, and `zig build test -Dasan=true -Dubsan=true`, plus any additional stage-specific focused verification commands the current candidate still depends on",
    "- candidate compatibility and artifact-verification record: the current `make release-validate` result for that same candidate identity plus the compatibility-review/checklist notes that prove the supported surface still matches the public contract",
    "- candidate archived artifacts, notes, and validation logs: the exact artifact filenames, checksum companion, release notes or migration-note references, and the archived validation logs or review notes the approver will inspect for that same candidate identity",
    "If the current candidate `<release-identity>`, candidate branch, or candidate commit changes, refresh the archive in the same change; do not keep stale evidence from a prior prerelease string or earlier candidate tip under the current candidate heading.",
    "Treat `Canonical Release-Stage Promotion Evidence Bundle`, `Canonical Candidate Branch And Tag Procedure End-To-End`, `Canonical Release-Prep Changelog Readiness`, `Canonical Release-Prep Migration Notes Readiness`, `Canonical Release-Prep Compatibility Review And Artifact Verification`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this archive lane; this section fixes the versioned candidate bundle shape and archive path, not the deeper policy details of those prerequisite lanes.",
    "Run `make check-release-candidate-evidence-bundle` after editing this section, `docs/completed/stage9-release-candidate-evidence.md`, the approval-facing release checklist bullets, or contributor-facing candidate-evidence wording so the Stage 9 candidate evidence bundle contents stay explicit and versioned.",
    "This same owner also closes the exact Stage 9 GA launch-gate child `current candidate evidence archive stays bound to the same candidate identity and commit`: the archive path, recorded release identity, recorded source lane, recorded candidate commit, and release decision owner must all stay explicit on one maintained candidate lane instead of drifting across separate notes or older prerelease snapshots.",
    "- [ ] `docs/completed/stage9-release-candidate-evidence.md` is the current candidate evidence archive for the same candidate `<release-identity>`, and `make check-release-candidate-evidence-bundle` is green before tagging or release approval continues",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-candidate-evidence-bundle` after editing Stage 9 release-governance docs, `docs/completed/stage9-release-candidate-evidence.md`, the approval-facing release checklist bullets, or contributor-facing candidate-evidence wording.",
    "- Treat `docs/project/RELEASE.md#canonical-candidate-evidence-bundle-archive` as the canonical owner for the Stage 9 candidate evidence archive and the Stage 9 GA launch-gate child `current candidate evidence archive stays bound to the same candidate identity and commit`: use `docs/completed/stage9-release-candidate-evidence.md` as the stable archive path, bind each archived entry to the same current candidate `<release-identity>`, stage, source lane, commit, and explicit release decision owner, and keep the bundle contents explicit instead of relying on loop notes, chat summaries, unpublished local files, or ad-hoc shell history.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "- [x] current candidate evidence archive stays bound to the same candidate identity and commit",
)

REQUIRED_ARCHIVE_LINES: tuple[str, ...] = (
    "# Stage 9 Release Candidate Evidence Archive",
    "This document is the stable archive path for the exact candidate evidence bundle that must be reviewed before a Stage 9 candidate `<release-identity>` is tagged or promoted.",
    "- Release identity:",
    "- Candidate stage:",
    "- Candidate source lane:",
    "- Candidate commit:",
    "- Release decision owner:",
    "Every archived entry below must refer to that same current candidate identity. If the candidate release identity, stage, source lane, or reviewed commit changes, refresh the archive in the same change instead of reusing stale prerelease evidence.",
    "## Required Bundle Contents",
    "- Release identity and source-lane record",
    "- Candidate test/build gate record",
    "- Candidate compatibility and artifact-verification record",
    "- Candidate archived artifacts, notes, and validation logs",
    "### Candidate test/build gate record",
    "- `zig build test`",
    "- `zig build test-w15-backend`",
    "- `zig build test -Dasan=true -Dubsan=true`",
    "- Additional stage-specific commands:",
    "### Candidate compatibility and artifact-verification record",
    "- `make release-validate`",
    "- Compatibility review notes:",
    "### Candidate archived artifacts, notes, and validation logs",
    "- Artifact filenames:",
    "- Checksum companion:",
    "- Release notes / migration-note references:",
    "- Validation logs / approver review notes:",
)


IDENTITY_FIELDS = (
    "Release identity",
    "Candidate stage",
    "Candidate source lane",
    "Candidate commit",
    "Release decision owner",
)
REQUIRED_EVIDENCE_FIELDS = (
    "Additional stage-specific commands",
    "Compatibility review notes",
    "Artifact filenames",
    "Checksum companion",
    "Release notes / migration-note references",
    "Validation logs / approver review notes",
)
PLACEHOLDER_VALUES = {"", "unassigned", "pending", "tbd", "none", "n/a"}


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def read_identity_field(archive_text: str, field: str) -> str | None:
    match = re.search(rf"^- {re.escape(field)}:\s*(.+?)\s*$", archive_text, re.MULTILINE)
    return match.group(1).strip().strip("`") if match else None


def is_placeholder(value: str | None) -> bool:
    if value is None:
        return True
    normalized = value.strip().lower()
    return normalized in PLACEHOLDER_VALUES or (normalized.startswith("<") and normalized.endswith(">"))


def git_output(repo_root: Path, *args: str) -> str | None:
    result = subprocess.run(
        ["git", *args],
        cwd=repo_root,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
        check=False,
    )
    return result.stdout.strip() if result.returncode == 0 else None


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    ga_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(encoding="utf-8", errors="ignore")
    archive_path = repo_root / "docs/completed/stage9-release-candidate-evidence.md"

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate-evidence-bundle line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release candidate-evidence-bundle line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing candidate-evidence-bundle line: {line}")

    for line in REQUIRED_GA_GATE_LINES:
        print(f"required_ga_gate={line}")
        if line not in ga_gate_text:
            failures.append(f"missing GA gate candidate-evidence-bundle line: {line}")

    print(f"required_file={archive_path.relative_to(repo_root)}")
    if not archive_path.is_file():
        failures.append("missing candidate evidence archive doc: docs/completed/stage9-release-candidate-evidence.md")
    else:
        archive_text = archive_path.read_text(encoding="utf-8", errors="ignore")
        for line in REQUIRED_ARCHIVE_LINES:
            print(f"required_archive={line}")
            if line not in archive_text:
                failures.append(f"missing candidate evidence archive content: {line}")

        identity = {field: read_identity_field(archive_text, field) for field in IDENTITY_FIELDS}
        for field, value in identity.items():
            if is_placeholder(value):
                failures.append(f"candidate evidence archive has no explicit {field.lower()}")

        evidence = {
            field: read_identity_field(archive_text, field) for field in REQUIRED_EVIDENCE_FIELDS
        }
        for field, value in evidence.items():
            if is_placeholder(value):
                failures.append(f"candidate evidence archive has no recorded {field.lower()}")

        expected_identity = (repo_root / "VERSION").read_text(encoding="utf-8").strip()
        if not is_placeholder(identity["Release identity"]) and identity["Release identity"] != expected_identity:
            failures.append(
                "candidate evidence archive release identity does not match VERSION: "
                f"expected {expected_identity}, got {identity['Release identity']}"
            )

        stage = identity["Candidate stage"]
        if not is_placeholder(stage) and "beta" in expected_identity.lower() and "beta" not in stage.lower():
            failures.append("candidate evidence archive stage must identify the current Beta prerelease lane")

        commit = identity["Candidate commit"]
        source_lane = identity["Candidate source lane"]
        resolved_commit = (
            git_output(repo_root, "rev-parse", "--verify", f"{commit}^{{commit}}")
            if not is_placeholder(commit)
            else None
        )
        if not is_placeholder(commit) and not resolved_commit:
            failures.append("candidate evidence archive commit is not a local Git commit")
        if resolved_commit and source_lane:
            branch_ref = git_output(repo_root, "rev-parse", "--verify", f"refs/heads/{source_lane}")
            if not branch_ref:
                failures.append("candidate evidence archive source lane is not a local branch")
            else:
                contains = subprocess.run(
                    ["git", "merge-base", "--is-ancestor", resolved_commit, branch_ref],
                    cwd=repo_root,
                    stdout=subprocess.DEVNULL,
                    stderr=subprocess.DEVNULL,
                    check=False,
                )
                if contains.returncode != 0:
                    failures.append("candidate evidence archive commit is not contained by its source lane")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
