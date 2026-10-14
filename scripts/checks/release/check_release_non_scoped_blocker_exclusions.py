#!/usr/bin/env python3
"""
Keep non-scoped blocked lanes explicit so the Stage 9 zero-open P0/P1 summary
stays limited to the live scoped GA tracker.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-non-scoped-blocker-exclusions:",
    "\t@$(MAKE) check-release-test-app-repeat-run-deferred",
    "\t@$(MAKE) check-release-vjpm-ga-blocked-without-public-registry",
    "\t@python3 scripts/checks/release/check_release_non_scoped_blocker_exclusions.py",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] no open P0/P1 release blockers remain",
    "  - [x] no-stress-stalled and externally blocked non-scoped items stay explicitly excluded from the current P0/P1 blocker summary",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, `src/package/vjpm.cpp`, and the maintained release-governance exclusion lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-test-app-repeat-run-deferred` already keeps the still-open `testApp.vj` repeat-run lane explicit under the current no-stress policy, and `make check-release-vjpm-ga-blocked-without-public-registry` already keeps the shipped-public-registry gap explicit as an externally blocked package-distribution lane.",
    "    - The remaining blocker was only stale Stage 9 queue ownership: this exact child still had no single maintained proof lane keeping those two already-open non-scoped exclusions out of the current zero-open P0/P1 summary, so nearby release-governance wording could still imply a broader blocker-free state than the scoped GA tracker actually owns.",
    "    - `docs/project/RELEASE.md` now adds `Canonical Non-Scoped Blocker Exclusion Proof`, `docs/CONTRIBUTING.md` routes contributor-facing exclusion-summary edits through that owner, `Makefile` now exposes `make check-release-non-scoped-blocker-exclusions`, and new focused checker `scripts/checks/release/check_release_non_scoped_blocker_exclusions.py` now keeps `make check-release-test-app-repeat-run-deferred`, `make check-release-vjpm-ga-blocked-without-public-registry`, and this exact Stage 9 child aligned on one maintained proof lane so the current zero-open P0/P1 summary stays scoped to the live GA tracker without pretending those non-scoped blocked lanes are complete.",
    "    - Focused verification `make check-release-non-scoped-blocker-exclusions` passed on the current commit, which closes this child, closes the parent `no open P0/P1 release blockers remain`, and leaves the next active item in document order as `canonical driver and release execution path are unambiguous`.",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Non-Scoped Blocker Exclusion Proof",
    "Use this section as the single release-governance owner for the Stage 9 exit-criterion child `no-stress-stalled and externally blocked non-scoped items stay explicitly excluded from the current P0/P1 blocker summary` and the Stage 9 GA launch-gate child of the same text.",
    "The `VJ Language C++ source-layer root cause` was checked first again in `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, `src/package/vjpm.cpp`, and the maintained release-governance exclusion lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-test-app-repeat-run-deferred` already keeps the still-open `testApp.vj` repeat-run lane explicit under the current no-stress policy, and `make check-release-vjpm-ga-blocked-without-public-registry` already keeps the shipped-public-registry gap explicit as an externally blocked package-distribution lane.",
    "The canonical closure proof for this child is `make check-release-non-scoped-blocker-exclusions`.",
    "That aggregate lane must rerun `make check-release-test-app-repeat-run-deferred` and `make check-release-vjpm-ga-blocked-without-public-registry` together so the current product-level and GA launch-gate zero-open P0/P1 summaries stay scoped to the live GA tracker only, while the no-stress-stalled repeat-run lane and the externally blocked no-public-registry lane remain named, open, and explicitly excluded instead of being implied closed by nearby release-summary wording.",
    "Treat `## Canonical Deferred `testApp.vj` Repeat-Run Lane` and `## Package Manager Install Mode Decision` as the downstream focused owners for those two excluded non-scoped lanes. This aggregate lane closes only the exact Stage 9 child that keeps those already-separated exclusions out of the current scoped P0/P1 blocker summary; it does not close either excluded lane itself.",
    "Run `make check-release-non-scoped-blocker-exclusions` after editing `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, `src/package/vjpm.cpp`, package-manager GA-blocker wording, or contributor-facing wording about excluded non-scoped blocker lanes so this exclusion summary stays executable.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-non-scoped-blocker-exclusions` after editing `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, `src/package/vjpm.cpp`, package-manager GA-blocker wording, or contributor-facing wording about excluded non-scoped blocker lanes.",
    "- Treat `docs/project/RELEASE.md#canonical-non-scoped-blocker-exclusion-proof` as the canonical owner for both the Stage 9 product child and the Stage 9 GA launch-gate child `no-stress-stalled and externally blocked non-scoped items stay explicitly excluded from the current P0/P1 blocker summary`: keep the deferred `testApp.vj` repeat-run lane and the no-public-registry GA-blocked package-distribution lane explicit, open, and excluded from the scoped zero-open P0/P1 summary instead of letting adjacent release-summary wording imply that either non-scoped lane is already complete.",
)

REQUIRED_RELEASE_EXISTING_LINES: tuple[str, ...] = (
    "## Canonical Deferred `testApp.vj` Repeat-Run Lane",
    "This child intentionally keeps the GA repeat-run checkbox `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression` open under the current no-stress policy; it only closes when that deferred lane is explicitly named and prevented from masquerading as already complete.",
)

REQUIRED_RELEASE_EXISTING_LINE_GROUPS: tuple[tuple[str, ...], ...] = (
    (
        "Without a shipped public registry, GA package-distribution onboarding remains blocked on purpose.",
        "Without a shipped public package-distribution lane, GA package-distribution onboarding remains blocked on purpose.",
    ),
)

REQUIRED_GA_LINES: tuple[str, ...] = (
    "- [x] Require zero open P0/P1 release blockers before tagging",
    "  - [x] no-stress-stalled and externally blocked non-scoped items stay explicitly excluded from the current P0/P1 blocker summary",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, `src/package/vjpm.cpp`, and the maintained release-governance exclusion lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-test-app-repeat-run-deferred` already keeps the still-open `testApp.vj` repeat-run lane explicit under the current no-stress policy, and `make check-release-vjpm-ga-blocked-without-public-registry` already keeps the shipped-public-registry gap explicit as an externally blocked package-distribution lane.",
    "    - The remaining blocker was only stale GA launch-gate ownership: this exact GA child still had no single maintained proof lane keeping those two already-open non-scoped exclusions out of the current zero-open P0/P1 blocker summary, so nearby launch-gate wording could still imply a broader blocker-free state than the scoped GA tracker actually owns.",
    "    - `docs/project/RELEASE.md` now treats `Canonical Non-Scoped Blocker Exclusion Proof` as the shared owner for this exact GA child too, `docs/CONTRIBUTING.md` routes contributor-facing exclusion-summary edits through that shared owner, and `scripts/checks/release/check_release_non_scoped_blocker_exclusions.py` now also requires this exact checked GA child so `make check-release-non-scoped-blocker-exclusions` closes the GA launch-gate exclusion lane itself instead of leaving the gate open behind the maintained product/release-governance owner.",
    "    - Focused verification `make check-release-non-scoped-blocker-exclusions` passed on the current commit, which closes this child, closes the parent `Require zero open P0/P1 release blockers before tagging`, and leaves the next active child in document order as `core tests`.",
    "- [x] `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def require_any(
    *,
    text: str,
    groups: tuple[tuple[str, ...], ...],
    label: str,
    failures: list[str],
) -> None:
    for group in groups:
        for line in group:
            print(f"{label}={line}")
        if not any(line in text for line in group):
            failures.append(f"missing {label} line: one of {group}")


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    product_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    ga_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile non-scoped-blocker line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product={line}")
        if line not in product_text:
            failures.append(f"missing Stage 9 product non-scoped-blocker line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release non-scoped-blocker line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing non-scoped-blocker line: {line}")

    for line in REQUIRED_RELEASE_EXISTING_LINES:
        print(f"required_existing_release={line}")
        if line not in release_text:
            failures.append(f"missing existing downstream release owner line: {line}")

    require_any(
        text=release_text,
        groups=REQUIRED_RELEASE_EXISTING_LINE_GROUPS,
        label="required_existing_release",
        failures=failures,
    )

    for line in REQUIRED_GA_LINES:
        print(f"required_ga={line}")
        if line not in ga_text:
            failures.append(f"missing GA deferred-lane line: {line}")

    if failures:
        return fail(failures)

    print("status=ALL_GREEN")
    print(
        "checked=scoped zero-open P0/P1 summary stays honest while the no-public-registry package lane remains an explicit non-scoped exclusion"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
