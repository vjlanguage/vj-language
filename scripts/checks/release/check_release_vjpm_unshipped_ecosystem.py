#!/usr/bin/env python3
"""Lock Stage 9 package-manager ecosystem downgrades for unshipped surfaces."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
PACKAGE_HEADER = ROOT / "include/vj/package.hpp"
PACKAGE_DOC = ROOT / "docs/features/package-manager.md"
GA_GATE_DOC = ROOT / "docs/stages/stage9-ga-launch-gate.md"
PRODUCT_TODO_DOC = ROOT / "docs/stages/stage9-product-release-todo.md"
MAKEFILE = ROOT / "Makefile"

REQUIRED_HEADER_LINES = [
    "These declarations are low-level implementation/future surfaces, not proof that the",
    "Stage 9 `vjpm` CLI ships publish/search/login/config/private-package workflows today.",
    "Stage 9 note: the shipped `vjpm` CLI dispatches `publish` only for the focused",
    "`VJPM_REGISTRY=file://...` validation lane; shipped public-registry publish remains open.",
    "Stage 9 note: the shipped `vjpm` CLI does not dispatch a public `search` command yet.",
    "Stage 9 note: this low-level hook exists ahead of a shipped `vjpm publish` CLI surface and",
]

REQUIRED_DOC_LINES = [
    "Low-level registry-facing declarations in `include/vj/package.hpp` do not promote these surfaces into",
    "Stage 9 note: `include/vj/package.hpp` still contains lower-level registry/publish/search declarations",
    "Verify that the package already exists under `vj_packages/<name>/` or a configured `VJPM_REGISTRY=file://...` source",
    "At Stage 9, checksum/integrity verification is not part of the shipped package-manager contract yet.",
    "the install from a known-good local source instead of expecting a shipped integrity checker.",
]

FORBIDDEN_DOC_LINES = [
    "- Verify registry connectivity",
    "- Check network for corruption",
    "- Verify registry is not compromised",
]

REQUIRED_GA_DOC_LINES = [
    "- [x] package docs and C API reference explicitly classify undispatched registry/publish/search/private-package surfaces as not shipped Stage 9 user-facing ecosystem support",
    "- [x] package-manager surface is truthful and tested at the claimed level",
]

REQUIRED_PRODUCT_TODO_LINES = [
    "- [x] the Stage 9 queue keeps current undispatched registry/publish/search/private-package downgrade wording synchronized with the GA gate and focused checker evidence",
    "Focused verification `make check-release-vjpm-unshipped-ecosystem` passed on the current commit, which closes this child and the parent `unshipped ecosystem promises are clearly downgraded or completed`.",
]

REQUIRED_MAKEFILE_LINES = [
    "check-release-vjpm-unshipped-ecosystem:",
    "\t@python3 scripts/checks/release/check_release_vjpm_unshipped_ecosystem.py",
]


def main() -> int:
    header_text = PACKAGE_HEADER.read_text()
    doc_text = PACKAGE_DOC.read_text()
    ga_doc_text = GA_GATE_DOC.read_text()
    product_todo_text = PRODUCT_TODO_DOC.read_text()
    makefile_text = MAKEFILE.read_text()
    failures: list[str] = []

    for line in REQUIRED_HEADER_LINES:
        if line not in header_text:
            failures.append(f"missing package header downgrade line: {line}")

    for line in REQUIRED_DOC_LINES:
        if line not in doc_text:
            failures.append(f"missing package doc downgrade line: {line}")

    for line in FORBIDDEN_DOC_LINES:
        if line in doc_text:
            failures.append(f"stale unsupported ecosystem troubleshooting still present: {line}")

    for line in REQUIRED_GA_DOC_LINES:
        if line not in ga_doc_text:
            failures.append(f"missing Stage 9 gate child line: {line}")

    for line in REQUIRED_PRODUCT_TODO_LINES:
        if line not in product_todo_text:
            failures.append(f"missing Stage 9 product todo line: {line}")

    for line in REQUIRED_MAKEFILE_LINES:
        if line not in makefile_text:
            failures.append(f"missing Makefile ecosystem check wiring: {line}")

    if failures:
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1

    print("Unshipped Stage 9 package-manager ecosystem promises are explicitly downgraded.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
