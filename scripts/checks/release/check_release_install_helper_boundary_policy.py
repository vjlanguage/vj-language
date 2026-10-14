#!/usr/bin/env python3
"""
Lock the Stage 9 boundary between repo-dev helper failures and public release
install failures.

This focused checker keeps the current decision explicit that source-checkout
helper failures must not be reported or documented as public unpack-and-run
release install failures.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "Those repo-dev helper prerequisite failures are not public release install failures: they belong to the source-checkout helper lane only.",
    "If the helper prerequisite check fails, the maintainer must repair the checkout helper path; public install failure reports must stay on the unpacked `<release-identity>/bin/vj` path from `Unpack-And-Run Install Mode Decision`, not on `make install-user` or `scripts/distribution/install-local.sh`.",
    "Repo-dev helper prerequisite failures on this `/usr/local/bin` path are not public release install failures.",
    "If this helper fails, repair the source checkout or its prerequisites; public install failure reports must stay on the unpacked `<release-identity>/bin/vj` or `bin/vj.exe` path from `Unpack-And-Run Install Mode Decision`, not on `make install` or `scripts/distribution/install.sh`.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-install-helper-boundary` after editing repo-dev install-helper failure wording, unpack-and-run install wording, or contributor-facing claims that distinguish source-checkout helper failures from public release install failures.",
    "- Treat repo-dev helper prerequisite failures as source-checkout helper failures only; public install failure reports must stay on the unpacked `<release-identity>/bin/vj` or `bin/vj.exe` bundle path from `docs/project/RELEASE.md#unpack-and-run-install-mode-decision`, not on `make install`, `make install-user`, `scripts/distribution/install.sh`, or `scripts/distribution/install-local.sh`.",
)

REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    "This failure is on the source-checkout helper path, not the public release install path.",
    "For public release installs, use the unpacked <release-identity>/bin/vj bundle path described in docs/project/RELEASE.md#unpack-and-run-install-mode-decision.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    install_local_text = (repo_root / "scripts/distribution/install-local.sh").read_text(encoding="utf-8", errors="ignore")
    install_system_text = (repo_root / "scripts/distribution/install.sh").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    if "check-release-install-helper-boundary:" not in makefile_text or "\t@python3 scripts/checks/release/check_release_install_helper_boundary_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-install-helper-boundary")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing install-helper boundary release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing install-helper boundary contributing line: {line}")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in install_local_text:
            failures.append(f"missing install-local.sh boundary line: {line}")
        if line not in install_system_text:
            failures.append(f"missing install.sh boundary line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
