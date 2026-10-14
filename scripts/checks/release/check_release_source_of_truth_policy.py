#!/usr/bin/env python3
"""
Lock the aggregate Stage 9 release truth-source proof lane.

This focused checker keeps the canonical release owner, current release state,
and public/archive truth-source status on one explicit aggregate proof path so
the GA gate can close on a single maintained verification command.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-source-of-truth:",
    "\t@$(MAKE) check-release-current-state",
    "\t@$(MAKE) check-release-readiness-owner",
    "\t@$(MAKE) check-release-readiness-summary",
    "\t@$(MAKE) check-release-readiness-doc-status",
    "\t@$(MAKE) check-release-doc-truth-source-status",
    "\t@$(MAKE) check-release-archive-reference-doc-status",
    "\t@python3 scripts/checks/release/check_release_source_of_truth_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Release Truth-Source Proof",
    "Treat `make check-release-source-of-truth` as the aggregate Stage 9 proof that one obvious release-readiness source of truth is both named and maintained.",
    "Treat this section as the canonical owner for the Stage 9 GA child `overlapping release-adjacent docs stay reference/archive only instead of competing as current owners`.",
    "This aggregate lane must keep the canonical current-owner path, the current public release-state wording, the fixed release-readiness summary contract, the adjacent-doc status boundary, the public truth-source status registry, and the archive/reference status registry green together before the GA launch gate may treat release-truth ownership as closed.",
    "Run `make check-release-source-of-truth` after editing `docs/project/RELEASE.md`, `README.md`, `docs/README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/project/VERSIONING.md`, `docs/project/CHANGELOG.md`, or the Stage 9 release-truth queue docs so the whole truth-source lane stays executable instead of depending on scattered per-doc checks.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Add one authoritative \"release readiness\" doc that summarizes current blockers and latest truth",
    "  - [x] pick the canonical release-readiness document path",
    "  - [x] define which status dimensions it must summarize: blockers, current maturity, supported surfaces, pending gates, latest evidence",
    "  - [x] mark overlapping older docs as archive/reference so they stop competing as truth sources",
    "    - Progress (2026-07-01): `VJ Language C++ source-layer root cause` was checked first and ruled out again for this umbrella because the blocker was not another compiler/runtime defect but the GA/docs lane still lacked one aggregate proof command that kept the now-split release-owner truth-source checks together. `docs/project/RELEASE.md` now adds `Canonical Release Truth-Source Proof`, `Makefile` now exposes `make check-release-source-of-truth`, and new focused checker `scripts/checks/release/check_release_source_of_truth_policy.py` now locks that aggregate lane over the canonical owner path, current release-state wording, summary contract, adjacent-doc status, public truth-source status, and archive/reference status. Focused verification remains `make check-release-source-of-truth`, which closes the umbrella `Add one authoritative \"release readiness\" doc that summarizes current blockers and latest truth`; the next active child in document order is `classify README / FAQ / stage docs / release-readiness docs by truth-source status` under `Define which docs are historical/archive and which docs are current source-of-truth`.",
    "- [x] Define which docs are historical/archive and which docs are current source-of-truth",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-source-of-truth` after editing `docs/project/RELEASE.md`, `README.md`, `docs/README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/project/VERSIONING.md`, `docs/project/CHANGELOG.md`, `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `scripts/checks/release/check_release_source_of_truth_policy.py`, or contributor-facing wording about the aggregate Stage 9 release truth-source lane.",
    "- Treat `docs/project/RELEASE.md#canonical-release-truth-source-proof` as the canonical owner for the Stage 9 GA child `overlapping release-adjacent docs stay reference/archive only instead of competing as current owners`: keep the canonical owner path, current release-state wording, fixed release-readiness summary contract, adjacent-doc status boundary, public truth-source status registry, and archive/reference status registry aligned on `make check-release-source-of-truth` instead of letting the GA launch gate drift behind the already-maintained proof lane.",
)

REQUIRED_GA_LINES: tuple[str, ...] = (
    "  - [x] overlapping release-adjacent docs stay reference/archive only instead of competing as current owners",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `include/vj/version.hpp`, `src/main.cpp`, and `src/repl/repl.cpp` and ruled out because the current source/build release identity already remained aligned on `v1.0.0-beta.1`, while the maintained adjacent-doc status, public truth-source status, archive/reference status, and aggregate source-of-truth proof lanes were already green on the same release-owner surface.",
    "    - The remaining blocker was stale GA launch-gate ownership only: `docs/project/RELEASE.md#canonical-release-truth-source-proof` still named only the broader product queue truth-source lane, and contributor guidance still lacked the same GA binding, so this exact GA child remained open even though `make check-release-source-of-truth` already proved the maintained release-truth ownership path.",
    "    - `docs/project/RELEASE.md` now treats `Canonical Release Truth-Source Proof` as the canonical owner for this exact GA child too, `docs/CONTRIBUTING.md` routes contributor-facing release-truth edits through that shared owner, and `scripts/checks/release/check_release_source_of_truth_policy.py` now requires the GA launch-gate child to stay closed against the same maintained `make check-release-source-of-truth` proof lane. Focused verification `make check-release-source-of-truth` passed on the current commit, which closes this child, closes the parent `Keep one authoritative release-readiness doc and mark historical docs as archive/reference where needed`, and leaves the next unchecked GA item in document order as `README, FAQ, stages, changelog, and versioning docs no longer contradict each other`.",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile release-source-of-truth line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release source-of-truth line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 source-of-truth line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing source-of-truth line: {line}")

    for line in REQUIRED_GA_LINES:
        print(f"required_ga={line}")
        if line not in ga_text:
            failures.append(f"missing GA launch-gate source-of-truth line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
