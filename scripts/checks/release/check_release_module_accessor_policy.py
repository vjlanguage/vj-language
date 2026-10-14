#!/usr/bin/env python3
"""
Lock the Stage 9 module accessor policy contract.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Canonical Module Accessor Policy",
    "Use this block as the single release-governance owner for the Stage 9 product",
    "child `define which accessor each consumer must use instead of raw cache-field",
    "reuse at every phase boundary`.",
    "The canonical closure proof for that child is",
    "`make check-release-module-accessor-policy`.",
    "- ready imported-module discovery uses `module_loader_get_ready_module(...)`",
    "- loader diagnostics and recovery may inspect cached owners through `module_loader_get_cached(...)`, but never as a semantic or IR reuse substitute",
    "- later semantic and imported-symbol lookup reuse finalized module state only through `module_get_semantic_symbols_for_reuse(...)`",
    "- later IR/module collection reuses imported AST only through `module_get_ast_for_reuse(...)`",
    "- later IR/module collection reuses the IR-visible symbol table only through `module_get_ir_symbol_table_for_reuse(...)`",
    "- errored cached-owner reporting uses `module_get_loader_owned_error(...)`",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-module-accessor-policy` after editing `include/vj/module.hpp`, `src/module/module.cpp`, `src/ir/ir_builder.cpp`, `tests/module/test_module.cpp`, `docs/design/module-ir-phase-contract.md`, `docs/design/module-ir-compilation-pipeline.md`, `docs/stages/stage9-product-release-todo.md`, `docs/CONTRIBUTING.md`, or contributor-facing module accessor-policy wording.",
    "- Treat `docs/project/RELEASE.md#canonical-module-accessor-policy` as the canonical owner for the Stage 9 product child `define which accessor each consumer must use instead of raw cache-field reuse at every phase boundary`: keep ready-module discovery, cached diagnostics, semantic-symbol reuse, IR AST reuse, IR symbol-table reuse, and loader-owned error reporting on explicit accessors instead of letting later stages reach back into raw cached module fields.",
)

REQUIRED_PHASE_CONTRACT_LINES: tuple[str, ...] = (
    "## Canonical Accessor Map",
    "- ready imported-module discovery uses `module_loader_get_ready_module(...)`",
    "- cached diagnostics and recovery use `module_loader_get_cached(...)` only for owner inspection, never for semantic or IR payload reuse",
    "- later semantic/type lookup and imported-symbol lookup use `module_get_semantic_symbols_for_reuse(...)`",
    "- later IR/module collection uses `module_get_ast_for_reuse(...)` for imported AST payload",
    "- later IR/module collection uses `module_get_ir_symbol_table_for_reuse(...)` for imported IR-visible symbols",
    "- errored cached-owner reporting uses `module_get_loader_owned_error(...)`",
)

REQUIRED_PIPELINE_LINES: tuple[str, ...] = (
    "- later consumers now have one explicit accessor policy instead of raw cached-field",
    "  reuse: discovery uses `module_loader_get_ready_module(...)`, imported semantic",
    "  lookup uses `module_get_semantic_symbols_for_reuse(...)`, imported AST reuse",
    "  uses `module_get_ast_for_reuse(...)`, imported IR symbol reuse uses",
    "  `module_get_ir_symbol_table_for_reuse(...)`, and errored-owner reporting uses",
    "  `module_get_loader_owned_error(...)`",
)

REQUIRED_HEADER_LINES: tuple[str, ...] = (
    " * This table makes each allowed consumer/accessor pair explicit so later",
    " * semantic and IR stages stop treating raw cached fields as interchangeable.",
    "    MODULE_ACCESSOR_POLICY_READY_MODULE_DISCOVERY = 0,",
    "const VJModuleAccessorPolicyInfo* module_get_accessor_policy_table(size_t* count);",
)

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "- [x] Design a single canonical per-module compilation state machine",
    "  - [x] define which accessor each consumer must use instead of raw cache-field reuse at every phase boundary",
    "    - Progress (2026-07-02): `VJ Language C++ source-layer root cause` was checked first in `include/vj/module.hpp`, `src/module/module.cpp`, and `src/ir/ir_builder.cpp`, where the remaining blocker was no longer another loader or IR ordering defect but the absence of one canonical accessor map telling each later consumer which loader-owned API must be used instead of re-reading raw cached fields.",
    "    - Verification: `make check-release-module-accessor-policy`",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-module-accessor-policy:",
    "\t@python3 scripts/checks/release/check_release_module_accessor_policy.py",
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
    phase_contract_text = (repo_root / "docs/design/module-ir-phase-contract.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    pipeline_text = (repo_root / "docs/design/module-ir-compilation-pipeline.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    header_text = (repo_root / "include/vj/module.hpp").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        if line not in makefile_text:
            failures.append(f"missing Makefile module-accessor-policy line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        if line not in release_text:
            failures.append(f"missing release module-accessor-policy line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        if line not in contributing_text:
            failures.append(f"missing contributing module-accessor-policy line: {line}")

    for line in REQUIRED_PHASE_CONTRACT_LINES:
        if line not in phase_contract_text:
            failures.append(f"missing phase-contract accessor-policy line: {line}")

    for line in REQUIRED_PIPELINE_LINES:
        if line not in pipeline_text:
            failures.append(f"missing pipeline accessor-policy line: {line}")

    for line in REQUIRED_HEADER_LINES:
        if line not in header_text:
            failures.append(f"missing module.h accessor-policy line: {line}")

    for line in REQUIRED_STAGE9_LINES:
        if line not in stage9_text:
            failures.append(f"missing Stage 9 accessor-policy line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
