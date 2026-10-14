#!/usr/bin/env python3
"""
Lock which clean-machine onboarding path counts as the Stage 9 candidate proof.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Stage 9 Candidate Clean-Machine Onboarding Proof",
    "For the current Stage 9 candidate, the clean-machine onboarding proof path is the public unpacked `<release-identity>/bin/vj` or `bin/vj.exe` bundle lane, not the repo-dev source-checkout helper lane.",
    "Treat `make check-release-public-install-surface` as the aggregate owner for that candidate proof choice: it keeps the unpack-and-run install decision, the shipped public-binary inventory, the package-manager install exclusion, the shipped smoke lane, and the native-host release validation sequence aligned on one public docs-only onboarding surface.",
    "Treat `make source-checkout-validate` and `make check-release-install-helper-contract` as maintainer-only supporting evidence for the repo checkout helper lane. They validate source-checkout helper behavior, but they must not replace the public candidate clean-machine proof.",
    "The prerequisites for this candidate proof are exactly `Release Host Prerequisites`, the matching host-family prerequisite section for the active native release target, and the checked-in release payload inputs required by `make release-validate`; do not substitute repo-checkout helper prerequisites, PATH-mutating install helpers, or auxiliary-tool install assumptions when claiming this public onboarding proof.",
    "Run the current docs-only command sequence for this candidate proof in this exact order:",
    "make check-release-host-prerequisites",
    "make check-release-public-install-surface",
    "make release-validate",
    "Treat `make check-release-host-prerequisites` as the shared host/readiness gate, `make check-release-public-install-surface` as the public unpacked-bundle policy gate, and `make release-validate` as the executable staged-bundle proof for this child. Record results against the same candidate identity instead of substituting repo-relative smoke commands or source-checkout helper runs.",
    "Until another supported public install mode is explicitly promoted in the same release line, this exact unpacked-bundle lane is the candidate proof owner for `Validate at least one clean-machine onboarding flow from docs only`.",
    "Run `make check-release-candidate-clean-machine-onboarding` after editing this section, the unpack-and-run owner docs, the source-checkout helper boundary, or contributor-facing wording about which clean-machine path counts as the Stage 9 candidate proof.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-candidate-clean-machine-onboarding` after editing the candidate clean-machine onboarding owner, the unpack-and-run owner docs, the source-checkout helper boundary, or contributor-facing wording about which fresh-machine path counts as the Stage 9 candidate proof.",
    "- Treat `docs/project/RELEASE.md#stage-9-candidate-clean-machine-onboarding-proof` as the canonical owner for the current Stage 9 product child `public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane`: keep `make check-release-public-install-surface` as the aggregate public proof owner and keep `make source-checkout-validate` plus `make check-release-install-helper-contract` explicitly secondary to that public candidate lane.",
    "- Treat `docs/project/RELEASE.md#release-host-prerequisites`, the matching host-family prerequisite section, and `docs/project/RELEASE.md#stage-9-candidate-clean-machine-onboarding-proof` as the canonical owner for the exact prerequisites used to prove the public candidate clean-machine onboarding lane.",
    "- Treat the canonical public candidate clean-machine proof as this exact docs-only command order: `make check-release-host-prerequisites`, `make check-release-public-install-surface`, then `make release-validate` on the same candidate identity.",
)

REQUIRED_PRODUCT_LINES: tuple[str, ...] = (
    "- [x] Validate at least one clean-machine onboarding flow from docs only",
    "  - [x] public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane",
    "  - [x] record the exact docs-only commands and prerequisites used for that public candidate proof",
)

REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-candidate-clean-machine-onboarding:",
    "\t@python3 scripts/checks/release/check_release_candidate_clean_machine_onboarding.py",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    product_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    release_lines = {line.strip() for line in release_text.splitlines()}
    contributing_lines = {line.strip() for line in contributing_text.splitlines()}
    product_lines = product_text.splitlines()

    failures: list[str] = []

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_lines:
            failures.append(f"missing candidate-onboarding release doc line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_lines:
            failures.append(f"missing candidate-onboarding contributing line: {line}")

    for line in REQUIRED_PRODUCT_LINES:
        print(f"required_product={line}")
        if line not in product_lines:
            failures.append(f"missing product queue line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile candidate-onboarding line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
