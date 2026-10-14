#!/usr/bin/env python3
"""Lock the Stage 9 support-tier classification for shipped `vjpm outdated` / `audit` / `cache clean`."""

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
    "- [x] classify `outdated` / `audit` / `cache`",
]

REQUIRED_RELEASE_LINES = [
    "## Stage 9 `vjpm outdated` / `audit` / `cache clean` Classification",
    "Use this section as the single release-governance owner for the Stage 9 package-manager child",
    "`classify `outdated` / `audit` / `cache``.",
    "At Stage 9, `outdated`, `audit`, and `cache clean` are classified as shipped `experimental`",
    "commands: they are not placeholders, they do have public CLI dispatch today, and they must not be",
    "presented as `GA` package-manager features until registry freshness, vulnerability-data, and",
    "cache-policy guarantees land with broader focused release proof on the same owner lane.",
    "Run `make check-release-vjpm-outdated-audit-cache-classification` after editing",
]

REQUIRED_PACKAGE_LINES = [
    "## Stage 9 `outdated` / `audit` / `cache clean` Classification",
    "Use this section as the Stage 9 owner for the current package-manager child `classify `outdated` / `audit` / `cache``.",
    "`outdated`, `audit`, and `cache clean` are classified as shipped `experimental` commands at Stage 9.",
    "They already have real `src/package/vjpm.cpp` dispatch plus dedicated CLI behavior proof in",
    "`tests/package/test_vjpm.cpp`, so they are not `Beta-only placeholders`.",
    "Until broader registry freshness, vulnerability-data, and cache-policy guarantees gain the same",
    "focused release proof as the core package lifecycle, do not present `outdated`, `audit`, or",
    "`cache clean` as `GA` package-manager features.",
]

REQUIRED_CONTRIBUTING_LINES = [
    "- Run `make check-release-vjpm-outdated-audit-cache-classification` after editing `src/package/vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording about the Stage 9 classification of `outdated` / `audit` / `cache`.",
    "- Treat `docs/project/RELEASE.md#stage-9-vjpm-outdated--audit--cache-clean-classification` as the canonical owner for the Stage 9 package-manager child `classify `outdated` / `audit` / `cache``: keep the shipped `experimental` decision aligned with the real `vjpm` dispatch, the package-manager docs, and the current focused behavior-proof lane.",
]

REQUIRED_SOURCE_LINES = [
    'printf("  outdated/audit/cache clean are shipped experimental maintenance commands: they are\\n");',
    'printf("  real CLI dispatch today, but broader registry freshness, security, and cache policy remain provisional.\\n");',
]

REQUIRED_MAKE_LINES = [
    "check-release-vjpm-outdated-audit-cache-classification:",
    "\t@python3 scripts/checks/release/check_release_vjpm_outdated_audit_cache_classification.py",
    "\t@$(MAKE) check-release-vjpm-outdated-audit-cache-classification",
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
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release outdated/audit/cache classification line")
    require_lines(package_text, REQUIRED_PACKAGE_LINES, failures, "package outdated/audit/cache classification line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing outdated/audit/cache classification line")
    require_lines(source_text, REQUIRED_SOURCE_LINES, failures, "vjpm source outdated/audit/cache classification line")
    require_lines(makefile_text, REQUIRED_MAKE_LINES, failures, "Makefile outdated/audit/cache classification wiring")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 `vjpm outdated` / `audit` / `cache clean` classification stays locked to the shipped experimental lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
