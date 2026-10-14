#!/usr/bin/env python3
"""
Lock the first executable older-to-newer prerelease upgrade proof lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Focused Prior Prerelease Upgrade Proof",
    "The canonical first older-to-newer prerelease upgrade proof lane is `make release-upgrade-validate`.",
    "Treat `scripts/build/tooling/release_upgrade_validate.sh` plus `make release-upgrade-validate` as the canonical owner for this focused proof lane: the script must stage the older baseline bundle root `vj-v0.2.0-beta.1-<target>/`, stage the newer `<release-identity>/` bundle root beside it, prove the older bundle remains runnable after the newer unpack, rewrite one launcher path from the older bundle to the newer bundle, and only then remove the older bundle root as manual leftover cleanup while keeping the newer bundle runnable.",
    "This focused proof lane is intentionally narrower than the broader native-host `make release-validate` lane: it proves the first supported older-to-newer prerelease bundle transition and its required migration/leftover notes, not the whole release-matrix or checksum/archive publication surface.",
    "Run `make check-release-upgrade-proof` after editing this section, `scripts/build/tooling/release_upgrade_validate.sh`, the `make release-upgrade-validate` entrypoint, or contributor-facing claims about tested older-to-newer prerelease upgrades so the first executable upgrade proof stays tied to one exact script and command order.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-upgrade-proof` after editing prerelease-upgrade proof wording, `scripts/build/tooling/release_upgrade_validate.sh`, the `make release-upgrade-validate` entrypoint, or contributor-facing claims about tested older-to-newer prerelease upgrades.",
    "- Treat `docs/project/RELEASE.md#focused-prior-prerelease-upgrade-proof` as the canonical owner for the first executable upgrade-proof lane: `make release-upgrade-validate` must stage `vj-v0.2.0-beta.1-<target>/` beside the newer `<release-identity>/` bundle root, prove the older bundle still runs after the newer unpack, rewrite one launcher path to the newer bundle, and only then delete the older bundle root as manual leftover cleanup.",
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-upgrade-proof:",
    "\t@python3 scripts/checks/release/check_release_upgrade_proof_policy.py",
    "release-upgrade-validate:",
    "\t@bash scripts/build/tooling/release_upgrade_validate.sh",
)

REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    'baseline_release_identity="v0.2.0-beta.1"',
    'older_bundle_root="${validation_root}/vj-${baseline_release_identity}-${release_subpath}"',
    'newer_bundle_root="${validation_root}/${current_release_identity}"',
    'run_cmd zig build -Doptimize=ReleaseFast -Drelease_subpath="${release_subpath}" install-vj-release',
    'run_cmd_in_dir "${baseline_source_root}" zig build -Doptimize=ReleaseFast -Drelease_subpath="${release_subpath}" install-vj-release',
    'launcher_path="${validation_root}/active-vj.sh"',
    'run_cmd rm -rf "${older_bundle_root}"',
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    script_text = (repo_root / "scripts/build/tooling/release_upgrade_validate.sh").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release upgrade-proof line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing upgrade-proof line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile upgrade-proof line: {line}")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in script_text:
            failures.append(f"missing release_upgrade_validate.sh line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
