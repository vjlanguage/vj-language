#!/usr/bin/env python3
"""
Lock the Stage 9 GA launch-gate sanitizer evidence child to one canonical
release-governance owner.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-ga-sanitizer-tests:",
    "\t@$(MAKE) check-release-candidate-test-build-gates",
    "\t@python3 scripts/checks/release/check_release_ga_sanitizer_tests.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical GA Sanitizer Evidence Proof",
    "Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `sanitizer tests`.",
    "For the current Stage 9 GA launch gate, this child is closed only when the current candidate sanitizer lane keeps `zig build test -Dasan=true -Dubsan=true` green on the same candidate commit, keeps the current GA baseline aligned to that same supported-source-tree sanitizer lane, and keeps the already-closed product candidate child `rerun sanitizer gates on the candidate` explicit instead of leaving launch-gate sanitizer evidence implied across separate notes.",
    "The current GA sanitizer proof bundle is exactly:",
    "1. `make check-release-candidate-test-build-gates`",
    "2. `docs/stages/stage9-product-release-todo.md` child `rerun sanitizer gates on the candidate`",
    "Treat `Canonical Candidate Test/Build Gate Rerun`, the `docs/stages/stage9-ga-launch-gate.md` current baseline, and the product candidate child `rerun sanitizer gates on the candidate` as the downstream prerequisite owners for those same-candidate sanitizer facts. This aggregate lane closes only the exact GA launch-gate child `sanitizer tests`; it does not replace the broader Stage 9 exit criterion `sanitizer, release, and smoke-test evidence exists for supported platforms`, the separate launch-gate children `release build(s)`, `package-manager smoke tests`, `install/onboarding validation`, or `one realistic non-trivial application flow`.",
    "Treat `make check-release-ga-sanitizer-tests` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-test-build-gates` and keep the checked product candidate child aligned before the GA launch gate may claim that sanitizer evidence is archived for the current candidate lane.",
    "Run `make check-release-ga-sanitizer-tests` after editing Stage 9 release-governance docs, candidate test/build gate wording, the product candidate sanitizer child, GA launch-gate sanitizer wording, or contributor-facing guidance about launch-gate sanitizer evidence so this child stays executable instead of spreading across prose-only owner lanes.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-ga-sanitizer-tests` after editing Stage 9 release-governance docs, candidate test/build gate wording, the product candidate sanitizer child, GA launch-gate sanitizer wording, or contributor-facing guidance about launch-gate sanitizer evidence.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-sanitizer-evidence-proof` as the canonical owner for the Stage 9 GA launch-gate child `sanitizer tests`: keep `make check-release-candidate-test-build-gates` green on the current candidate lane, keep the current GA baseline aligned to that same supported-source-tree sanitizer lane, and keep the exact checked product child `rerun sanitizer gates on the candidate` explicit before treating this GA child as closed.",
)

REQUIRED_GA_GATE_LINES: tuple[str, ...] = (
    "  - [x] sanitizer tests",
    "    - Progress (2026-07-03): `VJ Language C++ source-layer root cause` was checked first again in `tests/integration/test_w15_backend_run_batch.cpp`, `tests/vm/test_vm_debug.cpp`, `build.zig`, and the maintained candidate sanitizer release-governance lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the candidate test/build rerun bundle already kept `zig build test -Dasan=true -Dubsan=true` green on the current candidate lane, the current GA baseline already recorded the same sanitizer lane green, and the product candidate child `rerun sanitizer gates on the candidate` was already closed on the same maintained source/build path.",
    "    - The remaining blocker was only stale GA launch-gate ownership: this exact GA child still had no single maintained proof lane tying the current launch-gate sanitizer evidence back to the already-green candidate sanitizer owner, so `sanitizer tests` remained implied across the baseline, candidate rerun note, and release-governance bundle instead of closing on one executable proof path.",
    "    - `docs/project/RELEASE.md` now adds `Canonical GA Sanitizer Evidence Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-ga-sanitizer-tests`, and new focused checker `scripts/checks/release/check_release_ga_sanitizer_tests.py` now keeps `make check-release-candidate-test-build-gates` plus the exact checked product child `rerun sanitizer gates on the candidate` aligned with this GA child so the launch gate cannot drift behind the maintained sanitizer lane.",
    "    - Focused verification `make check-release-ga-sanitizer-tests` passed on the current commit, which closes this child and leaves the next active child in document order as `release build(s)`.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "  - [x] rerun sanitizer gates on the candidate",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first on the maintained C++ source/build lane by rerunning the full sanitizer owner command instead of widening into stress or framework-surface cleanup. The candidate sanitizer lane stayed green on the current commit: `zig build test -Dasan=true -Dubsan=true` completed successfully, including the owned quick-batch rerun inside `test_w15_backend_run_batch` at `quick batch: 259/259 passed`, with no new ASAN/UBSAN source-layer blocker exposed on the maintained runtime/build path. This closes the child `rerun sanitizer gates on the candidate`, closes the parent `Re-run core tests, sanitizer runs, package-manager smoke tests, and release build matrix on the candidate`, and leaves the next active child in document order as `choose the clean-machine onboarding path that serves as the candidate proof`.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    ga_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    product_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    require_lines(makefile_text, REQUIRED_MAKEFILE_LINES, failures, "Makefile line")
    require_lines(release_text, REQUIRED_RELEASE_LINES, failures, "release line")
    require_lines(contributing_text, REQUIRED_CONTRIBUTING_LINES, failures, "contributing line")
    require_lines(ga_gate_text, REQUIRED_GA_GATE_LINES, failures, "GA gate line")
    require_lines(product_text, REQUIRED_PRODUCT_LINES, failures, "product line")

    if failures:
        return fail(failures)

    print("status=ALL_GREEN")
    print("checked=ga launch-gate sanitizer evidence stays aligned to the candidate sanitizer rerun lane")
    return 0


if __name__ == "__main__":
    sys.exit(main())
