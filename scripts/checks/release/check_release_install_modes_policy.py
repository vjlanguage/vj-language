#!/usr/bin/env python3
"""
Close the Stage 9 supported-install-modes parent on one focused proof lane.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-install-modes:",
    "\t@$(MAKE) check-release-local-user-install",
    "\t@$(MAKE) check-release-system-install",
    "\t@$(MAKE) check-release-unpack-and-run",
    "\t@$(MAKE) check-release-package-manager-install",
    "\t@python3 scripts/checks/release/check_release_install_modes_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Supported Install Modes Closure Lane",
    "At Stage 9, treat `Define supported installation modes: local user install, system install, unpack-and-run, package-manager-based install` as closed only when one focused proof lane keeps the repo-dev local-user helper disposition, the repo-dev system-helper disposition, the public unpack-and-run lane, and the package-manager-install exclusion green together.",
    "The aggregate install-mode lane is `make check-release-install-modes`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat the supported-install-modes parent as closed:",
    "- `make check-release-local-user-install`",
    "- `make check-release-system-install`",
    "- `make check-release-unpack-and-run`",
    "- `make check-release-package-manager-install`",
    "Treat this section together with `Local User Install Mode Decision`, `System Install Mode Decision`, `Unpack-And-Run Install Mode Decision`, and `Package-Manager Install Mode Decision` as the canonical owner for the Stage 9 supported-install-modes parent.",
    "Run `make check-release-install-modes` after editing install-mode docs, `make install`, `make install-user`, `scripts/distribution/install.sh`, `scripts/distribution/install-local.sh`, `build.zig`, `scripts/build/tooling/release_validate.sh`, or contributor-facing claims about supported Stage 9 installation modes so this parent stays executable instead of depending on four scattered child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-install-modes` after editing install-mode docs, `make install`, `make install-user`, `scripts/distribution/install.sh`, `scripts/distribution/install-local.sh`, `build.zig`, `scripts/build/tooling/release_validate.sh`, or contributor-facing claims about supported Stage 9 installation modes.",
    "- Treat `docs/project/RELEASE.md#supported-install-modes-closure-lane` as the canonical owner for the Stage 9 supported-install-modes parent: keep the local-user helper disposition, system-helper disposition, unpack-and-run lane, and package-manager install exclusion green together before treating `Define supported installation modes: local user install, system install, unpack-and-run, package-manager-based install` as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Define supported installation modes: local user install, system install, unpack-and-run, package-manager-based install",
)

REQUIRED_VALIDATION_LINES: tuple[str, ...] = (
    '"check-release-install-modes"',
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
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    validation_text = (repo_root / "scripts/build/tooling/release_validate.sh").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile install-modes line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release install-modes line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing install-modes line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 install-modes line: {line}")

    for line in REQUIRED_VALIDATION_LINES:
        print(f"required_validation={line}")
        if line not in validation_text:
            failures.append(f"missing release_validate.sh install-modes line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
