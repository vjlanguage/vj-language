#!/usr/bin/env python3
"""
Lock the Stage 9 uninstall-step contract for current install lanes.

This focused checker keeps the current release/install docs explicit about how
maintainers and users remove the current supported or owned Stage 9 install
lanes without inventing a broader installer/uninstaller surface.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Install-Mode Uninstall Steps",
    "At Stage 9, uninstall/removal instructions must stay aligned with the current install-mode decisions instead of implying a broader installer or package-manager contract.",
    "No current supported Stage 9 install mode needs a standalone uninstall script: the public unpack-and-run lane owns only the extracted `<release-identity>/` bundle root, and each repo-dev helper lane owns only the single `vj` PATH entry it created from this checkout.",
    "For the supported public unpack-and-run lane, uninstall by deleting the extracted `<release-identity>/` bundle root; no files outside that bundle are part of the supported public install contract.",
    "For the repo-dev local-user helper lane, uninstall by removing `~/.local/bin/vj` only when that path was created from this checkout's `$VJ_ARTIFACT_ROOT/bin/vj`; this is source-checkout helper cleanup, not public release uninstall proof.",
    "For the repo-dev system helper lane, uninstall by removing `/usr/local/bin/vj` only when that path was created from this checkout's `$VJ_ARTIFACT_ROOT/bin/vj`; this is source-checkout helper cleanup, not public release uninstall proof.",
    "Package-manager uninstall steps remain unsupported in Stage 9 because package-manager distribution itself is out of scope for the current public release contract.",
    "If a future install mode writes broader owned state than that bundle root or single helper path, the same change must add its uninstall owner, uninstall commands or script, and focused verification before claiming support.",
    "Run `make check-release-uninstall-steps` after editing this section, install-mode docs, repo-dev install helpers, or contributor-facing uninstall wording so Stage 9 removal guidance stays aligned with the current install contract.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Add uninstall instructions and, if needed, uninstall scripts",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-uninstall-steps` after editing install-mode docs, repo-dev install helpers, or contributor-facing uninstall wording.",
    "- Treat `docs/project/RELEASE.md#install-mode-uninstall-steps` as the canonical owner for the current Stage 9 uninstall/removal guidance: delete the unpacked `<release-identity>/` bundle for the supported public lane, remove `~/.local/bin/vj` or `/usr/local/bin/vj` only for repo-dev helper cleanup from this checkout, and keep package-manager uninstall out of scope until package-manager install itself is supported.",
    "- Treat the current Stage 9 uninstall decision as explicit: no supported install mode needs a standalone uninstall script because owned install state is limited to the unpacked `<release-identity>/` bundle root or one repo-dev helper PATH entry, and any future wider install mode must add its uninstall owner, uninstall commands or script, and focused verification in the same change.",
)

REQUIRED_VALIDATION_SCRIPT_LINES: tuple[str, ...] = (
    '"check-release-uninstall-steps"',
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-uninstall-steps:",
    "\t@python3 scripts/checks/release/check_release_uninstall_steps_policy.py",
)

REQUIRED_INSTALL_LOCAL_LINES: tuple[str, ...] = (
    'echo "To remove this repo-dev helper later, run:"',
    'echo "  rm -f \\"$INSTALL_PATH\\""',
)

REQUIRED_INSTALL_SYSTEM_LINES: tuple[str, ...] = (
    'echo "To remove this repo-dev helper later, run:"',
    'echo "  sudo rm -f \\"$INSTALL_PATH\\""',
    'echo "  To remove this repo-dev helper later, run: sudo rm -f \\"$INSTALL_PATH\\""',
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(encoding="utf-8", errors="ignore")
    install_local_text = (repo_root / "scripts/distribution/install-local.sh").read_text(encoding="utf-8", errors="ignore")
    install_system_text = (repo_root / "scripts/distribution/install.sh").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    stage9_lines = {line.strip() for line in stage9_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing uninstall-step release doc line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_lines:
            failures.append(f"missing uninstall-step Stage 9 queue line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing uninstall-step contributing line: {line}")

    for line in REQUIRED_VALIDATION_SCRIPT_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh uninstall-step line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile uninstall-step line: {line}")

    for line in REQUIRED_INSTALL_LOCAL_LINES:
        print(f"required_install_local={line}")
        if line not in install_local_text:
            failures.append(f"missing install-local.sh uninstall-step line: {line}")

    for line in REQUIRED_INSTALL_SYSTEM_LINES:
        print(f"required_install_system={line}")
        if line not in install_system_text:
            failures.append(f"missing install.sh uninstall-step line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
