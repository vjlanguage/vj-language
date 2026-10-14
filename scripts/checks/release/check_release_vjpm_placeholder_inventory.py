#!/usr/bin/env python3
"""Lock the Stage 9 vjpm placeholder/absent command inventory to the real CLI boundary."""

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
    "- [x] inventory documented aliases and option variants that exist but still lack dedicated behavior assertions",
    "- [x] inventory documented commands that are still placeholders or absent",
]

REQUIRED_RELEASE_LINES = [
    "## Documented VJPM Commands Still Placeholder or Absent",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`inventory documented commands that are still placeholders or absent`.",
    "| `publish` | focused `src/package/vjpm.cpp` file-backed dispatch plus `docs/project/RELEASE.md#stage-9-vjpm-registry-e2e-validation-split` | Beta-only placeholder for public package distribution: the shipped CLI only dispatches `publish` on the focused `VJPM_REGISTRY=file://...` validation lane, not as a shipped default-onboarding or public package-distribution flow. |",
    "| `search` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-truth-surface` | Placeholder/absent on the shipped CLI; no public `vjpm search` dispatch exists yet. |",
    "| `info` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-truth-surface` | Placeholder/absent on the shipped CLI; no public `vjpm info` dispatch exists yet. |",
    "| `login` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-truth-surface` | Placeholder/absent on the shipped CLI; authenticated registry login is not a current Stage 9 CLI contract. |",
    "| `config` | `src/package/vjpm.cpp` not-shipped list plus the focused `VJPM_REGISTRY=file://...` environment contract | Placeholder/absent on the shipped CLI; registry configuration remains environment-only for focused validation. |",
    "| Global package installation via `-g` / `--global` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-install-mode-decision` | Placeholder/absent on the shipped CLI; package-manager-based public installation remains out of scope. |",
    "Run `make check-release-vjpm-placeholder-inventory` after editing `src/package/vjpm.cpp`,",
]

REQUIRED_PACKAGE_DOC_LINES = [
    "## Documented Commands Still Placeholder or Absent",
    "Use this inventory as the Stage 9 owner for documented `vjpm` commands that are still named in",
    "| `publish` | focused `src/package/vjpm.cpp` file-backed dispatch plus `docs/project/RELEASE.md#stage-9-vjpm-registry-e2e-validation-split` | Beta-only placeholder for public package distribution: the shipped CLI only dispatches `publish` on the focused `VJPM_REGISTRY=file://...` validation lane, not as a shipped default-onboarding or public package-distribution flow. |",
    "| `search` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-truth-surface` | Placeholder/absent on the shipped CLI; no public `vjpm search` dispatch exists yet. |",
    "| `info` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-truth-surface` | Placeholder/absent on the shipped CLI; no public `vjpm info` dispatch exists yet. |",
    "| `login` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-truth-surface` | Placeholder/absent on the shipped CLI; authenticated registry login is not a current Stage 9 CLI contract. |",
    "| `config` | `src/package/vjpm.cpp` not-shipped list plus the focused `VJPM_REGISTRY=file://...` environment contract below | Placeholder/absent on the shipped CLI; registry configuration remains environment-only for focused validation. |",
    "| Global package installation via `-g` / `--global` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-install-mode-decision` | Placeholder/absent on the shipped CLI; package-manager-based public installation remains out of scope. |",
    "Treat these surfaces as explicitly absent until the real `vjpm` dispatch adds them together with",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-placeholder-inventory` after editing `src/package/vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about which documented `vjpm` commands still remain placeholder-only or absent.",
    "- Treat `docs/project/RELEASE.md#documented-vjpm-commands-still-placeholder-or-absent` as the canonical owner for the Stage 9 package-manager child `inventory documented commands that are still placeholders or absent`: keep that absence inventory aligned with the shipped `vjpm --help` not-shipped list in `src/package/vjpm.cpp`, the package-manager truth surface, and the current public-install/package-source boundaries.",
]

REQUIRED_SOURCE_LINES = [
    'printf("\\nRegistry/public-package surfaces still not shipped at Stage 9:\\n");',
    'printf("  publish remains limited to the focused VJPM_REGISTRY=file://... validation lane,\\n");',
    'printf("  not a shipped default-onboarding or public package-distribution command.\\n");',
    'printf("  search, info, login, config\\n");',
    'printf("  publish is classified as a Beta-only placeholder until a shipped public package-distribution lane exists and\\n");',
    'printf("  global package installation via -g/--global\\n");',
    'printf("  registry/private-package CLI flows that depend on those commands\\n");',
]

FORBIDDEN_SOURCE_LINES = [
    'else if (strcmp(command, "search") == 0) {',
    'else if (strcmp(command, "info") == 0) {',
    'else if (strcmp(command, "login") == 0) {',
    'else if (strcmp(command, "config") == 0) {',
    'strcmp(command, "--global")',
    'strcmp(command, "-g")',
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-placeholder-inventory:",
    "\t@python3 scripts/checks/release/check_release_vjpm_placeholder_inventory.py",
    "\t@$(MAKE) check-release-vjpm-command-surface",
    "\t@$(MAKE) check-release-vjpm-unshipped-ecosystem",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def forbid_lines(text: str, forbidden: list[str], failures: list[str], label: str) -> None:
    for line in forbidden:
        if line in text:
            failures.append(f"stale {label} still present: {line}")


def main() -> int:
    stage9_text = STAGE9_DOC.read_text()
    release_text = RELEASE_DOC.read_text()
    package_text = PACKAGE_DOC.read_text()
    contributing_text = CONTRIBUTING_DOC.read_text()
    source_text = VJPM_CPP.read_text()
    makefile_text = MAKEFILE.read_text()
    failures: list[str] = []

    require_lines(stage9_text, REQUIRED_STAGE9_LINES, failures, "Stage 9 line")
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release inventory line")
    require_lines(package_text, REQUIRED_PACKAGE_DOC_LINES, failures, "package doc inventory line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing inventory line")
    require_lines(source_text, REQUIRED_SOURCE_LINES, failures, "vjpm source boundary line")
    forbid_lines(source_text, FORBIDDEN_SOURCE_LINES, failures, "unsupported vjpm dispatch")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile inventory lane")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("vjpm placeholder/absent command inventory matches the shipped Stage 9 CLI boundary.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
