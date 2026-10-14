#!/usr/bin/env python3
"""
Lock the canonical source-checkout helper validation prerequisites and commands.

This Stage 9 check keeps the repo-checkout fresh-machine proof lane executable
by ensuring one exact prerequisite/command contract exists in the release docs
and contributor guidance, rather than drifting across ad-hoc shell history.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Source-Checkout Helper Validation Lane",
    "Use this lane only for validating the repo-dev source-checkout helper contract, not for claiming public release installation.",
    "The prerequisites for this validation are exactly the documented source checkout plus the helper preflight contract: Zig `0.16.0+` must be available when `$VJ_ARTIFACT_ROOT/bin/vj` is missing, `zig build` must be able to rebuild `$VJ_ARTIFACT_ROOT/bin/vj`, and the checkout-built binary must answer `--version` before any helper mutates a PATH link.",
    "Treat `scripts/distribution/source_checkout_validate.sh` plus `make source-checkout-validate` as the canonical owner for this source-checkout helper validation sequence; if the sequence changes, update that script, this section, and the focused checker in the same change.",
    "The exact command order is:",
    "1. `make check-release-local-user-install`, `make check-release-system-install`, and `make check-release-install-helper-prerequisites` to lock the current source-checkout helper ownership, support boundary, and prerequisite wording before any fresh-machine helper claim is made.",
    "2. Capture `<repo-root>` as the absolute source checkout root, then create a clean temporary home directory and a clean temporary working directory outside that checkout so no pre-existing `~/.local/bin/vj` link, shell state, or repo-relative cwd behavior can satisfy the proof accidentally.",
    "3. From the source checkout root, run `HOME=<temp-home> make install-user` so the repo-dev helper creates `~/.local/bin/vj` as a symlink to this checkout's `$VJ_ARTIFACT_ROOT/bin/vj` instead of copying a detached binary.",
    "4. From the clean temporary working directory, run `<temp-home>/.local/bin/vj --version`.",
    "5. From that same clean temporary working directory, run `<temp-home>/.local/bin/vj run <repo-root>/examples/tutorial/01HelloWorld.vj`.",
    "6. From that same clean temporary working directory, run `<temp-home>/.local/bin/vj run <repo-root>/examples/tutorial/13BasicModuleImportSmoke.vj` so file-backed `std/math` import still resolves through the helper-owned checkout sibling `stdlib/` lane.",
    "Treat `docs/project/RELEASE.md#local-user-install-mode-decision`, `docs/project/RELEASE.md#system-install-mode-decision`, and this section as the canonical owner for the exact prerequisites and commands used to prove fresh-machine source-checkout helper setup.",
    "Run `make check-release-source-checkout-validation-sequence` after editing this section, `scripts/distribution/source_checkout_validate.sh`, the repo-dev install-helper proof wording, or contributor-facing claims about source-checkout helper validation so this Stage 9 lane stays exact.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-source-checkout-validation-sequence` after editing the source-checkout helper validation docs, `scripts/distribution/source_checkout_validate.sh`, repo-dev helper proof wording, or contributor-facing claims about fresh-machine source-checkout validation.",
    "- Treat `docs/project/RELEASE.md#local-user-install-mode-decision`, `docs/project/RELEASE.md#system-install-mode-decision`, `docs/project/RELEASE.md#canonical-source-checkout-helper-validation-lane`, and `make source-checkout-validate` as the canonical owner for the exact prerequisites and commands used to prove fresh-machine source-checkout helper setup.",
    "- Treat the canonical source-checkout helper proof as: policy checks first, then capture `<repo-root>`, then a clean temp-home/temp-cwd `HOME=<temp-home> make install-user` run from the repo checkout, then `<temp-home>/.local/bin/vj --version`, hello-world compile/run, and basic module import smoke from a clean working directory outside the repo checkout using `<repo-root>/examples/...` paths.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Validate fresh-machine setup from repo checkout using only documented prerequisites",
    "- [x] validate one clean-machine source-checkout path from docs only",
    "- [x] record the exact documented commands and prerequisites used for that validation",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}
    stage9_lines = {line.strip() for line in stage9_text.splitlines()}

    failures: list[str] = []

    if "check-release-source-checkout-validation-sequence:" not in makefile_text or "\t@python3 scripts/checks/release/check_release_source_checkout_validation_sequence.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-source-checkout-validation-sequence")
    if "source-checkout-validate:" not in makefile_text or "\t@bash scripts/distribution/source_checkout_validate.sh" not in makefile_text:
        failures.append("missing Makefile target: source-checkout-validate")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing source-checkout validation release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing source-checkout validation contributing line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_lines:
            failures.append(f"missing source-checkout validation Stage 9 line: {line}")

    script_text = (repo_root / "scripts/distribution/source_checkout_validate.sh").read_text(encoding="utf-8", errors="ignore")
    for line in (
        'echo "source_checkout_repo_root=${repo_root}"',
        'run_cmd make -C "${repo_root}" check-release-local-user-install',
        'run_cmd make -C "${repo_root}" check-release-system-install',
        'run_cmd make -C "${repo_root}" check-release-install-helper-prerequisites',
        'run_cmd make -C "${repo_root}" check-release-source-checkout-validation-sequence',
        'run_cmd env HOME="${tmp_home}" make -C "${repo_root}" install-user',
        'run_cmd_in_dir "${tmp_cwd}" "${helper_bin}" --version',
        'run_cmd_in_dir "${tmp_cwd}" "${helper_bin}" run "${hello_smoke}"',
        'run_cmd_in_dir "${tmp_cwd}" "${helper_bin}" run "${module_import_smoke}"',
    ):
        print(f"required_script={line}")
        if line not in script_text:
            failures.append(f"missing source-checkout validation script line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
