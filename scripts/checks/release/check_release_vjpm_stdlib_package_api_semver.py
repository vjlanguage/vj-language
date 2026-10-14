#!/usr/bin/env python3
"""Lock the Stage 9 stdlib package API SemVer rule to one package-manager owner lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
MAKEFILE = ROOT / "Makefile"

REQUIRED_VJPM_LINES = (
    'printf("\\nStage 9 stdlib package API SemVer contract:\\n");',
    'printf("  Compatibility is measured at the exported package API boundary: public package names,\\n");',
    'printf("  exported functions/types, required package entrypoints, and documented observable behavior.\\n");',
    'printf("  MAJOR: breaking that public API boundary in a published stdlib package.\\n");',
    'printf("  MINOR: backward-compatible exported API additions.\\n");',
    'printf("  PATCH: compatible behavior, fix, or documentation updates that preserve the exported API shape.\\n");',
)

REQUIRED_PACKAGE_DOC_LINES = (
    "## Stage 9 Stdlib Package API SemVer Contract",
    "Treat `docs/project/RELEASE.md#stage-9-vjpm-stdlib-package-api-semver-compatibility` as the",
    "At Stage 9, stdlib package API compatibility is measured at the exported package boundary:",
    "- public package names",
    "- exported functions and exported types",
    "- required package entrypoints that downstream packages import or invoke",
    "- documented observable behavior that those exported APIs promise to callers",
    "- `MAJOR`: breaking change to the exported stdlib package API boundary above",
    "- `MINOR`: backward-compatible exported API addition",
    "- `PATCH`: compatible behavior fix, implementation fix, or documentation clarification that keeps",
    "Manifest/lockfile schema",
    "evolution and `vjpm` CLI behavior/versioning remain separate semver children",
)

REQUIRED_RELEASE_DOC_LINES = (
    "## Stage 9 VJPM Stdlib Package API SemVer Compatibility",
    "`define semver rules for stdlib package API compatibility`.",
    "At Stage 9, stdlib package API compatibility is measured at the exported package boundary:",
    "- public package names",
    "- exported functions and exported types",
    "- required package entrypoints that downstream packages import or invoke",
    "- documented observable behavior that those exported APIs promise to callers",
    "- `MAJOR`: breaking change to the exported stdlib package API boundary above",
    "- `MINOR`: backward-compatible exported API addition",
    "- `PATCH`: compatible behavior fix, implementation fix, or documentation clarification that keeps",
    "This child does not own manifest schema evolution, lockfile schema evolution, or `vjpm` CLI flag /",
    "Run `make check-release-vjpm-stdlib-package-api-semver` after editing `src/package/vjpm.cpp`,",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-stdlib-package-api-semver-compatibility` as the canonical owner for the Stage 9 package-manager child `define semver rules for stdlib package API compatibility`: keep the shipped `vjpm` help surface, the package-manager docs, and `make check-release-vjpm-stdlib-package-api-semver` aligned on the same exported-stdlib-package API boundary instead of silently widening this rule into manifest/lockfile or CLI semver.",
)

REQUIRED_STAGE9_LINES = (
    "- [x] define semver rules for stdlib package API compatibility",
    "Focused verification `zig build test-vjpm` and `make check-release-vjpm-stdlib-package-api-semver` passed on the current commit",
)

REQUIRED_MAKEFILE_LINES = (
    "check-release-vjpm-stdlib-package-api-semver:",
    "\t@python3 scripts/checks/release/check_release_vjpm_stdlib_package_api_semver.py",
)


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(VJPM_CPP.read_text(), REQUIRED_VJPM_LINES, failures, "vjpm help line")
    require_lines(PACKAGE_DOC.read_text(), REQUIRED_PACKAGE_DOC_LINES, failures, "package doc line")
    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_DOC_LINES, failures, "release doc line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures, "contributing doc line")
    require_lines(STAGE9_DOC.read_text(), REQUIRED_STAGE9_LINES, failures, "Stage 9 queue line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKEFILE_LINES, failures, "Makefile line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 stdlib package API SemVer contract is aligned across the owner surfaces.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
