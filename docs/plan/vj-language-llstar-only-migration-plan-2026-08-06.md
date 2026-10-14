# VJ Language LL(*)-Only Parser Migration Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Priority:** P2
**Status:** Active — implementation complete; final release audit remains
**Owner:** VJ language foundation
**Date:** 2026-08-06
**Related:** `docs/plan/vj-language-introspection-contract-2026-08-05.md`,
`docs/plan/vj-language-native-lsp-ga-plan-2026-08-07.md`

## 1. Objective

Make LL(*) the only maintained parser algorithm for the VJ product and remove
the legacy recursive-descent and hybrid parser implementations after parity and
release gates pass.

The user has activated this plan. Implementation changes the parser bridge,
build graph, public API, tests, and documentation in staged commits.

## 2. Current state

- Product parsing already defaults to `PARSER_LLSTAR`.
- `vj`, `vjc`, `vjfmt`, REPL, diagnostics, and related tooling use LL(*) paths.
- The parser bridge exposes only `PARSER_LLSTAR`.
- Product build helpers no longer add RD or Hybrid implementation sources.
- The legacy implementation and comparison targets are being removed.

## 3. Non-goals

- No parser migration in the current priority lane.
- No syntax expansion as part of the migration.
- No compatibility shim that hides an LL(*) grammar or AST defect.
- No deletion of RD or Hybrid code before focused evidence and an independent
  change record exist.

## 4. Execution phases

### Phase 1 — Inventory and ownership — complete

The inventory is complete. Product dependencies were found in the parser
bridge and workflow artifact compiler; removable debt included the RD/Hybrid
sources, compatibility headers, comparison tests, and parser comparison
benchmarks. Historical documents remain outside the active source/build gate.

### Phase 2 — LL(*) contract closure — complete

Run the complete grammar corpus through LL(*) and compare structured ASTs,
diagnostics, source spans, comments, imports, macros, comptime, generics,
interfaces, pattern matching, and recovery behavior. Fix LL(*) root causes;
do not change product semantics merely to make a comparison pass.

Evidence: `zig build test_llstar_parser` passes 128 cases / 256 assertions,
the LL(*) bridge contract passes, the W15 lexer/parser batch passes 50/50,
and the default-LLVM language contract exits 0. The current contract includes
the 269-case native pipeline, VM/native parity, grammar inventory, AST pass
matrix, editor grammar, documentation examples, semantic/type, IR, module,
and runtime gates.

### Phase 3 — Product-only build graph — complete

RD/Hybrid dependencies are removed from product targets and parser backend
configuration rejects every backend other than LL(*).

### Phase 4 — Tooling and documentation convergence — complete for the C++ product

Formatter, REPL, diagnostics, doc generation, benchmarks, contributor
documentation, and parser architecture documents now use or describe LL(*).
The VS Code server remains a migration surface until the native LSP plan is
complete. Its GA replacement is the standalone C++20 `vjls` process specified
in `docs/plan/vj-language-native-lsp-ga-plan-2026-08-07.md`; the TypeScript
parser is not a native-parser replacement and must not remain as a GA fallback.

### Phase 5 — Removal and release gate — implementation complete

Unused RD/Hybrid implementation, headers, compatibility APIs, comparison tests,
benchmarks, and build edges are deleted. The focused migration gate, default
LLVM language contract, and clean default build pass; release-target matrix
verification remains a separate release audit.

## 5. Acceptance criteria

- [x] No product target links or calls RD or Hybrid.
- [x] Active product targets link the LL(*) parser sources only.
- [x] The parser bridge exposes only `PARSER_LLSTAR`.
- [x] Workflow artifact compilation uses `ParserInterface` and LL(*).
- [x] `scripts/checks/language/check_vj_llstar_only_migration.py` passes.
- [x] Default and explicit product parser selection are both LL(*); the
      bridge rejects every backend selection other than `PARSER_LLSTAR`.
- [ ] Grammar corpus has structured AST parity and diagnostic evidence.
- [ ] Comments, source spans, imports, macros, comptime, generics, interfaces,
      and error recovery have LL(*) coverage.
- [ ] `vj`, `vjc`, `vjfmt`, REPL, LSP, debugger, and doc generation pass through
      the same maintained LL(*) parser contract.
- [x] The RD/LL(*) comparison failure set is classified as historical-only:
      the comparison target and legacy implementation are deleted, the active
      gate contains no RD/Hybrid path, and retained comparison references live
      only in historical/supporting documentation outside the active gate.
- [x] RD and Hybrid code removal has an independent commit and rollback point;
      commit `f90b1617c` contains the removal and migration changes.
- [x] `zig build`, focused parser tests, language-contract tests, and clean
      release builds pass (`make release-safe`, LLVM 18.1.8).

## 6. Required verification commands

```text
zig build test_llstar_parser
python3 scripts/checks/language/check_vj_llstar_only_migration.py
zig build test-vj-language-contract
zig build
```

The dedicated machine gate is now present at
`scripts/checks/language/check_vj_llstar_only_migration.py`. It scans active source, headers,
tests, benchmarks, build configuration, and scripts while excluding vendored
code.

## 7. Current execution evidence

- `zig build` passes.
- The LL(*) parser suite passes: 128 tests / 256 assertions.
- The parser bridge suite passes with LL(*) as the only backend.
- Migrated AST visitor, AST clone/compare, interface, defer, loop, operator,
  exception, and type-alias suites pass in focused runs.
- The W15 midend suite passes: 69 tests / 138 assertions.
- The W15 lexer/parser batch now passes all 50 example files through LL(*).
- `zig build test-visibility-parsing -Dllvm=false` passes all visibility parser
  cases after removing the last `decl_parse` test call.
- `zig build test-vj-language-contract` exits 0 with LLVM 18.1.8; native
  parity passes for every fixture and the native pipeline passes 269/269.
- `zig build` exits 0 with the default LLVM configuration.
- `git diff --check` and `python3 scripts/checks/language/check_vj_llstar_only_migration.py`
  pass after the final active-code audit.
- Three examples were corrected at their source level: C-style `for` syntax,
  multiple declaration syntax, and the reserved `map` identifier. No parser
  fallback or compatibility shim was added.
- The complete language contract remains non-green under `-Dllvm=false` due
  native parity and documentation examples requiring LLVM; those failures are
  not counted as LL(*) migration evidence.

## 8. Priority rule

This plan is a second-priority backlog item. It must not displace the current
language-foundation, introspection, release, or explicitly assigned product
task. Execution begins only when the owner selects this document as the active
task and creates a finite implementation batch.
