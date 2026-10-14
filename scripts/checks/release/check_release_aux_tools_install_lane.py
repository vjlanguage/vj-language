#!/usr/bin/env python3
"""
Lock the canonical maintainer/developer auxiliary-tool install and proof lane.

This focused Stage 9 checker keeps the intentionally excluded auxiliary tools
on one explicit opt-in install lane with one exact proof sequence, without
turning that lane into shipped release-bundle evidence.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_SCRIPT_LINES: tuple[str, ...] = (
    'policy_checks=(',
    '"check-release-aux-tools"',
    '"check-release-aux-tools-install-lane"',
    '"check-release-aux-tools-default-location"',
    'run_cmd zig build -Dinstall_aux_tools=true',
    'require_file "$(tool_path "vj")"',
    'require_file "$(tool_path "vjpm")"',
    'require_file "$(tool_path "vjc")"',
    'require_file "$(tool_path "vjbuild")"',
    'require_file "$(tool_path "vjfmt")"',
    'require_file "$(tool_path "vjdoc")"',
    'require_absent "$(tool_path "test_runner")"',
    'require_absent "$(tool_path "test_test_runner")"',
    'run_cmd "$(tool_path "vjpm")" --version',
    'run_cmd "$(tool_path "vjc")" --help',
    'run_cmd "$(tool_path "vjbuild")" --version',
    'run_cmd "$(tool_path "vjfmt")" --help',
    'run_cmd "$(tool_path "vjdoc")" --version',
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Auxiliary Tool Maintainer Install And Proof Lane",
    "Use `make release-aux-tools-validate` as the canonical maintainer/developer Stage 9 install/proof lane for auxiliary tools that are intentionally excluded from shipped `release-*` bundles.",
    "This lane is intentionally separate from release-bundle evidence: it proves only that the opt-in auxiliary-tool install path still builds and exposes the dedicated tool entrypoints under `$VJ_ARTIFACT_ROOT/bin/` on the current maintainer machine.",
    "The exact command order is:",
    "1. `make check-release-aux-tools`, `make check-release-aux-tools-install-lane`, and `make check-release-aux-tools-default-location` to keep the bundle-exclusion contract, maintainer-path discovery rule, and this maintainer-only install lane executable before any tool-install claim is made.",
    "2. `zig build -Dinstall_aux_tools=true` to install the opt-in auxiliary-tool set into the default native output lane.",
    "3. Verify `$VJ_ARTIFACT_ROOT/bin/vj`, `$VJ_ARTIFACT_ROOT/bin/vjpm`, `$VJ_ARTIFACT_ROOT/bin/vjc`, `$VJ_ARTIFACT_ROOT/bin/vjbuild`, `$VJ_ARTIFACT_ROOT/bin/vjfmt`, and `$VJ_ARTIFACT_ROOT/bin/vjdoc` exist, while `$VJ_ARTIFACT_ROOT/bin/test_runner` and `$VJ_ARTIFACT_ROOT/bin/test_test_runner` remain absent from this install lane.",
    "4. `$VJ_ARTIFACT_ROOT/bin/vjpm --version`.",
    "5. `$VJ_ARTIFACT_ROOT/bin/vjc --help`.",
    "6. `$VJ_ARTIFACT_ROOT/bin/vjbuild --version`.",
    "7. `$VJ_ARTIFACT_ROOT/bin/vjfmt --help`.",
    "8. `$VJ_ARTIFACT_ROOT/bin/vjdoc --version`.",
    "Treat `scripts/build/tooling/release_aux_tools_validate.sh` plus `make release-aux-tools-validate` as the canonical owner for this maintainer/developer auxiliary-tool proof sequence; if the lane changes, update that script, this section, and the focused checker in the same change.",
    "Run `make check-release-aux-tools-install-lane` after editing this section, `scripts/build/tooling/release_aux_tools_validate.sh`, the auxiliary-tool install/proof order, or the `make release-aux-tools-validate` entrypoint so the maintainer-facing lane stays exact.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-aux-tools-install-lane` after editing the auxiliary-tool maintainer-lane docs, `scripts/build/tooling/release_aux_tools_validate.sh`, or the `make release-aux-tools-validate` entrypoint.",
    "- Treat `make release-aux-tools-validate` as the canonical maintainer/developer Stage 9 install/proof entrypoint for auxiliary tools that are intentionally excluded from shipped `release-*` bundles; keep it wired to `scripts/build/tooling/release_aux_tools_validate.sh` instead of re-spreading that lane across ad-hoc shell history.",
    "- Treat `scripts/build/tooling/release_aux_tools_validate.sh` plus `docs/project/RELEASE.md#auxiliary-tool-maintainer-install-and-proof-lane` as the canonical owner for the exact auxiliary-tool maintainer lane: aux-tool policy checks first, then `zig build -Dinstall_aux_tools=true`, then installed-binary existence checks, then the dedicated tool proof commands.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    script_text = (repo_root / "scripts/build/tooling/release_aux_tools_validate.sh").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}

    failures: list[str] = []

    if (
        "release-aux-tools-validate:" not in makefile_text
        or "\t@bash scripts/build/tooling/release_aux_tools_validate.sh" not in makefile_text
    ):
        failures.append("missing Makefile target: release-aux-tools-validate")
    if (
        "check-release-aux-tools-install-lane:" not in makefile_text
        or "\t@python3 scripts/checks/release/check_release_aux_tools_install_lane.py" not in makefile_text
    ):
        failures.append("missing Makefile target: check-release-aux-tools-install-lane")

    for line in REQUIRED_SCRIPT_LINES:
        print(f"required_script={line}")
        if line not in script_text:
            failures.append(f"missing release_aux_tools_validate.sh line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing auxiliary-tool install doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing contributing auxiliary-tool line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
