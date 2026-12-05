#!/usr/bin/env python3
"""
Lock the contributor-facing Stage 9 module/import compilation model.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Contributor Module-Import Model",
    "Use this block as the single release-governance owner for the Stage 9 GA",
    "launch-gate child `canonical contributor-facing docs describe the real",
    "module/import compilation model`.",
    "The canonical closure proof for that child is `make check-release-module-import-docs`.",
    "- `include/vj/module.hpp` owns the loader-side pre-IR phase contract `parse -> semantic bind -> finalize`",
    "- `docs/design/module-ir-phase-contract.md` is the contributor-facing contract for the current module/import model",
    "- `docs/design/module-ir-compilation-pipeline.md` is the detailed current snapshot and must not contradict that contract",
    "- later semantic and IR reuse must be described through finalized loader-owned accessors, not raw cache-field reuse",
    "- imported scheduling must stay explicit and deterministic instead of being described as incidental compile-on-reference behavior",
)

REQUIRED_PHASE_CONTRACT_LINES: tuple[str, ...] = (
    "This document is the contributor-facing contract for the current Stage 9",
    "module/import compilation model.",
    "- `parse -> semantic bind -> finalize`",
    "same-module and imported callback/function-ref lowering must reuse scheduled",
    "module state instead of extending compilation on first reference",
    "reintroduce compile-on-reference scheduling tails for same-module helpers,",
)

REQUIRED_PIPELINE_LINES: tuple[str, ...] = (
    "After CLI semantic analysis finishes, `main.cpp` registers each CLI root through",
    "`module_loader_register_cli_module(...)` and then discovers imported modules",
    "through the loader-owned ready-module lane.",
    "same-module helpers, exported functions, imported function refs, and namespace",
    "function refs now reuse this scheduled state instead of compiling on first reference",
    "The current pipeline is deterministic, but it is still transitional:",
)

REQUIRED_HEADER_LINES: tuple[str, ...] = (
    " * This tracks the canonical pre-IR state machine for one module:",
    " * parse -> semantic bind -> finalize.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-module-import-docs:",
    "\t@python3 scripts/checks/release/check_release_module_import_docs.py",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    phase_contract_text = (repo_root / "docs/design/module-ir-phase-contract.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    pipeline_text = (repo_root / "docs/design/module-ir-compilation-pipeline.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    header_text = (repo_root / "include/vj/module.hpp").read_text(encoding="utf-8", errors="ignore")
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile module-import-docs line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release module-import-docs line: {line}")

    for line in REQUIRED_PHASE_CONTRACT_LINES:
        print(f"required_phase_contract={line}")
        if line not in phase_contract_text:
            failures.append(f"missing phase-contract line: {line}")

    for line in REQUIRED_PIPELINE_LINES:
        print(f"required_pipeline={line}")
        if line not in pipeline_text:
            failures.append(f"missing pipeline line: {line}")

    for line in REQUIRED_HEADER_LINES:
        print(f"required_header={line}")
        if line not in header_text:
            failures.append(f"missing module.h line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
