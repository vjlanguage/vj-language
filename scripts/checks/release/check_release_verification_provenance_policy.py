#!/usr/bin/env python3
"""
Close the Stage 9 native-vs-cross verification provenance acceptance lane.

This checker keeps one aggregate owner tied to the maintained proof surfaces for:
- release-target verification classification
- current validation-host support tiers
- reproducibility claim boundaries
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-verification-provenance:",
    "\t@$(MAKE) check-release-target-verification",
    "\t@$(MAKE) check-release-support-tiers",
    "\t@$(MAKE) check-release-reproducibility",
    "\t@python3 scripts/checks/release/check_release_verification_provenance_policy.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Verification Provenance Closure Lane",
    "At Stage 9, treat `maintainers can tell the difference between native-verified and cross-verified outputs` as closed only when one focused proof lane keeps the native-host verification class, cross-built packaging-only class, current validation-host tier split, and reproducibility claim boundaries green together.",
    "The aggregate verification-provenance lane is `make check-release-verification-provenance`.",
    "That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat native-vs-cross verification provenance as closed:",
    "- `make check-release-target-verification`",
    "- `make check-release-support-tiers`",
    "- `make check-release-reproducibility`",
    "Treat this section together with `Release Verification Ownership`, `Current Validation-Host Support Tier Classification`, and `Reproducibility Expectations` as the canonical owner for the Stage 9 native-vs-cross verification-provenance acceptance lane.",
    "Run `make check-release-verification-provenance` after editing release verification docs, current validation-host tier wording, reproducibility claim boundaries, or the `build.zig` release-wrapper graph so the Stage 9 native-vs-cross provenance lane stays executable instead of depending on scattered child checks.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-verification-provenance` after editing release verification docs, current validation-host tier wording, reproducibility claim boundaries, or the `build.zig` release-wrapper graph.",
    "- Treat `docs/project/RELEASE.md#verification-provenance-closure-lane` as the canonical owner for the Stage 9 native-vs-cross verification-provenance acceptance lane: keep the native-host verification class, cross-built packaging-only class, current validation-host tier split, and reproducibility claim boundaries green together before treating that acceptance item as closed.",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] maintainers can tell the difference between native-verified and cross-verified outputs",
    "  - [x] the Stage 9 acceptance lane names the aggregate verification-provenance owner for native-host classification, cross-built packaging evidence, validation-host tier split, and reproducibility-claim boundaries",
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
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(
                f"missing Makefile verification-provenance aggregate line: {line}"
            )

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release verification-provenance line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(
                f"missing contributing verification-provenance line: {line}"
            )

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing Stage 9 verification-provenance queue line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
