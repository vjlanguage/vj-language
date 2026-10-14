#!/usr/bin/env python3
"""
Keep the still-active Stage 7 GA gates mapped to exact current Stage 9 owner
sections and focused proof lanes.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-stage7-gate-mapping:",
    "\t@python3 scripts/checks/release/check_release_stage7_gate_mapping.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "### Still-Active Stage 7 Gate To Stage 9 Owner/Check Map",
    "Use this focused map when a still-active Stage 7 GA gate needs its exact current Stage 9 owner section and proof lane, not just the broader workstream name.",
    "| `zig build test` + `test-w15-backend` green without subprocess retry | `docs/stages/stage9-ga-launch-gate.md` -> `Workstream 1: Release-Gate Stability` | `zig build test` and `zig build test-w15-backend` |",
    "| ASAN/UBSAN clean on supported platforms | `docs/stages/stage9-product-release-todo.md` candidate-release gate `rerun sanitizer gates on the candidate`, with the current minimum baseline still recorded in `docs/stages/stage9-ga-launch-gate.md` | `zig build test -Dasan=true -Dubsan=true` |",
    "| Express stdlib free of compiler-bug workarounds (and any retained workaround-shaped text is explicitly outside GA scope) | `docs/stages/stage9-ga-launch-gate.md` -> `GA-critical stdlib flows are workaround-free`, with `docs/stages/stage9c-express-commercial-readiness.md` as the supported public Express surface owner and `Canonical Workaround Scope Boundary` as the release-governance owner | `make check-release-workaround-scope`, `make check-release-express-known-issues`, and `make check-release-stage-express-maturity` |",
    "| Single canonical compiler driver documented (`main.cpp` path) | `docs/stages/stage9-product-release-todo.md` dual-track / canonical-driver workstream, enforced through `docs/CONTRIBUTING.md` -> `Dual-Track Ownership Registry` | `make check-dual-track-ownership` |",
    "| README and `docs/stages/README.md` consistent with the current release assessment | `docs/project/RELEASE.md` -> `Current Public Maturity Model` plus `Public Release Truth-Source Status` | `make check-release-readme-maturity`, `make check-release-stage7-truth-source-link`, and `make check-release-doc-truth-source-status` |",
    "| Multi-platform release smoke tests (Week 20 Day 96) | `docs/project/RELEASE.md` -> `Supported GA Platform Matrix` plus `Canonical Release Validation Entry Point`, with the candidate-release gate `rerun declared release build matrix on the candidate` kept in `docs/stages/stage9-product-release-todo.md` | `make check-release-platform-matrix`, `make check-release-target-verification`, and `make release-validate` |",
    "The retired `No P0/P1 open issues in docs/migration/cpp20/WEEK19_ISSUE_TRIAGE.md` gate is intentionally excluded from this still-active map because it now routes through the separate scoped-tracker replacement recorded in the inventory table above.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "  - [x] map still-active Stage 7 gates to canonical Stage 9 owner sections and checks",
    "    - `docs/project/RELEASE.md` now adds `Still-Active Stage 7 Gate To Stage 9 Owner/Check Map`, which maps each still-live Stage 7 gate to its exact current Stage 9 owner section and focused check lane for no-retry stability, sanitizer proof, Express workaround removal, canonical `main.cpp` ownership, public-doc truth, and multi-platform release validation. `Makefile` and new focused checker `scripts/checks/release/check_release_stage7_gate_mapping.py` now keep that executable mapping tied to this queue item instead of leaving it implicit in broader workstream prose.",
    "    - Focused verification `make check-release-stage7-gate-mapping` passed on the current commit, which closes this child checkbox; the next active child in document order is `explicitly retire or rename Stage 7-only gate wording that no longer matches the Stage 9 workflow`.",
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
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile Stage 7 gate mapping line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing Stage 7 gate mapping release line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 gate mapping queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
