#!/usr/bin/env python3
"""Lock the Stage 9 decision about whether any extra vjpm commands are still GA-blocking."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
MAKEFILE = ROOT / "Makefile"

REQUIRED_STAGE9_LINES = [
    "- [x] record the exact remaining `vjpm` command implementations, if any, that are still required before first GA",
]

REQUIRED_RELEASE_LINES = [
    "## Remaining VJPM Commands Required Before First GA",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`record the exact remaining `vjpm` command implementations, if any, that are still required before first GA`.",
    "The current Stage 9 remaining GA-required `vjpm` command set is empty.",
    "- public onboarding stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` path",
    "- package-manager-based public distribution stays off the default onboarding lane until one shipped public package-distribution lane is explicitly owned and verified",
    "- documented-but-unshipped `publish`, `search`, `info`, `login`, `config`, and `-g` / `--global`",
    "Run `make check-release-vjpm-remaining-ga-required-commands` after editing `src/package/vjpm.cpp`,",
]

REQUIRED_PACKAGE_DOC_LINES = [
    "## Remaining VJPM Commands Required Before First GA",
    "Use this section as the Stage 9 owner for the current package-manager child",
    "`record the exact remaining `vjpm` command implementations, if any, that are still required before first GA`.",
    "The current Stage 9 remaining GA-required `vjpm` command set is empty.",
    "- the shipped first-GA public onboarding path remains the unpacked release bundle `bin/vj` path",
    "- package-manager-based public distribution stays off the default onboarding lane until one shipped public package-distribution lane is explicitly owned and verified",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-remaining-ga-required-commands` after editing `src/package/vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about whether any additional `vjpm` command implementation is still required before first GA.",
    "- Treat `docs/project/RELEASE.md#remaining-vjpm-commands-required-before-first-ga` as the canonical owner for the Stage 9 package-manager child `record the exact remaining `vjpm` command implementations, if any, that are still required before first GA`: keep the no-extra-command decision aligned with the shipped `vjpm --help` surface, the package-manager docs, the no-public-registry GA decision, and the explicit placeholder/future-work inventory.",
]

REQUIRED_SOURCE_LINES = [
    'printf("  No additional vjpm command implementations are required for the first GA release while\\n");',
    'printf("  public onboarding stays on that release bundle path and package-manager distribution remains out of scope.\\n");',
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-remaining-ga-required-commands:",
    "\t@python3 scripts/checks/release/check_release_vjpm_remaining_ga_required_commands.py",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    stage9_text = STAGE9_DOC.read_text()
    release_text = RELEASE_DOC.read_text()
    package_text = PACKAGE_DOC.read_text()
    contributing_text = CONTRIBUTING_DOC.read_text()
    source_text = VJPM_CPP.read_text()
    makefile_text = MAKEFILE.read_text()
    failures: list[str] = []

    require_lines(stage9_text, REQUIRED_STAGE9_LINES, failures, "Stage 9 line")
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release decision line")
    require_lines(package_text, REQUIRED_PACKAGE_DOC_LINES, failures, "package doc decision line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing decision line")
    require_lines(source_text, REQUIRED_SOURCE_LINES, failures, "vjpm source decision line")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile decision line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm remaining GA-required command decision matches the shipped Stage 9 scope.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
