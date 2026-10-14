#!/usr/bin/env python3
"""Lock the Stage 9 manifest/lockfile schema SemVer rule to one package-manager owner lane."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
VJPM_CPP = ROOT / "src/package/vjpm.cpp"
PACKAGE_CPP = ROOT / "src/package/package.cpp"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
STAGE9_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
MAKEFILE = ROOT / "Makefile"

REQUIRED_VJPM_LINES = (
    'printf("\\nStage 9 manifest/lockfile schema SemVer contract:\\n");',
    'printf("  Compatibility is measured at the shipped on-disk package-manager schema boundary: vj.json\\n");',
    'printf("  field names/meanings used by the current CLI, dependency/devDependency/script object shapes,\\n");',
    'printf("  and the vj.lock lockfile_version plus package entry fields name/version/source/dependencies/integrity.\\n");',
    'printf("  MAJOR: rename/remove/change meaning of those existing schema fields, or require a new schema\\n");',
    'printf("  shape that the current shipped parser/writer cannot read as the same contract.\\n");',
    'printf("  MINOR: additive optional schema fields that older Stage 9 parsers safely ignore while the\\n");',
    'printf("  existing field meanings and accepted files stay compatible.\\n");',
    'printf("  PATCH: compatible parser/writer fixes, formatting normalization, or docs clarifications that\\n");',
    'printf("  preserve the accepted schema and field meanings above.\\n");',
)

REQUIRED_PACKAGE_CPP_LINES = (
    'lockfile->lockfile_version = "1";',
    '} else {',
    '            // Skip unknown field value',
    '} else if (strcmp(key, "dependencies") == 0) {',
    '} else if (strcmp(key, "scripts") == 0) {',
    '} else if (strcmp(key, "integrity") == 0) {',
)

REQUIRED_PACKAGE_DOC_LINES = (
    "## Stage 9 Manifest/Lockfile Schema SemVer Contract",
    "Treat `docs/project/RELEASE.md#stage-9-vjpm-manifest-and-lockfile-schema-semver-compatibility` as",
    "At Stage 9, manifest/lockfile schema compatibility is measured at the shipped on-disk",
    "- `vj.json` field names and field meanings used by the current CLI",
    "- the object shapes for `dependencies`, `devDependencies`, and `scripts`",
    "- the `vj.lock` top-level `lockfile_version`",
    "- `MAJOR`: rename, remove, or change the meaning of those existing schema fields, or require a new",
    "- `MINOR`: additive optional schema fields that older Stage 9 parsers safely ignore while the",
    "- `PATCH`: compatible parser/writer fixes, formatting normalization, or documentation",
    "Stdlib package API",
    "compatibility and `vjpm` CLI behavior/versioning remain separate semver children",
)

REQUIRED_RELEASE_DOC_LINES = (
    "## Stage 9 VJPM Manifest And Lockfile Schema SemVer Compatibility",
    "`define semver rules for manifest and lockfile schema evolution`.",
    "At Stage 9, manifest/lockfile schema compatibility is measured at the shipped on-disk",
    "- `vj.json` field names and field meanings used by the current CLI",
    "- the object shapes for `dependencies`, `devDependencies`, and `scripts`",
    "- the `vj.lock` top-level `lockfile_version`",
    "- the current per-package lock entry fields `name`, `version`, `source`, `dependencies`, and",
    "- `MAJOR`: rename, remove, or change the meaning of those existing schema fields, or require a new",
    "- `MINOR`: additive optional schema fields that older Stage 9 parsers safely ignore while the",
    "- `PATCH`: compatible parser/writer fixes, formatting normalization, or documentation",
    "This child does not own stdlib package API compatibility or `vjpm` CLI flag / exit-code /",
    "Run `make check-release-vjpm-manifest-lockfile-semver` after editing `src/package/vjpm.cpp`,",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-manifest-and-lockfile-schema-semver-compatibility` as the canonical owner for the Stage 9 package-manager child `define semver rules for manifest and lockfile schema evolution`: keep the shipped `vjpm` help surface, `src/package/package.cpp`, the package-manager docs, and `make check-release-vjpm-manifest-lockfile-semver` aligned on the same on-disk `vj.json` / `vj.lock` schema boundary instead of silently widening this rule into stdlib package API or CLI semver.",
)

REQUIRED_STAGE9_LINES = (
    "- [x] define semver rules for manifest and lockfile schema evolution",
    "Focused verification `zig build test-vjpm` and `make check-release-vjpm-manifest-lockfile-semver` passed on the current commit",
)

REQUIRED_MAKEFILE_LINES = (
    "check-release-vjpm-manifest-lockfile-semver:",
    "\t@python3 scripts/checks/release/check_release_vjpm_manifest_lockfile_semver.py",
)


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(VJPM_CPP.read_text(), REQUIRED_VJPM_LINES, failures, "vjpm help line")
    require_lines(PACKAGE_CPP.read_text(), REQUIRED_PACKAGE_CPP_LINES, failures, "package source line")
    require_lines(PACKAGE_DOC.read_text(), REQUIRED_PACKAGE_DOC_LINES, failures, "package doc line")
    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_DOC_LINES, failures, "release doc line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures, "contributing doc line")
    require_lines(STAGE9_DOC.read_text(), REQUIRED_STAGE9_LINES, failures, "Stage 9 queue line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKEFILE_LINES, failures, "Makefile line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 manifest/lockfile schema SemVer contract is aligned across the owner surfaces.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
