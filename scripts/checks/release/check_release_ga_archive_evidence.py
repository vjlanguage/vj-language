#!/usr/bin/env python3
"""Lock the GA archive-evidence parent to one exact owner lane."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RELEASE_DOC = ROOT / "docs/project/RELEASE.md"
CONTRIBUTING_DOC = ROOT / "docs/CONTRIBUTING.md"
MAKEFILE = ROOT / "Makefile"
GA_GATE_DOC = ROOT / "docs/stages/stage9-ga-launch-gate.md"

REQUIRED_RELEASE_LINES = (
    "## Canonical GA Archive-Evidence Parent Proof",
    "Use this block as the single release-governance owner for when the Stage 9 GA launch-gate parent `Run and archive evidence for:` is actually closed.",
    "For the current Stage 9 GA launch gate, this parent is closed only when the current no-stress core-test archive lane, sanitizer lane, release-build lane, package-manager smoke lane, install/onboarding lanes, and realistic-application archive lane all stay green on the same candidate commit, and the launch gate records those archive-evidence children on one maintained proof path instead of leaving launch-review evidence implied across separate child notes.",
    "The current GA archive-evidence parent proof bundle is exactly:",
    "1. `make check-release-core-tests-no-retry-masking`",
    "2. `make check-release-ga-sanitizer-tests`",
    "3. `make check-release-ga-release-builds`",
    "4. `make check-release-ga-package-manager-smoke`",
    "5. `make check-release-ga-install-onboarding`",
    "6. `make check-release-ga-install-onboarding-command-order`",
    "7. `make check-release-ga-realistic-app-flow`",
    "8. `make check-release-ga-realistic-app-evidence-archive`",
    "Treat `Canonical Core-Test No-Retry/No-Rerun Proof`, `Canonical GA Sanitizer Evidence Proof`, `Canonical GA Release-Build Parent Proof`, `Canonical GA Package-Manager Smoke Proof`, `Canonical GA Install/Onboarding Candidate Proof`, `Canonical GA Install/Onboarding Docs-Only Command Proof`, `Canonical GA Realistic Application Flow Proof`, and `Canonical GA Realistic Application Evidence Archive Proof` as the downstream focused owners for those current-candidate archive-evidence lanes. This aggregate lane closes only the exact Stage 9 GA launch-gate parent `Run and archive evidence for:`; it does not replace the earlier still-open deferred repeat-run child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression` or the later sibling GA release-governance parents.",
    "Treat `make check-release-ga-archive-evidence` as the focused combined proof for this parent: it must rerun the eight GA archive-evidence child commands above on the same candidate commit before the launch gate may claim that `Run and archive evidence for:` is archived explicitly enough for the current candidate lane.",
    "Run `make check-release-ga-archive-evidence` after editing Stage 9 release-governance docs, candidate archive-evidence wording, GA launch-gate archive-evidence wording, or contributor-facing guidance about how the launch-review archive-evidence children stay closed together on the same candidate lane.",
)

REQUIRED_CONTRIBUTING_LINES = (
    "- Run `make check-release-ga-archive-evidence` after editing Stage 9 release-governance docs, candidate archive-evidence wording, GA launch-gate archive-evidence wording, or contributor-facing guidance about how the launch-review archive-evidence children stay closed together on the same candidate lane.",
    "- Treat `docs/project/RELEASE.md#canonical-ga-archiveevidence-parent-proof` as the canonical owner for when the Stage 9 GA launch-gate parent `Run and archive evidence for:` is actually closed: keep the current no-stress core-test lane, sanitizer lane, release-build lane, package-manager smoke lane, install/onboarding lanes, and realistic-application archive lane green together on the same candidate commit before claiming that parent is closed.",
)

REQUIRED_MAKE_LINES = (
    "check-release-ga-archive-evidence:",
    "\t@$(MAKE) check-release-core-tests-no-retry-masking",
    "\t@$(MAKE) check-release-ga-sanitizer-tests",
    "\t@$(MAKE) check-release-ga-release-builds",
    "\t@$(MAKE) check-release-ga-package-manager-smoke",
    "\t@$(MAKE) check-release-ga-install-onboarding",
    "\t@$(MAKE) check-release-ga-install-onboarding-command-order",
    "\t@$(MAKE) check-release-ga-realistic-app-flow",
    "\t@$(MAKE) check-release-ga-realistic-app-evidence-archive",
    "\t@python3 scripts/checks/release/check_release_ga_archive_evidence.py",
)

REQUIRED_GA_GATE_LINES = (
    "- [x] Run and archive evidence for:",
    "  - [x] core tests",
    "  - [x] sanitizer tests",
    "  - [x] release build(s)",
    "  - [x] package-manager smoke tests",
    "  - [x] install/onboarding validation",
    "  - [x] one realistic non-trivial application flow",
    "  - Progress (2026-07-03): before the repeat-run authorization was granted, the earlier GA child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression` remained a no-stress stall, so this turn rotated to the next focused-closable GA parent in document order instead of spending another harness-only turn on repeat-run evidence. `VJ Language C++ source-layer root cause` was checked first again across the maintained archive-evidence owner lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: the exact child lanes `core tests`, `sanitizer tests`, `release build(s)`, `package-manager smoke tests`, `install/onboarding validation`, and `one realistic non-trivial application flow` were already green on the same candidate commit, but this GA launch-gate parent still had no single maintained proof lane tying those archive-evidence children together.",
    "  - `docs/project/RELEASE.md` now adds `Canonical GA Archive-Evidence Parent Proof`, `docs/CONTRIBUTING.md` routes contributor-facing edits through that owner, `Makefile` now exposes `make check-release-ga-archive-evidence`, and new focused checker `scripts/checks/release/check_release_ga_archive_evidence.py` now keeps the current no-stress core-test lane, sanitizer lane, release-build lane, package-manager smoke lane, install/onboarding lanes, and realistic-application archive lane green together so this parent closes on one maintained launch-gate proof lane instead of remaining an already-green umbrella.",
    "  - Focused verification `make check-release-ga-archive-evidence` passed on the current commit, which closes this parent and leaves the next active item in document order as `Verify version strings, release notes, tag name, artifact names, and changelog entry all match`.",
)


def require_lines(text: str, lines: tuple[str, ...], failures: list[str], label: str) -> None:
    for line in lines:
        if line not in text:
            failures.append(f"missing {label}: {line}")


def main() -> int:
    failures: list[str] = []

    require_lines(RELEASE_DOC.read_text(), REQUIRED_RELEASE_LINES, failures, "release line")
    require_lines(CONTRIBUTING_DOC.read_text(), REQUIRED_CONTRIBUTING_LINES, failures, "contributing line")
    require_lines(MAKEFILE.read_text(), REQUIRED_MAKE_LINES, failures, "Makefile line")
    require_lines(GA_GATE_DOC.read_text(), REQUIRED_GA_GATE_LINES, failures, "GA gate line")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Stage 9 GA archive-evidence parent stays locked to one exact candidate owner lane.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
