#!/usr/bin/env python3
"""Lock the Stage 9 support-tier classification for the documented `vjpm publish` surface."""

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
    "- [x] classify `publish`",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 `vjpm publish` Classification",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`classify `publish``.",
    "At Stage 9, `publish` is classified as a `Beta-only placeholder` for public package distribution:",
    "the real `vjpm publish` CLI dispatch now exists for the focused `VJPM_REGISTRY=file://...`",
    "validation lane, but it must not be presented as a shipped `experimental` command, a `GA` feature,",
    "or the default onboarding path until one shipped public package-distribution lane and its behavior",
    "proof land together on the same owner lane. An npm-style distribution lane is acceptable transition",
    "scope; a VJ-owned public registry remains later ecosystem work.",
    "Run `make check-release-vjpm-publish-classification` after editing `src/package/vjpm.cpp`,",
]

REQUIRED_PACKAGE_LINES = [
    "## Stage 9 `publish` Classification",
    "Use this section as the Stage 9 owner for the current package-manager child `classify `publish``.",
    "`publish` is classified as a `Beta-only placeholder` at Stage 9. It is named only so the package",
    "docs, `vjpm --help`, and release-governance surfaces can truthfully say that the only shipped",
    "`vjpm publish` dispatch is the focused `VJPM_REGISTRY=file://...` validation lane.",
    "Until a shipped public package-distribution lane and its behavior proof land, do not present",
    "`publish` as a shipped `experimental` command, a GA feature, or the default onboarding path. An",
    "npm-style distribution lane is acceptable transition scope; a VJ-owned public registry remains",
    "later ecosystem work.",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-publish-classification` after editing `src/package/vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about the Stage 9 classification of `publish`.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-publish-classification` as the canonical owner for the Stage 9 package-manager child `classify `publish``: keep the `Beta-only placeholder` decision aligned with the shipped `vjpm --help` text, the package-manager docs, and the no-public-registry Stage 9 distribution decision.",
]

REQUIRED_SOURCE_LINES = [
    'printf("  publish is classified as a Beta-only placeholder until a shipped public package-distribution lane exists and\\n");',
    'printf("  the shipped package-distribution proof lane closes on the same Stage 9 owner path.\\n");',
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-publish-classification:",
    "\t@python3 scripts/checks/release/check_release_vjpm_publish_classification.py",
    "\t@$(MAKE) check-release-vjpm-publish-classification",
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
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release publish-classification line")
    require_lines(package_text, REQUIRED_PACKAGE_LINES, failures, "package publish-classification line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing publish-classification line")
    require_lines(source_text, REQUIRED_SOURCE_LINES, failures, "vjpm source publish-classification line")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile publish-classification wiring")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 `vjpm publish` classification stays locked to the Beta-only placeholder lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
