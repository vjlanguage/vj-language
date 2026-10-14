#!/usr/bin/env python3
"""
Lock the Stage 9 stale-claim cleanup lane for subsystem-level maturity wording.

This focused checker keeps the current child executable after the stale-claim
inventory was split into per-surface cleanup work.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_TODO_LINES: tuple[str, ...] = (
    "- [x] inventory subsystem-level production-ready claims that overstate current product maturity",
    "- [x] downgrade `docs/analysis/cli-tools-analysis.md` so it no longer presents the current CLI surface as public production-ready release evidence",
    "`docs/analysis/cli-tools-analysis.md` now states that the repo has six implemented CLI-oriented tools in maintainer/developer workflows while the current public Stage 9 release contract ships only `vj` and keeps the line on `Alpha / early Beta`",
    "- [x] downgrade or quarantine the stale `docs/stages/stage8/string-interpolation-complete.md` production-ready front-end claim",
    "`docs/stages/stage8/string-interpolation-complete.md` now declares itself a historical Stage 8 implementation snapshot, routes current maturity/release truth to `docs/project/RELEASE.md#current-public-maturity-model` plus `docs/project/RELEASE.md#current-public-release-state`, and no longer describes the front-end as \"production-ready\"; `docs/stages/stage8/stage8-roadmap.md` now labels that link as historical implementation documentation rather than current public release-readiness evidence.",
    "Focused checker `scripts/checks/release/check_release_subsystem_maturity_inventory.py` now locks both the historical-report quarantine wording and the roadmap-link downgrade under the same focused verification `make check-release-subsystem-maturity-inventory`.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-subsystem-maturity-inventory:",
    "\t@python3 scripts/checks/release/check_release_subsystem_maturity_inventory.py",
)

README_LINK = "- [CLI Tools Analysis](docs/analysis/cli-tools-analysis.md)"
CLI_DOWNGRADED_CLAIM = "**What We Have**: 6 implemented CLI-oriented tools in the repo-maintainer/developer workflow, but they are not public Stage 9 GA proof by themselves."
CLI_RELEASE_STATUS = "**Status**: VJ currently has 6 implemented CLI-oriented tools in the source tree, but the public Stage 9 release contract still ships only `vj` and the overall line remains `Alpha / early Beta`."
CLI_RELEASE_OWNER = "Public readiness and shipped-binary truth should be read from `docs/project/RELEASE.md#current-public-release-state` and `docs/project/RELEASE.md#stage-9-public-install-binary-inventory`, not from this historical subsystem analysis in isolation."
STAGE8_LINK = "**Documentation**: See historical implementation snapshot `docs/stages/stage8/string-interpolation-complete.md` (not current public release-readiness evidence; use `docs/project/RELEASE.md` for current maturity/release state)"
STAGE8_HISTORY_NOTE = "This is a historical Stage 8 implementation snapshot, not the current public"
STAGE8_MATURITY_OWNER = "- `docs/project/RELEASE.md#current-public-maturity-model`"
STAGE8_RELEASE_OWNER = "- `docs/project/RELEASE.md#current-public-release-state`"
STAGE8_HISTORICAL_SUMMARY = "At this historical checkpoint, string interpolation was **75% complete** and"
STAGE8_STALE_CLAIM = "The front-end (lexer, parser, semantic) is production-ready with comprehensive test coverage."


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    readme_text = (repo_root / "README.md").read_text(encoding="utf-8", errors="ignore")
    cli_analysis_text = (repo_root / "docs/analysis/cli-tools-analysis.md").read_text(encoding="utf-8", errors="ignore")
    stage8_roadmap_text = (repo_root / "docs/stages/stage8/stage8-roadmap.md").read_text(encoding="utf-8", errors="ignore")
    stage8_report_text = (repo_root / "docs/stages/stage8/string-interpolation-complete.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile subsystem-maturity-inventory line: {line}")

    for line in REQUIRED_TODO_LINES:
        print(f"required_todo={line}")
        if line not in todo_text:
            failures.append(f"missing Stage 9 subsystem-maturity stale-claim line: {line}")

    print(f"required_readme_link={README_LINK}")
    if README_LINK not in readme_text:
        failures.append("README no longer links docs/analysis/cli-tools-analysis.md; update the inventory child before closing it")

    print(f"required_cli_claim={CLI_DOWNGRADED_CLAIM}")
    if CLI_DOWNGRADED_CLAIM not in cli_analysis_text:
        failures.append("docs/analysis/cli-tools-analysis.md is missing the downgraded CLI maturity summary")

    print(f"required_cli_status={CLI_RELEASE_STATUS}")
    if CLI_RELEASE_STATUS not in cli_analysis_text:
        failures.append("docs/analysis/cli-tools-analysis.md is missing the Stage 9 Alpha / early Beta CLI status wording")

    print(f"required_cli_owner={CLI_RELEASE_OWNER}")
    if CLI_RELEASE_OWNER not in cli_analysis_text:
        failures.append("docs/analysis/cli-tools-analysis.md is missing the release-owner routing note")

    if "6 production-ready CLI tools" in cli_analysis_text:
        failures.append("docs/analysis/cli-tools-analysis.md still contains the stale \"6 production-ready CLI tools\" claim")

    print(f"required_stage8_link={STAGE8_LINK}")
    if STAGE8_LINK not in stage8_roadmap_text:
        failures.append("docs/stages/stage8/stage8-roadmap.md is missing the downgraded historical-report link wording")

    print(f"required_stage8_history_note={STAGE8_HISTORY_NOTE}")
    if STAGE8_HISTORY_NOTE not in stage8_report_text:
        failures.append("docs/stages/stage8/string-interpolation-complete.md is missing the historical Stage 8 quarantine note")

    print(f"required_stage8_maturity_owner={STAGE8_MATURITY_OWNER}")
    if STAGE8_MATURITY_OWNER not in stage8_report_text:
        failures.append("docs/stages/stage8/string-interpolation-complete.md is missing the current public maturity owner link")

    print(f"required_stage8_release_owner={STAGE8_RELEASE_OWNER}")
    if STAGE8_RELEASE_OWNER not in stage8_report_text:
        failures.append("docs/stages/stage8/string-interpolation-complete.md is missing the current public release-state owner link")

    print(f"required_stage8_historical_summary={STAGE8_HISTORICAL_SUMMARY}")
    if STAGE8_HISTORICAL_SUMMARY not in stage8_report_text:
        failures.append("docs/stages/stage8/string-interpolation-complete.md is missing the downgraded historical conclusion wording")

    if STAGE8_STALE_CLAIM in stage8_report_text:
        failures.append("docs/stages/stage8/string-interpolation-complete.md still contains the stale production-ready front-end claim")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
