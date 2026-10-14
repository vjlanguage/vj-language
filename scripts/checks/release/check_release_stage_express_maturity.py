#!/usr/bin/env python3
"""
Lock stage and Express public-doc maturity wording to the current Stage 9 release truth.

This focused Stage 9 check keeps the roadmap overview plus the public Express
docs aligned to docs/project/RELEASE.md instead of drifting back to stale
"not started", production-ready, or versionless GA wording.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


REQUIRED_STAGE_LINES: tuple[str, ...] = (
    "vjlanguage is a high-performance script programming language implemented in C++20 with Zig as the build system, designed for game development, web development, and other performance-critical scenarios.",
    "**Criteria**: Stage 9 launch-blocking work is closed, release evidence is archived, and the public GA tag is justified by the release owner docs",
    "| 9 Productization & GA release | In progress; current launch-blocking execution stage |",
    "**Language maturity**: Alpha / early Beta — not GA.",
    "Stages 1-8 describe implementation breadth and historical completion, not public release certification.",
    "Stage 9 is the active release-readiness and GA-closing stage for the current public line.",
    "Treat [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owner for public maturity-model wording.",
)

FORBIDDEN_STAGE_LINES: tuple[str, ...] = (
    "vjlanguage is a high-performance script programming language based on C, C++, and Zig, designed for game development, web development, and other performance-critical scenarios.",
    "**Criteria**: Production-ready, documented, stable",
    "| 9 Productization & GA release | **New execution stage** — not started |",
)

REQUIRED_EXPRESS_FRAMEWORK_LINES: tuple[str, ...] = (
    "Status: Stage 9C commercial-readiness contract in progress",
    "Stages 1-8 describe implementation breadth and historical completion, not public release certification.",
    "Stage 9 is the active release-readiness and GA-closing stage for the current public line.",
    "Use [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owner for public maturity-model wording.",
    "Commercial readiness is tracked in [../stages/stage9c-express-commercial-readiness.md](../stages/stage9c-express-commercial-readiness.md). If this document and older implementation-status notes disagree, this document owns the Express API boundary, while `docs/project/RELEASE.md` owns product-wide maturity/version wording.",
)

REQUIRED_EXPRESS_README_LINES: tuple[str, ...] = (
    "- VJ is not yet public GA. Treat the current release line as Alpha / early Beta with prerelease identity `v1.0.0-beta.1`.",
    "- Stages 1-8 describe implementation breadth and historical completion, not public release certification.",
    "- Stage 9 is the active release-readiness and GA-closing stage for the current public line.",
    "- Treat [docs/project/RELEASE.md#current-public-maturity-model](../../docs/project/RELEASE.md#current-public-maturity-model) as the canonical owner for public maturity-model wording.",
    "- Treat [docs/project/RELEASE.md#release-identity-consistency](../../docs/project/RELEASE.md#release-identity-consistency) as the canonical owner for release status, version identity, supported platforms, and prerelease/GA wording.",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Release Identity Consistency",
    "The current Stage 9 release identity is `v1.0.0-beta.1`.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    stage_text = (repo_root / "docs/stages/README.md").read_text(encoding="utf-8", errors="ignore")
    express_framework_text = (repo_root / "docs/express/vj-express-framework.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    express_readme_text = (repo_root / "stdlib/express/README.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release stage/express anchor: {line}")

    identity_match = re.search(
        r"The current Stage 9 release identity is `([^`]+)`\.",
        release_text,
    )
    if not identity_match:
        failures.append("could not extract current release identity from docs/project/RELEASE.md")
        current_identity = None
    else:
        current_identity = identity_match.group(1)
        print(f"release_identity={current_identity}")

    required_make_lines = (
        "check-release-stage-express-maturity:",
        "\t@python3 scripts/checks/release/check_release_stage_express_maturity.py",
    )
    for line in required_make_lines:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile stage/express maturity line: {line}")

    for line in REQUIRED_STAGE_LINES:
        print(f"required_stage={line}")
        if line not in stage_text:
            failures.append(f"missing stage maturity line: {line}")

    if current_identity is not None:
        stage_identity_line = f"**Current release identity**: `{current_identity}` prerelease."
        framework_identity_line = (
            f"VJ itself is not yet public GA. Treat the current release line as Alpha / early Beta, "
            f"with prerelease identity `{current_identity}`."
        )
        print(f"required_stage_identity={stage_identity_line}")
        print(f"required_framework_identity={framework_identity_line}")
        if stage_identity_line not in stage_text:
            failures.append("stage README release identity drifted from docs/project/RELEASE.md")
        if framework_identity_line not in express_framework_text:
            failures.append("Express framework release identity drifted from docs/project/RELEASE.md")

    for line in FORBIDDEN_STAGE_LINES:
        print(f"forbidden_stage={line}")
        if line in stage_text:
            failures.append(f"forbidden stale stage maturity line still present: {line}")

    for line in REQUIRED_EXPRESS_FRAMEWORK_LINES:
        print(f"required_framework={line}")
        if line not in express_framework_text:
            failures.append(f"missing Express framework maturity line: {line}")

    for line in REQUIRED_EXPRESS_README_LINES:
        print(f"required_express_readme={line}")
        if line not in express_readme_text:
            failures.append(f"missing Express README maturity line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
