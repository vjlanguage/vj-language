#!/usr/bin/env python3
"""
Focused Stage 9 checker for the public Node/Go-class competitiveness boundary.

This keeps the release owner, contributor guidance, and Stage 9 queue aligned
so public docs cannot quietly turn architectural comparison language or narrow
benchmark lanes into broad Node/Go-class competitiveness claims.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-competitiveness-claims:",
    "\t@python3 scripts/checks/release/check_release_competitiveness_claims.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Public Node/Go-Class Competitiveness Claim Boundary",
    "For Stage 9, VJ does not yet have a public Node/Go-class competitiveness claim.",
    "Do not let public docs, release notes, benchmark summaries, or Express/framework comparisons imply that VJ already matches or beats Node-, Go-, or similar production-runtime/toolchain classes unless the exact claim points at current archived evidence from the matching owned benchmark lane and the same change promotes that scope explicitly.",
    "Comparative architecture language is still allowed when it describes product shape or ownership boundaries, but it must stay descriptive rather than promotional until a later release owner promotes a measured competitiveness claim.",
    "Treat broad phrases such as faster-than-Node, Go-class throughput, web-server competitiveness, or production-gateway capacity as internal-only positioning unless a named Stage 9 benchmark archive entry and release owner explicitly back that exact scope.",
    "Run `make check-release-competitiveness-claims` after editing this section, public maturity/performance wording, release-note competitiveness language, or the Stage 9 queue item for competitiveness claims so the owner boundary stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-competitiveness-claims` after editing public performance wording, public architecture-comparison wording, release-note competitiveness language, or the Stage 9 competitiveness-claim queue item.",
    "- Treat `docs/project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary` as the canonical owner for Node/Go-class competitiveness wording: public docs may compare architecture or supported surface shape descriptively, but they must not imply broad competitiveness with Node-, Go-, or similar production-runtime/toolchain classes unless one exact owned benchmark lane and archived release evidence are promoted for that same scope.",
)

REQUIRED_README_LINES: tuple[str, ...] = (
    "A systems-oriented scripting language designed for game development, web development, and typed application/runtime workflows.",
    "Treat [docs/project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary](docs/project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary) as the canonical owner for public Node/Go-class competitiveness wording and broad performance-positioning claims.",
)

REQUIRED_FAQ_LINES: tuple[str, ...] = (
    "These comparisons describe runtime shape, language ergonomics, and tooling boundaries only.",
    "Treat [../project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary](../project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary) as the canonical owner for any public Node/Go-class competitiveness wording or broad performance-positioning claims.",
    "| Performance claims | See owned benchmark lanes in `docs/project/RELEASE.md` | Depends on engine/runtime/workload |",
    "| Compile/build claims | See owned benchmark lanes in `docs/project/RELEASE.md` | Depends on toolchain/workload |",
    "| Performance claims | See owned benchmark lanes in `docs/project/RELEASE.md` | Depends on workload and release profile |",
    "| Performance claims | See owned benchmark lanes in `docs/project/RELEASE.md` | Depends on interpreter/runtime/workload |",
)

REQUIRED_EXPRESS_LINES: tuple[str, ...] = (
    "Treat [../project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary](../project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary) as the canonical owner for public Node/Go-class competitiveness wording, including broad Express/web performance positioning.",
)

REQUIRED_TODO_LINES: tuple[str, ...] = (
    "- [x] Identify slow paths hidden by tests but visible to real users, especially in router/profile scenarios",
    "- [x] Turn benchmark output into tracked release evidence instead of ad-hoc one-off notes",
    "- [x] Ensure docs stop implying Node/Go-class competitiveness unless backed by current measured evidence",
    "  - [x] define the canonical release-owner boundary for Node/Go-class competitiveness claims",
    "  - [x] route public README/FAQ/Express wording back to that owner instead of making ad-hoc competitiveness implications",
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
    readme_text = (repo_root / "README.md").read_text(encoding="utf-8", errors="ignore")
    faq_text = (repo_root / "docs/guides/FAQ.md").read_text(encoding="utf-8", errors="ignore")
    express_text = (repo_root / "docs/express/vj-express-framework.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    todo_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile competitiveness line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release competitiveness line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing competitiveness line: {line}")

    for line in REQUIRED_README_LINES:
        print(f"required_readme={line}")
        if line not in readme_text:
            failures.append(f"missing README competitiveness line: {line}")

    for line in REQUIRED_FAQ_LINES:
        print(f"required_faq={line}")
        if line not in faq_text:
            failures.append(f"missing FAQ competitiveness line: {line}")

    for line in REQUIRED_EXPRESS_LINES:
        print(f"required_express={line}")
        if line not in express_text:
            failures.append(f"missing Express competitiveness line: {line}")

    for line in REQUIRED_TODO_LINES:
        print(f"required_todo={line}")
        if line not in todo_text:
            failures.append(f"missing Stage 9 competitiveness queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
