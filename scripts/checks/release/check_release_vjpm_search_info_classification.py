#!/usr/bin/env python3
"""Lock the Stage 9 support-tier classification for the documented `vjpm search` / `info` surfaces."""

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
    "- [x] classify `search` / `info`",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 `vjpm search` / `info` Classification",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`classify `search` / `info``.",
    "At Stage 9, `search` and `info` are classified as `Beta-only placeholders`: they are not shipped",
    "CLI commands, they have no public `vjpm search` or `vjpm info` dispatch, and they must not be",
    "presented as `experimental`, `GA`, or as supported package-discovery onboarding paths until a",
    "VJ-owned public registry, real CLI dispatch, and focused behavior proof land together on the same",
    "owner lane.",
    "Run `make check-release-vjpm-search-info-classification` after editing `src/package/vjpm.cpp`,",
]

REQUIRED_PACKAGE_LINES = [
    "## Stage 9 `search` / `info` Classification",
    "Use this section as the Stage 9 owner for the current package-manager child `classify `search` / `info``.",
    "`search` and `info` are classified as `Beta-only placeholders` at Stage 9. They are named only so",
    "the package docs, `vjpm --help`, and release-governance surfaces can truthfully say that no public",
    "`vjpm search` or `vjpm info` dispatch is shipped yet.",
    "Until a shipped public registry exists and the real `src/package/vjpm.cpp` CLI dispatch lands with",
    "focused behavior proof, do not present `search` or `info` as shipped `experimental` commands, GA",
    "features, or supported package-discovery onboarding paths.",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-search-info-classification` after editing `src/package/vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about the Stage 9 classification of `search` / `info`.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-search--info-classification` as the canonical owner for the Stage 9 package-manager child `classify `search` / `info``: keep the `Beta-only placeholder` decision aligned with the shipped `vjpm --help` text, the package-manager docs, and the no-public-registry Stage 9 distribution decision.",
]

REQUIRED_SOURCE_LINES = [
    'printf("  search/info are classified as Beta-only placeholders until a shipped public\\n");',
    'printf("  registry and real CLI dispatch exist together on the same Stage 9 proof lane.\\n");',
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-search-info-classification:",
    "\t@python3 scripts/checks/release/check_release_vjpm_search_info_classification.py",
    "\t@$(MAKE) check-release-vjpm-search-info-classification",
]


def require_lines(text: str, required: list[str], failures: list[str], label: str) -> None:
    for line in required:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    stage9_text = STAGE9_DOC.read_text(encoding="utf-8", errors="ignore")
    release_text = RELEASE_DOC.read_text(encoding="utf-8", errors="ignore")
    package_text = PACKAGE_DOC.read_text(encoding="utf-8", errors="ignore")
    contributing_text = CONTRIBUTING_DOC.read_text(encoding="utf-8", errors="ignore")
    source_text = VJPM_CPP.read_text(encoding="utf-8", errors="ignore")
    makefile_text = MAKEFILE.read_text(encoding="utf-8", errors="ignore")
    failures: list[str] = []

    require_lines(stage9_text, REQUIRED_STAGE9_LINES, failures, "Stage 9 line")
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release search/info-classification line")
    require_lines(package_text, REQUIRED_PACKAGE_LINES, failures, "package search/info-classification line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing search/info-classification line")
    require_lines(source_text, REQUIRED_SOURCE_LINES, failures, "vjpm source search/info-classification line")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile search/info-classification wiring")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 `vjpm search` / `info` classification stays locked to the Beta-only placeholder lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
