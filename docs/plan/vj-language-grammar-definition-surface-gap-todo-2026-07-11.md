# VJ Grammar Surface Drift Tasks (2026-07-11)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Synchronization checkpoint (2026-07-20)

The total audit is the only task-status authority. `VJLANG-GRAMMAR-001..043`
are complete; this register is supporting evidence only. Batch 568 and Batch
669, 788, 789, 790, 791, 792, 793, 794, 795, 796, 797, and 798 are historical
boundaries; Batch 799 is the latest synchronized boundary and records The historical Batch 568
Aliases inside cyclic dynamic objects surviving cleanup and final reclamation.
Wider
composed matrices remain open under `VJLANG-GAP-033`.
The historical Batch 568
latest synchronized auxiliary boundary: raw dynamic-object handles now
participate in the shared recursive equality owner; boxed and legacy aggregate equality now
uses a visited-pair guard for cyclic values; boxed arrays now compare embedded
legacy handles through representation-aware recursive equality; boxed and legacy array membership now
use the shared recursive equality owners, including nested arrays, while array
ownership, slice, reverse, sort, JSON equality, and external-callee callable
escape remain covered by the preceding batches.
Callable values ​​remain explicitly non-serializable. General escape analysis and
automatic lifecycle integration remains open under `VJLANG-GAP-033`.
Namespace/re-exported defaults and the remaining GRA-004
lifecycle matrix also stay open.

> **Synchronized 2026-07-20:** The authoritative audit
> [`vj-language-grammar-contract-audit.md`](vj-language-grammar-contract-audit.md)
> is complete through `VJLANG-GRAMMAR-043`. This file remains a supporting
> surface-drift register. Historical/open-looking `GRA-*` rows below represent
> evidence context only and never override the parent audit status. The current
> project priority is portable-release RLS-001 candidate acceptance.

Goal: Align grammar definition files with executable grammars (`RULE_*`) under the same "executable contract". Anything that is not "executable syntax + downstream semantics/execution support complete" must not be used as a document fact.

## Current auxiliary status (2026-07-20)

This file is supporting evidence only. `VJLANG-GAP-027` is closed: ordinary
array literal inference now produces dynamic `[T]`, while explicit `[T; N]`
and expected fixed-array contexts preserve fixed size. Focused inference,
formatter, VM/native composition, and negative spread checks passed. GAP-031 is
closed with product evidence for circular import rejection, duplicate named-import
rejection, re-export, private-export rejection, imported operators, import
initialization order, cache identity, reverse invalidation, and persistent-watch
refresh. The RD/LL(*)/Hybrid import-form matrix and complete import-syntax
diagnostic parity cases pass with `0 failed`; the Stage12.2 closure audit also
passes. GAP-032 is closed: all active namespace imports use canonical module
aliases, and the active-source grammar gate rejects new `import * as` forms.
Historical/external parser compatibility is explicitly bounded to non-normative
fixtures. The frozen GAP-033/GAP-034 baselines are complete. Wider ownership,
escape, and lifecycle work requires a new finite owner-authoritative scope and
is not the current task; Batch 549 remains historical evidence.

## Scanning evidence

- Source of executable rules: `include/vj/vj_grammar.hpp`
 - Spec source: `docs/design/grammar.md`
- Check script: `scripts/checks/language/check_vj_language_grammar_contract.py` (rule name mapping stage)
- Current observation: 19 high-confidence accountability gaps in `RULE_*` vs. EBNF mapping differences.

 Unaligned executable rule (high priority):

- `comptime_stmt`
- `enum_variant`
- `generic_args`
- `generic_type`
- `grouping_expr`
- `interpolated_string`
- `match_expr`
- `module_decl`
- `multiplicative`
- `optional_type`
- `pointer_type`
- `postfix`
- `primary`
- `shift`
- `struct_literal`
- `trait_decl`
- `tuple_literal`
- `unary`
- `additive`
- `var_decl_no_semi`
- `match` syntax entry and semantic naming (`RULE_MATCH_EXPR` is inconsistent with the document `match` expression)

 ## Task list (by priority)

### P0: First ensure the closed loop of "whether executable rules are documented"

- [x] **GRA-001: Unify policies for `RULE_MATCH_EXPR` and `rule match`. **
 - Choose one:
 - Added in `grammar.md` `match_expr` specification, and clear expression/statement boundaries of `match`;
- Or sink documented `RULE_MATCH_EXPR` to a semantic downgrade/retention state, disallowing generally reachable paths.
- Evidence: RD/LL(*) AST and semantic error codes are in the same direction on match expressions and match statements.

### 2026-07-11 Bottom round 34: match expression grammar ownership

- `docs/design/grammar.md` now defines `match_expr` as a unique product surface, and explicitly marks `match_stmt` as an internal parser wrapper; statement grammar no longer exposes match as a second statement.
- `primary_expr` now explicitly includes `match_expr`, and the documentation makes it clear that match can be used in initializer, return, nested arm value and expression statements.
- Grammar contract script is verified with existing enum/struct/array/OR/guard/tuple VM/native fixtures. exhaustiveness severity and named union type-pattern are still part of follow-up GAP-033 work.

### 2026-07-11 Bottom round 35: exhaustiveness subject flow

- Added `tests/misc/testMatchExhaustivenessContract.vj` to cover the complete coverage of direct enum subject, enum-returning call subject, and the partial case of intentionally missing arm.
- Fix semantic exhaustiveness: parsing enum declaration from function return type when known function returns enum no longer recognizes only identifier subject.
- partial case outputs `Non-exhaustive match` warning but continues to execute, both VM/native pass; named union type-pattern continues to be open.

- [x] **GRA-002: Clarify product status of `module_decl`. **
- If `mod` is still the active syntax: added EBNF `module_decl` (with nested declarations and scoping behavior).
 - If not yet in production: strip it from the executable entry or mark it as `reserved/planned` in the documentation.
- Evidence: `tests/misc/testNestedModuleContract.vj` overrides direct scope calls with nested modules, and via VM/native.

### 2026-07-11 Bottom round 36: nested module ownership

- `mod name { ... }` has been confirmed to be the currently active inline namespace container, not the file loading syntax; the module body only accepts declaration, and the nested module uses `::` qualified access.
- Fixed the gap where semantic only registers one layer of module symbols, and recursively creates qualified symbols such as `math::nested` and `math::nested::twice`.
- Fix the problem of IR mixing the semantic qualified name of the local nested module function with the emitted function link name, and fix the out-of-bounds read of link-name caused by scope-name slice not being NUL terminated.
- VM/native, `zig build` and grammar contract checker of `testNestedModuleContract.vj` all pass; GRA-002 is closed.

### 2026-07-11 Bottom round 37: GRA-004 generic function-type argument

- `generic_args` now has clear executable evidence: `CallbackBox<fn(int) -> int>` as full `type_expr` argument, via AST applied type, semantic instantiation, struct callable field and VM/native calls.
- Negative examples of `fn(int)` missing `-> returnType` are stably rejected in the parser phase.
- Only the function-type argument sub-item is closed in this round; pointer/reference, cross-module lifecycle and the complete AST/downstream matrix remain open.

### 2026-07-11 Bottom round 38: GRA-004 generic pointer/reference argument

- Fix `type_checker_resolve_type_expr_impl` missing `AST_TYPE_POINTER` branch; `TypeBox<*int>`, `TypeBox<&int>` and `TypeBox<(*int)?>` now pass semantic substitution and VM/native codegen.
- Added negative examples of pointer/reference missing pointee, `*` and `&` are both stably rejected in the parser phase.
- Existing `testTypeCompositionContract.vj` VM/native regression passed; GRA-004's cross-module and complete AST/downstream lifecycle continue to be open.

### 2026-07-11 Bottom round 39: GRA-004 cross-module pointer/reference lifecycle

- Added cross-module helpers and entry fixtures to cover exporting `TypeBox<*int>`, `TypeBox<&int>`, `TypeBox<(*int)?>` signatures, import parsing and function-reference binding.
- Both the new fixture and the existing VM/native of `testGenericNullableUnionAnyModule.vj` pass; there is no new workaround in this round, and the pointer resolver repair of Batch 64 has covered this boundary.
- GRA-004 continues to open wider cross-module AST ownership and composed downstream lifecycle.

### 2026-07-11 Bottom round 40: GRA-004 imported generic type ownership

- The helper now exports `TypeBox<T>`, and the entry module directly uses `TypeBox<*int>`, `TypeBox<&int>`, `TypeBox<(*int)?>`, covering the AST applied ownership and semantic substitution of imported generic types.
- New fixtures VM/native, local generic pointer regression, `zig build` and grammar contract checker all pass.
- The GRA-004 general term continues to open up a wider AST/downstream lifecycle matrix.

### 2026-07-11 Bottom Round 41: GRA-004 cross-module generic type alias

- Added `export type BoxAlias<T> = TypeBox<T>;` and entrance `BoxAlias<*int>`, `BoxAlias<&int>`, `BoxAlias<(*int)?>` applications, covering alias AST ownership and cross-module substitution.
- Fix the root cause of `action_build_type_alias_decl()` discarding `AST_GRAMMAR_GENERIC_PARAMS` causing generic alias to degenerate into zero-parameter alias.
- Both new alias fixtures and existing function-type alias cross-module VM/native are passed; GRA-004 continues to open up a wider lifecycle matrix.

- [x] **GRA-003: Define contract hierarchy for `comptime_stmt`. **
 - The current implementation path wraps it as an expression statement, but the documentation is incompletely marked, which is a document-implementation conflict.
 - Either document as a full executable construct (with semantics and downstream prohibitions), or disable the construct and return unified diagnostics.
- Evidence: End-to-end consistency testing of `comptime` statements in parsing/semantics/IR/VM/Native.

### 2026-07-11 The thirty-first round of the bottom layer: comptime statement contract

- The product contract of `comptime` converges to expression-only, side-effect-free; `comptime { ... }` is retained as a parser syntax node, but is uniformly rejected in the semantic phase and does not enter IR, bytecode, VM or native.
- Pure expression fixture `tests/misc/testComptimeExpressionContract.vj` overrides primitive, nested expression, array, tuple, object and generic constant, and passes VM/native.
- `tests/misc/testComptimeRuntimeDependencyInvalid.vj` and `tests/misc/testComptimeBlockInvalid.vj` both fail non-zero in semantic phase and output stable compile-time diagnostic.
- GRA-003 has been closed; if block/control-flow comptime is productized in the future, it must be used as a new semantic contract instead of reusing the current reserved nodes.

### 2026-07-11 Bottom round 32: match binding narrowing

- Added `tests/misc/testMatchNarrowingContract.vj` to cover nullable guard, recursive binding of nullable elements in arrays, and use of non-null types in arm values.
- Fixed `type_check_match` binding: identifier, array element, and struct field are no longer registered as `unknown` by default; after guard is successful, it only clears the nullable flag of the binding type and uses arena-owned copy.
- Fixed tuple regression fixture to use canonical `(single,)`, keep `(single)` as grouping, and do not expand parser semantics.
- VM/native verification of `zig build`, new narrowing fixture, and existing enum/struct/array/OR/guard/tuple pattern passed. GAP-033 continues to open union narrowing in combination with wider ABIs.

### 2026-07-11 Bottom round 33: enum payload narrowing

- Added `tests/misc/testMatchUnionPayloadNarrowingContract.vj` to cover the nested string match of `Signal::Text(string)` and the payload arithmetic of `Signal::Count(int)`.
- Semantic variant binding now reads the `ASTEnumVariant` metadata of qualified enum-member, parses the declaration-derived tuple payload type, and no longer downgrades the payload binding to `unknown`.
- VM/native verification of `zig build`, new fixtures, nullable narrowing, and existing enum/struct/array/OR/guard/tuple pattern passed. The named union type-pattern and full exhaustiveness flow remain open.

- [x] **GRA-004: Add missing expressions: `generic_args`, `generic_type`, `pointer_type`, `optional_type`. **
- Requirements: Consistency on generic arguments, syntax for generic types and pointer/nullable types, AST attribution, semantic check locations, and downstream runtime commitments.
- Evidence: There is a positive example and a corresponding negative example of "successful grammar + correct AST + consistent runtime verification".

- [x] **GRA-005: Unify expression priority naming mapping. **
- Solidify the naming relationship between `additive/multiplicative/shift/unary/postfix/primary` and `*_expr` in the specification into a named access control.
- Evidence: `scripts/checks/language/check_vj_language_grammar_contract.py` no longer relies on manual convention, using explicit mapping via a one-time scan.

### P1: Structured semantics and document consistency

- [x] **GRA-006: Confirm final terminology for `trait_decl` and `interface_decl`. **
- Verified by `VJLANG-GRAMMAR-030`, `034` and documentation contracts; trait-item used
Canonical term for `interface`, historical name retained only in audit evidence.
- Decide which set of names to use for documents and unify them into syntax rules + parser actions + standard documents.
- Evidence: `syntax.md` is consistent with existing test coverage of `e.g. GAP-003/004`.

- [x] **GRA-007: Complete EBNF semantic mapping of `enum_variant`. **
- The document currently uses the `enum_data / enum_member` style, and the execution surface is `RULE_ENUM_VARIANT`; change the relationship between the two to an explicit `enum_variant` entry.
- Evidence: enumeration variants (tuple/struct payload) are consistent on parser/semantic/formatter.

### 2026-07-11 Bottom Round 42: GRA-007 enum_variant ownership

- The grammar document is changed to explicit `enum_variant` / `enum_variant_data`, covering the three variant boundaries of unit, tuple payload and struct payload.
- RD/LL(*) parser uniformly rejects empty tuple payload `Variant()` to avoid contract drift with non-empty `type_list`; add positive and negative fixtures and complete VM/native verification.
- The existing pattern runtime native regression and grammar contract checker are passed, and GRA-007 is closed.

- [x] **GRA-008: Clarify the grammatical identity of `grouping_expr` and `tuple_literal`. **
- `grouping_expr` (`(expr)`) and `tuple_expr`/`tuple_literal` are currently missing or confused in EBNF.
- Evidence: The parser + AST + diagnostic of the minimally ambiguous examples `()`, `(a)`, `(a,)`, `(a,b)` are consistent.

### P2: Fix the problem of "defined in the code but not universally documented" at the high-frequency functional level

- [x] **GRA-009: Determine the product visibility state of `interpolated_string`. **
 - There are now enforcement rules, but the specification is not independently modeled; either documented in production with examples, or downgraded to retaining literals.
- Evidence: String class syntax (normal/interpolated) must pass the same set of lexer+parser+formatter certificates.

- [x] **GRA-010: Unify `struct_literal` with object literals. **
- Separate dynamic objects from typed struct construction: the executable distinction between `{k:v}` and `Type { ... }` must be reflected in EBNF and semantics.
 - Evidence: Scenario-specific acceptance scripts for structure construction, object assignment, dynamic keys, short attributes, etc.

- [x] **GRA-011: Check syntactic and semantic boundaries of `var_decl_no_semi`. **
- Current rules are in effect for `for` initialization support, but differences in error recovery after document and `for` clause refactoring need to be fixed.
- Evidence: `for` initialization, `for` mid-line continuation, `for-in/range` error recovery unification.

### P3: Align import / public syntax style

- [x] **GRA-012: Check documented boundaries of imports and module declarations. **
- Covered by `VJLANG-GRAMMAR-018`, `034` and import/module product path validation.
- Combined with the `import fs from 'std.fs'` style you mentioned, unify the canonical semantics of "named import/namespace import/naked import".
- Evidence: a documented import specification table + corresponding parser/semantic/IR/VM acceptance.

- [x] **GRA-013: Add "Planning/Reserved" section to grammar definition file. **
- Completed by source-authority and documentation contract for `VJLANG-GRAMMAR-003`, `025`.
- `grammar.md` currently has historical annotations and ongoing content mixed in the same layer, and has been unified into two types of blocks: `normative` and `future`.
 - Evidence: Added lint: Uncategorized entries are rejected by default by contract.

## Execution order suggestion

1. Do P0 first (closed-loop problem);
2. Do P1 again (structural semantic layer);
3. Finally do P2/P3 (product semantic visibility and document governance).

## Quick acceptance command

- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`
- `zig build test-vj-grammar-contract`
- `zig build test-parser`
- `zig build test-semantic-analyzer`
- `zig build test-vj-native-pipeline`

## 2026-07-11 Incremental closed-loop recording

- Completed and verified:
- `tests/express/testModMountedRouterInfoAlias.vj`
- `tests/express/testMountedRouterStructArrayAliasAccess.vj`
- `tests/express/testAppImportedMiddlewareMerge.vj`
- Common fix: Array length reads uniformly use `len(...)`; structure array indexes and cross-module field reads continue to be retained as end-to-end
 regression boundaries.
- All three fixtures passed `$VJ_ARTIFACT_ROOT/bin/vj run`, but the overall task related to GRA-012/GRA-030 has not been closed;
Still need to deal with other Express, vjblog and standard library user interface remnants.

### 2026-07-11 The second batch of incremental closed-loop records

- Completed and verified:
- `tests/express/testNestedRouterDuplicateParamShadowing.vj`
- `tests/express/testRegexRoutes.vj`
- `tests/express/testJsonObjectGetArrayRuntime.vj`
- `tests/express/testMiddlewareChainNativeValueContract.vj`
- This batch validates both collection surfaces and mutable binding surfaces: array length/element reads using `len(...)` / indexing, indeed
Use `let mut` to reassign nested route counters, routers, and apps.
- All four fixtures are run via `$VJ_ARTIFACT_ROOT/bin/vj run`; the overall contract for GRA-012 and GAP-030 remains open.

### 2026-07-11 The third batch of incremental closed-loop records

 - Completed and verified:
- `tests/express/testStringStdlibBinarySafetyRegression.vj`
- `tests/express/testCollectionsBinaryStringRegression.vj`
- `tests/express/testJsonArrayTypedGettersRuntime.vj`
- `tests/express/testHeaderCaseInsensitiveContract.vj`
 - This batch confirms that `std.json.get`, `len(...)` with index expressions are sufficient to host these user plane regressions while preserving binary
Joint behavior assertions such as safe strings, typed getter fallback, header case normalization, etc.
- All four fixtures passed `$VJ_ARTIFACT_ROOT/bin/vj run`; overall GRA-012/GAP-030 remains open.

### 2026-07-11 The fourth batch of incremental closed-loop records

 - Completed and verified:
- `tests/express/testDirectHandlers.vj`
- `tests/express/testNamedWildcardRouteContract.vj`
- `tests/express/testCallableNameContract.vj`
- This batch validates index expressions and callable/route composition boundaries, and explicitly marks real reassignment bindings as `let mut`.
- All three fixtures pass `$VJ_ARTIFACT_ROOT/bin/vj run`; overall GRA-012/GAP-030 remains open, currently only
Two Express helper hit files.

### 2026-07-11 The fifth batch of incremental closed-loop records

 - Completed and verified:
- `tests/express/testRouter.vj`
- `tests/express/testIntegration.vj`
- This batch changes the private reading of the route record array to `len(...)`/index access, and verifies fluent router/
The `let mut` contract for response rebinding.
- Both fixtures pass `$VJ_ARTIFACT_ROOT/bin/vj run`; the entire `tests/express` private helper scan is empty,
However, warehouse-level GRA-012/GAP-030 and the underlying grammar closure remain open.

### 2026-07-11 Bottom syntax incremental closed-loop recording

- The implementation evidence of GRA-008 has been completed: `()` -> `EXPR_TUPLE(count=0)`, `(expr)` -> `EXPR_GROUPING`,
comma forms -> `EXPR_TUPLE`, `(,)` are rejected in RD/LL(*).
- RD/LL(*) parity and parser tests passed, tuple fixture passed VM/native two product paths; both retained
`() => ...` lambda precedence, avoid zero tuple fix breaking lambda syntax.
- The closed loop implementation of GRA-008 has been confirmed: `zig build test-parser` 98/98, `zig build
test_llstar_vs_recursive` 32 items 0 failed, `zig build test_llstar_parser` 87 items
0 failed, grammar contract checker, VM tuple fixture and native object compilation all passed.
- This round does not use `vjfmt` as a tuple evidence entry: the current formatter CLI does not use the existing VJ function body fixture
Still following the old parsing path and rejecting `let`, this is a standalone formatter toolchain gap that is not masked by a compatibility layer.
- Follow-up debt for GRA-008 explicitly split out for formatter parser alignment, and LL(*) exposed diagnostic payload API;
Both of them no longer block the parser, AST, and VM/native contracts of grouping/tuple.

### 2026-07-11 Bottom Round 43: GRA-004 function-type composition

- Fix identifier lookahead root cause of RD function-type parameter: `fn(Box<int>, *Box<bool>,
(int | string)?) -> Box<int>` now retains the full AST subtree, `value: Box<int>` remains named
 parameter semantics.
- Added parity, direct AST, VM/native fixtures, and verified existing combined types and four illegal type fixtures.
- Only the composition boundary is closed in this round; other diagnostics and downstream matrix of GRA-004 remain open.

### 2026-07-11 Bottom round 44: GRA-004 function-type AST lifecycle

- Fix function-type clone's uninitialized ownership gap for unnamed parameter name slot,
And let the dedicated function-type test target link against the actual AST compare implementation.
- Cross-arena clone/compare, AST clone/compare full set, parser, mixed named/unnamed parameters
grammar, VM/native verification passed.
- This cycle only closes the function-type AST lifecycle child, and the GRA-004 parent remains open.

### 2026-07-11 Bottom round 45: GRA-004 generic substitution downstream

- Added `CallbackBox<T>` product matrix to verify that `T` appears in both the parameters/return values ​​of the function field and
nullable array field, the instantiated type remains intact.
- VM/native, existing generic function-type argument fixture and grammar checker pass.
- This round closes the function/array/nullable downstream child of generic substitution, while the parent is still open.

### 2026-07-11 Type contract incremental closed-loop record

- Specification gap for GRA-004 has been advanced: type rule ownership now clearly distinguishes between `generic_type`, `generic_args`,
`pointer_type`, `optional_type`, `type_primary` and `nullable_primary`.
- RD/LL(*) Add `Box<>` negative example and maintain consistent rejection; `testTypeCompositionContract.vj` via VM/native
 product path, proving that the combination type is still executable.
- GRA-004 remains open, remaining work is full negative case diagnosis with AST lifecycle/downstream matrices, rather than continuing to stack annotations.
- The negative example of product entry has been completed: `vj build --emit obj` of `testGenericTypeInvalid.vj` exits with code 1 in
 parse phase rejects empty generic args.

### 2026-07-11 Priority Mapping Access Control Closed Loop Record

- `scripts/checks/language/check_vj_language_grammar_contract.py` adds six independent precedence mappings:
`shift`, `additive`, `multiplicative`, `unary`, `postfix`, `primary` must be explicitly mapped to
`shift_expr`, `additive_expr`, `multiplicative_expr`, `unary_expr`, `postfix_expr`,
  `primary_expr`.
- The contract script passed, and the current inventory is 121 tokens and 83 rules; this access control no longer relies on the general suffix fallback.
- GRA-005 has been completed; if the name is changed or any mapping is deleted later, the contract script should fail directly.

### 2026-07-11 native object/array nested writeback closed-loop recording

- Completed and verified nested dynamic mutation of `tests/misc/testObjectLiteralCompositionContract.vj`
Product path: `nested.items[1].inner = 10` Keep observable updates in both VM and native.
- Root cause fix in IR nested lvalue writeback and native `VjArray` JSON array setter symmetry, not
 Add wrapper alias or bypass logic.
- GAP-028 continues to be open, and the remaining scope is wider object/JSON conversion, detached getter and multi-layer paths
 combination matrix.

### 2026-07-11 recursive member/index nested writeback closed-loop record

- Object contract fixture adds deep member, continuous computed index, array element replacement and JSON round-trip,
And all through the VM/native product path.
- IR now uses the same recursive writeback for dynamic member assignment and dynamic index assignment
Contract, covering member/member, member/index, index/member, index/index mixed paths.
- GAP-028 is still open; the next batch continues to deal with duplicate-key negative examples, explicit JSON conversion, and module boundary evidence.

### 2026-07-11 duplicate-key negative example closed-loop record

- Completed and verified identifier/quoted key mixed legal object parity, and duplicate-key in both orders
semantic negative fixture.
- Both negative examples stably output `Duplicate object key 'name'` and fail in the analysis phase; they will not be downgraded to
 last-write-wins, also does not flow into native lowering.
- GAP-028 is still open, remaining object key ordering, JSON conversion and module-boundary combinations.

### 2026-07-11 Closed-loop recording across module object boundaries

- Completed and verified object literal cross-module return/parameter mutations: named import, `any` ABI, computed key,
Nested array and JSON round-trip are passed in both VM/native product paths.
- This fixture proves that dynamic object updates will not be lost when passing across modules; GAP-028 is still open and continues to handle sorting and conversion
 Ownership union boundaries with other modules/structures.

### 2026-07-11 Object null/order closed loop record

- Verified and documented `null` semantics of missing member, `undefined` null alias, source insertion
order and exact JSON serialization; VM/native dual path passes.
- Duplicate-key semantic negative together with current value model assertions form the object key/missing value base contract.
- GAP-028 remains open, remaining conversion ownership, object/struct intersection with wider module boundaries.

### 2026-07-11 conversion ownership closed loop record

- Verified and documented `objectGet` detached owned value, `clone` deep isolation, `objectSet`
replacement publication; VM/native dual path passes.
- Tests explicitly use `let mut`, retaining immutable binding diagnostics and not using wrappers to bypass language rules.
- GAP-028 is still open, next step continues to deal with object/struct conversion and more complete array/module combination.

### 2026-07-11 object/struct conversion closed loop record

- Completed and verified deep mutation and JSON output after object literals are written into struct `any` / `[any]` fields,
VM/native dual path passes.
- IR recursive writeback now covers both dynamic JSON parent and static struct member parent; no
Use dynamic wrappers to bypass typed field ownership.
- GAP-028 continues to be open, leaving a wider range of array ownership, struct conversion and module combinations.

### 2026-07-11 array literal dynamic ownership closed loop record

- Verified `arrayGetValue` alias, `clone` isolation, `arraySetValue` after array literal goes into `any`
replacement, `arrayPushValue` object literal and length behavior, VM/native dual path passed.
- Fix VM VJArray push/set and native legacy dynamic-array handle get/push/set/length parity.
- GAP-027 remains open with remaining spread, formatter round-trip, equality, ABI and other array union bounds.

### 2026-07-11 array spread rejection closed loop record

- Unified spread rejection has been added to RD/LL(*) array literal owner, parity passed, product negative example parse
phase exits 1; no unimplemented spreads are allowed to flow into the AST/IR.
- active grammar/reference explicitly spread is not implemented, currently using `std.array.push`; GAP-027 will still be needed in the future
Handles formatter/equality/ABI and other array contracts.

### 2026-07-11 array equality closed loop record

- Done array recursive value equality: nested equal/unequal/self cases via VM/native.
- Fixed three alignment gaps in VM, LLVM native comparison and legacy dynamic-array raw ABI bits.
- GAP-027 remains open with remaining formatter round-trip, full ABI and other array union boundaries.

### 2026-07-11 array literal dynamic ownership closed loop record

- Verified `arrayGetValue` alias, `clone` isolation, `arraySetValue` after array literal goes into `any`
 replacement, `arrayPushValue` object literal and length behavior, VM/native dual path passes.
- Fix VM VJArray push/set and native legacy dynamic-array handle get/push/set/length parity.
- GAP-027 remains open with remaining spread, formatter round-trip, equality, ABI and other array union bounds.
### 2026-07-11 Batch 48 surface status: array formatter round-trip

- `tests/misc/testArrayLiteralCompositionContract.vj` was formatted and checked with `vjfmt` on a temporary copy.
- VM and native product-path verification passed after formatting, with unchanged output `21` and `7` and native exit code 0.
- Array surface status: formatter preservation is verified; GAP-027 still needs broader ABI edge and stress coverage.
### 2026-07-11 Bottom Round 24: GRA-004 Type Combination Boundary

- RD/LL(*) parity adds positive examples of generic nesting, pointer, nullable, function type and union combination, and adds negative examples of trailing comma, missing closure, prefix nullable and missing pointer target.
- `generic_params` / `generic_args` action now explicitly returns arena-owned grammar payload, declaring that the action consumes its AST type data, and no longer uses placeholder semantic annotations.
- This round only advances the evidence of parser/AST ownership, and the complete closed loop of semantic/IR/VM/native has not yet been closed.
### 2026-07-11 Bottom round 25: generic closer status root cause

- Fixed the underlying state error of uninitialized `pending_generic_closers` when the LL(*) parser was created, to prevent the arena random residual value from mistaking the missing `>` for the remaining closers of `>>`.
- `type Values ​​= Box<int;` now rejects all three parity paths in RD/LL(*)/Hybrid; the total parity result is `32 total, 62 passed, 0 failed`.
- VM/native product verification and parse-negative verification of generic function passed; semantic errors of generic struct receiver and existing link/interface errors of aggregate generic target still need to be handled independently.
- GRA-004 still only advances parser/AST ownership, without turning off full semantic/IR/VM/native lifecycle evidence.
### 2026-07-11 Bottom round 26: generic receiver specialization

- The generic struct fixture has been migrated to `self: Container<T>` and actually calls `get/set` and mutations through `Container<int>` to avoid doing parser-only declaration tests.
- Semantic method call reuses the owner struct generic binding, replaces the `T` of the receiver with the instantiated type, and then verifies the parameters and return value.
- VM/native generic struct and generic operator are verified; wrong-owner and explicit receiver negative examples continue to be stably rejected.
- GRA-004/GAP-033 is still open for cross-module, nullable/union/any combination lifecycle coverage.
### 2026-07-11 Bottom round 27: generic + nullable/union/any

- Added a new union contract fixture to verify the `T?` field of generic owner, union alias parameter, null mutation and `any` transmission.
- Fixed field parsing scope, nullable unified representation, union alias expansion, nullable union compatibility, and tagged-any packing of native dynamic struct field.
- VM/native and existing union, generic struct, object-to-struct any-field regression passed; GAP-033 continues to open cross-module, closure, comptime and wider ABI combination.

### 2026-07-11 Bottom round 28: cross-module generic + nullable/union/any

- Added new cross-module fixtures, covering imported generic struct method, `T?` field and mutation, union alias and `any` transport.
- Fix module support's method emission order, external declaration replacement, qualified method scope lookup, and native nullable tagged-any ABI.
- VM/native new fixtures all pass, and generic struct, object literal, union, any-field and existing cross-module method regressions pass.
- GAP-033 continues to open the combination of closure, comptime and wider ABI, and does not mislabel the local matrix of this round as the total task completion.

### 2026-07-11 Bottom round 29: generic nullable/any closure

- Added closure union contract fixture, covering generic `T?` capture, `any` return, nullable `() -> null` and union string capture.
- Fixed missing capture caused by generic function body being skipped by semantic pass, zero-length arena allocation with zero-parameter type substitution, lambda return context, any mapping of nullable flag to IR, and native any+i64 boxing.
- New fixtures, mutable closures, lambdas, generic function/struct, and cross-module generic regressions all go through the VM/native product path.
- GAP-033 continues to open nested collection/object closure, comptime and wider ABI combinations.

### 2026-07-11 The 30th round of the bottom layer: object/array closure transport

- Added `tests/misc/testObjectArrayClosureContract.vj`, overwrite closure and put it into object field, array field, nested object field and then retrieve and call it.
- Fix the JSON wrapper's representation boundary for any VJ value: the JSON-enabled value can continue to go through the JSON tree, closure, and the array/object containing the closure enter the dynamic sidecar; VM GC will track the key/value of the sidecar, and the native runtime uses the same keyed storage semantics.
- Added `_call_value` dynamic callable-return ABI, retaining `_call_fn`'s boolean handler ABI; native function value uses explicit function tag and restores raw pointer when function target is unpacked.
- Fix arg-count layout of LLVM variadic declaration and packing/unpacking of function tag, eliminate object callback return value error and function-array callable crash.
- `zig build`, new fixture VM/native, and generic closure, mutable capture, lambda, array composition, struct-field lambda-call regressions all pass. GAP-033 is still open to comptime and wider ABI combinations.
### 2026-07-11 Bottom round 61: named union type-pattern boundary

- The current lexer does not have an `is` token; `typeof` and `instanceof` are still reserved lexemes, and executable expressions are explicitly rejected by the parser.
- This round does not add named union type-pattern out of thin air; `type_guard.h` is changed to clarify the internal groundwork, and the output part of dormant `instanceof` helper has also been initialized.
- This item continues to remain open, and a complete lexer/parser/semantic/runtime contract must be formed before deciding whether to implement it.

### 2026-07-11 Bottom round 46: GRA-004 expected-type propagation

- Fixed the root cause of the struct literal in the function call parameter not receiving the expected specialized type, covering the union boundary of `CallbackBox<fn(Inner<int>) -> Inner<int>>` and `Inner { value: 7 }`.
- Added nested generic function argument fixture, VM/native, parser, existing generic combinations and grammar checker passed; type mismatch diagnostics added canonical expected/actual type.
- The nested generic call-site ownership child is closed this round, and the GRA-004 parent remains open.

### 2026-07-11 Bottom round 47: GRA-004 cross-module nested generic function

- Added new cross-module helper/entry fixture, covering imported `Inner<T>`, exported callback-bearing generic struct, nested function type argument and call site struct literal.
- VM/native and grammar checker pass to confirm that expected-type propagation and module type ownership are consistent across module paths.
- This round closes the cross-module nested generic function ownership sub-item, and GRA-004 parent remains open.

### 2026-07-11 Bottom round 48: GRA-004 composite AST visitor

- Added nested applied/function/pointer/nullable/union type visitor assertion to confirm that all composite subtrees and child type nodes are traversed.
- AST visitor 37/37, parser 98/98, grammar checker passed; the current built-in type is still represented as named node in the AST surface, and the fact contract is maintained without rewriting.
- The composite AST visitor coverage child is closed in this round, and the GRA-004 parent remains open.

### 2026-07-11 Bottom round 49: GRA-004 generic call struct literal inference

- Fix why generic owner could not be deduced for struct literals without expected type in generic function calls: field values ​​can now bind `T` and instantiate `Inner<int>`.
- Added generic call fixture, VM/native, parser, AST visitor, RD/LL(*) parity, grammar checker all pass.
- This round closes the generic call struct-literal inference sub-item, and the GRA-004 parent continues to be open.

### 2026-07-11 Bottom 50th round: GRA-004 compound generic literal inference

- Added array/function generic `T` positive examples and conflicting field negative examples to confirm that inference will not silently degenerate into `any`.
- Positive example VM/native, negative example stable failure, parser/parity/grammar and nested/cross-module regression passed.
- This round closes the compound generic literal inference subkey, and the GRA-004 parent remains open.


## Batch 78: Interpolated string composite contract

- **Status:** verified.
- **Scope:** `${...}` interpolation across lexer brace-depth handling, RD/LL(*)/Hybrid parser ownership, AST shape, semantic checking, and VM/native lowering.
- **Coverage added:** tuple expressions containing object literals, calls with object arguments, nested escaped string literals, and adjacent interpolation segments.
- **Evidence:** `tests/parser/test_string_interpolation.cpp` now asserts the composite AST shape; `tests/parser/test_llstar_vs_recursive.cpp` asserts RD/LL(*)/Hybrid AST parity; `tests/misc/testStringInterpolationCompositeContract.vj` passes in both VM run and native build/execution.
- **Validation:** `zig build test-string-interpolation` 5/5; `zig build test-parser` 98/98; `zig build test_llstar_parser` 87 total / 174 passed / 0 failed; `zig build test_llstar_vs_recursive` 33 total / 64 passed / 0 failed; `zig build test-ast-visitor` 37/37; grammar contract checker passed.
- **Conclusion:** interpolated strings are product-visible and closed for the covered composite expression boundary. No implementation workaround was added. Malformed/nested interpolation diagnostic quality remains a follow-up item.


## Batch 79: struct literal and object literal boundary

- **Status:** verified.
- **Root fix:** RD no longer applies a first-letter-uppercase heuristic when deciding `identifier { ... }`; the following `{` is the grammar boundary, matching LL(*) and the executable `struct_literal` production.
- **Contract:** `{ key: value }` remains `EXPR_OBJECT` dynamic object construction, while `identifier { field: value }` remains `EXPR_STRUCT` typed construction. The two forms retain distinct AST and semantic paths.
- **Coverage:** added lowercase identifier-based typed-struct parser parity, while retaining object shorthand, quoted keys, nested arrays/objects, dynamic mutation, duplicate-key rejection, JSON round-trip, and object-to-struct boundaries in the existing composition fixture.
- **Validation:** `zig build test_llstar_vs_recursive` 34 total / 66 passed / 0 failed; `zig build test-parser` 98/98; `zig build test-string-interpolation` 5/5; grammar contract checker passed; `testObjectLiteralCompositionContract.vj` passed VM execution, native build, and native executable execution.
- **Conclusion:** GRA-010 implementation boundary is closed. Remaining object value ownership/conversion work stays under the broader VJLANG-GAP-028 follow-up and is not silently reclassified as complete.

## Batch 80: `var_decl_no_semi` and for-clause boundary

- **Status:** verified for the syntax/AST/VM/native range and C-style contract.
- **Root fix:** identifier-followed-by-brace struct detection now requires an actual struct-field prefix (`}` or `identifier :`), so `for item in items { ... }` keeps the loop body brace instead of entering typed-struct parsing in RD and LL(*).
- **Root fix:** LL(*) `for_stmt` now has one executable direct owner for optional initializer, condition, and increment slots. The declarative rule remains registered for grammar inventory, while the direct owner preserves null AST fields for `for (;;)` and `for (let i = 0; ; i++)`.
- **Coverage:** added for-in body boundary parity, malformed body/separator parity, C-style empty-slot handling, and `tests/misc/testForLoopContract.vj` for range plus C-style VM/native execution.
- **Validation:** `zig build` passed; `zig build test-parser` 98/98; `zig build test_llstar_vs_recursive` 36 total / 70 passed / 0 failed; `zig build test-for-loop-enhancements` 14/14; VM run, native build, and native executable all exited 0; grammar contract checker passed.
- **Remaining explicit debt:** collection `for-in` native lowering still emits `IR_ITER_NEW`/`IR_ITER_NEXT`, whose iterator value is currently VM-stack-owned while the IR expose instructions only the boolean result. That is an independent IR/native ownership task and remains open.

## Batch 81: Explicit iteration result ownership and native array for-in closure (2026-07-11)

This batch continues to close the native collection `for-in` boundary of GRA-011 / GAP-028. The focus of the fix is ​​not to add a compatibility layer, but to make the second result of the iterator have clear ownership between IR, LLVM lowering and native runtime.

### Root cause repair

- `IR_ITER_NEXT` now explicitly carries the current element via `IRInstruction::secondary_result` and no longer relies on the implicit convention of "staying on the VM stack".
- LLVM backend accesses native iterator ABI for `IR_ITER_NEW`, `IR_ITER_NEXT`, `IR_ITER_CLOSE`, and maps primary/secondary IR result at the same time.
- Native runtime adds array iterator handle, next, and close implementations, covering both array representations of boxed `VjArray` and dynamic arrays.
- LL(*)'s `for_stmt` uses direct owner to handle optional init/condition/increment of C-style loop while retaining declarative grammar inventory to avoid grammar registration being disconnected from real ownership.

### Product path and verification

`tests/misc/testForLoopContract.vj` now overrides:

- Array collection `for-in`
- range and inclusive range
- C-style loop with empty condition/increment
- Complete C-style loop

 The following verifications were all successful:

- clean `zig build`
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `zig build test-for-loop-enhancements`: 14/14
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`
- VM: `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testForLoopContract.vj`
- native: `$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testForLoopContract.vj`, followed by `./a.out`

### Status boundary

The IR/native ownership chain for array collection `for-in` has been closed, but this batch does not declare the entire GRA-011/GAP-028 complete. String collection iterators, more destructuring modes, and uses of elements involving `any/dynamic` representations still need to continue to be validated and implemented as independent boundaries.


## Batch 82: for-in deconstruction and bytecode secondary-result ownership (2026-07-12)

This batch continues to advance the joint syntax boundary of GRA-011 / GAP-028, adds collection `for-in` coverage of product-level array patterns and tuple patterns, and fixes similar problems that were missed on the bytecode path in the previous batch of native ownership changes.

### Root cause repair

- The two results of `IR_ITER_NEXT` are now saved in the bytecode emitter in real VM stack order: the secondary current element at the top of the stack is saved first, then the primary `has_value`.
- Subsequent `IR_ARRAY_GET` reads the current iteration element through explicit secondary-result local and no longer relies on the temporary VM stack layout.
- This fix also covers ordinary array collection, array pattern destructuring and tuple pattern destructuring, maintaining the consistent contract between VM and LLVM/native for iterator result ownership.

### Product fixture

`tests/misc/testForLoopContract.vj` Added and verified:

- `for [left, right] in pairs`
- `for (first, second) in tuples`
- Joint execution of array collection `for-in`, range, inclusive range, empty slot C-style loop and complete C-style loop

### Verification results

- `zig build): successful
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `zig build test-for-loop-enhancements`: 14/14
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testForLoopContract.vj`: Success
- `$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testForLoopContract.vj` and `./a.out`: successful

### State boundary

The for-in bytecode and VM/native ownership of array/tuple pattern have been closed. This batch does not close the entire GRA-011/GAP-028; the string collection iterator, production-level for-in destructuring with rest, and the `any/dynamic` element ABI still need to be independently verified and implemented.


## Batch 83: String collection iterator and packed secondary value contract (2026-07-12)

This batch completes the VM/native union boundary of string collection `for-in` in GRA-011/GAP-028, and fixes the root cause of iterator secondary value being mistaken as a naked integer in native downstream semantics.

### Root cause repair

- Native runtime adds `vj_iterator_new_string_native(const VjNativeString*)`, strings and arrays no longer share incorrect LLVM parameter signatures.
- LLVM `IR_ITER_NEW` selects a string-specific entry based on the `IR_TYPE_STRING` of the collection operand, and the array continues to use the original handle entry.
- native string iterator generates a single-character VJ string for each next and returns it as a packed VJ value.
- IR builder explicitly declares `IR_ITER_NEXT.secondary_result` as `IR_TYPE_ANY` because the iterator protocol returns a packed VJ value; this way equality, dynamic calls and nested patterns do not treat string pointers as naked integers.
- native equality now correctly matches iterated characters and string literals via `vj_any_equals`.

### Product fixture

`tests/misc/testForLoopContract.vj` now also overrides:

- Array collection `for-in`
- Array pattern and tuple pattern destructuring
- string collection `for-in`
- Iterate over character counts and equality conditions
- range, inclusive range, empty C-style loop and full C-style loop

### Verification result

- `zig build): successful
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `zig build test-for-loop-enhancements`: 14/14
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- VM fixture: successful
- native fixture build with `./a.out`: successful

### State boundary

The string collection iterator's IR/native ABI and packed element downstream equality have closed the loop. GRA-011/GAP-028 is still not closed overall; for-in product-level destructuring with rest, more calls/fields/nested ABIs for `any/dynamic` elements, and other collection types still need to be verified item by item.


## Batch 84: Deconstructing product-level execution closed loop for-in rest (2026-07-12)

This batch has completed the product boundary verification of GRA-011 / GAP-028 with rest array pattern, confirming that the existing `IR_ARRAY_LEN` + `IR_ARRAY_SLICE` owner can correctly consume the packed iterator secondary value.

### Product fixture

`tests/misc/testForLoopContract.vj` New:

- `for [head, ...tail] in triples`
-Two rounds of rest binding count
- `tail[0]` equality, verify that the slice content can continue to be indexed and used in the loop body

### Verification result

- VM fixture: successful
- native fixture build with `./a.out`: successful
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `zig build test-for-loop-enhancements`: 14/14
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed

### State boundary

Arrays, tuples, strings, and collections with rest `for-in` have completed this round of VM/native product path verification. GRA-011/GAP-028 is still not closed overall; next step continues to cover more complex nested rest, `any/dynamic` element calls/fields/nested ABI, and other collection types.


## Batch 85: nested rest recursive binding and dynamic pattern typing (2026-07-12)

This batch continues GRA-011/GAP-028, verifying the recursive binding of nested array patterns to inner rests, and fixing the semantic pattern checker's incorrect rejection of `any/unknown` dynamic values.

### Root cause repair

- `type_check_binding_pattern` adopts dynamic recursive binding for array, tuple, struct patterns of `TYPE_ANY` / `TYPE_UNKNOWN`: continue to register subbindings as `any`, but still maintain strict errors for known concrete non-array/non-struct types.
- Non-array pattern diagnostics now include actual deduced types, exposing real `[int] | int` type issues for mixed-shape nested literals, rather than swallowing errors.
- nested rest is still executed through existing `IR_ARRAY_GET`, `IR_ARRAY_LEN`, `IR_ARRAY_SLICE` owners, no compatibility layer is added.

### Product fixture

`tests/misc/testForLoopContract.vj` New:
- `for [[first, ...middle], last] in nestedTriples`
- Recursive binding of two-layer array pattern
- Loop execution of inner rest slice

### Verification result
- `zig build`: successful
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `zig build test-for-loop-enhancements`: 14/14
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- VM fixture: successful
- native fixture build with `./a.out`: successful

### State boundary

nested homogeneous array/rest binding completed VM/native verification. Mixed-shape nested literals are currently deduced to `[int] | int`, and dynamic nested indexing (e.g. `middle[0][0]`) is still open on the semantic/type/index ABI; these two issues cannot be mistakenly marked as complete by this batch. GRA-011/GAP-028 remains open.


## Batch 86: nested pattern binding type propagation and second-level index (2026-07-12)

This batch continues GRA-011/GAP-028, closing the underlying issue of nested for-in patterns being covered by flattening in the semantic analyzer stage.

### Root cause fix

- `semantic_define_pattern_bindings` originally enumerated all bindings and unified each variable in the nested pattern into an outer binding type.
- This will cause the inner rest variable and the same layer array variable to lose their true type. For example, `middle` should be the inner rest array, but is incorrectly marked as the outer element type of the array.
- The semantic analyzer now recursively propagates element, field and rest types by `PATTERN_ARRAY` / `PATTERN_TUPLE` / `PATTERN_STRUCT` / guard / OR structures, consistent with the type checker's recursive ownership.
- No compatibility branch is added to the index layer; `middle[0]` and `last[0]` directly use the real array type after recursive binding to complete type checking and IR lowering.

### Product fixture

`tests/misc/testForLoopContract.vj` now overrides:
- `for [[first, ...middle], last] in nestedTriples`
- Read the integer element of the inner rest: `middle[0]`
- Second-level array reading of nested array binding: `last[0]`
- VM/native two product execution paths

The previous attempt of `middle[0][0]` was not a legal shape for this pattern: `middle` is `[int]`, not a nested array; the fixture has been changed to a semantically correct second-level bound index assertion.

### Verification result
- `zig build`: successful
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `zig build test-for-loop-enhancements`: 14/14
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- VM fixture: successful with zero errors in semantic analysis
- native fixture build with `./a.out`: successful, exit code 0

### State boundary

The recursive type propagation and VM/native second-level index of nested homogeneous array/rest binding have been verified. A mixed-shape nested literal may still be deduced to `[int] | int`, whose array literal's union element type contract still belongs to VJLANG-GAP-027/GRA-011 follow-up tasks; GRA-011/GAP-028 is still not closed overall.


## Batch 87: Array elements union remains indexable (2026-07-12)

This batch advances VJLANG-GAP-027, which fixes the underlying problem of nested heterogeneous array literals losing indexability when merging types.

### Root cause fix

- `type_common` originally did not handle the common type of two array types; arrays of different element types will degenerate into the union of the entire array type.
 - Array common type now recursively merges element type, resulting in "union elements of arrays" instead of "union of array types".
- Fixed length is only retained when the lengths on both sides are consistent, otherwise it degenerates into dynamic length; this avoids false claims that arrays of different lengths still have the same fixed-size contract.
- There is no new private builtin or runtime compatibility layer, nested indexing continues to use normal array types and IR owners.

### Product fixture

`tests/misc/testArrayLiteralCompositionContract.vj` adds new derived nested heterogeneous literal:
- `let nestedMixed = [[1, 2], [3.5, 4.5]]`
- `nestedMixed[0][0]` holds an integer value
- `nestedMixed[1][0]` holds floating point values
- Both VM/native product paths are covered

### Verification results
- `zig build`: successful
- `zig build test-type-checker`: 44/44
- `zig build test-type-infer`: 36/36
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- array composition VM fixture: success
- native fixture build and execution: success, exit code 0

### State boundary

Array nested heterogeneous element common type and two-level indexing have completed this batch verification. VJLANG-GAP-027 is still open: future semantics for spread/rest, formatter roundtrip, full array ABI/equality/mutation combinations, and more nullable/union/generic boundaries still need to be closed on a piece-by-piece basis.


## Batch 88: contextual generic nullable array literal (2026-07-12)

This batch advances VJLANG-GAP-027/GAP-033, closing the `Array<Box<T?>>` generic nullable literal type propagation gap in declaration context.

### Root cause fix

- Variable declaration initialization originally only passed the expected type to the top-level struct literal; the struct literal in the array element was first deduced independently and then compared with the declared array type.
- This causes `Box { value: 7 }` in `[Box<int?>]` to be deduced to `Box<int>` first, and the final error is reported as initializer type mismatch.
 - Added recursive `type_check_expr_with_expected` Path:
 - Array expected type is recursively passed into each element;
 - nested array continues to be passed in element array type;
- struct element uses `type_check_struct_literal_with_expected`;
- grouping preserves expected type.
 - This fix is located in type checker The expected-type owner, not bypassed by explicit generic construction or any downgrade.

### Product fixture

Added `tests/misc/testGenericNullableArrayContract.vj`, covering:
- `[Box<int?>]` contextually typed array literal
- generic `first<T>([T]) -> T` returns array elements
- `[Scalar]` union array creation and indexing
- `[int?]` nullable array creation, null/value index
- VM/native two product paths

### Verification result
- `zig build`: successful
- new fixture VM: successful
- New fixture native build/execution: successful, exit code 0
- `zig build test-type-checker`: 44/44
- `zig build test-type-infer`: 36/36
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- Existing generic nullable/union/any and array composition VM regression: passed

### State boundary

Nested generic nullable contextual array typing in declaration initialization has been validated. GAP-027/GAP-033 remain open: Homogeneous expected-type propagation in function parameters/return values, cross-module generic arrays, nullable collection mutations, any boxing/serialization, and wider ABI combinations will continue to be closed on a case-by-case basis.


## Batch 89: Function parameter/return contextual array typing and conditional inner struct literal (2026-07-12)

This batch continues to advance VJLANG-GAP-027/GAP-033, closes the problem of missing recursive expected-type in function call parameters and return positions, and fixes the joint syntax gap where nested struct literals in conditional expressions are globally suppressed by the parser.

### Root cause repair

- Ordinary function call parameters originally only passed the expected type for the top-level `EXPR_STRUCT`, and the struct literal in the array parameter would lose the `[Box<T?>]` context.
- `return` originally only passed the expected type to the top-level struct literal. `return [Box { ... }]` cannot be checked according to the function return array type.
- Now call parameters, return, and variable declarations uniformly using recursion `type_check_expr_with_expected`:
 - array literal recursive propagation element expected type;
- nested array continues to propagate inner array type;
- struct literal uses expected generic specialization;
- grouping preserves expected type.
- RD/LL(*)'s if/while condition no longer passes struct literal suppression globally into the entire expression tree, so `consume([Box { ... }])` is also parsed according to the normal array/struct literal syntax in the condition; the match subject's dedicated suppression remains unchanged.

### Product fixture

`tests/misc/testGenericNullableArrayContract.vj` New:
- `consume([Box { value: 6 }, Box { value: null }])` parameter contextual typing
- return contextual typing of `makeBoxes() -> [Box<int?>]`
- nullable member guard, union array and nullable array index combinations
- VM/native two product paths

### Verification result
- `zig build`: successful
- new fixture VM: successful
- New fixture native build/execution: successful, exit code 0
- `zig build test-type-checker`: 44/44
- `zig build test-type-infer`: 36/36
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- Existing generic nullable/union/any and array composition VM regression: passed

### State boundary

Nested generic nullable array contextual typing for function parameters/return is complete. The repeated index expression of the current nullable member will not be automatically narrowed to non-null due to the preceding null guard, which is an independent flow-narrowing task; the deeper contextual inference, cross-module array ABI, serialization and mutation combination of the generic call when `T` has not been determined still need to continue to be verified. GAP-027/GAP-033 remain open.


## Batch 90: nullable branch flow narrowing access TypeChecker (2026-07-12)

This batch advances VJLANG-GAP-033, fixes the problem that the existing type-guard infrastructure is not connected to the actual TypeChecker, and verifies that the branches of generic nullable array elements are narrowed.

### Root cause fix

- `TypeGuardContext` originally only existed in standalone type-guard single test, and TypeChecker's identifier lookup did not read active narrowing.
- TypeChecker now holds and initializes/resets/destroy `TypeGuardContext`.
- `type_check_identifier` queries the narrowed type of the current branch before returning the symbol type.
- Ordinary if statement now:
- Check active null guard;
- Apply non-null or null type in then scope;
 - Apply opposite branch type in else scope;
 - Automatically remove narrowing after leaving branch.
- Fixed null guard extractor length ownership bug using a non-NUL terminated AST identifier pointer and calling `strlen`; now uses the AST's true identifier length.
 - narrowing is not permanently written back to symbol and does not pass any or constant replacement type checks.

### Product fixture

`consume` of `tests/misc/testGenericNullableArrayContract.vj` now overrides:
- Read nullable member from `[Box<int?>]` to local variable;
- non-null branch narrowing of `if value != null { return value }`;
- null branches and function returns;
- VM/native path to generic nullable array parameter.

### Verification result
- `zig build`: successful
- new fixture VM: successful
- New fixture native build/execution: successful, exit code 0
- `zig build test-type-guard`: 17/17
- `zig build test-type-checker`: 44/44
- `zig build test-type-infer`: 36/36
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- `testMatchNarrowingContract.vj` VM regression: passed
- `testGenericNullableUnionAnyContract.vj` VM regression: Passed

### Status boundary

The if/else branch narrowing of direct nullable identifier has been verified. The narrowing of the member/index path itself (for example, directly accessing `box.value != null` and then repeatedly accessing `box.value`) has not been connected to the path identity; union variant narrowing, truthiness flow, and cross-module dynamic ABI still need to be closed one by one.


## Batch 91: nullable member/index path narrowing (2026-07-12)

This batch continues to advance VJLANG-GAP-033, expands the direct identifier narrowing of Batch 90, and closes the repeated access narrowing of nullable members and integer-index paths.

### Root cause repair

- Type guard originally only saved the variable name, and could not reuse narrowing in guarded branch.
- Added unified expression path identity builder:
- identifier: `value`
- member: `box.value`
- integer index: `values[0]`
- nested combination: `values[0].value`
- The identifier/member/index lookup of guard extractor and type checker share the same canonical path to avoid identity inconsistency caused by splicing each other.
- The original type of null guard is now directly derived from the guarded expression, supporting path independent of symbol-table top-level name lookup.
- narrowing still only exists in the current branch scope, and is automatically cleaned up after leaving then/else.

### Product fixture

`consume` override of `tests/misc/testGenericNullableArrayContract.vj`:
- `[Box<int?>]` parameter;
- `if values[0].value != null`;
- Repeatedly read `values[0].value` in guarded branch and return;
- VM/native two product paths.

### Verification result
- `zig build`: successful
- new fixture VM: successful
- New fixture native build/execution: successful, exit code 0
- `zig build test-type-guard`: 17/17
- `zig build test-type-checker`: 44/44
- `zig build test-type-infer`: 36/36
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- match narrowing and generic nullable/union/any VM regression: passed

### State boundary

Nullable identifier, member path, and integer-index path narrowing have been validated. Dynamic index paths, union variant narrowing, truthiness flow, cross-module dynamic ABI, and wider nullable mutation combinations will continue to be closed on a case-by-case basis; GAP-033 remains open.


## Batch 92: dynamic identifier index path narrowing (2026-07-12)

This batch continues to advance VJLANG-GAP-033, turning off nullable path narrowing support for dynamic identifier index.

### Root cause repair

- The path builder of Batch 91 only accepts integer index, such as `values[0].value`, and does not recognize `values[index].value`.
- path candidate now supports identifier/member as index expression.
- canonical path Unified generation:
- `values[index]`
- `values[index].value`
- guard extractor, member checker, and index checker continue to share the same path identity.
- Unsupported complex dynamic index expression will not be mistakenly regarded as a narrowing path, and normal type checking will still be performed.

### Product fixture

`tests/misc/testGenericNullableArrayContract.vj` New:
- `consumeAt(values: [Box<int?>], index: int)`
- `if values[index].value != null`
- Repeated access to `values[index].value` within guarded branch
- generic nullable array parameters, dynamic indexing and VM/native execution

### Verification result
- `zig build`: successful
- Dynamic index fixture VM: successful
- dynamic index fixture native build/execution: success, exit code 0
- `zig build test-type-guard`: 17/17
- `zig build test-type-checker`: 44/44
- `zig build test-type-infer`: 36/36
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- match narrowing and generic nullable/union/any VM regression: passed

### State boundary

Validation has been completed for identifier, member, integer-index, and dynamic identifier-index path narrowing. More complex combinations of computed index expression, union variant narrowing, truthiness flow, cross-module dynamic ABI and nullable mutations will continue to be closed on a case-by-case basis; GAP-033 remains open.


## Batch 93: cross-module generic nullable array ABI (2026-07-12)

This batch advances VJLANG-GAP-033 and completes the module boundary evidence of nullable array fields, parameters and dynamic indexes in imported generic owner.

### Product fixture

 new:
- `tests/bugs/genericNullableArrayModuleHelper.vj`
- `tests/bugs/testGenericNullableArrayModule.vj`

 coverage:
- imported `ArrayBox<T>` generic struct;
- `[int?]` field in `ArrayBox<int>`;
- helper returns `ArrayBox<int>`;
- imported helper accepts generic struct and dynamic index;
- nullable guard/narrowing of `box.values[index]`;
- VM/native module-boundary execution.

### Root Cause / Contract Conclusion

- generic substitution preserves the element nullable flag of `[T?]` in cross-module struct fields.
- The imported function parameter/return type is consistent with the local instantiated `ArrayBox<int>`.
- nullable path narrowing of dynamic index does not rely on local symbol aliases, module boundaries still use canonical `values[index]` paths.
- No new wrapper, any fallback or private builtin.

### Verification Results
- `zig build`: successful
- cross-module array fixture VM: success
- cross-module array fixture native build/execution: success, exit code 0
- `testGenericNullableUnionAnyModule.vj` VM regression: Success
- `zig build test-type-guard`: 17/17
- `zig build test-type-checker`: 44/44
- `zig build test-type-infer`: 36/36
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed

### State Boundary

Field/parameter/return/dynamic-index underlying matrix of cross-module generic nullable array has been validated. More complex computed indexes, union variant narrowing, truthiness flow, cross-module any serialization/mutation and closure/comptime combinations will continue to be closed on a case-by-case basis; GAP-033 remains open.


## Batch 94 surface status（2026-07-12）

- `truthiness` condition surface: closed for nullable scalar and canonical dynamic array index paths.
- `type_guard` path surface: closed for identifier/member/integer-index/dynamic-identifier-index truthiness narrowing.
- native branch ABI surface: closed for integer, floating-point, and pointer conditions by LLVM-side `i1` normalization.
- still open: union variant narrowing, complex computed index expressions, cross-module `any` serialization/mutation, closure/comptime combinations.

## Batch 95 surface status（2026-07-12）

- `generic_params`: direct parser owner registered; multiple constraints and default type production shape represented.
- `generic_args`: direct parser owner registered; nested generic closer handling remains in the same parser owner.
- `impl_item`: direct parser owner registered; generic method declaration reaches the canonical function AST path.
- grammar contract checker: validates direct owner registration instead of stale special-case routing.
- still open: generated mutation production gate, trait/impl semantic dispatch breadth, default constraint validation, and full negative/ambiguity corpus.

## Batch 96 surface status（2026-07-12）

- generic struct default constraint: closed for local and imported type construction.
- invalid default constraint: deterministic semantic error before IR/bytecode/native lowering.
- valid default constraint: preserved through generic struct declaration and VM/native execution.
- still open: generic function defaults, interface/type-alias defaults, cross-module diagnostic ownership, union/`any` default composition.

## Batch 97 surface status（2026-07-12）

- generic function default binding: closed for local and imported functions.
- generic function constraint checking: closed for declaration defaults and inferred/default call bindings.
- invalid generic declaration/call: deterministic semantic rejection before substitution/lowering.
- still open: explicit function type arguments, interface/type-alias defaults, closure/comptime calls, union/`any` constraint composition.

## Batch 98 surface status（2026-07-12）

- explicit function type arguments: executable for direct identifier calls and multi-argument local calls.
- parser parity: RD and LL(*) both preserve explicit call type arguments.
- semantic binding: explicit arguments are merged with inferred/default bindings before constraint checks.
- negative boundary: non-generic callee and excessive explicit type-argument count reject semantically.
- still open: member/cross-module/closure/comptime explicit calls, formatter roundtrip assertions, union/`any` compositions.

## Batch 98: explicit function type arguments (2026-07-12)

- [x] Call surface: `callee<typeArgs>(args)` has access to RD and LL(*) postfix parsers.
- [x] AST surface: Explicit type args are already held by `ASTCallExpr`, overriding clone/compare/visitor/formatter/dump/visualizer.
- [x] Semantic surface: Explicit args injects generic binding, executing parameter number, constraint, and default contracts.
- [x] Module surface: imported generic function signature rebuild preserved `TypeParam`, namespace member/cross-module path verified.
- [x] Closure/comptime explicit calls are covered by local and imported VM/native contracts.
- [x] Formatter roundtrip is covered for explicit generic calls and closure/comptime
expressions by AST parity tests.
- [x] Cross-module generic union/any serialization and mutation are covered by
  the aggregate contracts.
- [x] Formatter roundtrip coverage for the verified generic union/any surface
is covered by the visualizer parity gate.
- [x] Current generic union/any boundary is explicit: literal/wildcard
patterns are supported, while reserved type-query spellings are rejected.
- [x] Design boundary recorded: future named union type-pattern narrowing is
not current syntax, and no grammar/AST/lowering owner is claimed.
- [ ] Implement a canonical named type-pattern contract and its wider
lifecycle matrix after the language syntax decision is adopted.

## Batch 99：explicit type arguments with closure/comptime（2026-07-12）

- [x] Closure surface: lambda body and returned closure calls retain explicit function type args.
- [x] Closure lowering: Both VM/native and RD/native paths are verified.
- [x] Comptime boundary: function call clearly does not belong to the constant evaluator surface, negative examples are stable semantic rejection.
- [ ] Remaining surface: generic union/any composition, formatter roundtrip, wider comptime value construction.

## Batch 100: generic union/any composition (2026-07-12)

- [x] Explicit binding precedence: Explicit type arg is not overridden by `any` or union variant inference.
- [x] Union compatibility: union alias, variant, nullable union into generic call/array/contextual typing.
- [x] Dynamic value path: `any` boxing/unboxing through explicit generic call in VM/native.
- [x] Generic owner path: `Box<Scalar>` is passed in the same fixture as a nullable union array.
- [ ] Remaining surface: cross-module dynamic serialization/mutation, generic union pattern narrowing, formatter roundtrip.

## Batch 101: generic union literal-pattern matching (2026-07-12)

- [x] Generic union subject: `match` literal arms executable for `T = int | string`.
- [x] Runtime representation: VM/native literal comparison uses consistent tagged dynamic value semantics.
- [x] Fallback coverage: wildcard arm reserved to avoid mistaking literal coverage for enum exhaustiveness.
- [ ] Named union type-pattern: There is no canonical syntax/token/AST/lowering owner yet, continue as an independent design task.
- [ ] Remaining: type-based narrowing binding, cross-module pattern ABI, formatter roundtrip.

## Batch 102: cross-module dynamic struct mutation/serialization (2026-07-12)

- [x] Imported struct `any` field: nested object mutation survives echo ABI.
- [x] Imported struct `[any]` field: nested object mutation and primitive replacement survives ABI.
- [x] Serialization surface: dynamic payload available in VM/native stringify after mutation.
- [ ] Remaining surface: clone/merge ownership, dynamic callable cross-module ABI, delete/order semantics, complete conversion matrix.

## Batch 103: cross-module clone/merge ownership (2026-07-12)

- [x] Cross-module clone: ​​nested object/array mutation does not write back source.
- [x] Cross-module merge: base/override inputs remain unchanged, results are independent and override precedence is stable.
- [x] VM/native/RD-native dynamic handle ownership parity.
- [ ] Remaining surface: dynamic callable cross-module ABI, delete/order semantics, deep merge policy, wider serialization conversion.

## Batch 104: cross-module dynamic callable ABI (2026-07-12)

- [x] Imported `any` unary closure direct dynamic call.
- [x] Imported closure retrieved from object field and called dynamically.
- [x] Imported closure retrieved from array element and nested object field and called dynamically.
- [x] VM/native/RD-native callable carrier and captured-environment parity.
- [x] Native pipeline registration and end-to-end execution (`214/214`).
- [ ] Remaining surface: multi-arity callable transport, callable parameters, callable clone/serialization, delete/order semantics, deep merge policy, wider serialization conversion.

## Batch 105: ASI composite literal and call continuation (2026-07-12)

- [x] RD call arguments consume leading/inter-argument/trailing newlines.
- [x] RD and LL(*) accept a trailing call comma before `)`.
- [x] Multiline array/object plus newline member/index and binary continuation execute through VM/native/RD-native.
- [x] Parser parity and grammar inventory remain green.
- [ ] Remaining surface: formatter roundtrip, spread syntax, other future delimiter extensions.

## Batch 106: explicit generic call formatter roundtrip (2026-07-12)

- [x] Formatter preserves explicit union type args in `identity<int | string>(42)`.
- [x] Formatter preserves nullable type args in `identity<int?>(null)`.
- [x] Formatted source reparses with AST parity after ignoring source locations.
- [x] Product fixture passes on VM/native/RD-native and grammar gate remains green.
- [ ] Remaining surface: closure/comptime generic formatter combinations, complex aggregate/module formatter lifecycle, other generic AST lifecycle matrices.

## Batch 107: explicit generic calls with closure/comptime roundtrip (2026-07-12)

- [x] Explicit generic call inside returned closure preserves formatter output and AST parity.
- [x] Explicit generic call inside local closure body preserves formatter output and AST parity.
- [x] `comptime identity<int>(42)` remains parseable/reformattable while semantic rejection is preserved.
- [x] Closure product fixture passes on VM/native/RD-native; grammar gate remains green.
- [ ] Remaining surface: multi-arity closure combinations, generic closure parameters, complex aggregate/module formatter lifecycle, other generic AST lifecycle matrices.

## Batch 108: generic multi-arity closure parameter (2026-07-12)

- [x] Generic callback parameter preserves `func(left: T, right: T) -> T` AST shape.
- [x] Two-parameter closure body preserves explicit `identity<int>(...)` call.
- [x] Explicit `applyPair<int>(...)` call passes RD/LL(*) parity and formatter AST roundtrip.
- [x] VM/native/RD-native execution and grammar gate remain green.
- [ ] Remaining surface: heterogeneous generic callback parameters, variadic callback, `any`/cross-module callable transport, broader multi-arity ABI.

## Batch 109: heterogeneous generic closure callback (2026-07-12)

- [x] `func(left: T, right: U) -> string` generic callback AST shape is preserved.
- [x] Closure body preserves explicit `identity<string>(...)` and the call preserves explicit `selectPair<int, string>(...)`.
- [x] RD/LL(*) parity and formatter AST roundtrip pass.
- [x] VM/native/RD-native execution passes with exit code 0.
- [x] Native dispatch metadata and exact boxed string/int normalization are fixed at their owning runtime/codegen layers.
- [x] Parser/type/LL* regressions and grammar contract gate remain green.
- [ ] Remaining surface: variadic heterogeneous callback, `any`/cross-module callable transport, more than six parameters and wider callable ABI.

## Batch 110: variadic callback with fixed and heterogeneous tail (2026-07-12)

- [x] Product fixture invokes `main()` and exercises zero-tail and non-empty-tail callback calls.
- [x] Fixed `string` parameter plus `any...` tail preserves heterogeneous integer/string values.
- [x] RD/LL(*) parser parity and formatter AST roundtrip pass.
- [x] VM/native/RD-native execution passes with exit code 0.
- [x] Parser/type/LL* regressions and grammar contract gate remain green.
- [ ] Remaining surface: more than six transported arguments, `any`/cross-module variadic callable transport, broader callable/closure ABI.

## Batch 111: cross-module dynamic variadic callable beyond six arguments (2026-07-12)

- [x] Imported `any` closure receives one fixed string plus seven dynamic tail values.
- [x] LLVM dynamic call forwards the complete argument vector without truncation.
- [x] Runtime packs raw dynamic variadic arguments into the declared final array slot.
- [x] Static pre-packed variadic calls remain unchanged and do not receive a second packing pass.
- [x] RD/LL(*) parity and formatter AST roundtrip pass.
- [x] VM/native/RD-native execution passes with exit code 0.
- [x] Parser/type/LL* regressions, grammar contract gate, and full product build pass; full suite retains only the two documented baseline failures.
- [ ] Remaining surface: Wider arity of non-variadic dynamic call, raw handler dispatch, captured callable ABI matrix over six fixed ABI parameters.

## Batch 112: cross-module dynamic fixed callable with captured eight-slot ABI (2026-07-12)

- [x] Imported seven-parameter fixed function survives `any` dynamic invocation.
- [x] Captured closure with one capture plus seven fixed user parameters survives native invocation.
- [x] Runtime promoted invocation supports seven and eight packed parameters.
- [x] RD/LL(*) parity and formatter AST roundtrip pass.
- [x] VM/native/RD-native execution passes with exit code 0.
- [x] Parser/type/LL* regressions and grammar contract gate remain green.
- [ ] Remaining surface: more than eight promoted parameters, raw handler wider arity, more captured callable ABI categories.

## Batch 113: cross-module dynamic fixed callable with ten-slot ABI (2026-07-12)

- [x] Imported nine-parameter fixed function survives `any` dynamic invocation.
- [x] Captured closure with one capture plus nine fixed user parameters survives native invocation.
- [x] Runtime promoted invocation supports nine and ten packed parameters.
- [x] RD/LL(*) parity and formatter AST roundtrip pass.
- [x] VM/native/RD-native execution passes with exit code 0.
- [x] Parser/type/LL* regressions and grammar contract gate remain green.
- [ ] Remaining surface: more than ten promoted parameters, raw handler wider arity, heterogeneous fixed ABI category combinations.

## Batch 114: heterogeneous fixed ABI category dispatch (2026-07-12)

- [x] Imported `[int, float, string, bool]` fixed function survives `any` dynamic invocation.
- [x] Captured closure with one capture plus `[int, float, string, bool]` fixed user parameters survives native invocation.
- [x] Runtime category-aware dispatch preserves float `double` ABI and captured argument ordering for the verified signatures.
- [x] RD/LL(*) parity and formatter AST roundtrip pass.
- [x] VM/native/RD-native execution passes with exit code 0.
- [x] Parser/type/LL* regressions and grammar contract gate remain green.
- [ ] Remaining surface: other ABI category permutations, nullable/union/any fixed parameters, pointer/function category, broader promoted arity, return-type combinations, raw handler wider arity.

## Batch 116: array literal deep equality with any and nullable elements (2026-07-12)

- [x] Heterogeneous `any` arrays compare by nested value equality.
- [x] Nullable `[int?]` arrays compare equal/unequal through the main TypeChecker and runtime.
- [x] Nested heterogeneous `any` arrays preserve deep equality across VM/native/RD-native.
- [x] Array relational comparison remains rejected at semantic analysis.
- [x] Formatter checks, parser/type/inference/LL* regressions, visualizer, and grammar gate remain green.
- [ ] Remaining surface: nested dynamic mutation, cross-module `any` serialization, comptime/closure ownership, collection equality and broader array ABI combinations.

## Batch 117: nested dynamic array getter mutation and clone isolation (2026-07-12)

- [x] Detached nested object getter mutation writes through to the original `any` array.
- [x] Nested `json.clone` mutation is isolated from the source array.
- [x] Immutable detached bindings remain rejected; mutable bindings are required for member writes.
- [x] VM/native/RD-native, formatter, parser/type/inference/LL*, visualizer, and grammar gates remain green.
- [ ] Remaining surface: cross-module nested mutation, serialization round trip, collection ownership, comptime/closure combinations, broader array ABI.

## Batch 118: cross-module nested dynamic mutation and clone isolation (2026-07-12)

- [x] Imported `any` nested array/object return survives mutation by an imported function.
- [x] Detached nested getter/member writes remain visible at the caller module boundary.
- [x] Cross-module `json.clone` mutation remains isolated from the source value.
- [x] VM/native/RD-native, formatter, parser/type/inference/LL*, visualizer, and grammar gates remain green.
- [ ] Remaining surface: cross-module serialization round trip, wider collection ownership, comptime/closure combinations, broader array ABI.

## Batch 119: cross-module nested JSON serialization roundtrip (2026-07-12)

- [x] Imported nested `any` array/object values ​​stringify and parse across the module boundary.
- [x] Entry-side and imported parse-and-mutate paths preserve fields and nested arrays.
- [x] Source values ​​remain isolated from parsed/mutated values.
- [x] Formatter string escaping preserves valid source roundtrip for embedded JSON text.
- [x] VM/native/RD-native, formatter, parser/type/inference/LL*, visualizer, and grammar gates remain green.
- [ ] Remaining surface: other serialization conversion, collection ownership, comptime/closure serialization, broader array ABI.

## Batch 120: cross-module mixed JSON conversion matrix (2026-07-12)

- [x] Cross-module `any` bool/float/null values ​​survive stringify/parse.
- [x] Heterogeneous arrays survive conversion and dynamic indexing.
- [x] Nested object fields survive conversion and dynamic member reads.
- [x] VM/native/RD-native, formatter, parser/type/inference/LL*, visualizer, and grammar gates remain green.
- [ ] Remaining surface: undefined, special numeric edge cases, cyclic/aliasing structures, comptime/closure serialization, broader collection ABI.

## Batch 121: undefined-to-null JSON conversion across object and array values ​​(2026-07-12)

- [x] Imported object `undefined` field reads as `null`.
- [x] Imported array `undefined` element reads as `null`.
- [x] Both positions stringify to JSON `null` and parse back as `null`.
- [x] VM/native/RD-native, formatter, parser/type/inference/LL*, visualizer, and grammar gates remain green.
- [ ] Remaining surface: undefined in other runtime containers, special numeric values, cyclic/aliasing structures, comptime/closure serialization, broader collection ABI.

## Batch 122: cross-module finite numeric JSON edges and non-standard rejection (2026-07-12)

- [x] Scientific notation and tiny/huge finite floats survive cross-module JSON roundtrip.
- [x] Negative zero and negative finite values ​​remain valid numeric values.
- [x] `NaN`, `Infinity`, and `-Infinity` are rejected by JSON validation.
- [x] VM/native/RD-native, formatter, parser/type/inference/LL*, visualizer, and grammar gates remain green.
- [ ] Remaining surface: precision overflow/underflow policy, other numeric containers, cyclic/aliasing structures, comptime/closure serialization, broader collection ABI.

## Batch 115: heterogeneous fixed ABI permutation dispatch (2026-07-12)

- [x] Imported `[int, string, float, bool]` fixed function survives `any` dynamic invocation.
- [x] Captured closure with one capture plus `[int, string, float, bool]` fixed user parameters survives native invocation.
- [x] Runtime category-aware dispatch preserves the reordered string/float ABI positions.
- [x] VM/native/RD-native execution passes with exit code 0.
- [x] Parser/type/inference/LL* regressions and formatter/grammar gates remain green.
- [ ] Remaining surface: other ABI category permutations, nullable/union/any fixed parameters, pointer/function category, broader promoted arity, return-type combinations, raw handler wider arity.
### Batch 123: JSON cycle boundary

- `json.stringifyValue` direct object self-reference: closed as safe rejection, empty string.
- `json.stringifyValue` direct array self-reference: closed as safe rejection, empty string.
- VM/native converter ownership: closed with active-path identity tracking in both implementations.
- Non-cyclic shared child aliasing: preserved by path-local push/pop tracking.
- Cross-module cycle graph: closed by `tests/bugs/testCrossModuleJsonCycleBoundary.vj`; imported object and array cycles use the same empty-string rejection contract.
- Existing JSON handle cycle candidate: closed for the public setter surface; setters deep-copy the input node, so self-attachment remains finite rather than forming a cycle.
- Clone/merge ownership behavior: covered by the dedicated cross-module ownership fixture; deeper aggregate ownership and GC lifetime remain audit-required.
- VM manual GC stack-root lifetime: closed for nested VJ arrays and owned JSON handles by the focused `tests/vm/test_vm.cpp` regression.
- Evidence: `zig build test-vm` 44/44; cross-module cycle VM/native paths and the grammar/documentation audit gates pass.
- VM automatic GC trigger: closed; the interpreter invokes threshold collection at safe points and the low-threshold regression preserves a rooted aggregate.
- Native raw/boxed aggregate lifetime: closed for registered dynamic array/object and boxed VJ string/array/JSON objects; `vj_native_runtime_cleanup` is idempotent and process-shutdown registered.
- Native array/string iterator lifetime: closed for registry ownership, explicit close, stale-handle rejection, and process cleanup.
- Asynchronous/thread roots: closed for the exercised future payload,
cross-thread, native registry, task-argument, combinator/waiter, and
typed/untyped-error ownership paths.
- Broader aggregate ownership and lifecycle combinations: audit-required.

Fixture: `tests/bugs/testJsonCycleRejection.vj`. Product and focused regression verification passed; the full-suite baseline remains `300/303` with the two known unrelated failures.
### Batch 124: array literal surface parity

- Multiline empty array: verified in LL(*)/RD and runtime.
- Multiline singleton with trailing comma: verified.
- Nested arrays with empty child and trailing commas: verified.
- Array literal directly as function argument: verified.
- Tuple literals adjacent inside an array: verified without grouping collapse.
- Formatter parity: verified with `vjfmt --check`.
- Spread syntax: remains explicitly rejected.
- Object/struct/JSON literal boundary and wider generic/nullable/union array combinations: remain audit-required.

Fixture: `tests/bugs/testArrayLiteralSurfaceContract.vj`.
### Batch 125: object/struct literal surface parity

- Object literal multiline fields and trailing comma: verified.
- Object shorthand field: verified.
- Nested object, tuple, and array values: verified.
- Typed struct literal multiline fields: verified.
- Typed struct literal in array and direct function argument: verified.
- Duplicate object key: rejected in semantic analysis with `Duplicate object key 'name'`.
- JSON conversion ownership and generic/cross-module aggregate combinations: audit-required.

Fixtures: `tests/bugs/testObjectStructLiteralSurfaceContract.vj`, `tests/bugs/testObjectDuplicateKeyInvalid.vj`.
### Batch 126: nested generic struct surface/ownership parity

- Nested `Pair<Box<Scalar>, Box<Scalar?>>` literal: closed.
- Generic struct literal inside typed array: closed.
- Nullable and union type arguments: closed for the tested matrix.
- Direct generic struct field projection and function argument: closed.
- IR specialized layout ownership: fixed through semantic `expr->inferred_type`.
- Direct typed generic struct value in JSON-shaped object followed by dynamic internal traversal: audit-required.

Fixture: `tests/bugs/testNestedGenericStructLiteralCompositionContract.vj`.
### Batch 127: typed struct / JSON-shaped object boundary

- Typed struct as object literal field: semantic rejection, loop closed.
- Primitive projection as object field: retained and validated.
- Nested object/array JSON-shaped fields: retained and validated.
- Typed struct as array/function/declared type value: not affected by this closure.
- `any` explicit struct boxing with dynamic internal field access: continued audit-required.
- Cross-module aggregate transport, JSON clone/merge ownership: continue audit-required.

Fixture: `tests/bugs/testObjectTypedStructFieldInvalid.vj`.
### Batch 128: explicit any / struct boundary

- Direct typed struct to `any`: closed for tested field reads.
- Typed struct through `[any]` array: audit-required; current runtime value loses the concrete struct owner at collection/index boundary.
- Cross-module typed struct through `any`: audit-required.
- Dynamic member traversal after array extraction: audit-required.

Fixture: `tests/bugs/testAnyStructBoxingContract.vj`.

### Batch 129: generic nested type AST lifecycle

- Nested applied type ownership through clone/compare is verified across destruction arena.
- Covered shape: `Result<[T?], T | string>` with generic constraint/default.
- Focused evidence: `tests/parser/test_ast_clone.cpp`.
- AST clone `40/40`, AST compare `42/42`, parser `98/98`, and grammar contract `26/26` passed.
- Remaining: generic semantic/downstream lifecycle, imported generic ownership, and typed struct through `[any]` collection boxing.

## Batch 130 surface closure (2026-07-12)

- `array_literal -> ellipsis`: closed as an explicit invalid surface in standalone and call-argument positions.
- LL(*) speculative array parsing: closed diagnostic ownership gap; the first spread error is retained.
- `typed_array_literal -> expected_array_type`: closed contextual element compatibility gap.
- `array_literal -> [any] -> typed_struct member access`: remains audit-required at the runtime/ABI boundary.
- `try/throw -> native LLVM`: remains audit-required; VM ownership exists but native lowering is not implemented.

## Batch 131 surface closure (2026-07-12)

- `let name: [any] = [Struct { ... }]` plus `name[constant].field`: closed for VM/native lowering.
- Array literal `[any]` storage: closed for boxed element representation in IR.
- AST identifier lookup used by constant-index recovery: closed; lookup now respects explicit identifier length.
- `mut name: [any]` plus `name[index].field`: remains audit-required for runtime field-name dispatch.
- Heterogeneous `[any]` runtime-index member access: remains audit-required; no static type recovery is asserted.

## Batch 132 surface closure (2026-07-12)

- `mut [any]` plus runtime integer index plus typed struct field: closed for VM/native.
- Heterogeneous typed structs in `[any]` with distinct field names: closed for VM/native.
- Post-construction `array[index] = struct` followed by dynamic member access: closed.
- Native boxed object handle after array round trip: closed.
- Native struct field representation for static and dynamic reads: closed as boxed-any plus typed decode.
- JSON wrapper dynamic field access: preserved and covered by existing native pipeline regressions.

## Batch 133 surface closure (2026-07-12)

- `try { throw value } catch (err) { ... } finally { ... }`: closed for VM value flow.
- `IR_LANDINGPAD -> catch binding`: closed as `IR_TYPE_ANY`, matching `BC_CATCH`.
- `catch (err: Type)`: explicitly unsupported, no longer lowered through invalid `IR_STRUCT_GET`.
- Native `try/throw/catch/finally`: remains audit-required until LLVM exception lowering is implemented.

## Batch 138 surface closure (2026-07-12)

- `export struct ImportedError -> imported throw -> catch (ImportedError)`: closed for VM identity and payload binding.
- Imported module descriptor -> consumer typed catch: closed across dependency-level bytecode cache compilation.
- Imported struct field access after catch: closed through original payload preservation.
- `catch (Box<int>)` or other applied generic catch types: remains audit-required; AST currently accepts identifier-like type names only.
- Generic struct instance identity: remains audit-required.
- Native `try/throw/catch/finally`: remains audit-required until LLVM exception lowering is implemented.

## Batch 137 surface closure (2026-07-12)

- `struct CustomError { ... } -> throw -> catch (CustomError)`: closed for VM identity and payload binding.
- `CustomError` versus same-shape `OtherError`: closed as non-matching named identities.
- Struct name -> IR -> bytecode descriptor -> `VjObject.type_id`: closed for local user-defined structs.
- Typed struct catch field access after throw: closed through original payload slot binding.
- Generic/imported user-defined exception identity: remains audit-required.
- Native `try/throw/catch/finally`: remains audit-required until LLVM exception lowering is implemented.

## Batch 136 surface closure (2026-07-12)

- `throw int -> catch (err: int)`: closed for VM execution.
- `throw bool -> catch (err: bool)`: closed for VM execution.
- `throw float -> catch (err: float)`: closed for VM execution.
- `throw array -> catch (err: array)`: closed without confusing arbitrary arrays with internal exception payloads.
- Semantic `throw` restriction to string/struct: removed; runtime type classification is now authoritative.
- User-defined exception type IDs: remains audit-required.
- Native `try/throw/catch/finally`: remains audit-required until LLVM exception lowering is implemented.

## Batch 135 surface closure (2026-07-12)

- `try -> catch(Type1) -> catch(Type2)`: closed for VM typed matching with one shared landing-pad value.
- `typed catch mismatch -> next typed catch`: closed in the IR branch chain.
- `all typed catches mismatch -> outer handler`: closed through explicit rethrow of the original exception value.
- `BC_CATCH` ownership: closed as one consumption per try catch chain.
- User-defined exception type IDs: remains audit-required.
- Native `try/throw/catch/finally`: remains audit-required until LLVM exception lowering is implemented.

## Batch 134 surface closure (2026-07-12)

- `throw string -> runtime exception value`: closed as `[typeId, message]` for VM execution.
- `catch (err)`: preserved as message binding through the runtime value's second slot.
- `catch (err: string)`: closed for VM type matching and message binding.
- `BC_CONST_I8/I16/I32/I64`: closed in the interpreter dispatch path used by typed-catch IR constants.
- `catch (err: Type)` with multiple typed clauses: remains audit-required until unmatched propagation and handler chaining are defined.
- User-defined exception type IDs: remains audit-required.
- Native `try/throw/catch/finally`: remains audit-required until LLVM exception lowering is implemented.
## Batch 139 status

- `try/catch` surface: structured catch type expression is implemented in both parser backends and semantic checking.
- `catch (name: Box<int>)`: parser/AST/semantic boundary closed; AST lifecycle comparison is covered.
- `catch` runtime matching for applied generic user types: `audit-required`.
- Native exception lowering: `audit-required`; current native pipeline still rejects exception opcodes by design.
## Batch 140 status

- `catch` type-expression composition: closed for nullable generic, generic array, and union forms through VM execution.
- Typed catch non-match behavior: closed for the composed fixture; untyped fallback remains reachable.
- Applied generic struct exception identity: `audit-required` until `Box<int>` and `Box<string>` are distinct runtime IDs.
- Imported applied-generic exception identity: `audit-required`.
- Native exception lowering: `audit-required`.
## Batch 141 status

- Local applied generic exception identity: closed for `Box<int>` versus `Box<string>`.
- Generic struct catch payload binding: closed for the local VM fixture.
- IR/bytecode/VM identity propagation: closed for local applied generic structs.
- Imported applied generic exception identity: `audit-required`.
- Native exception lowering: `audit-required`.
## Batch 142 status

- Cross-module applied generic exception identity: closed for exported/imported `ImportedBox<int>`.
- Cross-module generic payload binding: closed for the verified VM fixture.
- Local and imported applied generic identity distinction: closed for `int` versus `string` arguments.
- Native exception lowering: `audit-required`.
## Batch 143 status

- Native untyped exception lowering: closed for the verified local fixture.
- Native typed string catch: closed, including finally execution.
- Native try-end and typed catch-chain CFG ownership: closed for the verified shapes.
- Native generic struct exception payload/type identity: `audit-required`.
- Native nested/rethrow/finally combinations: `audit-required`.
## Batch 144 status

- Native local applied generic exception identity: closed.
- Native imported applied generic exception identity: closed.
- Native generic payload binding: closed for local and imported fixtures.
- Native nested/rethrow/finally combinations: `audit-required`.
## Batch 145 status

- Native nested typed rethrow: closed for the verified inner/outer catch fixture.
- Native catch-chain plus finally matching path: closed for current typed-chain fixture.
- Native no-catch finally rethrow: `audit-required`.
- Native deeper nested finally/rethrow combinations: `audit-required`.

## Batch 150 status

- Constant interpolation inside `comptime`: closed for literal, integer, boolean, and float expression parts.
- Comptime interpolation formatting parity with runtime conversion: closed for the verified scalar matrix.
- Runtime-dependent interpolation in `comptime`: `audit-required` and rejected by the constant evaluator.
- Closure/struct interpolation in `comptime`: `audit-required` and intentionally not widened by this batch.

## Batch 151 status

- Constant array interpolation in `comptime`: closed for aggregate display materialization.
- Constant object interpolation in `comptime`: closed, including nested braces in `${...}`.
- Non-constant struct and closure interpolation: `audit-required`.

## Batch 152 status

- Interface `readonly` field-only modifier: closed for parser parity.
- `readonly` interface method rejection: closed in RD, LL(*), and Hybrid.
- Interface/impl semantic and downstream lifecycle matrix: `audit-required`.

## Batch 153 status

- RD impl generic parameter constraints: closed through the canonical type-parameter parser.
- RD impl generic parameter defaults: closed through the canonical type-parameter parser.
- Constrained/defaulted impl AST parity with LL(*): closed for the verified fixture.
- Interface/impl semantic, method ownership, and downstream lifecycle matrix: `audit-required`.

## Batch 154 status

- Generic default-before-required ordering in RD: closed.
- Generic default-before-required ordering in LL(*): closed and parity-backed.
- Combined invalid impl generic parameter boundary: closed for parser contract.
- Impl generic semantic substitution and interface/impl downstream lifecycle matrix: `audit-required`.

## Batch 155 status

- Impl generic parameter scope during semantic type resolution: closed for local target/interface applications.
- Impl generic parameter scope during TypeChecker method validation: closed for the verified generic method fixture.
- Local `impl<T> Mapper<T> for Box<T>` VM/native execution: closed.
- Imported impl substitution, method-level generic composition, and interface/impl downstream lifecycle matrix: `audit-required`.

## Batch 156 status

- Named-imported generic struct impl methods: closed for the verified local/imported fixture.
- Imported type owner scheduling for impl method IR: closed.
- Owner-module link name for direct imported struct method calls: closed.
- Namespace-imported impl methods, imported method-level generic composition, and broader interface/impl lifecycle matrix: `audit-required`.

## Batch 157 status

- Namespace-imported generic struct impl methods: closed for the verified `genericModule.Box<int>` fixture.
- Namespace AST identifier normalization for qualified impl method keys: closed.
- Namespace VM/native direct method execution: closed; native pipeline `74/74`.
- Imported method-level generic composition and broader cross-module interface/impl lifecycle matrix: `audit-required`.

## Batch 147 status

- Reserved type-query documentation (`typeof`/`instanceof`): closed; design examples now match the rejected executable surface.
- Reserved constructor/destructor spellings (`new`/`delete`): closed for documentation alignment; they remain rejected expression forms.
- Reserved-operator parser/native regression: closed and still passing.
- Future executable type-query semantics: `audit-required` and intentionally not part of the current language contract.

## Batch 148 status

- Named import list cardinality: closed; `{}` is rejected in RD and LL(*).
- Named import trailing comma: remains supported and covered by the existing parser contract.
- Import backend parity: partially closed for named-list cardinality; quoted/qualified path and multiline ASI combinations remain `audit-required`.
- Product import path regression: closed for the current native pipeline coverage.

## Batch 149 status

- Named import qualified module paths: closed in RD and LL(*).
- Namespace import qualified module paths: closed in RD and LL(*).
- Multiline `from`/`as` import boundaries: closed for the verified combined fixture.
- Import path and ASI matrix beyond the verified forms: `audit-required`.

## Batch 146 status

- Native no-catch `try/finally` pending rethrow: closed for the verified nested fixture.
- Native catch-body/finally handler association: closed for conditional catch bodies represented by the verified IR shape.
- Native exception payload/type preservation through finally rethrow: closed for the verified internal landingpad payload.
- Native return from catch through enclosing finally: `audit-required`.
- Native deeper nested finally/rethrow combinations: `audit-required`.

## Batch 158 status

- Method-level generic metadata on impl methods: closed for the verified `convert<U>` shape.
- Local generic impl method explicit binding: closed.
- Named-import generic impl method explicit binding: closed.
- Namespace-import generic impl method explicit binding: closed.
- Method-level constraints/defaults, closure/comptime composition, higher-order calls, and broader interface/impl lifecycle: `audit-required`.

## Batch 159 status

- Method-level generic constraints in impl methods: closed for the verified `Comparable` matrix.
- Method-level default type parameters: closed for the verified omitted-type-argument path.
- Local/imported/namespace constraint and default propagation: closed for the verified VM/native fixtures.
- Default parameter expression against an uninstantiated method type variable: `audit-required`.
- Closure/comptime/higher-order composition and broader interface/impl lifecycle: `audit-required`.

## Batch 160 status

- TypeChecker validation of defaults dependent on method generic parameters: closed for self-contained expressions.
- Generic method call min-arity with default arguments: closed.
- IR receiver-method default argument materialization: closed for local/named/namespace paths.
- Closure/higher-order/comptime combinations and broader interface/impl lifecycle: `audit-required`.

## Batch 161 status

- Method-level generic call captured by typed closure: closed.
- Method-level generic closure passed to typed higher-order callback: closed.
- Local/named/namespace owner-module closure linkage: closed for the verified matrix.
- Method-level generic plus comptime and broader interface/impl lifecycle: `audit-required`.

## Batch 162 status

- Explicit generic call inside `comptime`: closed as a stable semantic rejection boundary.
- Method-level generic call captured by a typed closure inside `comptime`: closed as a stable semantic rejection boundary.
- Native rejection coverage for both call shapes: closed.
- Actual function/method execution by the comptime evaluator: `audit-required` and intentionally not claimed by this batch.
- Broader interface/impl lifecycle combinations: `audit-required`.

## Batch 163 status

- Local non-generic named comptime function with scalar arguments: closed for the single-return-expression shape.
- Nested local named comptime function composition: closed for the verified bounded call-depth shape.
- Program ownership from semantic validation and IR materialization: closed for the verified local path.
- Generic/defaulted functions, methods, closures, imported functions, aggregate returns, local comptime statements, and control flow: `audit-required`.
- Const-initializer recognition for comptime function calls: `audit-required`.

## Batch 164 status

- Typed array return from local non-generic comptime function: closed for the verified scalar-element shape.
- Parameter-dependent aggregate element evaluation: closed for the verified array shape.
- Object/tuple/nested aggregate returns: `audit-required`.
- Local comptime declarations, conditionals, loops, mutation, and default parameters: `audit-required`.
- Generic/method/closure/imported comptime functions and const-initializer recognition: `audit-required`.

## Batch 168 status

- Initialized mutable local binding in pure comptime function: closed for the verified scalar shape.
- Direct identifier `=` assignment: closed.
- Immutable/unbound/non-identifier/compound assignment rejection: closed for the verified evaluator paths.
- Compound assignment, indexed/member mutation, loops, and other side effects: `audit-required`.
- Generic/defaulted functions, methods, closures, imported functions, and const-initializer recognition: `audit-required`.

## Batch 169 status

- Compound identifier assignment `+=`, `-=`, `*=`, `/=`, `%=`: closed for mutable comptime bindings.
- Shared binary-evaluator ownership for compound assignment: closed.
- Indexed/member mutation and array/object write ownership: `audit-required`.
- Loops, default parameters, generic/method/closure/imported functions, and const-initializer recognition: `audit-required`.

## Batch 170 status

- Mutable array index assignment and compound assignment: closed for the verified nested array shape.
- Mutable object/member assignment and compound assignment: closed for the verified nested object shape.
- Comptime index/member reads after mutation: closed for the verified aggregate matrix.
- Loops and remaining function ownership boundaries: `audit-required`.

## Batch 171 status

- Finite boolean `while` loop in pure comptime function: closed for the verified mutation shape.
- Compile-time iteration guard: closed for the verified limit/error ownership.
- `break`/`continue` and `for` loop evaluation: `audit-required`.
- Default parameters, generic/method/closure/imported functions, and const-initializer recognition: `audit-required`.

## Batch 172 status

- `break` inside pure comptime `while`: closed for the verified nested-control shape.
- `continue` inside pure comptime `while`: closed for the verified nested-control shape.
- Explicit control-state propagation and outside-loop rejection: closed for the verified evaluator paths.
- `for` loops and remaining function ownership boundaries: `audit-required`.

## Batch 173 status

- Integer range `for-in` with identifier pattern: closed for pure comptime evaluation.
- Exclusive/inclusive range handling and loop-variable scope: closed for the verified matrix.
- Range loop integration with break/continue and mutable outer state: closed.
- Collection iteration and non-identifier/destructuring patterns: `audit-required`.
- Default parameters, generic/method/closure/imported functions, and const-initializer recognition: `audit-required`.

## Batch 166 status

- Immutable initialized local `let` inside pure comptime function: closed for the verified scalar/aggregate shape.
- Scoped local binding chains: closed for the verified nested initializer shape.
- Mutable locals, assignments, conditionals, loops, and arbitrary comptime statements: `audit-required`.
- Generic/defaulted functions, methods, closures, imported functions, and const-initializer recognition: `audit-required`.

## Batch 167 status

- Boolean `if/else` selection in pure comptime functions: closed for the verified local shape.
- Branch-local immutable binding scope: closed for the verified true/else branch matrix.
- Aggregate values returned from selected branches: closed for the verified array shape.
- Mutation/assignment, loops, other statements, and default parameters: `audit-required`.
- Generic/method/closure/imported comptime functions and const-initializer recognition: `audit-required`.

## Batch 165 status

- Object aggregate return: closed for the verified local non-generic shape.
- Tuple aggregate return: closed for the verified positional shape.
- Nested object/array aggregate materialization: closed for the verified member/index read matrix.
- Local comptime declarations, conditionals, loops, mutation, and default parameters: `audit-required`.
- Generic/method/closure/imported comptime functions and const-initializer recognition: `audit-required`.
### Batch 174 status

- `comptime collection for-in` identifier binding: completed.
- `comptime collection for-in` fixed array/tuple destructuring: completed.
- `comptime collection for-in` wildcard elements: completed.
- `comptime collection for-in` rest patterns: explicitly rejected; follow-up remains for a deliberate rest-value contract.
- `comptime collection for-in` struct/variant/or/guard patterns: still pending and must not be inferred from the fixed aggregate slice.
### Batch 175 status

- `comptime collection for-in` rest pattern materialization: completed for fixed prefix plus identifier rest.
- Rest storage isolation from the source element: completed through fresh comptime array materialization.
- Empty rest and nested rest-pattern policy: still pending explicit boundary fixtures.
- Struct/variant/or/guard collection patterns: still pending.
### Batch 176 status

- `comptime collection for-in` empty rest: completed.
- Nested fixed-prefix plus rest binding: completed for nested array patterns.
- Zero-size rest allocation ownership: completed with explicit zero-length handling.
- Struct/variant/or/guard collection patterns: still pending.
### Batch 177 status

- Typed struct collection pattern fields: completed.
- Struct field shorthand and alias binding: completed.
- Typed struct literal comptime materialization: completed.
- Static iterator element type propagation into IR: completed.
- Direct anonymous `for { ... } in ...` parser form: still pending; parenthesized form is the verified surface.
- Variant/or/guard collection patterns: still pending.
### Batch 178 status

- Direct anonymous struct `for { ... } in ...` parser entry: completed.
- Direct typed struct `for Type{ ... } in ...` parser entry: completed.
- Parenthesized and unparenthesized struct collection forms: aligned and verified.
- Variant/or/guard collection patterns: still pending.
### Batch 179 status

- Irrefutable collection patterns: unchanged and verified.
- Refutable collection patterns: pending semantic decision and end-to-end lowering.
- OR backtracking in collection iteration: pending.
- Variant and guard collection iteration: pending.
### Batch 180 status

- Unmatched-element behavior for refutable iteration: resolved as unsupported by contract, not implicit skipping.
- Irrefutable collection binding: verified.
- Match-expression refutable pattern lowering: still pending audit by literal/range/OR/guard/variant family.
### Batch 181 status

- Integer literal match lowering: completed.
- String literal match lowering: completed.
- Boolean literal match lowering: completed.
- Nested array literal match lowering: completed.
- Range, OR, guard, and variant match lowering: still pending.
### Batch 182 status

- Exclusive range pattern lowering: completed.
- Inclusive range pattern lowering: completed.
- Range endpoint fallback behavior: completed.
- OR, guard, and variant match lowering: still pending.
### Batch 183 status

- Scalar OR pattern lowering: completed.
- Nested array OR pattern lowering: completed.
- OR binding ownership and fallback flow: completed.
- Guard and variant match lowering: still pending.
### Batch 184 status

- Scalar guard lowering: completed.
- Nested array guard lowering: completed.
- Guard failure and fallback control flow: completed.
- Variant match lowering: still pending.
### Batch 185 status

- Unit variant match lowering: completed.
- Tuple variant payload lowering: completed.
- Record variant payload lowering: completed.
- Variant fallback flow: completed.
- Cross-module/generic variant identity and nested variant payloads: still pending.
### Batch 186 status

- Nested enum payload narrowing: completed for local enum payloads.
- Nested variant fallback composition: completed.
- Cross-module variant identity: still pending.
- Generic enum variant identity: still pending.
### Batch 187 status

- Cross-module enum type identity: completed.
- Cross-module unit and tuple variant identity: completed.
- Cross-module nested payload matching: completed.
- Generic enum variant identity: still pending.

## Batch 188 surface closure

### Generic enum applied identity

- Surface: `enum GenericSignal<T> { Empty, Value(T) }`
- Canonical constructor: `GenericSignal::Value(value)`
- Applied owner: `GenericSignal<int>`
- Closed paths: local constructor return typing, payload type substitution, match binding, fallback arm
- Evidence: `tests/misc/testGenericEnumVariantMatchContract.vj`, native pipeline 92/92
- Remaining path: imported/cross-module applied generic enum identity

## Batch 189 surface closure

### Cross-module generic enum identity

- Surface: imported `enum ImportedSignal<T>`
- Canonical applied type: `ImportedSignal<int>`
- Canonical constructors: `ImportedSignal::Value(value)`, `ImportedSignal::Empty`
- Closed paths: import binding, applied type annotation, constructor return identity, payload narrowing, fallback
- Evidence: `tests/misc/testCrossModuleGenericEnumVariantMatchContract.vj`, native pipeline 93/93
- Remaining paths: multi-field tuple payloads and struct payloads under generic enum application

## Batch 190 surface closure

### Generic enum payload shape composition

- Surface: imported `enum ImportedShape<T, U>`
- Tuple shape: `Pair(T, U)`
- Struct shape: `Named { value: T, count: U }`
- Closed paths: constructor lowering, applied payload IR typing, tuple extraction, struct extraction, field binding
- Evidence: `tests/misc/testGenericEnumShapeMatchContract.vj`, native pipeline 94/94
- Remaining paths: nested variant plus OR/guard/literal/range combinations

## Batch 191 surface closure

### Nested generic enum combined patterns

- Surface: `GenericEnvelope<T>::Leaf(GenericLeaf<T>)`
- Closed forms: nested applied payload, literal OR, guard, comparison range, outer tuple variant
- Evidence: `tests/misc/testNestedGenericEnumPatternContract.vj`, native pipeline 95/95
- Remaining paths: generic enum payloads combined with array/tuple destructuring, struct patterns, and rest bindings

## Batch 192 surface closure

### Generic enum destructuring

- Surface: `GenericArray<T>` with array and struct-array payloads
- Closed forms: array pattern, nested struct pattern, `...rest` binding
- Evidence: `tests/misc/testGenericEnumDestructurePatternContract.vj`, native pipeline 96/96
- Remaining paths: object/JSON literals and array literal composition inside generic enum payloads

## Batch 193 surface closure

### Applied generic struct and array payload composition

- Surface: `GenericEnvelope<T>::Struct(Payload<T>)` and `GenericEnvelope<T>::Items([T])`
- Closed forms: explicit `Payload<int>` literal, enum payload binding, generic struct field access, array literal, array rest pattern
- Evidence: `tests/misc/testGenericEnumStructArrayPayloadContract.vj`, direct native build and execution passed
- Focused contracts: parser 98/98, type checker 44/44, LL*/RD 70/0, grammar 26/0, all generated inventories green
- Remaining paths: dynamic object/JSON literals inside generic enum payloads and implicit generic struct literal inference

## Batch 194 surface closure

### Generic enum object and JSON payload composition

- Surface: `GenericPayload<T>::Object(T)`
- Closed forms: object literal payload, `std.json.parseValue` payload, variant match, dynamic field comparison
- Evidence: `tests/misc/testGenericEnumObjectJsonPayloadContract.vj`, direct native build and execution passed
- Focused contracts: parser 98/98, type checker 44/44, LL*/RD 70/0, grammar 26/0, all generated inventories green
- Remaining paths: `GenericPayload::List([{ ... }])` object-element inference and implicit generic struct literal inference

## Batch 195 surface closure

### Generic object-array and implicit struct inference

- Surface: `GenericEnvelope<T>::Objects([T])` and `GenericEnvelope<T>::Struct(Payload<T>)`
- Closed forms: object literal array elements, inferred generic element type, unannotated generic struct literal, enum constructor argument compatibility
- Evidence: `tests/misc/testGenericEnumObjectArrayInferenceContract.vj`, native pipeline 101/101
- Focused contracts: parser 98/98, type checker 44/44, LL*/RD 70/0, grammar 26/0, all generated inventories green
- Remaining path: direct inline match over a locally inferred enum subject without typed function context

## Batch 196 surface closure

### Direct inline match over an inferred generic enum subject

- Surface: local `GenericSignal<T>` constructor result used directly as a `match` subject
- Closed forms: scalar value with literal/guard patterns; array payload with rest destructuring
- Ownership guarantee: inferred applied enum owner and concrete payload element type survive without a typed function boundary
- Evidence: `tests/misc/testGenericEnumInlineMatchInferenceContract.vj`, native pipeline 102/102
- Focused contracts: parser 98/98, type checker 44/44, type-infer 36/36, LL*/RD 70/0, grammar 26/0, all generated inventories green
- Remaining paths: cross-module/local inferred generic enum matching with nested payload composition and combined patterns

## Batch 197 surface closure

### Cross-module inferred generic enum payload composition

- Surface: imported `ImportedEnvelope<T>` with `ImportedPayload<T>` and `[T]` payloads
- Closed forms: local constructor inference, direct match subject, struct guard field access, array-rest binding
- Ownership guarantee: imported generic struct type parameters and applied enum owner survive module resolution and native lowering
- Evidence: `tests/misc/genericEnumInlineMatchHelper.vj`, `tests/misc/testCrossModuleGenericEnumInlineMatchContract.vj`, native pipeline 103/103
- Focused contracts: parser 98/98, type checker 44/44, type-infer 36/36, LL*/RD 70/0, grammar 26/0, all generated inventories green
- Remaining paths: cross-module generic enum object/JSON payloads combined with nested generic enum patterns and OR/guard/range forms

## Batch 198 surface closure

### Cross-module object, JSON, and nested generic enum composition

- Surface: imported `ImportedEnvelope<T>` with `Object(T)`, `Objects([T])`, and `Nested(ImportedLeaf<T>)`
- Closed forms: object literal, JSON value, object-array rest, nested literal/guard/range match
- Canonical access: unconstrained dynamic object fields use `json.objectGetInt`; direct `.count` inference is not claimed
- Canonical layout: guard `if` stays attached to the variant pattern; newline-before-guard remains rejected
- Evidence: `tests/misc/testCrossModuleGenericEnumObjectNestedContract.vj`, native pipeline 104/104
- Focused contracts: parser 98/98, type checker 44/44, type-infer 36/36, LL*/RD 70/0, grammar 26/0, all generated inventories green
- Remaining paths: direct dynamic object field access and multiline guard layout semantics

## Batch 199 surface closure

### Dynamic object fields and multiline match guards

- Surface: local/imported inferred `GenericEnvelope<T>::Object(T)` subjects
- Closed forms: direct `.count` field access, guard condition, arm expression, and cross-module ownership
- Layout guarantee: newline before guard is consumed only when the next significant token is `if`
- Evidence: `tests/misc/testGenericEnumDynamicObjectFieldContract.vj`, `tests/misc/testMultilineMatchGuardContract.vj`, native pipeline 106/106
- Focused contracts: parser 98/98, type checker 44/44, type-infer 36/36, LL*/RD 70/0, grammar 26/0, all generated inventories green
- Remaining paths: multiline guards combined with OR/range/nested patterns and imported dynamic payloads

## Batch 200 surface closure

### Imported OR/range/nested multiline guard composition

- Surface: imported `ImportedEnvelope<T>` and `ImportedLeaf<T>` match subjects
- Closed forms: nested range guard, leaf OR guard, dynamic object guard, canonical JSON access
- Ownership guarantee: imported applied enum and payload types survive the combined pattern graph
- Evidence: `tests/misc/testCrossModuleGenericEnumPatternCompositionContract.vj`, native pipeline 107/107
- Focused contracts: parser 98/98, type checker 44/44, type-infer 36/36, LL*/RD 70/0, grammar 26/0, all generated inventories green
- Remaining paths: mixed OR/range/nested patterns with struct and array payload destructuring
# Batch 201 surface status

- `imported generic enum -> tuple payload -> struct field pattern`: verified.
- `imported generic enum -> tuple payload -> array OR/rest pattern`: verified.
- `imported generic enum -> tuple payload -> struct field -> array rest pattern`: deferred to the next IR binding task.

# Batch 202 surface status

- `imported generic enum -> applied struct payload -> nested array rest`: verified.
- `imported generic enum -> applied struct payload -> guard + rest`: verified.
- Remaining applied-payload work moves to nested generic enum and array/object composition boundaries.

# Batch 203 surface status

- `imported nested generic enum -> applied struct -> nested array OR/rest -> guard`: verified.
- Remaining surface matrix work continues with object/JSON payload composition and other nested applied generic forms.

# Batch 204 surface status

- `nested imported generic enum -> JSON object -> guard/getter`: verified.
- `nested imported generic enum -> JSON object array -> rest + guard/getter`: verified.
- Remaining work moves to deeper nested object fields and alternate applied generic payload shapes.

# Batch 205 surface status

- `nested imported generic enum -> nested JSON object getter`: verified.
- `nested imported generic enum -> JSON array getter -> nested object getter`: verified.
- `tagged any JSON array -> array pattern/rest`: next root-cause task.

# Batch 206 surface status

- `tagged any JSON array -> [first, ...rest] -> guard -> nested JSON getter`: verified in VM and native.
- `legacy/boxed array -> rest slice -> any length/index`: verified through native runtime normalization.
- `heterogeneous enum tuple -> dynamic element access -> string length`: verified in native tuple contract.
- `import { name } from` with multiline `from`, `import name` with multiline `from`, and `import module.path as alias`: verified by LL* parser tests.
- Remaining surface work continues with the next mixed OR/range/nested payload matrix; the aggregate semantic test target still needs build-graph cleanup for duplicate/undefined AST linkage.

# Batch 207 surface closure

- [x] Imported nested variant plus struct-field range pattern.
- [x] Imported array-element OR pattern plus array rest binding.
- [x] Multiline guard over the combined pattern graph.
- [x] VM and standalone native execution.
- [x] Parser, LL*/RD, semantic, grammar, syntax inventory, and AST pass-matrix verification.

Remaining surface work: reject malformed mixed patterns deterministically, enforce OR-branch binding consistency, and preserve AST parity across multiline LL(*) and recursive-descent parsing.

# Batch 208 surface closure

- [x] Reject OR alternatives with inconsistent binding names.
- [x] Reject array rest bindings that are not final.
- [x] Reject range endpoints that are not literals.
- [x] Verify positive mixed imported pattern in VM and standalone native execution.

Remaining surface work: retain the specific nested pattern diagnostic during LL(*) recovery, and add multiline variants of the malformed rest/range cases.

# Batch 209 surface closure

- [x] Preserve nested non-final-rest diagnostics through LL(*) speculation.
- [x] Preserve nested non-literal-range diagnostics through LL(*) speculation.
- [x] Suppress redundant enclosing recovery diagnostics after a structural pattern error.
- [x] Verify valid mixed patterns still execute in VM and native paths.

Remaining surface work: verify pending diagnostic reset between parses and retention policy across multiple malformed match arms and nested OR/range alternatives.

# Batch 210 surface closure

- [x] Reset pending speculative pattern diagnostics.
- [x] Reset parser error flag and error count.
- [x] Reparse a valid source after reset without stale diagnostics.
- [x] Verify parser/LL*/RD/native/type/grammar/inventory gates.

Remaining surface work: define and test deterministic ordering for multiple actionable errors and mixed pattern/non-pattern errors in one parse.

## Batch 211 - Reset Error-State Reparse Evidence (2026-07-12)

- Closed the parser lifecycle evidence gap for ordinary errors: reset clears `has_errors` and `error_count`, and reparsing re-establishes the diagnostic state from the source.
- Verification: `zig build test_llstar_parser` passed with 90 tests and 180 assertions.
- Remaining lifecycle task: specify multi-diagnostic ordering and actionable-error retention.

## Batch 212 - Concrete Error Supersedes Pending Pattern State (2026-07-12)

- Closed the pending-diagnostic precedence gap between nested pattern speculation and ordinary expected-token failures.
- Remaining diagnostic surface gap: multiple malformed arms in one source and stable source-order retention rules.
- Verification: LL(*) `91/91` tests, parser `98/98`, LL(*)/RD `70/70`.

## Batch 213 - Multiple Malformed Match Arm Retention (2026-07-12)

- Closed the lifecycle/count contract for multiple malformed match arms combining array rest and range syntax.
- Remaining gap: stable retrieval and assertion of the retained diagnostic message and source location.
- Verification: LL(*) parser `92/92` tests and `184/184` assertions.

## Batch 214 - First Diagnostic Retrieval Contract (2026-07-12)

- Closed the diagnostic identity retrieval gap for the first retained LL(*) error.
- Remaining gap: exact source-order identity assertions for multiple malformed arms and a documented multi-error policy.
- Verification: LL(*) `92/92`, parser `98/98`, LL(*)/RD `70/70`.

## Batch 215 - Exact First Diagnostic Identity (2026-07-12)

- Closed exact message/lexeme/source-line assertions for reversed malformed rest/range arms.
- Remaining surface decision: first-error-only API versus bounded ordered diagnostic list.
- Verification: product fixtures and LL(*) `92/92` passed.

## Batch 216 - First-Error Snapshot Policy (2026-07-12)

- Closed the public policy ambiguity: count all emitted errors, retrieve only the stable first diagnostic.
- Remaining surface gap: validate this policy across real parser recovery paths with multiple concrete failures.
- Verification: LL(*) `93/93`, `186/186`.

## Batch 217 - Top-Level Recovery Across Multiple Concrete Errors (2026-07-12)

- Closed the top-level recovery gap for multiple concrete declaration errors and malformed compound-arm cascades.
- Remaining surface gap: preservation of valid declarations after mixed malformed declarations.
- Verification: LL(*) `94/94`, parser `98/98`, LL(*)/RD `70/70`, product fixtures green.

## Batch 218 - Preserve Valid Declarations After Top-Level Recovery (2026-07-12)

- Closed the surface gap for valid variable and function declarations following malformed top-level input.
- Verification: LL(*) 95/95, 190/190; parser 98/98; LL(*)/RD 70/70; product run completed without abnormal termination.
- Remaining surface gap: imports, exports, and nested declarations after recovery.

## Batch 219 - Preserve Module Declarations After Recovery (2026-07-12)

- Closed the recovery surface gap for canonical import, export, and nested module declarations.
- Verification: LL(*) 96/96, 192/192; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: visibility-prefixed declarations and type aliases after malformed input.

## Batch 220 - Preserve Visibility and Type Alias Declarations After Recovery (2026-07-12)

- Closed the surface gap for public function and public type alias declarations after malformed top-level input.
- Verification: LL(*) 97/97, 194/194; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: generic aliases and visibility-qualified module paths across recovery.

## Batch 221 - Preserve Generic Aliases with Qualified Visibility After Recovery (2026-07-12)

- Closed the surface gap for generic type aliases with pub(in ...) visibility after malformed input.
- Verification: LL(*) 98/98, 196/196; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: qualified visibility on generic modules and nested generic aliases.

## Batch 222 - Preserve Qualified Modules with Nested Generic Aliases After Recovery (2026-07-12)

- Closed the surface gap for pub(in ...) modules containing nested generic aliases after malformed input.
- Verification: LL(*) 99/99, 198/198; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: generic functions and module import/export declarations across recovery.

## Batch 223 - Preserve Module Import Export and Generic Function Composition After Recovery (2026-07-12)

- Closed the surface gap for module-body imports, re-exports, and generic functions after malformed top-level input.
- Verification: LL(*) 100/100, 200/200; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: nested generic functions with generic aliases and module-qualified imports.

## Batch 224 - Preserve Qualified Imports and Nested Generic Composition After Recovery (2026-07-12)

- Closed the surface gap for qualified imports combined with nested generic aliases and functions.
- Verification: LL(*) 101/101, 202/202; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: generic import/export payloads and nested declaration recovery.

## Batch 225 - Recover Inside Module Bodies After Malformed Nested Declarations (2026-07-12)

- Closed the surface gap for recovery inside module bodies after malformed nested declarations.
- Verification: LL(*) 102/102, 204/204; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: malformed generic aliases and nested modules inside recovered module bodies.

## Batch 226 - Recursive Recovery Through Malformed Generic Aliases and Nested Modules (2026-07-12)

- Closed the surface gap for recursive recovery through malformed generic aliases and nested modules.
- Verification: LL(*) 103/103, 206/206; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: malformed nested module delimiters and sibling declaration ordering.

## Batch 227 - Recover Nested Module Delimiters and Preserve Sibling Ordering (2026-07-12)

- Closed the surface gap for missing nested module delimiters and sibling ordering after malformed input.
- Verification: LL(*) 105/105, 210/210; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: malformed delimiters mixed with sibling modules and trailing top-level declarations.

## Batch 228 - Preserve Sibling Modules and Trailing Top-Level Declarations (2026-07-12)

- Closed the surface gap for malformed nested module delimiters mixed with sibling and trailing declarations.
- Verification: LL(*) 106/106, 212/212; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: multiple sibling modules and trailing imports/exports after delimiter errors.

## Batch 229 - Preserve Multiple Sibling Modules and Trailing Import Export Collections (2026-07-12)

- Closed the surface gap for multiple sibling modules plus trailing import/export declarations after delimiter errors.
- Verification: LL(*) 107/107, 214/214; parser 98/98; LL(*)/RD 70/70; full build passed.
- Remaining surface gap: trailing imports/exports mixed with malformed top-level declarations.

### Batch 230 surface result

- Top-level declaration recovery: verified that synchronization continues across two malformed module declarations and does not discard an intervening valid function.
- Import/export surface: verified both declarations remain ordered in the program list and are registered exactly once.
- Remaining work: extend the same combined boundary to malformed `type`, `struct`, `interface`, `impl`, and macro declarations.

### Batch 231 surface result

- Type declaration recovery: verified malformed aliases at both sides of a valid declaration sequence do not consume subsequent top-level boundaries.
- Registry surface: verified import/export remain ordered and are registered once after type recovery.
- Remaining work: exercise malformed aggregate declarations, beginning with `struct`, then interface/impl/macro combinations.

### Batch 232 surface result

- Struct declaration recovery: verified malformed struct boundaries do not consume subsequent top-level declarations.
- Registry surface: verified import/export remain ordered and are registered once after struct recovery.
- Remaining work: exercise malformed interface, impl, and macro declarations in the same combined matrix.

### Batch 233 surface result

- Interface declaration recovery: verified malformed interface boundaries do not consume subsequent top-level declarations.
- Registry surface: verified import/export remain ordered and are registered once after interface recovery.
- Remaining work: exercise malformed impl and macro declarations in the same combined matrix.

### Batch 234 surface result

- Impl declaration recovery: verified malformed impl boundaries do not consume subsequent top-level declarations.
- Registry surface: verified import/export remain ordered and are registered once after impl recovery.
- Remaining work: exercise malformed macro declarations in the same combined matrix.

### Batch 235 surface result

- Macro declaration recovery: verified malformed macro boundaries do not consume subsequent top-level declarations.
- Registry surface: verified import/export remain ordered and are registered once after macro recovery.
- Remaining work: exercise visibility-prefixed malformed declarations and mixed malformed declaration kinds.

### Batch 236 surface result

- Visibility recovery: verified `PUB` synchronization preserves later top-level declarations after malformed `pub type` input.
- Registry surface: verified import/export remain ordered and are registered once after visibility-prefixed recovery.
- Remaining work: combine visibility-prefixed malformed declaration kinds and verify source-order recovery across the mixed matrix.

### Batch 237 surface result

- Mixed visibility recovery: verified repeated `PUB` boundaries and declaration-specific diagnostics preserve source order.
- Registry surface: verified import/export remain ordered and are registered once after mixed visibility recovery.
- Remaining work: combine malformed declarations with nested module and generic boundaries.

### Batch 238 surface result

- Nested module recovery: verified malformed generic aliases do not consume nested module boundaries or a valid generic function.
- Registry surface: verified trailing import/export remain ordered and are registered once after nested recovery.
- Remaining work: combine nested generic recovery with visibility-prefixed malformed declarations and sibling modules.

### Batch 239 surface result

- Sibling module recovery: verified malformed visibility-prefixed generic aliases do not consume either sibling module or its valid generic function.
- Registry surface: verified trailing import/export remain ordered and are registered once after nested sibling recovery.
- Remaining work: extend the nested matrix to mixed malformed sibling bodies and EOF/brace recovery.

### Batch 240 surface result

- EOF/brace recovery: verified an unclosed outer module does not discard valid sibling modules after a malformed nested body.
- Nested function surface: verified both sibling functions remain owned by their respective modules.
- Remaining work: combine EOF/brace recovery with trailing top-level declarations in recoverable partial-module layouts.

### Batch 241 surface result

- Partial-brace recovery: verified a malformed nested alias does not corrupt the later nested module ownership.
- Registry surface: verified trailing import/export remain top-level and are registered once after partial-brace recovery.
- Remaining work: extend partial-brace recovery to mixed sibling declaration kinds and trailing top-level functions.

### Batch 242 surface result

- Mixed sibling recovery: verified function/module sibling ordering after malformed generic alias input.
- Top-level surface: verified trailing generic function precedes and does not disturb import/export registry ownership.
- Remaining work: continue the combined recovery matrix with malformed sibling bodies and additional trailing declaration kinds.

### Batch 243 surface result

- Trailing declaration surface: verified generic function, struct, and enum continue parsing after malformed module recovery.
- Registry surface: verified import/export remain ordered after the additional declarations and are registered once.
- Remaining work: extend trailing declaration coverage to interface/impl/macro and visibility-qualified forms.

### Batch 244 surface result

- High-level trailing surface: verified interface, impl, macro, and visibility-qualified struct declarations continue after malformed module recovery.
- Registry surface: verified import/export remain ordered after all high-level declarations and are registered once.
- Remaining work: combine trailing high-level declarations with malformed visibility-prefixed bodies and nested recovery.

### Batch 245 surface result

- Nested visibility surface: verified malformed interface/impl/macro declarations do not consume the valid nested function or outer module boundary.
- High-level tail surface: verified trailing struct/interface and import/export remain ordered and independently classified.
- Remaining work: continue mixed nested/high-level recovery with visibility-qualified trailing declarations and malformed bodies.

### Batch 246 surface result

- Qualified visibility surface: verified qualified malformed generic input does not corrupt later declaration ownership.
- High-level surface: verified qualified struct, interfaces, impl, macro, import, and export remain ordered and independently classified.
- Remaining work: continue the language contract matrix beyond recovery into direct grammar/AST ownership and cross-feature combinations.

### Batch 247 surface closure

- `generic_args` direct rule: closed for nested applied arguments followed by outer comma.
- Generic closer surface: closed for physical `>` plus pending closers synthesized from `>>` in LL(*) and recursive type parsing.
- Generic declaration AST surface: closed for recursive binding of type parameter references in function, alias, struct, and impl-owned type trees.
- Explicit generic call surface: covered by nested applied type arguments and ordinary call arguments after the closer boundary.
- Remaining: interface/trait item ownership and nested declaration scope/shadowing.

### Batch 247 final verification update

Nested generic argument ownership, pending closer handling, and declaration generic-parameter binding are verified by the focused parser suite and LL(*)/recursive parity suite. The complete build succeeds; the two unrelated full-suite failures remain open for a later root-cause pass.

### Batch 248 completion

- [x] Bind generic parameter constraints and defaults to their owning declaration scope.
- [x] Bind outer struct/impl generic parameters into nested method signatures and metadata without overriding local shadowing.
- [x] Add combined struct/interface/impl regression and LL(*)/recursive parity coverage.
- [ ] Continue remaining generic lifecycle work in semantic substitution and downstream IR/native ownership.


### Batch 249 completion

- [x] Preserve generic alias `constraint/default_type` metadata during semantic collection and Pass 2 resolution.
- [x] Preserve generic alias parameter metadata during `TYPE_ALIAS` substitution.
- [x] Add symbol-level semantic and direct type-system regressions.
- [ ] Continue generic alias application/instantiation coverage and downstream IR/native generic method ownership.


### Batch 250 completion

- [x] Repair monomorphization ownership for current Type API and AST function metadata.
- [x] Close missing and duplicate parser/AST/module dependencies in generic test targets.
- [x] Verify the full `test-generics` aggregate and native product build.
- [ ] Continue generic alias application/instantiation semantics and IR/native generic method behavior beyond the aggregate harness.


### Batch 251 completion

- [x] Permit generic `TYPE_ALIAS` owners in type instantiation.
- [x] Preserve generic alias ownership through semantic and type-checker name resolution.
- [x] Verify alias application with array substitution, semantic function signatures, defaults, constraints, aggregate generic tests, and native build.
- [ ] Continue generic method specialization and IR/native execution combinations.


### Batch 252 completion

- [x] Preserve generic function/method `TypeParam` ownership when substituting an outer generic type.
- [x] Preserve local generic constraints/default metadata, generic flags, and minimum arity during function substitution.
- [x] Add outer-`T` plus method-local-`U` regression and run generic/native/build gates.
- [ ] Close the existing generic-pair integration skip and verify a real generic struct pair execution path.
- [ ] Continue combined generic method specialization through alias/struct/impl and native code generation.


### Batch 254 completion

- [x] Add generic alias receiver over a generic struct with an impl-owned generic method.
- [x] Verify explicit and default method type arguments through native execution.
- [x] Verify generic aggregate, native pipeline 113/113, and `zig build`.
- [ ] Continue combined generic method specialization through imported aliases and nested alias/struct/impl boundaries.


### Batch 255 completion

- [x] Resolve imported generic alias targets inside their own TypeParam scope.
- [x] Preserve namespace-qualified imported alias wrappers through semantic type lookup.
- [x] Resolve imported alias receiver methods from the defining module symbol table with length-safe member names.
- [x] Verify named-import and namespace-import alias receiver contracts, generic aggregate, native pipeline 115/115, and `zig build`.
- [ ] Continue nested imported alias/struct/impl combinations involving re-export chains and multi-hop modules.


### Batch 253 completion

- [x] Replace malformed generic struct/pair integration fixtures with valid source newlines.
- [x] Remove generic struct and generic-pair parser skip branches in favor of hard assertions.
- [x] Add and verify native `Pair<int, string>` construction and field-access execution.
- [ ] Continue combined generic method specialization through alias/struct/impl and native code generation.

### Batch 256 surface closure

- Re-export surface: closed named and namespace multi-hop generic alias imports.
- Generic alias surface: closed owner-context recovery for alias targets behind a forwarding module.
- Impl/native surface: closed namespace alias receiver method lookup and forwarded function compilation.
- Verification surface: generic aggregate, native pipeline 117/117, and `zig build` passed.
- Remaining: continue the language contract matrix with the next unresolved grammar/AST and literal/import boundary.

### Batch 257 surface closure

- Keyword surface: `typeof`, `instanceof`, `new`, and `delete` remain reserved and non-executable.
- Public API surface: no callable builtin entry is documented for those spellings.
- Diagnostic surface: the API reference records the exact stable parser messages and parser/native regressions cover them.
- Remaining: continue with the object/struct/JSON literal boundary contract.

### Batch 258 surface closure

- Generic object surface: anonymous object literals survive generic identity and generic-to-`any` wrapping.
- Nested value surface: nested object/array access and JSON round-trip pass on VM/native.
- Parser surface: RD and LL(*) produce equivalent ASTs for generic calls containing object literals.
- Remaining: continue GAP-028 conversion ownership and module-boundary combinations.

### Batch 259 surface closure

- Module surface: generic object producers/consumers preserve anonymous object ownership across imports.
- Dynamic surface: nested mutation and `any` wrapping remain observable at the caller boundary.
- Conversion surface: imported generic object values survive JSON stringify/parse.
- Remaining: continue GAP-028 conversion ownership and broader aggregate ABI combinations.

### Batch 260 surface closure

- Rule surface: generic parameter/argument and trait/impl item rules now have executable inventory status.
- Action surface: typed AST owners and direct grammar routes remain enforced by the fidelity gate.
- Exception surface: try/throw stays explicitly audit-required until its capability boundary is closed.
- Keyword surface: `use` remains reserved/rejected with canonical import alternatives.

### Batch 261 surface closure

- Module surface: inline and nested module qualified symbols now resolve through the current semantic table before loader lookup.
- Type surface: inline module structs and function signatures retain owner-context types through IR lowering.
- Receiver surface: inline struct methods register callable ownership, `this` resolves through the explicit `self` receiver, and method argument binding excludes `self`.
- Visibility surface: `pub(super)` is executable visibility syntax; `super` remains reserved outside that form.

### Batch 269 surface closure

- Exception type surface: applied generic types now match inside nullable and union
  catch annotations for local and imported generic owners.
- Runtime identity surface: `Box<int>` and `ImportedBox<int>` retain their applied
  identities when nested under `?` or `| string`.
- Payload surface: matching generic catch bindings preserve typed field access.
- Remaining: deeper nested applied types, dynamic `any` exception identity, and
  multi-hop alias/re-export combinations.

### Batch 270 surface closure

- Dynamic exception surface: local and imported named/applied structs retain their
  user type-id after transport through an explicit `any` value.
- Payload surface: typed catches can access the original struct fields after the
  dynamic boundary in VM and native output.
- Remaining: deeper nested applied types and multi-hop alias/re-export exception
  identity; callable/array dynamic ABI combinations are closed by Batch 271.

### Batch 271 surface closure

- Dynamic callable surface: function and closure values transported through
  `any` retain the function exception identity and match typed callable catches.
- Dynamic array surface: array values transported through `any` retain the array
  exception identity and match typed array catches.
- Cache surface: direct module-cache finalization now publishes a linked entry;
  VM exception unwind restores the handler module before landingpad access.
- Remaining: deeper nested applied types and multi-hop alias/re-export exception
  identity.

### Batch 272 surface closure

- Nested applied surface: local `Box<Box<int>>` catches preserve both outer and
  inner payload access.
- Nested nullable surface: `Box<Box<int>>?` retains applied identity and payload
  access.
- Imported nested surface: outer and inner generic owners survive a module
  boundary, including a nested union argument and an `any` transport.
- Multi-hop alias surface: named and namespace-qualified generic aliases now
  preserve the defining owner through two re-export modules.
- Native identity surface: nested nullable and union arguments inside applied
  catches expand to concrete type-id candidates.
- Forwarded function surface: namespace re-export calls use declaration-owned
  aggregate return types instead of stale scalar support signatures.
- Verification surface: cold/cache-hit VM, native execution, native pipeline
  `133/133`, parser parity, grammar contract, formatter, inventory, and AST matrix
  all pass.
- Remaining: continue the next unresolved language grammar/surface contract.

### Batch 274 surface closure

- `[any]` boxing surface: local typed structs retain fields after homogeneous
  array storage and index extraction.
- Cross-module surface: imported typed structs and explicitly typed imported
  values retain dynamic field access after `[any]` array transport.
- Verification surface: VM, standalone native, formatter, `zig build`, and native
  pipeline `135/135` pass.
- Remaining: JSON clone/merge ownership and broader aggregate ABI combinations.

### Batch 275 surface closure

- Dynamic-index surface: mutable `[any]` arrays preserve local typed-struct fields
  after identifier-based indexing.
- Cross-module surface: imported typed struct payloads preserve the same
  name-based dynamic field access after non-constant indexing.
- Verification surface: VM, standalone native, formatter, `zig build`, and native
  pipeline `135/135` pass.
- Remaining: JSON clone/merge ownership and broader aggregate transport.

### Batch 276 surface closure

Closed the cross-module JSON clone/merge ownership surface. Dynamic values returned from an imported helper can be cloned and merged, and nested object/array mutation of the returned results does not mutate either input. This closes the current clone/merge ownership slice without claiming broader aggregate transport or dynamic ABI completion.

### Batch 277 surface closure

Closed the nested cross-module any aggregate transport slice. A typed struct can carry an any payload, a [any] field, and a nested [[any]] field across imported construction and return boundaries while preserving dynamic member and index mutation. This does not close the wider nullable/union/generic aggregate ABI matrix.

### Batch 278 surface closure

Closed the cross-module generic nullable/union aggregate slice. GenericEnvelope<Scalar> preserves T?, [T?], explicit union, and nested any ownership through imported construction, dynamic mutation, and echo return. Generic closure/comptime and deeper nullable/union ABI combinations remain separate open surfaces.

### Batch 279 surface closure

Closed the generic comptime call and aggregate materialization surface. Both inferred and explicit generic calls now execute through the pure comptime evaluator after semantic specialization, while closure/method comptime remains an explicit unsupported surface. Generic defaults, imported functions, closure capture, and const-initializer integration remain open.

### Batch 280 surface closure

Closed the generic/defaulted comptime call surface. Omitted arguments are evaluated from declaration-owned defaults, explicit generic calls remain valid, and required-argument diagnostics remain intact. Imported functions, methods, closure capture, and const-initializer comptime integration remain open.

### Batch 281 surface closure

Closed the imported comptime function surface for ready dependency modules. Cross-module comptime calls now retain function declaration ownership through semantic and IR evaluation, including defaulted parameters and nested aggregate results. Imported generic functions, methods, closure capture, and const-initializer integration remain open.

### Batch 282 surface closure

Closed the imported generic comptime function surface for defaulted and explicit type arguments. Generic aggregate results retain nested field/index ownership after dependency-module evaluation. Imported methods, closure capture, and const-initializer integration remain open.

### Batch 283 surface closure

Closed the imported comptime method surface for explicit self receivers and default/explicit method arguments. Receiver evaluation and method declaration ownership now survive the module boundary. Generic imported methods, closure capture, and const-initializer integration remain open.

### Batch 284 surface closure

Closed the imported generic comptime method surface for defaulted and explicit method-level type arguments. Receiver/self binding and aggregate materialization remain stable across the dependency boundary. Closure capture and const-initializer comptime integration remain open.

### Batch 285 surface closure

Closed the comptime const initializer surface for local arithmetic plus imported function and method calls. Native entry initialization now matches the VM global-store contract without duplicating non-const side effects. Closure capture and broader const aggregate combinations remain open.

### Batch 286 surface closure

Closed the direct comptime lambda invocation surface. A lambda used immediately as a call target can capture enclosing comptime locals, apply explicit/default parameters, and return through either an expression body or a block body on VM and native paths. This does not claim that comptime values can carry returned closures/function values or that closure environments can be serialized across modules.

### Batch 287 surface closure

Closed the local comptime closure-value surface. A lambda expression can become a comptime value, remain callable after local binding, and be captured by a nested lambda with persistent arena-owned capture storage. This closes evaluator ownership for local closure values only; function-returning-closure native ABI, callable object/array type propagation, and cross-module closure transport remain open.

### Batch 288 surface closure

Closed the direct object-literal callable field typing surface. The checker follows a local object literal to its known function field or function array field and preserves the callable result type through member/index calls without changing unknown-field JSON dynamics. Nested object inference, function-returning-closure native ABI, and cross-module closure transport remain separate open surfaces.

### Batch 289 surface closure

Closed the nested object-literal callable path surface. Recursive initializer/path resolution preserves known callable field types through nested member and array-index expressions while retaining dynamic behavior for unknown JSON paths. Function-returning-closure native ABI and cross-module closure transport remain separate open surfaces.

### Batch 290 surface closure

Closed the function-returning-closure surface for the current single-module VM/native contract. Typed function returns, local callable rebinding, invocation, and struct-field callable extraction now have a permanent combined regression and native pipeline owner. Cross-module closure transport remains a separate open surface.

### Batch 291 surface closure

Closed imported comptime closure materialization for the VM contract and the native-compatible no-runtime-capture subset. The evaluator now owns recursive lambda cloning, capture literal substitution, and transitive capture propagation across imported comptime calls. Nested runtime-capture execution remains VM-only until the native `IR_CLOSURE` captured-value ABI is implemented.

### Batch 292 surface closure

Closed the nested native closure surface for scalar immutable and mutable captures, including imported comptime materialization. The owning IR and native runtime paths now preserve lexical capture chains, avoid cross-function stack references, and keep mutable state alive after an outer lambda returns. Broader native capture types and closure-slot GC ownership remain separate follow-up surfaces.

### Batch 293 surface closure

Closed the typed nested capture surface for the current VM/native execution contract. Float, string, array, dynamic object, and typed struct mutable captures now retain their actual value representation through nested lambdas; native mutable storage is owned by the closure environment rather than a separate slot allocation. Generic native closure calls with arbitrary float argument/return signatures and environment reclamation remain separate follow-up surfaces.

## Batch 294 surface update: closure call ABI (2026-07-12)

- `closure_call -> native dispatch`: typed integer/float/string-pointer parameter categories and float return bit transport are closed for zero to three parameters.
- `closure_call -> native dispatch`: mixed captured-float plus user-float/integer composition is covered by `testNativeClosureAbiContract.vj` and native pipeline evidence.
- `closure_call -> native dispatch`: signatures above three parameters remain an explicit open surface; the legacy path is retained and must not be treated as the generic typed contract.
- `closure environment`: reclamation and cross-module transport remain open.

## Batch 295 surface status: GRA-012 import canonicalization (2026-07-12)

- `import { name } from path`: canonical named binding, parser coverage present.
- `import name from path`: canonical module-alias/namespace binding, parser coverage present for quoted and qualified paths.
- `import "path"`: supported side-effect-only import, documented separately.
- `import * as name from path`: legacy accepted parser surface, removed from normative examples; the 1,849 active lines were migrated in Batch 296.
- Bare qualified imports: legacy accepted parser surface, removed from normative examples.
- GRA-012 repository migration is complete; only the documented historical/external compatibility policy remains.

## Batch 296 surface status: GRA-012 canonical import migration (2026-07-12)

- Active source migration: complete; 529 files and 1,849 lines now use `import name from path`.
- Semantic module ownership: complete for imported generic struct `impl` methods; canonical module aliases now match namespace-import behavior.
- Regression gate: complete; grammar contract scans `stdlib`, `vjblog`, `examples`, and `tests` VJ files for legacy namespace imports.
- Product evidence: focused generic-impl VM path and native pipeline 152/152 pass; parser and grammar inventories remain green.
- Compatibility policy: retain legacy parser acceptance for historical/external fixtures until a deliberate major-version break; active source and normative docs remain gated against reintroduction.

## Batch 297 surface status: cross-module heterogeneous aggregate (2026-07-12)

- `[any]` element surface: imported typed struct, dynamic object, and nested array now coexist in one aggregate with VM/native parity.
- Native representation surface: typed struct handles are NaN-boxed as objects when entering `any`.
- Mutation surface: named dynamic writeback reaches typed `VjDynObject` fields instead of silently taking the JSON-wrapper fallback.
- Conversion surface: typed dynamic objects participate in native JSON stringify/clone/parse traversal.
- Verification surface: focused fixture and native pipeline 153/153 pass; GAP-027/GAP-028 remain open for broader aggregate combinations.

## Batch 298 surface status: generic nullable array through `any` (2026-07-12)

- Generic aggregate surface: `ArrayBox<int>` crosses a module boundary into `any` and preserves nullable `[int?]` elements.
- Dynamic indexing surface: direct mutation and imported helper mutation both update the transported array.
- Native tag surface: registered dynamic arrays retain the int-tagged handle convention; registered typed objects recover the object tag without arbitrary pointer probing.
- JSON surface: the mutated typed object and nested dynamic array stringify and parse successfully after `any` transport.
- Verification surface: focused VM/native fixture and native pipeline 154/154 pass; broader nullable/union/generic combinations and alias/cycle policy remain open.

## Batch 299 surface status: nested native finally control flow (2026-07-12)

- Grammar surface: nested `try`/`throw`/`finally` remains accepted as one structured control-flow contract.
- Unwinding surface: a no-catch `finally` now releases its native jump frame before cleanup executes.
- Replacement surface: a throw from `finally` overrides the pending original exception and propagates to the enclosing handler.
- Rethrow surface: normal cleanup preserves the original exception and rethrows it exactly once after nested finally completion.
- Verification surface: focused VM/native fixture and native pipeline 155/155 pass; broader return/throw interactions and cross-module exception transport remain open.

## Batch 300 surface status: defer with try/throw/finally (2026-07-12)

- Grammar surface: `defer` is now a reachable keyword statement inside `try`, `catch`, and `finally` blocks.
- AST surface: both `defer expression;` and `defer { ... }` are owned by the LL(*) direct parser and produce `ASTDeferStmt` bodies.
- Unwind surface: throwing exits and removes defers at the current and nested lexical depths before the throw terminator.
- Ordering surface: nested defers run in LIFO order before catch handling; finally-body defers run before a replacement throw propagates outward.
- Verification surface: focused VM/native fixture and native pipeline 156/156 pass; broader loop/return and cross-module cleanup combinations remain open.
## Batch 301 surface closure: defer control flow (2026-07-12)

- `return` surface: closed the return-value snapshot ordering gap.
- `while`/`for`/`for-in` control transfer: closed loop-body defer cleanup for `continue` and `break`.
- `block` cleanup: closed the duplicate post-terminator cleanup path.
- Regression surface: added `tests/misc/testDeferControlFlowContract.vj` and native pipeline registration.
- Follow-up: inspect closure/imported-function defer ownership and additional nested transfer combinations.
## Batch 302 surface closure: defer call targets (2026-07-12)

- `defer` + captured closure call: covered for a live defining frame with mutable local state.
- `defer` + imported function call: covered across the module graph and native folded-entry path.
- Return ordering: verified that the return snapshot is taken before both cleanup calls.
- Follow-up: design the native shared heap-cell ABI for returned mutable closures and sibling closure aliasing.
## Batch 303 surface closure: returned closure aliasing (2026-07-12)

- `defer` sibling mutating a captured local: closed with a shared native heap cell.
- Returned mutable closure reading the same source after outer return: closed and verified in VM/native.
- Native ABI surface: added `_closure_cell_new` and preserved shared pointer capture through closure packing.
- Follow-up: nested promoted capture chains and cell lifecycle/reclamation.
## Batch 304 surface closure: nested capture ownership (2026-07-12)

- Nested lambda semantic surface: closed missing capture aliases for variables already captured by the parent lambda.
- VM closure surface: closed value/open slot/existing upvalue modes are now distinct.
- Native closure surface: closed propagation from outer shared cell to deeper promoted lambda.
- Combined control flow: deferred sibling updates are visible through returned inner closure.
- Follow-up: cross-module nested closure transport and cell reclamation.
## Batch 305 surface closure: cross-module closure transport (2026-07-12)

- Imported direct closure factory: closed repeated mutable state transport.
- Imported nested closure factory: closed nested promoted capture transport.
- Native module folding: verified helper module state and closure ABI at the entry executable boundary.
- Follow-up: cell reclamation/lifecycle and non-folded or serialized dynamic closure transport.

## Batch 306 Surface Closure: Native Closure Lifecycle

- [x] Register native closure environments and shared capture cells in a runtime-owned process registry.
- [x] Expose live allocation counts and explicit cleanup for deterministic lifecycle tests.
- [x] Register process cleanup with `atexit`.
- [ ] Integrate per-closure destruction with reference counting or GC; process-level cleanup is not a substitute for this.

Evidence: native runtime 10/10, native pipeline 160/160, parser 98/98, grammar contract 26/26, documentation examples 686 fenced blocks / 675 executable candidates.

## Batch 307 Surface Closure: Exception Rules

- [x] Classify `RULE_TRY_STMT` as executable after direct parser, IR, VM, and native ownership was verified.
- [x] Classify `RULE_THROW_STMT` as executable after direct parser, IR, VM, and native ownership was verified.
- [x] Verify typed catch, generic/imported catch, rethrow, finally, and defer control-flow combinations through the native pipeline.

Evidence: `zig build` passed; parser 98/98; native pipeline 160/160; grammar contract 121 tokens / 83 rules with 26/26 assertions; syntax inventory 285 rows.

## Batch 308 Surface Closure: Exception AST Kinds

- [x] Close `STMT_THROW` inventory status with parser, IR, VM/native, and regression evidence.
- [x] Close `STMT_TRY` inventory status with parser, IR, VM/native, and regression evidence.
- [x] Preserve `audit-required` for all AST kinds without equivalent end-to-end proof.

Evidence: AST pass matrix 81/81; parser 98/98; grammar contract 121/83 with 26/26 assertions; native pipeline 160/160; syntax inventory 285 rows.

## Batch 309 Surface Closure: Literal AST Kinds

- [x] Close `EXPR_ARRAY` with nested, generic, nullable, any, JSON, mutation, and cross-module evidence.
- [x] Close `EXPR_TUPLE` with grouping/tuple distinction, nesting, function arguments, and aggregate evidence.
- [x] Close `EXPR_STRUCT` with typed literal, generic struct, object boundary, and imported aggregate evidence.
- [x] Close `EXPR_OBJECT` with nested object, shorthand, duplicate-key rejection, any/JSON, and cross-module evidence.
- [x] Preserve `audit-required` for unrelated AST kinds.

Evidence: AST matrix 81/81; parser 98/98; grammar contract 121/83 with 26/26 assertions; native pipeline 160/160; syntax inventory 285 rows.

## Batch 310 Surface Closure: Scalar Literal AST Kinds

- [x] Close `EXPR_INTEGER` with parser and VM/native scalar/aggregate/match evidence.
- [x] Close `EXPR_FLOAT` with parser and VM/native numeric/nullable/call evidence.
- [x] Close `EXPR_STRING` with parser and VM/native string/JSON/dispatch evidence.
- [x] Close `EXPR_BOOL` with parser and VM/native truthiness/match evidence.
- [x] Close `EXPR_NULL` with parser and VM/native nullable/any/aggregate evidence.
- [ ] Register native product-path coverage and close `EXPR_INTERPOLATED`.

Evidence: parser 98/98; standalone interpolation parser 5/5; native pipeline 160/160; AST matrix 81/81; grammar contract 121/83 with 26/26 assertions; syntax inventory 285 rows.

## Batch 311 Surface Closure: Interpolated Literal AST

- [x] Register composite interpolation in the native pipeline.
- [x] Cover function-result interpolation, nested call expressions, adjacent segments, and escaped nested strings.
- [x] Close `EXPR_INTERPOLATED` inventory ownership after VM/native and parser evidence.

Evidence: native pipeline 161/161; parser 98/98; standalone interpolation parser 5/5; AST matrix 81/81; grammar contract 121/83 with 26/26 assertions; syntax inventory 285 rows.

## Batch 312 Surface Closure: Call and Access AST Kinds

- [x] Close `EXPR_CALL` with local, imported, generic, callable-field, variadic, and closure-call evidence.
- [x] Close `EXPR_INDEX` with array, tuple, any, runtime-indexed, and operator-index boundaries.
- [x] Close `EXPR_MEMBER` with typed struct, dynamic object, callable field, mutation, and cross-module evidence.

Evidence: native pipeline 161/161; parser 98/98; AST matrix 81/81; grammar contract 121/83 with 26/26 assertions; syntax inventory 285 rows.

## Batch 313 Surface Closure: Expression Structure AST Kinds

- [x] Close `EXPR_UNARY` with prefix/postfix, overload, and native execution evidence.
- [x] Close `EXPR_TERNARY` with nested condition, branch typing, and native control-flow evidence.
- [x] Close `EXPR_GROUPING` with grouping-vs-tuple distinction, precedence, formatter, and AST parity evidence.
- [ ] Close `EXPR_BINARY` through a dedicated operator-family capability audit.

Evidence: native pipeline 161/161; parser 98/98; AST matrix 81/81; grammar contract 121/83 with 26/26 assertions; syntax inventory 285 rows.

## Batch 314 Surface Closure: Binary Expression AST

- [x] Close `EXPR_BINARY` for active arithmetic/comparison/logical/bitwise/shift/assignment/power families.
- [x] Verify operator AST formatter round-trip and VM/native executable matrix.
- [x] Preserve mixed/reserved/syntax classifications for unsupported or context-owned operator tokens.

Evidence: native pipeline 161/161; parser 98/98; AST matrix 81/81; grammar contract 121/83 with 26/26 assertions; operator matrix 46 rows; syntax inventory 285 rows.

## Batch 315 Surface Closure: Assignment AST Kinds

- [x] Close `EXPR_ASSIGNMENT` with simple, compound, indexed, member, and mutating lvalue evidence.
- [x] Close `EXPR_DESTRUCT_ASSIGN` with array, tuple, struct, nested, wildcard, rest, and alias pattern evidence.
- [ ] Audit and close `DECL_DESTRUCTURE` separately at declaration semantic/IR/native ownership.

Evidence: native pipeline 161/161; parser 98/98; AST matrix 81/81; grammar contract 121/83 with 26/26 assertions; syntax inventory 285 rows.

## Batch 316 Surface Closure: Declaration Destructuring AST

- [x] Add a first-class VM/native declaration destructuring fixture.
- [x] Close `DECL_DESTRUCTURE` for array wildcard/rest, nested tuple/array, dynamic object alias, and typed struct alias patterns.
- [x] Fix tuple child-type propagation in semantic binding validation.
- [x] Fix dynamic `any` object field extraction in IR declaration-pattern lowering.
- [x] Preserve invalid declaration pattern boundaries for duplicate, refutable, top-level, and typed-struct mismatch cases.

Evidence: native pipeline 162/162; parser 98/98; AST matrix 81/81; grammar contract 121/83 with 26/26 assertions; syntax inventory 285 rows.

## Batch 317 Surface Closure: Match Expression AST

- [x] Close `EXPR_MATCH` with literal, range, OR, guard, collection, struct, enum, generic, nullable, any/JSON, nested, and cross-module evidence.
- [x] Verify match narrowing and native lowering through the registered product matrix.
- [ ] Close `PATTERN_WILDCARD`, `PATTERN_LITERAL`, `PATTERN_IDENTIFIER`, `PATTERN_ARRAY`, `PATTERN_TUPLE`, `PATTERN_STRUCT`, `PATTERN_VARIANT`, `PATTERN_RANGE`, `PATTERN_OR`, and `PATTERN_GUARD` individually.

Evidence: native pipeline 162/162; parser 98/98; AST matrix 81/81; grammar contract 121/83 with 26/26 assertions; syntax inventory 285 rows.

## Batch 318 Surface Closure: Basic Pattern AST Kinds

- [x] Close `PATTERN_WILDCARD` with fallback and ignored-binding evidence.
- [x] Close `PATTERN_LITERAL` with scalar comparison, match, and invalid declaration/assignment boundary evidence.
- [x] Close `PATTERN_IDENTIFIER` with binding, guard/narrowing, declaration, assignment, and cross-composition evidence.
- [ ] Close composite array/tuple/struct/variant/range/or/guard pattern kinds separately.

Evidence: native pipeline 162/162; parser 98/98; AST matrix 81/81; grammar contract 121/83 with 26/26 assertions; syntax inventory 285 rows.

## Batch 319: Sequence Pattern AST-Kind Closure (2026-07-12)

Status: completed and verified.

`PATTERN_ARRAY` and `PATTERN_TUPLE` are now classified as executable sequence-pattern AST kinds with explicit semantic, IR, native-codegen, and native-pipeline ownership. The contract covers declaration and assignment destructuring, exact and rest bindings, empty and nested sequences, wildcard elements, tuple-versus-array shape preservation, nullable elements, generic enum payloads, cross-module patterns, and JSON/`any` values. Struct, variant, range, OR, and guard pattern kinds remain separate follow-up boundaries.

Evidence:

- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 162/162 tests passed.

## Batch 320: Struct Pattern AST-Kind Closure (2026-07-12)

Status: completed and verified.

`PATTERN_STRUCT` is now classified as an executable struct-pattern AST kind with explicit semantic, IR, native-codegen, and native-pipeline ownership. The direct native contract covers typed struct field aliases, literal matching with `..` rest, nested typed struct patterns, dynamic `any` object fields and nested objects, and destructuring assignment. The assignment contract is intentionally explicit: assignment uses an untyped struct pattern and writes only to `mut` bindings; typed struct patterns remain valid for declarations and match patterns.

Evidence:

- Added `tests/misc/testStructPatternNativeContract.vj` and registered it in `tests/codegen/test_native_pipeline.cpp`.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 163/163 tests passed.

## Batch 321: Enum Variant Pattern AST-Kind Closure (2026-07-12)

Status: completed and verified.

`PATTERN_VARIANT` is now classified as an executable enum-variant-pattern AST kind with explicit semantic, IR, native-codegen, and native-pipeline ownership. The direct native contract covers unit variants, single and multi-field tuple payloads, struct payloads with literal and alias fields, nested variant payloads, generic applied payloads, and mismatch fallback ordering. Existing cross-module and generic JSON/object contracts remain additional evidence. Range, OR, and guard pattern kinds remain separate follow-up boundaries.

Evidence:

- Added `tests/misc/testVariantPatternNativeContract.vj` and registered it in `tests/codegen/test_native_pipeline.cpp`.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 164/164 tests passed.

## Batch 322: Range Pattern AST-Kind Closure (2026-07-12)

Status: completed and verified.

`PATTERN_RANGE` is now classified as an executable range-pattern AST kind with explicit parser, semantic, IR, native-codegen, and native-pipeline ownership. The direct native contract covers exclusive and inclusive bounds, lower and upper endpoint behavior, variant payload ranges, and range-plus-guard composition. The language boundary is explicit: range patterns require literal start/end bounds, while ordinary range expressions may use variables or expressions; the attempted variable-bound pattern was rejected by the parser and was not treated as a supported pattern form.

Evidence:

- Added `tests/misc/testRangePatternNativeContract.vj` and registered it in `tests/codegen/test_native_pipeline.cpp`.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 165/165 tests passed.

## Batch 323: OR Pattern AST-Kind Closure (2026-07-12)

Status: completed and verified.

`PATTERN_OR` is now classified as an executable OR-pattern AST kind with explicit semantic, IR, native-codegen, and native-pipeline ownership. The direct native contract covers scalar alternatives, array alternatives with a shared binding set, struct-variant alternatives with shared aliases, nested generic variant alternatives, branch ordering, and fallback behavior. Guard semantics remain a separate `PATTERN_GUARD` boundary.

Evidence:

- Added `tests/misc/testOrPatternNativeContract.vj` and registered it in `tests/codegen/test_native_pipeline.cpp`.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 166/166 tests passed.

## Batch 324: Guard Pattern AST-Kind Closure (2026-07-12)

Status: completed and verified.

`PATTERN_GUARD` is now classified as an executable guard-pattern AST kind with explicit type-checking, semantic analysis, IR, native-codegen, and native-pipeline ownership. The direct native contract covers scalar bindings, boolean guard expressions, array bindings, variant payload bindings, range-plus-guard composition, and failed guards continuing to later arms without leaking the failed arm's result.

Evidence:

- Added `tests/misc/testGuardPatternNativeContract.vj` and registered it in `tests/codegen/test_native_pipeline.cpp`.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 167/167 tests passed.

## Batch 325: Identifier Expression AST-Kind Closure (2026-07-12)

Status: completed and verified.

`EXPR_IDENTIFIER` is now classified as an executable identifier-resolution AST kind with explicit semantic, IR, native-codegen, and native-pipeline ownership. The direct native contract covers parameter and local resolution, mutable assignment targets, function-call resolution, nested scope shadowing, and preservation of outer bindings after an inner scope ends.

Evidence:

- Added `tests/misc/testIdentifierExpressionNativeContract.vj` and registered it in `tests/codegen/test_native_pipeline.cpp`.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 168/168 tests passed.

## Batch 326: Qualified Scope Access AST-Kind Closure (2026-07-12)

Status: completed and verified.

`EXPR_SCOPE_ACCESS` is now classified as an executable qualified-scope-access AST kind with explicit resolver, semantic, IR, native-codegen, and native-pipeline ownership. The direct native contract covers direct inline-module calls, chained nested-module calls, and type-scope enum constructors followed by pattern matching. This remains distinct from ordinary `EXPR_MEMBER` object-field access and from import binding itself.

Evidence:

- Added `tests/misc/testScopeAccessExpressionNativeContract.vj` and registered it in `tests/codegen/test_native_pipeline.cpp`.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 169/169 tests passed.

## Batch 327: Lambda Expression AST-Kind Closure (2026-07-12)

Status: completed and verified.

`EXPR_LAMBDA` is now classified as an executable lambda/closure AST kind with explicit semantic, type-checking, comptime materialization, IR, native-codegen, and native-pipeline ownership. The direct native contract covers expression-body lambdas, block-body lambdas, immutable captures, mutable captures, and nested callable returns. Closure transport and ABI behavior remains covered by the existing dedicated closure contracts.

Evidence:

- Added `tests/misc/testLambdaExpressionNativeContract.vj` and registered it in `tests/codegen/test_native_pipeline.cpp`.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 170/170 tests passed.

## Batch 328: Comptime Expression AST-Kind Closure (2026-07-12)

Status: completed and verified.

`EXPR_COMPTIME` is now classified as an executable comptime-expression AST kind with explicit type-checking, comptime evaluator, IR materialization, native-codegen, and native-pipeline ownership. The direct native contract covers scalar expressions, pure function calls, nested comptime expressions, and array/object aggregate materialization. Expression-level comptime is intentionally distinct from `STMT_COMPTIME`; comptime statement blocks remain rejected by the current language contract and are not marked executable here.

Evidence:

- Added `tests/misc/testComptimeExpressionNativeContract.vj` and registered it in `tests/codegen/test_native_pipeline.cpp`.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 171/171 tests passed.

## Batch 329: Language Macro Call AST-Kind Closure (2026-07-12)

Status: completed and verified.

`EXPR_MACRO_CALL` is now classified as an executable language-macro-call AST kind with explicit macro expansion, semantic, type-checking, IR, native-codegen, and native-pipeline ownership. The direct native contract covers nested macro calls, argument precedence, aggregate substitution, argument order, and composition with comptime output. `DECL_MACRO` and preprocessor macro surfaces remain separate follow-up contracts.

Evidence:

- Added `tests/misc/testMacroCallExpressionNativeContract.vj` and registered it in `tests/codegen/test_native_pipeline.cpp`.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 172/172 tests passed.

## Batch 330: Comptime Statement Boundary Closure (2026-07-12)

Status: completed and verified.

`STMT_COMPTIME` is now explicitly classified as `reserved`, not `audit-required` or executable. The current VJ contract supports expression-level `comptime` and rejects statement-level `comptime { ... }` with the stable semantic diagnostic `comptime statement blocks are not supported`; this keeps the syntax inventory aligned with the actual implementation instead of treating parser acceptance as runtime support.

Evidence:

- Existing `tests/misc/testComptimeBlockInvalid.vj` exercises the reserved statement form.
- `native_pipeline_rejects_unmaterialized_comptime_inputs` asserts non-zero status and the stable diagnostic.
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and owners explicit.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- The current native pipeline baseline remains `172/172` after the preceding parallel test-harness verification.

## Batch 331: `STMT_EXPRESSION` executable ownership closed

- **Status:** completed
- **Contract:** `STMT_EXPRESSION` is an executable statement form. Its expression value may be discarded, but calls, ordinary assignments, and indexed assignments retain their runtime side effects.
- **Direct evidence:** `tests/misc/testExpressionStatementNativeContract.vj` covers a discarded call result, a local assignment expression statement, and an indexed assignment expression statement.
- **Native evidence:** `zig build test-native-pipeline` passed with `173/173` tests using the four-worker default.
- **Classification:** `STMT_EXPRESSION` is now classified as `executable` in the generated syntax inventory.
- **Contract evidence:** syntax inventory `285` rows, AST matrix `81` classified kinds, grammar inventory `121` tokens / `83` rules, grammar test suite `26/26` passed.
- **Next target:** `STMT_BLOCK` statement ownership and nested scope/control-flow execution.

## Batch 332: `STMT_BLOCK` executable ownership closed

- **Status:** completed
- **Contract:** `STMT_BLOCK` is an executable scoped statement form. Nested blocks create and release lexical scopes, preserve normal statement execution, and correctly propagate block-local control flow and cleanup.
- **Direct evidence:** `tests/misc/testBlockStatementNativeContract.vj` covers nested lexical blocks, blocks nested in `if` and `while`, deferred block-exit cleanup, and `return` from a nested block.
- **Native evidence:** `zig build test-native-pipeline` passed with `174/174` tests using the four-worker default.
- **Implementation ownership:** parser block construction, resolver/type-checker scope entry and exit, IR scope watermarks, block-depth defer handling, and native code generation are now recorded as explicit owners.
- **Classification:** `STMT_BLOCK` is now classified as `executable` in the generated syntax inventory.
- **Contract evidence:** syntax inventory `285` rows, AST matrix `81` classified kinds, grammar inventory `121` tokens / `83` rules, grammar test suite `26/26` passed.
- **Next target:** `STMT_IF` condition, branch scope, `else`/`elif`, and control-flow merge ownership.

## Batch 333: `STMT_IF` executable ownership closed

- **Status:** completed
- **Contract:** `STMT_IF` is an executable conditional form with ordinary conditions, `else`, canonical `elif`, nested `else if`, and `if-let` bindings whose then-scope narrows nullable values to non-null values.
- **Direct evidence:** `tests/misc/testIfStatementNativeContract.vj` covers `elif`, `else if`, branch-local shadowing, non-null and null `if-let` branches, and return from both ordinary branches.
- **Root-cause fixes:** LL(*) direct parsing now owns `elif` and `if-let`; native IR lowers tagged nullable `any` conditions through an explicit `any != null` comparison and narrows primitive if-let bindings before storage so the native backend unboxes them.
- **Native evidence:** `zig build test-native-pipeline` passed with `175/175` tests using the four-worker default.
- **Classification:** `STMT_IF` is now classified as `executable` in the generated syntax inventory.
- **Contract evidence:** syntax inventory `285` rows, AST matrix `81` classified kinds, grammar inventory `121` tokens / `83` rules, grammar test suite `26/26` passed.
- **Next target:** `STMT_WHILE` condition evaluation, loop scope, break/continue, and loop/defer control-flow ownership.

## Batch 334: `STMT_WHILE` executable ownership closed

- **Status:** completed
- **Contract:** `STMT_WHILE` is an executable loop form whose condition is reevaluated on every iteration; nested blocks preserve lexical scope, and `break`/`continue` transfer control to the loop's end/condition targets with deferred cleanup intact.
- **Direct evidence:** `tests/misc/testWhileStatementNativeContract.vj` covers a false condition, condition-driven repeated execution, nested-block local bindings, nested `continue`, nested `break`, and deferred cleanup on loop transfers.
- **Implementation ownership:** LL(*) while parsing, resolver/type-checker loop context, IR condition/body/end blocks, saved break/continue targets, and defer unwind depth are now recorded explicitly.
- **Native evidence:** `zig build test-native-pipeline` passed with `176/176` tests using the four-worker default.
- **Classification:** `STMT_WHILE` is now classified as `executable` in the generated syntax inventory.
- **Contract evidence:** syntax inventory `285` rows, AST matrix `81` classified kinds, grammar inventory `121` tokens / `83` rules, grammar test suite `26/26` passed.
- **Next target:** `STMT_FOR` C-style loop initialization, condition/increment, loop scope, and control-flow ownership.

## Batch 335: `STMT_FOR` executable ownership closed

- **Status:** completed
- **Contract:** `STMT_FOR` is an executable C-style loop form with an isolated initializer scope, ordered init/condition/body/increment execution, omitted init/increment clauses, and control transfers that preserve the increment target and deferred cleanup.
- **Direct evidence:** `tests/misc/testForStatementNativeContract.vj` covers continue-to-increment, break, loop-scope isolation, omitted clauses, nested blocks, and deferred cleanup on continue/break.
- **Implementation ownership:** LL(*) for parsing, resolver/type-checker loop scope and control context, IR condition/body/increment/end blocks, saved break/continue targets, and increment/defer sequencing are now recorded explicitly.
- **Native evidence:** `zig build test-native-pipeline` passed with `177/177` tests using the four-worker default.
- **Classification:** `STMT_FOR` is now classified as `executable` in the generated syntax inventory.
- **Contract evidence:** syntax inventory `285` rows, AST matrix `81` classified kinds, grammar inventory `121` tokens / `83` rules, grammar test suite `26/26` passed.
- **Next target:** `STMT_FOR_IN` collection/range iteration, destructuring bindings, loop scope, and control-flow ownership.

## Batch 336: `STMT_FOR_IN` executable AST ownership closure (2026-07-12)

Status: completed and verified.

The generated surface contract now classifies collection/range `for-in` as executable and names its parser, semantic, IR, bytecode, VM, native, and regression owners. Existing array, tuple, string, range, rest, and nested-pattern implementation work remains covered by the earlier batches; this batch closes only the stale audit classification.

Evidence: `scripts/checks/language/check_vj_syntax_inventory.py --write`, AST pass matrix, grammar contract checker, `zig build test-for-loop-enhancements` 14/14, VM fixture, and native fixture build/run all passed.

## Batch 337: `STMT_RETURN` executable AST ownership closure (2026-07-12)

Status: completed and verified.

`STMT_RETURN` is now classified as an executable control-flow AST kind with explicit parser, resolver, type-checker, IR, bytecode, VM, native, and regression-test ownership. The new product fixture covers return from a nested block, conditional early return, loop early return, and return with deferred cleanup. Existing finally, defer, closure, and exception return tests remain separate combined boundaries.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `STMT_RETURN` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build test-parser`: 98/98 passed.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testReturnStatementNativeContract.vj`: passed.
- Native fixture build and executable run exited 0.
- `zig build test-native-pipeline`: 178/178 passed.

Boundary: this closes the return AST ownership row; the broader return ABI matrix for every aggregate, generic, and cross-module shape remains covered by existing dedicated tasks and is not silently declared globally complete.

## Batch 338: `STMT_BREAK` executable ownership and finally-unwind closure (2026-07-13)

Status: completed and verified.

`STMT_BREAK` is now classified as an executable control-flow AST kind with explicit parser, resolver, type-checker, IR, bytecode, VM, native, and regression-test ownership. The direct contract covers break from nested loops, loop-target isolation, deferred cleanup on the break path, and break from an active `try/finally` region.

Root fix: `translate_break_stmt()` previously jumped directly to the loop target after defer handling and skipped active finally bodies. It now unwinds active finally regions in inner-to-outer order, disarms each handler, then performs the existing loop-defer cleanup and break jump. This is an IR control-flow fix shared by VM and native lowering, not a test-only adjustment.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `STMT_BREAK` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build`: passed.
- `zig build test-parser`: 98/98 passed.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testBreakStatementNativeContract.vj`: passed.
- Native fixture build and executable run exited 0.
- `zig build test-native-pipeline`: 179/179 passed with the restored sequential harness.

Boundary: this closes the `STMT_BREAK` ownership and active-finally unwind boundary. `STMT_CONTINUE`, `STMT_DEFER`, empty statements, declarations, and broader nested control-flow combinations remain separate tasks and are not declared complete here.

## Batch 339: `STMT_CONTINUE` executable ownership and finally-unwind closure (2026-07-13)

Status: completed and verified.

`STMT_CONTINUE` is now classified as an executable control-flow AST kind with explicit parser, resolver, type-checker, IR, bytecode, VM, native, and regression-test ownership. The direct contract covers C-style `for` increment transfer, collection `for-in` condition transfer, deferred cleanup, and continue from an active `try/finally` region.

Root fix: `translate_continue_stmt()` previously jumped directly to the loop condition/increment target after defer handling and skipped active finally bodies. It now unwinds active finally regions in inner-to-outer order, disarms each handler, then performs the existing loop-defer cleanup and continue transfer. This is an IR control-flow fix shared by VM and native lowering, not a compatibility workaround.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `STMT_CONTINUE` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build`: passed.
- `zig build test-parser`: 98/98 passed.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testContinueStatementNativeContract.vj`: passed.
- Native fixture build and executable run exited 0.
- `zig build test-native-pipeline`: 180/180 passed with the restored sequential harness.

Boundary: this closes the `STMT_CONTINUE` ownership and active-finally unwind boundary. The previously observed native direct-value issue for an implicit `for-in` scalar binding is a separate iterator/aggregate ABI task; this batch intentionally verifies `for-in` continue using loop state without claiming that unrelated ABI surface complete. `STMT_DEFER`, empty statements, declarations, and broader nested control-flow combinations remain separate tasks.

## Batch 340: `STMT_DEFER` executable ownership closure (2026-07-13)

Status: completed and verified.

`STMT_DEFER` is now classified as an executable deferred-scope-cleanup AST kind with explicit parser, AST lifecycle, semantic capture/macro, IR defer-stack, bytecode/native lowering, VM, and regression-test ownership. The direct contract covers LIFO ordering, nested lexical scope cleanup, deferred closure capture on return, throw/catch cleanup, normal try/finally cleanup, and loop transfer cleanup.

No runtime implementation change was required in this batch: the existing IR defer-stack and control-transfer paths satisfy the combined contract. The bytecode path intentionally relies on IR-level defer inlining; the ownership row records that boundary rather than falsely treating the unused defer opcodes as the implementation.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `STMT_DEFER` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build test-defer`: all 5 defer AST tests passed.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testDeferStatementNativeContract.vj`: passed.
- Native fixture build and executable run exited 0.
- `zig build test-native-pipeline`: 181/181 passed with the restored sequential harness.

Additional boundary note: `zig build test_control_flow` remains independently blocked by its existing LL(*) test executable link error for `_symbol_table_create`; this does not affect the passing `test-defer`, product VM/native fixture, parser, grammar gates, or native pipeline evidence and remains a separate build-target repair task.

Boundary: this closes the `STMT_DEFER` ownership row and the listed combined cleanup cases. Empty statements, declaration ownership, iterator/aggregate ABI, and broader cross-module cleanup policy remain separate tasks.

## Batch 341: `STMT_EMPTY` executable ownership closure (2026-07-13)

Status: completed and verified.

`STMT_EMPTY` is now classified as an executable no-op statement AST kind with explicit RD/LL(*) parser, AST clone/compare/visitor, semantic, IR, formatter, and regression-test ownership. The contract preserves empty statements as syntax nodes while generating no runtime operation.

The direct fixture covers top-level consecutive empty statements, empty statements adjacent to loop `continue`/`break`, empty statements inside `try/finally`, and empty statements inside a deferred block. No runtime opcode or compatibility workaround was added; IR intentionally treats the node as a no-op.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `STMT_EMPTY` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build test-parser`: 98/98 passed, including empty-statement parser cases.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testEmptyStatementNativeContract.vj`: passed.
- Native fixture build and executable run exited 0.
- `zig build test-native-pipeline`: 182/182 passed with the restored sequential harness.

Boundary: this closes the empty-statement AST and no-op execution contract. Declaration ownership, iterator/aggregate ABI, and broader formatting/documentation round-trip coverage remain separate tasks.

## Batch 342: `STMT_DECL` declaration-wrapper ownership closure (2026-07-13)

Status: completed and verified.

`STMT_DECL` is now classified as an executable declaration-wrapper AST kind with explicit parser, AST lifecycle, resolver, semantic collection/type resolution, IR local-declaration lowering, native ownership, and regression-test coverage. The direct contract covers local `let`, `mut`, and typed `const` declarations, nested lexical scope, branch-local declarations, C-style `for` initializer declarations, try/catch declarations, and declaration destructuring.

This batch intentionally closes only the wrapper statement. The individual declaration-kind rows (`DECL_VARIABLE`, `DECL_FUNCTION`, `DECL_STRUCT`, `DECL_ENUM`, `DECL_INTERFACE`, `DECL_IMPL`, `DECL_MACRO`, `DECL_IMPORT`, `DECL_EXPORT`, `DECL_MODULE`, and `DECL_TYPE_ALIAS`) remain separate tasks and are not implicitly marked complete.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `STMT_DECL` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build test-parser`: 98/98 passed.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testDeclarationStatementNativeContract.vj`: passed.
- Native fixture build and executable run exited 0.
- Existing `tests/misc/testDeclarationDestructuringContract.vj` remained covered by the native pipeline.
- `zig build test-native-pipeline`: 183/183 passed with the restored sequential harness.

Boundary: this closes the declaration-wrapper execution contract, not the full declaration-kind matrix or the separate iterator/aggregate ABI task.

## Batch 343: `DECL_VARIABLE` executable ownership closure (2026-07-13)

Status: completed and verified.

`DECL_VARIABLE` is now classified as an executable variable-declaration AST kind with explicit parser AST lifecycle, resolver, semantic collection/type checking, comptime capture/evaluation, IR local/global initialization, native lowering, and regression-test ownership. The direct contract covers inferred and explicit scalar types, `let`/`mut`/typed `const`, initializer ordering, nested scope, branch-local variables, C-style loop initializer variables, try/catch-local variables, closure-adjacent values, aggregate initialization, and declaration patterns.

This batch closes the variable declaration kind only. `DECL_FUNCTION`, `DECL_STRUCT`, `DECL_ENUM`, `DECL_INTERFACE`, `DECL_IMPL`, `DECL_MACRO`, `DECL_IMPORT`, `DECL_EXPORT`, `DECL_MODULE`, and `DECL_TYPE_ALIAS` remain separate declaration-kind tasks.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `DECL_VARIABLE` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build test-parser`: 98/98 passed.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testDeclarationStatementNativeContract.vj`: passed.
- Native fixture build and executable run exited 0.
- Existing `tests/misc/testDeclarationDestructuringContract.vj` remained covered by the native pipeline.
- `zig build test-native-pipeline`: 183/183 passed with the restored sequential harness.

Boundary: this closes variable declaration ownership across the exercised scalar, scope, control-flow, closure-adjacent, aggregate, and pattern combinations; it does not close the remaining declaration-kind matrix or the separate iterator/aggregate ABI issue.

## Batch 344: `DECL_FUNCTION` executable ownership closure (2026-07-13)

Status: completed and verified.

`DECL_FUNCTION` is now classified as an executable function-declaration AST kind with explicit parser AST lifecycle, grammar action, resolver, semantic function-type construction, type checking, comptime integration, IR/native lowering, and regression-test ownership. The direct contract covers typed parameters and return types, omitted and explicit defaults, recursion, generic type parameters, higher-order function parameters, and returned closure values.

This batch closes the function declaration kind only. Struct, enum, interface, impl, macro, import/export/module, and type-alias declaration kinds remain separate tasks.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `DECL_FUNCTION` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build test-parser`: 98/98 passed.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testFunctionDeclarationNativeContract.vj`: passed.
- Native fixture build and executable run exited 0.
- Existing default-parameter, generic-pair, generic-closure, imported-function, and comptime-function fixtures remained covered by the native pipeline.
- `zig build test-native-pipeline`: 184/184 passed with the restored sequential harness.

Boundary: this closes function declaration ownership across the exercised metadata, body, generic, default, higher-order, closure, and native/VM combinations; it does not close the remaining declaration-kind matrix.

## Batch 345: `DECL_STRUCT` executable ownership closure (2026-07-13)

Status: completed and verified.

`DECL_STRUCT` is now classified as an executable struct-declaration AST kind with explicit parser AST lifecycle, grammar action, field/type registration, resolver, semantic struct-type construction, generic specialization, IR/native aggregate ownership, and regression-test coverage. The direct contract covers generic fields, array fields, nullable generic fields, nested struct literals, field reads/writes, mutable aggregate propagation through function calls, and canonical inferred generic struct-literal syntax.

The fixture also records two language-contract boundaries discovered during validation: applied generic arguments are inferred in struct literals (`Record { ... }`, not `Record<int> { ... }`), and struct aggregate mutation through a function is observable by the caller under the current mutable aggregate semantics. Neither was papered over with compatibility code.

This batch intentionally does not close methods or impl bodies; those remain under `DECL_FUNCTION`/`DECL_IMPL` and their own ownership tasks.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `DECL_STRUCT` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build test-parser`: 98/98 passed.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testStructDeclarationNativeContract.vj`: passed.
- Native fixture build and executable run exited 0.
- Existing generic struct, declaration destructuring, cross-module struct, nullable/union/any, and aggregate fixtures remained covered by the native pipeline.
- `zig build test-native-pipeline`: 185/185 passed with the restored sequential harness.

Boundary: this closes struct declaration ownership across the exercised field, generic, nested, nullable, aggregate, and mutation combinations; enum, interface, impl, macro, import/export/module, and type-alias declaration rows remain separate.

## Batch 346: `DECL_ENUM` executable ownership closure (2026-07-13)

Status: completed and verified.

Surface closure: `DECL_ENUM` now has explicit ownership from parser construction through AST lifecycle, semantic registration, generic specialization, IR/native lowering, and end-to-end regression execution. The direct fixture covers unit, tuple, multi-field tuple, and record payload variants in a generic enum, including qualified construction and match extraction.

Evidence: `check_vj_syntax_inventory.py --write`, `check_vj_ast_pass_matrix.py`, and `check_vj_language_grammar_contract.py` passed; parser 98/98 passed; VM fixture passed; restored sequential native pipeline 186/186 passed.

Boundary: remaining declaration surfaces are interface, impl, macro, import/export/module, and type alias; enum pattern and cross-module composition remain their own existing contracts.

## Batch 347: `DECL_INTERFACE` executable ownership closure (2026-07-13)

Status: completed and verified.

Surface closure: `DECL_INTERFACE` now has explicit ownership from parser construction through AST lifecycle, generic/base/signature semantic resolution, implementation validation, and the IR no-body boundary. The direct fixture covers a generic inherited interface, generic method signature, readonly field, and VM/native consumption through `impl`.

Evidence: inventory, AST matrix, and grammar contract passed; parser 98/98 passed; VM fixture passed; restored sequential native pipeline 187/187 passed.

Boundary: `DECL_IMPL` remains a separate surface; the interface declaration surface is closed for the exercised combinations.

## Batch 348: `DECL_IMPL` executable ownership closure (2026-07-13)

Surface closure: `DECL_IMPL` now has explicit ownership from grammar construction through AST lifecycle, generic receiver and method semantic binding, interface-target validation, qualified native method lookup, and executable VM/native coverage. The direct surface fixture exercises inherent impl methods, interface-target impl methods, generic owner/method parameters, explicit method type arguments, and `self`/`this` receiver naming.

Native boundary fixed: qualified impl methods are resolved as `Owner::method` symbols during semantic IR lookup instead of falling through to the scalar fallback type.

Evidence: inventory, AST matrix, grammar contract, parser, direct VM/native fixture, and sequential native pipeline all pass; pipeline count is 188/188.

Boundary: macro, import/export, module, and type-alias surfaces remain pending.

## Batch 349: `DECL_MACRO` executable ownership closure (2026-07-13)

Surface closure: `DECL_MACRO` now has explicit ownership from grammar construction through AST lifecycle, macro environment collection, body validation, hygienic substitution, semantic expansion, and VM/native execution. The direct surface fixture exercises nested macro composition and expansion inside function, struct default, impl, lambda, `try/finally`, array, and index boundaries.

Boundary fixed in the contract: language macro declarations disappear before executable passes; an unexpanded macro call is rejected rather than assigned a runtime meaning. The fixture does not claim the separate scalar `for-in` native ABI issue.

Evidence: inventory, AST matrix, grammar contract, parser, direct VM/native fixture, and sequential native pipeline all pass; pipeline count is 189/189.

Boundary: preprocessor macro, module-local macro loading, iterator/aggregate ABI, and import/export/module/type-alias surfaces remain pending.

## Batch 350: `DECL_IMPORT` executable ownership closure (2026-07-13)

Surface closure: `DECL_IMPORT` now has explicit ownership from grammar construction through AST lifecycle, module-loader resolution, named/alias/namespace/side-effect semantic binding, imported generic/type/enum registration, and native module folding. The existing surface fixture and parser matrix cover local and stdlib modules plus re-exported symbols.

Boundary fixed in the contract: default module aliases, named bindings, and `* as` namespace imports remain distinct import kinds with distinct ownership; no syntax form is silently reinterpreted.

Evidence: inventory, AST matrix, grammar contract, parser, direct VM/native import fixture, re-export VM fixture, and sequential native pipeline all pass; pipeline count is 189/189.

Boundary: export, module, type-alias, and deeper module-loader cache/watch surfaces remain pending.

## Batch 351: `DECL_EXPORT` executable ownership closure (2026-07-13)

Surface closure: `DECL_EXPORT` now has explicit ownership from grammar construction through AST lifecycle, local declaration wrapping, export registry construction, named/all/namespace re-export resolution, generic/type/enum linkage, and VM/native consumption. The parser and re-export contracts exercise all supported export shapes and reject default export syntax.

Boundary fixed in the contract: local declaration exports and source-module re-exports remain separate AST/export kinds with preserved aliases and source paths.

Evidence: inventory, AST matrix, grammar contract, parser, export parser suite, direct VM/native re-export fixture, and sequential native pipeline all pass; pipeline count is 189/189.

Boundary: module, type-alias, and deeper module-loader cache/watch surfaces remain pending.

## Batch 352: `DECL_MODULE` executable ownership closure (2026-07-13)

Surface closure: `DECL_MODULE` now has explicit ownership from grammar construction through AST lifecycle, nested module registration, qualified scope resolution, linter traversal, and VM/native lowering. The direct surface fixture covers inline namespace declarations, nested modules, sibling functions, and chained `::` access.

Boundary fixed in the contract: inline `mod` containers remain distinct from file imports and do not acquire import semantics.

Evidence: inventory, AST matrix, grammar contract, parser, direct nested-module VM/native fixture, scope-access VM fixture, and sequential native pipeline all pass; pipeline count is 190/190.

Boundary: type-alias and deeper module-loader cache/watch surfaces remain pending.

## Batch 353: `DECL_TYPE_ALIAS` executable ownership closure (2026-07-13)

Surface closure: `DECL_TYPE_ALIAS` now has explicit ownership from grammar construction through AST lifecycle, generic parameter retention, semantic opaque/application handling, imported/re-exported context resolution, impl receiver specialization, typed-catch matching, and native identity. The existing surface matrix covers scalar/function/aggregate/pointer/reference/nullable/generic and multi-hop alias composition.

Boundary fixed in the contract: generic aliases are not eagerly flattened; they remain opaque until applied, then substitute in the defining module context.

Evidence: inventory, AST matrix, grammar contract, parser, function-type syntax 19/19, alias coverage 11/11, direct VM/native alias contracts, and sequential native pipeline all pass; pipeline count is 190/190.

Boundary: deeper alias diagnostics and unrelated loader cache/watch or iterator/aggregate ABI surfaces remain pending.

## Batch 354: primitive `TYPE_*` semantic and native ownership closure (2026-07-13)

Surface closure: `TYPE_VOID`, `TYPE_NULL`, `TYPE_BOOL`, `TYPE_INT`, `TYPE_FLOAT`, and `TYPE_STRING` now have explicit ownership from type-name resolution and semantic construction through compatibility/inference, type checking, IR conversion, and VM/native execution. The direct surface fixture combines annotations, null literal inference, and equality.

Boundary fixed in the contract: `TYPE_NULL` is literal-derived semantic state, while nullable annotations use the nullable type-expression surface; no unsupported `null` annotation was introduced.

Evidence: inventory, AST matrix, grammar contract, parser, direct primitive VM/native fixture, and sequential native pipeline all pass; pipeline count is 191/191.

Boundary: remaining aggregate, function, struct/interface, union, pointer/reference, dynamic, alias, and error-state type surfaces remain pending.

## Batch 355: `TYPE_ARRAY` semantic and native aggregate ownership closure (2026-07-13)

Surface closure: `TYPE_ARRAY` now has explicit ownership from array type parsing and fixed-size retention through element inference/compatibility, nested/nullable/heterogeneous/generic composition, indexing, iteration, and VM/native aggregate lowering. The direct fixture combines all primary array shape boundaries.

Boundary fixed in the contract: `[T; N]` fixed arrays and `[T]` dynamic arrays are different type shapes; generic and nested composition does not erase that distinction.

Evidence: inventory, AST matrix, grammar contract, parser, direct array VM/native fixture, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: remaining function, struct/interface, union, pointer/reference, dynamic, never/unknown/error/var, and alias type surfaces remain pending.

## Batch 356: `TYPE_FUNCTION` semantic and callable ABI ownership closure (2026-07-13)

Surface closure: `TYPE_FUNCTION` now has explicit ownership from function-type parsing and alias ASTs through semantic compatibility/inference, higher-order callbacks, lambda/closure transport, generic specialization, aggregate/comptime callable values, imported closure transport, and native lowering.

Boundary fixed in the contract: supported callable values remain typed callable entities across these surfaces; the legacy `std/fnTestLib.vj` missing native exports were fixed directly in Batch 531 rather than hidden by a fallback.

Evidence: inventory, AST matrix, grammar contract, parser, direct function/imported-closure VM/native fixtures, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: stdlib function-test-module export/linkage and remaining function/struct/interface/union/pointer/reference/dynamic/never/unknown/error/var/alias type surfaces remain pending.

## Batch 357: `TYPE_STRUCT` semantic and aggregate identity ownership closure (2026-07-13)

Surface closure: `TYPE_STRUCT` now has explicit ownership from semantic construction and field metadata through generic/applied substitution, field reads/writes, callable fields, `any` boxing/unboxing, cross-module/re-export transport, native descriptors, and typed exception matching. The direct contracts exercise local/generic structs and typed structs inside `[any]` arrays.

Boundary fixed in the contract: concrete struct descriptors and dynamic object values remain distinct, with only explicit `any` transport between them.

Evidence: inventory, AST matrix, grammar contract, parser, direct struct/[any] VM/native fixtures, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: interface, union, pointer/reference, dynamic-state, never/unknown/error/var, alias, and separate module-linker surfaces remain pending.

## Batch 358: `TYPE_INTERFACE` semantic compatibility ownership closure (2026-07-13)

Surface closure: `TYPE_INTERFACE` now has explicit ownership from interface type construction and generic/base inheritance through method/readonly-field compatibility, implementation constraints, and VM/native consumption. The direct surface contracts cover generic inherited interfaces and ordinary interface implementations.

Boundary fixed in the contract: type-level interface compatibility is separate from declaration AST ownership, and receivers remain explicit rather than implicit.

Evidence: inventory, AST matrix, grammar contract, parser, direct interface VM/native fixtures, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: union, pointer/reference, dynamic-state, never/unknown/error/var, alias, and separate module-linker surfaces remain pending.

## Batch 359: `TYPE_UNION` semantic composition and native type matching ownership closure (2026-07-13)

Surface closure: `TYPE_UNION` now has explicit ownership from union aliases and type expressions through nullable/generic composition, compatibility and inference, `any` transport, typed-catch matching, variant payload handling, and VM/native lowering. The existing union fixture combines alias, nullable, array, callback, and execution boundaries.

Boundary fixed in the contract: this stage does not claim named union type-pattern syntax or full exhaustiveness analysis; the current surface does not expose an `is` token or executable `typeof`/`instanceof` forms.

Evidence: inventory, AST matrix, grammar contract, parser, direct union VM/native fixture, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: pointer/reference, dynamic-state, never/unknown/error/var, alias diagnostics, named union patterns, and full exhaustiveness remain pending.

## Batch 360: `TYPE_POINTER` semantic composition and native signature transport ownership closure (2026-07-13)

Surface closure: `TYPE_POINTER` now has explicit ownership from pointee syntax through generic/nullable composition, alias substitution, compatibility/type checking, cross-module exported signatures, and VM/native transport. The exercised fixtures preserve pointer identity through local and imported generic type arguments.

Boundary fixed in the contract: pointer and reference remain separate type kinds; shared fixtures demonstrate composition only and do not close `TYPE_REFERENCE`.

Evidence: inventory, AST matrix, grammar contract, parser, direct pointer VM/native contracts, invalid pointer rejection, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: `TYPE_REFERENCE`, dynamic-state, never/unknown/error/var, alias diagnostics, and broader pointer dereference runtime semantics remain pending.

## Batch 361: `TYPE_REFERENCE` semantic composition and native signature transport ownership closure (2026-07-13)

Surface closure: `TYPE_REFERENCE` now has explicit ownership from reference AST/type syntax through pointee construction, generic/nullable composition, alias substitution, compatibility/type checking, cross-module signatures, and VM/native transport. Reference nodes remain distinct from pointer nodes in the AST.

Boundary fixed in the contract: value-level address-of and dereference operators are still reserved; closing the type-level reference surface does not claim runtime reference dereference behavior.

Evidence: inventory, AST matrix, grammar contract, parser, direct reference VM/native contracts, invalid reference/operator rejection, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: dynamic-state, never/unknown/error/var, alias diagnostics, and future value-level address-of/dereference semantics remain pending.

## Batch 362: `TYPE_ANY` dynamic boxing, aggregate transport, and native ABI ownership closure (2026-07-13)

Surface closure: `TYPE_ANY` now has explicit ownership from semantic dynamic values through tagged boxing/unboxing, primitive/struct/array/union/nullable/generic composition, closures, typed catches, cross-module aggregates, JSON clone/serialization, IR storage, and native/runtime transport. The direct matrix includes both local and imported aggregate mutation plus clone isolation.

Boundary fixed in the contract: this stage closes the exercised dynamic value and aggregate surfaces, not every possible dynamic ABI combination or the separate dynamic-state/error-state type kinds.

Evidence: inventory, AST matrix, grammar contract, parser, selected any-composition VM/native contracts, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: wider dynamic ABI combinations, dynamic-state, never/unknown/error/var, alias diagnostics, and unrelated linker surfaces remain pending.

## Batch 363: `TYPE_NEVER` public bottom type and non-returning control-flow closure (2026-07-13)

Surface closure: `TYPE_NEVER` now has explicit ownership from public name resolution through non-returning throw control flow, bottom compatibility, function type aliases/values, nullable expected returns, and VM/native execution.

Root cause fixed: the implementation previously created an internal never singleton and used it for inference/guards, but omitted public name resolution and the legacy compatibility path. No test-only or compatibility workaround was added.

Evidence: inventory, AST matrix, grammar contract, parser, `zig build`, direct never VM/native contract, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: path-sensitive exhaustiveness, richer loop/conditional non-return analysis, dynamic-state, unknown/error/var, and compile-time non-returning semantics remain pending.

## Batch 364: `TYPE_UNKNOWN` inference placeholder and refinement ownership closure (2026-07-13)

Surface closure: `TYPE_UNKNOWN` now has explicit ownership as an internal inference/refinement state from type construction through compatibility, unification, generic call inference, type guards, dynamic pattern binding, aggregate refinement, and IR fallback.

Boundary fixed in the contract: `unknown` is not a public VJ annotation. User-facing dynamic typing remains `any`; an explicit unknown annotation is rejected rather than silently downgraded or treated as a compatibility alias.

Evidence: inventory, AST matrix, grammar contract, parser, type unit suites 58/44/36/55, direct inference VM/native contracts, negative public-unknown rejection, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: dynamic-state, error/var types, broader inference diagnostics, and unresolved alias policy remain pending.

## Batch 365: `TYPE_ERROR` diagnostic sentinel and invalid-program rejection ownership closure (2026-07-13)

Surface closure: `TYPE_ERROR` now has explicit ownership as an internal diagnostic sentinel from parser recovery through semantic/type/inference propagation, compatibility rejection, IR rejection, and native boundary handling. Product invalid inputs remain non-zero failures.

Boundary fixed in the contract: `error` is not a user-facing type annotation and no error sentinel is allowed to become a successful runtime value.

Evidence: inventory, AST matrix, grammar contract, parser, unit suites 58/44/36/55 and 24/42, representative invalid fixtures, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: public error syntax, extended diagnostic ordering, dynamic-state, var, and unresolved alias diagnostics remain pending.

## Batch 366: `TYPE_VAR` generic lifecycle, unification, substitution, and constraint ownership closure (2026-07-13)

Surface closure: `TYPE_VAR` now has explicit ownership as an internal generic variable from creation through resolve/occurs-check, unification, substitution, constraints, semantic specialization, aggregate composition, and IR/native transport.

Boundary fixed in the contract: generic variables are not a public `var` annotation; unresolved variables and invalid constraint applications remain diagnostics.

Evidence: inventory, AST matrix, grammar contract, parser, type/inference/compatibility and generic semantic suites, direct generic VM/native contracts, invalid generic rejection, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: public var syntax, broader default-parameter type-variable inference, dynamic-state, alias diagnostics, and remaining generic ownership combinations remain pending.

## Batch 367: `TYPE_ALIAS` identity, applied substitution, cross-module ownership, and native identity closure (2026-07-13)

Surface closure: `TYPE_ALIAS` now has explicit ownership from alias identity and underlying resolution through generic/applied substitution, nullable/union/function/struct composition, constraints/defaults, cross-module and multi-hop re-export ownership, generic impl receivers, typed catches, and VM/native aggregate identity.

Boundary fixed in the contract: this type-level closure is distinct from `DECL_TYPE_ALIAS` AST ownership; applied aliases preserve defining-module identity and do not use wrapper compatibility aliases.

Evidence: inventory, AST matrix, grammar contract, parser, type/semantic/generic/alias suites, extended alias coverage 11/11, direct VM/native alias matrix, and sequential native pipeline all pass; pipeline count is 192/192.

Boundary: cyclic alias policy, alias diagnostics, broader default-parameter type-variable inference, and unrelated loader/cache surfaces remain pending.
## Batch 368 closure note (2026-07-13)

- [x] Native no-catch `finally` cleanup followed by rethrow: focused VM/native contract passed.
- [x] Nested `finally`/rethrow ordering and `finally` override: focused VM/native contract passed.
- [x] Return through `catch`/`finally` and typed-catch rethrow: focused VM/native contracts passed.
- [x] Full sequential native pipeline: `192/192` passed.
- [ ] Keep broader exception-control-flow ABI and remaining surface ownership entries open until independently covered.
## Batch 369 surface closure note (2026-07-13)

- [x] `generic_args` -> nested array/nullable/pointer/reference/function type arguments: executable positive contract passed in VM/native.
- [x] Invalid applied generic arity: semantic rejection passed through `vjc --check`.
- [x] Nullable `TYPE_VAR` equality with `null`: root semantic capability fix and regression coverage completed.
- [x] Full sequential native pipeline: `193/193` passed.
- [ ] Imported generic ownership, wider union/`any` composition, and remaining GRA-004 lifecycle rows remain open.
## Batch 370 surface closure note (2026-07-13)

- [x] `TOKEN_POWER` parser/semantic/IR/native ownership is explicit and executable.
- [x] Product coverage includes right association, numeric variants, array indexing, and ternary selection.
- [x] Reserved nullable-navigation/coalescing tokens and range tokens remain separate open surfaces.
## Batch 371 surface closure note (2026-07-13)

- [x] `TOKEN_QUESTION` executable ternary ownership is explicit.
- [x] Existing parser, semantic, VM/native, and operator-matrix evidence remains the contract owner.
- [x] `??`, `?:`, and `?.` remain reserved rather than being implicitly promoted.

## Batch 372 surface closure note (2026-07-13)

- [x] `TOKEN_DOT_DOT` and `TOKEN_DOT_DOT_EQ` now have explicit mixed ownership.
- [x] `for-in` exclusive/inclusive range execution is covered with literal,
  variable, and expression endpoints in the product path.
- [x] Standalone range expressions retain the stable reserved diagnostic;
  runtime range values remain a separate feature boundary.

## Batch 373 surface closure note (2026-07-13)

- [x] `TOKEN_QUESTION_DOT`, `TOKEN_QUESTION_QUESTION`, and
  `TOKEN_QUESTION_COLON` have explicit reserved ownership.
- [x] Combined parser shapes (`?.` with `??`/`?:`) and individual native
  rejection fixtures remain covered.
- [x] Nullable runtime values and operator semantics remain open rather than
  being inferred from parser acceptance.

## Batch 374 surface closure note (2026-07-13)

- [x] Array expression spread is explicitly outside the active syntax surface.
- [x] RD/LL(*) direct rejection and stable diagnostic are covered for mixed and
  spread-only array literals.
- [x] Pattern rest and variadic ellipsis remain separate supported contexts;
future array-value spread semantics remain open.

## Batch 375 surface closure note (2026-07-13)

- [x] Array formatter output preserves empty, nested, heterogeneous, and
  trailing-comma literal AST shapes.
- [x] Reparse and AST comparison pass through the formatter owner.
- [ ] Broader array ABI, equality, and runtime spread surfaces remain open.

## Batch 376 surface closure note (2026-07-13)

- [x] Public Express regressions no longer call private array/JSON/string/regex
  helpers directly.
- [x] Internal helper ownership remains restricted to owning implementation
  modules and is covered by semantic negative/positive tests.
- [ ] Broader public collection API and array ABI tasks remain independent.

## Batch 377 surface closure note (2026-07-13)

- [x] Canonical collection documentation names only active array operations:
  indexing, `len`, and `std.array` functions.
- [x] Dynamic object literals are no longer described as map/set type syntax.
- [ ] Higher-order collection operations and non-canonical tutorial examples
  remain separate open work.

## Batch 378 surface closure note (2026-07-13)

- [x] Tutorial and migration collection examples now use active array
  functions, indexing, `len`, and explicit loops.
- [x] Security membership examples now use the active `std.array.contains`
  function rather than an instance method.
- [x] Performance-guide `.map`/`.filter`/`.reduce`/`.lazy`/`.parallel` chains
  are explicitly pseudocode and are not counted as executable VJ capability.
- [ ] Higher-order collection runtime/API implementation remains open.

## Batch 379 surface closure note (2026-07-13)

- [x] Computed nullable paths now preserve grouped, unary, and pure binary
  index expressions through semantic guard extraction and lookup.
- [x] Non-equivalent computed indexes remain independently typed; a guard for
  `values[index + 1]` does not narrow `values[index]`.
- [x] Product and parser parity evidence is recorded with grammar, AST, and
  sequential native pipeline gates.
- [ ] Union-pattern narrowing and wider dynamic ABI combinations remain open.

## Batch 381 surface closure note (2026-07-13)

- [x] `DECL_IMPL` has direct canonical formatter coverage for generic
  interface/target declarations and parse-format-parse AST parity.
- [x] AST visualization includes `ImplDecl` and impl method traversal without
  unknown-node output.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 394 surface closure note (2026-07-13)

- [x] `STMT_FOR_IN` has direct canonical array iteration formatter coverage and
  AST round-trip evidence with `continue`.
- [x] Visualization names `ForInStmt` distinctly and traverses the loop body
  without unknown-node output.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 393 surface closure note (2026-07-13)

- [x] `STMT_TRY`, `STMT_THROW`, and `STMT_DEFER` have direct combined formatter
  coverage and AST round-trip evidence across catch/finally cleanup.
- [x] Visualization names and traverses the nested exception/defer statements
  without unknown-node output.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 392 surface closure note (2026-07-13)

- [x] `STMT_COMPTIME` has direct canonical block formatter retention and AST
  round-trip evidence.
- [x] Reserved/rejected semantics remain explicit; no executable capability was
  promoted by formatter coverage.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 391 surface closure note (2026-07-13)

- [x] `DECL_IMPORT` has direct canonical module-alias formatter coverage and
  AST round-trip evidence.
- [x] Historical shorthand is not used as an alias form; side-effect import
  ownership remains explicit.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 390 surface closure note (2026-07-13)

- [x] `DECL_EXPORT` has direct local export visualizer coverage and AST
  round-trip evidence.
- [x] Existing formatter coverage preserves declaration, named, and namespace
  re-export forms without unknown-node output.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 389 surface closure note (2026-07-13)

- [x] `DECL_TYPE_ALIAS` has direct canonical exported alias formatter coverage
  and AST round-trip evidence.
- [x] Visualization names a local alias as `TypeAliasDecl` without unknown-node
  output; generic/import/re-export product paths remain covered.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 388 surface closure note (2026-07-13)

- [x] `EXPR_MACRO_CALL` has direct canonical `@identity(2)` formatter coverage
  and AST round-trip evidence.
- [x] Existing `MacroCall` visualization and native expansion cover match,
  hygiene, comptime, and preprocessor composition without unknown nodes.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 387 surface closure note (2026-07-13)

- [x] `EXPR_SCOPE_ACCESS` has direct canonical qualified-access formatter
  coverage and AST round-trip evidence.
- [x] Existing `ScopeAccess` visualization traverses the nested module object
  without unknown-node output.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 386 surface closure note (2026-07-13)

- [x] `EXPR_INTERPOLATED` has direct canonical formatter coverage and AST
  round-trip evidence for nested arithmetic interpolation.
- [x] Existing `InterpolatedString` visualization traverses the embedded
  expression without unknown-node output.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 385 surface closure note (2026-07-13)

- [x] `EXPR_COMPTIME` has direct canonical expression formatter coverage and
  AST round-trip evidence.
- [x] Visualization names `ComptimeExpr` in the combined fixture while
  statement-level comptime remains explicitly reserved.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 384 surface closure note (2026-07-13)

- [x] `DECL_ENUM` has direct canonical generic enum formatter coverage and
  payload AST round-trip evidence.
- [x] Existing `EnumDecl` visualization traverses unit, tuple, and record
  payload variants without unknown-node output.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 383 surface closure note (2026-07-13)

- [x] `DECL_MODULE` has direct canonical `mod nested` formatter coverage and
  AST round-trip evidence.
- [x] Existing `ModuleDecl` visualization traverses nested declarations without
  unknown-node output.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 382 surface closure note (2026-07-13)

- [x] `DECL_MACRO` has direct canonical formatter coverage and AST round-trip
  evidence.
- [x] AST visualization names the macro declaration as `MacroDecl` in the
  combined macro/comptime fixture.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  GRA-042.

## Batch 380 surface closure note (2026-07-13)

- [x] `use` has an explicit `reserved` surface status with parser diagnostics;
  it is not an executable import or re-export form.
- [x] Local, visibility-prefixed, nested, RD, LL(*), and CLI/native negative
  cases preserve the same ownership boundary.
- [x] Canonical `import`/`export ... from` module forms remain unchanged.
- [ ] Union-pattern narrowing and wider dynamic ABI combinations remain open.

## Batch 395 surface closure note (2026-07-13)

- [x] `STMT_FOR` now has direct C-style formatter coverage for initialization,
  condition, increment, and body control flow.
- [x] AST visualization distinguishes `ForStmt`, and formatted output reparses
  with AST parity in the combined fixture.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 396 surface closure note (2026-07-13)

- [x] `STMT_BREAK` now has direct formatter coverage in a combined
  C-style `for`/`continue` fixture, with canonical `break;` output retained.
- [x] AST visualization distinguishes `BreakStmt`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 397 surface closure note (2026-07-13)

- [x] `STMT_EMPTY` now has direct standalone formatter coverage combined with
  `try`/`finally` and `defer`; canonical `;` output is retained.
- [x] AST visualization distinguishes `EmptyStmt`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 398 surface closure note (2026-07-13)

- [x] `STMT_DECL` now has direct formatter coverage for local declaration
  wrappers combined with loops, destructuring, comptime, and exception syntax.
- [x] AST visualization distinguishes `DeclStmt`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 399 surface closure note (2026-07-13)

- [x] `DECL_VARIABLE` now has direct formatter coverage for local variables
  combined with loops, comptime, destructuring, and exception syntax.
- [x] AST visualization distinguishes `VarDecl`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 400 surface closure note (2026-07-13)

- [x] `DECL_FUNCTION` now has direct formatter coverage for generic, typed,
  module, impl, and higher-order function declarations.
- [x] AST visualization distinguishes `FuncDecl`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 401 surface closure note (2026-07-13)

- [x] `DECL_STRUCT` now has direct formatter coverage for generic, nested,
  impl-associated declarations and struct-literal field access.
- [x] AST visualization distinguishes `StructDecl`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 402 surface closure note (2026-07-13)

- [x] `DECL_INTERFACE` now has direct formatter coverage for generic interface
  signatures and impl-consumer combinations.
- [x] AST visualization distinguishes `InterfaceDecl`, and formatted output
  reparses with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 403 surface closure note (2026-07-13)

- [x] `EXPR_LAMBDA` now has direct formatter coverage for expression-body arrow
  syntax combined with comptime, match, loops, and exceptions.
- [x] AST visualization distinguishes `LambdaExpr`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 404 surface closure note (2026-07-13)

- [x] `EXPR_TUPLE` now has direct formatter coverage for tuple construction
  combined with lambda, comptime, match, loops, and exceptions.
- [x] AST visualization distinguishes `TupleLit`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 405 surface closure note (2026-07-13)

- [x] `EXPR_OBJECT` now has direct formatter coverage for object construction
  combined with tuple, lambda, comptime, match, loops, and exceptions.
- [x] AST visualization distinguishes `ObjectLit`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 406 surface closure note (2026-07-13)

- [x] `EXPR_STRUCT` now has direct formatter coverage for typed struct construction
  combined with object, tuple, lambda, comptime, match, and control flow.
- [x] AST visualization distinguishes `StructLit`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 407 surface closure note (2026-07-13)

- [x] `EXPR_ARRAY` now has direct formatter coverage for array construction
  combined with object, struct, tuple, lambda, comptime, match, and loops.
- [x] AST visualization distinguishes `ArrayLit`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 408 surface closure note (2026-07-13)

- [x] `EXPR_CALL` now has direct formatter coverage for qualified calls combined
  with macro, generic, and higher-order callable syntax.
- [x] AST visualization distinguishes `CallExpr`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 409 surface closure note (2026-07-13)

- [x] `EXPR_INDEX` now has direct formatter coverage for array indexing combined
  with object, struct, tuple, lambda, and qualified calls.
- [x] AST visualization distinguishes `IndexExpr`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

## Batch 410 surface closure note (2026-07-13)

- [x] `EXPR_MEMBER` now has direct formatter coverage for typed struct field
  access combined with index, object, tuple, lambda, and qualified calls.
- [x] AST visualization distinguishes `MemberExpr`, and formatted output reparses
  with AST parity.
- [x] Stage evidence includes visualizer `29/29`, parser `98/98`, all grammar
  gates, AST matrix, and sequential native pipeline `196/196`.
- [ ] Remaining retained AST formatter/visualizer surfaces remain open under
  `GRA-042`.

### Batch 411: `EXPR_TERNARY`

- Status: closed for formatter and visualizer observability.
- Direct coverage now includes `TernaryExpr` in the extended AST tree and canonical ternary output in formatter roundtrip tests.
- Remaining work continues under `GRA-042`.

### Batch 412: `EXPR_ASSIGNMENT` / `EXPR_DESTRUCT_ASSIGN`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers member assignment, indexed compound assignment, and array destructuring assignment with AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 413: `DECL_DESTRUCTURE`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers array, nested tuple/array, and struct alias declaration patterns with AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 414: `STMT_EXPRESSION`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers the statement wrapper around member/index assignment-family expressions with AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 415: `STMT_BLOCK`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers a nested lexical block with declaration and assignment contents and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 416: `STMT_IF`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers nested `if`/`else` control flow with member/index assignment branch bodies and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 417: `STMT_WHILE`

- Status: closed for formatter and visualizer observability; redundant parser-owned grouping emission fixed.
- Direct evidence now covers indexed while conditions, compound assignment, `break`, and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 418: `STMT_RETURN`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers conditional ternary return, ordinary return, and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 419: `STMT_CONTINUE`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers canonical continue output across C-style, for-in, and while loops with AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 420: `EXPR_MATCH`

- Status: closed for direct formatter evidence and existing visualizer coverage.
- Direct evidence now covers scalar/typed-struct scrutinees, struct-pattern arms, OR arms, and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 421: `EXPR_GROUPING`

- Status: closed for direct formatter evidence and existing visualizer coverage.
- Direct evidence now covers precedence-preserving grouping and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 422: `EXPR_UNARY`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers unary negation, logical not, index/member operands, grouping, and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 423: `EXPR_BINARY`

- Status: closed for direct formatter evidence and existing operator matrix coverage.
- Direct evidence now covers nested precedence, index/member operands, grouping, and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 424: `EXPR_NULL`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers `NullLit`, canonical null output, and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 425: `EXPR_BOOL`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers `BoolLit`, canonical true/false output, and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 426: `EXPR_INTEGER`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers `IntegerLit`, canonical integer output, and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 427: `EXPR_FLOAT`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers `FloatLit`, canonical float output, and AST roundtrip parity.
- Remaining work continues under `GRA-042`.

### Batch 428: `EXPR_STRING`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers `StringLit`, canonical string output, and AST roundtrip parity separate from interpolation.
- Remaining work continues under `GRA-042`.

### Batch 429: `EXPR_IDENTIFIER`

- Status: closed for formatter and visualizer observability.
- Direct evidence now covers `Identifier`, canonical identifier output, and AST roundtrip parity separate from member/scope access.
- Remaining work continues under `GRA-042`.

### Batch 430: qualified import path

- Status: closed for the formatter boundary of unquoted qualified module-alias paths.
- Direct evidence covers `std.math` canonical quoted output and AST path parity.
- Remaining import path and ASI combinations remain audit-required.

### Batch 431: multiline named import

- Status: closed for multiline named-list formatter normalization.
- Direct evidence covers alias, qualified path, canonical quoted output, and AST parity.
- Remaining import path and ASI combinations remain audit-required.

### Batch 432: multiline module alias

- Status: closed for canonical module-alias multiline formatter normalization.
- Direct evidence covers `from` newline, qualified path, canonical quoted output, and AST parity.
- Remaining import path and ASI combinations remain audit-required.

### Batch 433: side-effect import

- Status: closed for side-effect import formatter observability.
- Direct evidence covers quoted path retention, no binding, and AST parity.
- Remaining import path and ASI combinations remain audit-required.

### Batch 434: quoted relative import path

- Status: closed for named-import formatter path retention.
- Direct evidence covers quoted relative separators, specifier identity, and AST parity.
- Remaining import path and ASI combinations remain audit-required.

### Batch 435: legacy bare-qualified import

- Status: closed for compatibility parsing and formatter normalization.
- Direct evidence covers side-effect classification and canonical quoted output.
- The form remains legacy; other import path and ASI combinations remain audit-required.

### Batch 442: qualified side-effect newline terminator

- Status: closed for RD/LL(*) and formatter compatibility coverage.
- Direct evidence covers omitted semicolon, newline terminator, side-effect classification, and path retention.
- Other import path and ASI combinations remain audit-required.

### Batch 444: quoted relative side-effect newline terminator

- Status: closed for RD/LL(*) and formatter compatibility coverage.
- Direct evidence covers quoted relative separators, omitted semicolon, newline terminator, and side-effect classification.
- Other import path and ASI combinations remain audit-required.

### Batch 443: quoted qualified side-effect newline terminator

- Status: closed for RD/LL(*) and formatter compatibility coverage.
- Direct evidence covers quoted qualified path, omitted semicolon, newline terminator, and side-effect classification.
- Other import path and ASI combinations remain audit-required.

### Batch 441: dotted alias before-as newline

- Status: closed for RD/LL(*) ASI and formatter compatibility coverage.
- Direct evidence covers newline-before-`as`, dotted path retention, alias ownership, and canonical namespace output.
- The form remains legacy; other import path and ASI combinations remain audit-required.

### Batch 440: legacy dotted selective import

- Status: closed for parser and formatter compatibility coverage.
- Direct evidence covers dotted path selection, multiline specifiers, alias retention, and canonical named-import output.
- The form remains legacy; other import path and ASI combinations remain audit-required.

### Batch 436: legacy namespace import ASI

- Status: closed for formatter/visualizer compatibility coverage.
- Direct evidence covers `*`, `as`, and `from` split across lines, canonical quoted output, and namespace-import AST parity.
- The form remains legacy; other import path and ASI combinations remain audit-required.

### Batch 437: multiline relative module alias

- Status: closed for RD/LL(*) and formatter matrix coverage.
- Direct evidence covers a newline before `from`, quoted relative separators, module-alias AST identity, and canonical output.
- Other import path and ASI combinations remain audit-required.

### Batch 438: multiline named relative import

- Status: closed for RD/LL(*) and formatter matrix coverage.
- Direct evidence covers multiline specifiers, alias retention, quoted relative separators, and canonical named-import output.
- Other import path and ASI combinations remain audit-required.

### Batch 439: legacy dotted namespace alias

- Status: closed for parser and formatter compatibility coverage.
- Direct evidence covers dotted path retention, explicit alias ownership, and canonical namespace-import output.
- The form remains legacy; other import path and ASI combinations remain audit-required.
### Batch 445: quoted side-effect import split after keyword

- Closed the `import` + newline + quoted relative path surface boundary.
- Kept the remaining import path/ASI combinations explicitly audit-required.
### Batch 446: named import separator composition

- Closed the combined newline boundary across `import`, named specifiers, `from`, and relative module path.
### Batch 447: module-alias separator composition

- Closed the combined newline boundary across module-alias syntax and a quoted relative path.
### Batch 448: namespace separator composition

- Closed the combined newline boundary across canonical namespace-import syntax and a relative module path.
### Batch 449: named re-export separator composition

- Closed the combined newline boundary across canonical named re-export syntax.
### Batch 450: namespace re-export separator composition

- Closed the combined newline boundary across canonical namespace re-export syntax.
### Batch 451: export-all separator composition

- Closed the combined newline boundary across canonical export-all re-export syntax.
### Batch 452: named re-export list composition

- Closed the multi-specifier, alias, comma, and trailing-comma composition boundary.
### Batch 453: generic parameter/argument composition

- Closed the direct grammar surface for split generic lists with nested applied types and trailing commas.
### Batch 454: cross-parser generic composition

- Closed the RD/LL(*)/Hybrid parity gap for split generic parameter and applied-argument payloads.
### Batch 455: corrected generic list boundary

- Closed the mismatch between direct generic-rule tests and the actual trailing-comma rejection contract.
- Closed the LL(*) newline boundary between export names and aliases.
### Batch 456: generic default composition

- Closed the cross-parser evidence gap for combined generic type and value defaults.
### Batch 457: explicit generic-call composition

- Closed the cross-parser evidence gap for split explicit generic-call type arguments.
### Batch 458: nested explicit generic-call composition

- Closed the cross-parser evidence gap for nested applied type arguments and consecutive generic closers.
### Batch 459: generic receiver/method-call composition

- Closed the cross-parser evidence gap for generic receiver and method-local generic argument composition.
### Batch 460: split generic impl method-call composition

- Closed the cross-parser newline composition boundary for generic impl method calls.
- RD/LL(*)/Hybrid parity passed for the combined receiver/member, method, generic-argument, and call-argument boundary.
- Remaining generic lifecycle and cross-feature boundaries stay open.

### Batch 461: generic trait impl target composition

- Added cross-parser coverage for split generic impl parameters, trait target, receiver target, and explicit method call.
- RD/LL(*)/Hybrid parity passed for the combined impl-target and method-call boundary.

### Batch 462: nested generic method-call composition

- Added coverage for nested applied method type arguments, consecutive generic closers, and a struct-literal call payload.
- RD/LL(*)/Hybrid parity passed for the nested generic method-call boundary.

### Batch 463: nullable/function-type generic method composition

- Added coverage for nullable applied impl targets and `fn(int) -> int` explicit method type arguments.
- RD/LL(*)/Hybrid parity passed for the nullable/function-type generic method boundary.

### Batch 464: union generic method composition

- Added coverage for union-applied impl targets and explicit union method type arguments.
- RD/LL(*)/Hybrid parity passed for the union generic method boundary.

### Batch 465: array generic method composition

- Added coverage for array-applied impl targets, explicit array method type arguments, and array call payloads.
- Fixed the LL(*) array type owner to accept newline-separated `[T]` closure; RD/LL(*)/Hybrid parity passed.

### Batch 466: fixed-array generic method composition

- Added coverage for `[T; 2]` applied impl targets, `[int; 2]` explicit method type arguments, and fixed-array call payloads.
- Fixed generic-call lookahead semicolon handling inside fixed-array type arguments; RD/LL(*)/Hybrid parity passed.

### Batch 467: nested fixed-array generic method composition

- Added coverage for `[[T; 2]; 2]` applied impl targets, nested explicit fixed-array method arguments, and nested array payloads.
- RD/LL(*)/Hybrid parity passed for the nested fixed-array generic method boundary.

### Batch 468: nullable fixed-array generic method composition

- Added coverage for `[T; 2]?` applied impl targets, nullable fixed-array method arguments, and a null call payload.
- RD/LL(*)/Hybrid parity passed for the nullable fixed-array generic method boundary.

### Batch 469: union nullable fixed-array generic method composition

- Added coverage for union-element fixed arrays with nullable suffixes in impl targets and explicit method arguments.
- RD/LL(*)/Hybrid parity passed for the union nullable fixed-array generic method boundary.

## Surface todo reconciliation: Batch 472 baseline (2026-07-13)

- Completed independent-task baseline: **472**.
- This document currently records explicit surface entries through Batch 469.
- Surface rows may represent shared parent gaps or multiple views of one contract boundary; their unchecked count is not the remaining independent-task count.
- Each remaining surface gap still requires an owning implementation/test/documentation decision before it can be closed.

### Batch 470: generic declaration-extension receiver composition

- Added the combined surface case for nested module visibility, generic declaration metadata, and `this` receiver ownership.
- RD/LL(*)/Hybrid parity is required before this surface boundary is considered closed.
- Verification: LL(*) parser `128 total, 256 passed, 0 failed`; RD/LL(*)/Hybrid `37 total, 72 passed, 0 failed`; parser `98 passed, 0 failed`; grammar contract `121 tokens, 83 rules`; syntax inventory `285 rows`; AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.

### Batch 471: guarded array-rest pattern formatter composition

- Added the `PATTERN_ARRAY` plus `PATTERN_GUARD` formatter/visualizer boundary with a fallback match arm.
- The surface uses the existing canonical syntax and preserves AST roundtrip parity.
- Verification: visualizer `29/29`; parser, grammar, syntax inventory, AST matrix, and sequential native pipeline `196/196` all passed.

### Batch 479: identifier and wildcard pattern formatter composition

- Added direct `PATTERN_IDENTIFIER` and `PATTERN_WILDCARD` formatter/visualizer coverage.
- The existing canonical match syntax preserves AST roundtrip parity.
- Verification: visualizer `29/29`; parser, grammar, syntax inventory, AST matrix, and sequential native pipeline `196/196` all passed.

### Batch 478: string literal pattern formatter composition

- Added the `PATTERN_LITERAL` formatter and visualizer boundary with a string arm and fallback.
- The canonical string-pattern syntax preserves AST roundtrip parity alongside expression literals.
- Verification: visualizer `29/29`; parser, grammar, syntax inventory, AST matrix, and sequential native pipeline `196/196` all passed.

### Batch 477: exact array pattern formatter composition

- Added the `PATTERN_ARRAY` formatter and visualizer boundary with an exact array arm and fallback.
- The canonical array-pattern syntax preserves AST roundtrip parity alongside the existing rest/guard form.
- Verification: visualizer `29/29`; parser, grammar, syntax inventory, AST matrix, and sequential native pipeline `196/196` all passed.

### Batch 476: tuple pattern formatter composition

- Added the `PATTERN_TUPLE` formatter and visualizer boundary with a literal tuple arm and fallback.
- The canonical tuple-pattern syntax preserves AST roundtrip parity.
- Verification: visualizer `29/29`; parser, grammar, syntax inventory, AST matrix, and sequential native pipeline `196/196` all passed.

### Batch 475: typed struct pattern formatter composition

- Added the `PATTERN_STRUCT` formatter and visualizer boundary with literal fields and a fallback arm.
- The canonical struct-pattern syntax preserves AST roundtrip parity and existing rest/alias behavior.
- Verification: visualizer `29/29`; parser, grammar, syntax inventory, AST matrix, and sequential native pipeline `196/196` all passed.

### Batch 474: inclusive range pattern formatter composition

- Added the `PATTERN_RANGE` formatter and visualizer boundary with explicit inclusive bounds and fallback arm.
- The canonical pattern syntax preserves AST roundtrip parity and remains distinct from range expressions.
- Verification: visualizer `29/29`; parser, grammar, syntax inventory, AST matrix, and sequential native pipeline `196/196` all passed.

### Batch 473: enum variant pattern formatter composition

- Added the `PATTERN_VARIANT` payload/unit-variant formatter and visualizer boundary with explicit fallback ordering.
- The existing canonical enum pattern syntax preserves AST roundtrip parity.
- Verification: visualizer `29/29`; parser, grammar, syntax inventory, AST matrix, and sequential native pipeline `196/196` all passed.

### Batch 472: composite array-pattern OR formatter composition

- Added the `PATTERN_OR` plus nested `PATTERN_ARRAY` formatter/visualizer boundary with a fallback arm.
- The existing canonical syntax preserves AST roundtrip parity.
- Verification: visualizer `29/29`; parser, grammar, syntax inventory, AST matrix, and sequential native pipeline `196/196` all passed.
### Batch 480: formatter/visualizer case ownership gate (2026-07-13)

- [x] Require each expression, statement, declaration, and pattern matrix kind to have formatter and visualizer `case` ownership.
- [x] Wire the check into the standalone and aggregate Zig test paths.
- [x] Verify `81` classified kinds, `13` pass owners, and `8` case owners.
- [x] AST lifecycle exhaustiveness is closed by `VJLANG-GRAMMAR-043`.
### Batch 481: AST type-expression formatter ownership (2026-07-13)

- [x] Register the real `ASTTypeExprKind` enum in the source-driven matrix.
- [x] Require formatter `case` ownership for all ten `AST_TYPE_*` kinds.
- [x] Verify `91` classified kinds, `13` pass owners, and `9` case owners.
- [ ] Continue semantic `TypeKind` and downstream lifecycle audits independently.
### VJLANG-GRAMMAR-003 progress: executable graph evidence (2026-07-13)

- [x] Bind `RULE_PROGRAM` graph reachability evidence into the grammar contract checker.
- [x] Require runtime assertions for invalid references, empty rules/alternatives, and unowned alternatives.
- [x] Verify `zig build test-vj-grammar-contract` with `13` runtime tests and `26` passed assertions.
- [ ] Continue the remaining authoritative-source, child-preservation, and documentation-drift checks.
### VJLANG-GRAMMAR-003 progress: source-authority roles (2026-07-13)

- [x] Mark the design EBNF as checked reference material rather than executable grammar source.
- [x] Mark the language reference as user-facing documentation rather than a second grammar implementation.
- [x] Add and pass the source-authority declaration gate through `test-vj-grammar-contract`.
- [ ] Continue duplicate/stale rule-content and child-preservation/action-fidelity checks.
### VJLANG-GRAMMAR-003 progress: child-preservation action evidence (2026-07-13)

- [x] Bind generic payload, applied alias, enum payload, missing-type, and trait/impl action regressions to the grammar contract target.
- [x] Verify LL(*) parser `128/256` and runtime grammar `13/26` with zero failures.
- [ ] Continue duplicate/stale rule-content and documentation-only implementation-drift checks.
### VJLANG-GRAMMAR-003 progress: duplicate rule definitions (2026-07-13)

- [x] Remove duplicate `visibility`, `type_list`, and `type_param` EBNF definitions.
- [x] Split module, type, and pattern qualified-name productions and register their executable-rule mapping.
- [x] Fail the grammar contract on duplicate EBNF LHS definitions.
- [ ] Continue stale extra reference productions and documentation-only implementation-drift checks.
### VJLANG-GRAMMAR-003 progress: stale extra productions (2026-07-13)

- [x] Remove `type_params` and use executable `generic_params` consistently.
- [x] Remove the non-executable `for_range` production and retain range expressions under `for_in`.
- [x] Add stale-symbol regression guards and run the full 003 contract target.
- [ ] Continue reviewing remaining reference fragments for implementation drift.
## VJLANG-GRAMMAR-003 progress: visibility path

- [x] Replace the undefined `visibility_scope -> path` reference with an explicit `visibility_path` production.
- [x] Align the EBNF with the parser/test form `pub(in crate::utils)`.
- [x] Add a contract-checker regression guard.
- Verification passed through `zig build test-vj-grammar-contract`.
- [ ] Continue remaining documentation surface gaps in task order.
## VJLANG-GRAMMAR-003 progress: reverse EBNF reference gate

- [x] Check that every EBNF nonterminal used on a production right-hand side has a corresponding definition.
- [x] Ignore comments and literal/special-terminal text during reference extraction.
- [x] Verify the complete grammar contract target.
- [ ] Continue the remaining documentation/source-authority drift checks in task order.
## VJLANG-GRAMMAR-003 progress: duplicate internal productions

- [x] Remove `match_stmt` from the surface EBNF and retain an explicit implementation-to-surface alias.
- [x] Remove the duplicate `call_expr` production from the EBNF.
- [x] Add regression guards for both removed symbols.
- [x] Verify parser and grammar contract coverage.
- [ ] Continue the remaining source-authority drift checks in task order.
## VJLANG-GRAMMAR-003 progress: orphan production gate

- [x] Classify intentional EBNF root/reference-only symbols.
- [x] Reject unreferenced non-reference productions.
- [x] Exercise undefined, referenced, and orphan synthetic cases.
- [x] Verify the parser and grammar contract target.
- [ ] Continue the remaining source-authority drift checks in task order.

## VJLANG-GRAMMAR-003 completion

- [x] Complete source-authority and documentation-drift review, including generated example inventory refresh.
- [x] Verify `python3 scripts/checks/language/check_vj_doc_examples.py` and `zig build test-vj-grammar-contract`.
- [x] Close this task before advancing to the next ordered language-contract task.

## VJLANG-GRAMMAR-TASK-001 completion

- [x] Remove reserved keywords from the callable builtin documentation surface.
- [x] Keep parser diagnostics and native negative coverage as the executable contract.
- [x] Synchronize all three public grammar/reference documents.

## VJLANG-GRAMMAR-TASK-002 completion

- [x] Define separate object, typed-struct, and tuple literal contracts.
- [x] Record nested and adjacent syntax boundary evidence.
- [x] Keep JSON conversion and cross-module aggregate ownership outside the surface-grammar claim.

## VJLANG-GRAMMAR-TASK-003 completion

- [x] Close the targeted rule-status and documentation mapping gap.
- [x] Record explicit executable owners and regression evidence for generic, trait/impl, and try/throw rules.
- [x] Verify the generated inventory reports `285` explicit rows.

## VJLANG-GRAMMAR-TASK-004 completion

- [x] Establish canonical named, module-alias, and side-effect import forms.
- [x] Keep legacy namespace-star and bare qualified forms out of new API/example guidance.
- [x] Verify documentation and parser canonical-import evidence.

## VJLANG-GRAMMAR-TASK-005 completion

- [x] Replace the stale container example.
- [x] Normalize active VJ code fences to canonical array type syntax.
- [x] Add the active-documentation deprecated-container syntax gate.

## VJLANG-GRAMMAR-TASK-006 completion

- [x] Close the grouping/tuple/array syntax ambiguity documentation gap.
- [x] Add positive and negative examples with explicit executable/reserved boundary wording.
- [x] Keep implementation verification attached to RD/LL(*) parity and literal product fixtures.

## VJLANG-GRAMMAR-TASK-007 completion

- [x] Align reserved, implemented, and planned labels for the targeted keywords.
- [x] Align the `use` rejection explanation across public grammar/reference docs.
- [x] Preserve parser/downstream ownership boundaries for `macro` and `operator`.

## VJLANG-GRAMMAR-TASK-008 completion

- [x] Require explicit AST/type enum rows and pass ownership.
- [x] Require case ownership for formatter/visualizer switch surfaces.
- [x] Keep broader semantic/IR/VM/native lifecycle gaps independently tracked.

## VJLANG-GRAMMAR-TASK-009 completion

- [x] Refresh the generated example inventory.
- [x] Preserve executable versus pseudocode classification.
- [x] Verify the inventory gate on the current documentation tree.

## VJLANG-GRAMMAR-004 completion

- [x] Keyword/token reality is closed for the current surface: implemented keywords have lexer/parser owners and future-reserved words are explicitly non-executable.
- [x] Evidence: `zig build test-lexer` and `zig build test-parser` (98/98).

## VJLANG-GRAMMAR-015 completion

- [x] Public array API and generic return contracts match `stdlib/std/array.vj` and API reference declarations.
- [x] Executable documentation cannot claim unsupported collection instance methods; future examples must be explicit pseudocode.
- [x] VM/native and native-pipeline evidence passed.

## Batch 381: typed string-return closure ABI evidence (2026-07-13)

- Added `tests/misc/testNativeClosureStringReturnContract.vj` for a returned closure with typed string input/output.
- VM and native execution passed; the native pipeline completed `213/213`.
- The active contract explicitly keeps pointer return outside the executable surface while pointer operators remain reserved/rejected; no fake pointer fixture or compatibility syntax was added.
- GAP-033 remains open for generic dispatcher breadth, closure environment reclamation, cross-module closure transport/serialization, and wider composed type matrices.

## Batch 382: cross-module dynamic closure pipeline evidence (2026-07-13)

- [x] Register the cross-module dynamic callable fixture in the native pipeline.
- [x] Verify direct/object/array/nested imported closure retrieval and calls on VM/native paths.
- [x] Verify native pipeline `214/214` with `native_pipeline_runs_cross_module_dynamic_callable_contract`.
- [ ] Keep serialized closure transport, callable clone/serialization, multi-arity transport, callable parameters, and closure lifecycle reclamation open.

## Batch 383: closure serialization rejection and callable identity (2026-07-13)

- [x] Local and imported closure serialization attempts are rejected with the stable empty-string result.
- [x] Closure-containing object/array and nested dynamic payload serialization attempts are rejected without destroying callable identity.
- [x] Native `any` boxing preserves callable tags and does not misclassify registered dynamic handles; VM/native pipeline `215/215` passed.
- [ ] Portable closure serialization, callable clone semantics, wider callable ABI, and per-closure lifecycle reclamation remain open.

## Batch 384: cross-module multi-arity callable pipeline evidence (2026-07-13)

- [x] Seven-argument fixed callable transport is registered and verified.
- [x] Nine-argument fixed callable transport, including one captured closure, is registered and verified.
- [x] Variadic-tail and heterogeneous fixed ABI callable transport are registered and verified.
- [x] VM fixtures and native pipeline `219/219` pass.
- [ ] Wider dispatcher signatures, callable clone/serialization, callable parameter expansion, and per-closure lifecycle reclamation remain open.

## Batch 385: cross-module callable parameter pipeline evidence (2026-07-13)

- [x] Add a cross-module typed callable-parameter fixture with a captured closure.
- [x] Add the corresponding cross-module dynamic `any` callable-parameter path.
- [x] Verify VM execution and native pipeline `220/220`.
- [ ] Wider callable-parameter arity/aggregate/variadic expansion, clone/serialization, and per-closure lifecycle reclamation remain open.

## Batch 386: generic packed closure-call ABI for callable parameters (2026-07-13)

- [x] Add seven-argument typed callable-parameter coverage across a module boundary.
- [x] Add heterogeneous typed and variadic callable-parameter coverage across the same boundary.
- [x] Replace the native six-slot closure-call fallthrough with packed argument storage and verify VM/native execution; native pipeline `221/221` passes.
- [ ] Callable parameters beyond the covered packed arity/type matrix, callable clone/serialization, and per-closure lifecycle reclamation remain open.

## Batch 387: callable clone rejection and identity preservation (2026-07-13)

- [x] Add clone-boundary coverage for local/imported closures and closure-containing object/array values.
- [x] Define unsupported callable clone results as `null` while preserving source callable identity.
- [x] Verify VM/native execution and native pipeline `222/222`.
- [ ] Portable closure serialization, clone semantics beyond rejection, and per-closure lifecycle reclamation remain open.

## Batch 388: seven-argument heterogeneous callable ABI (2026-07-13)

- [x] Cover a seven-argument cross-module typed callback with integer, float, string, and boolean parameters.
- [x] Extend native callable metadata encoding and mixed-category dispatch through the seventh parameter.
- [x] Verify VM/native execution; native pipeline `222/222` remains green.
- [ ] Other callable type permutations beyond the covered dispatch matrix and per-closure lifecycle reclamation remain open.

## Batch 389: seven-argument floating-point callable ABI (2026-07-13)

- [x] Cover a seven-`float` cross-module typed callback with a `float` return.
- [x] Add native double argument conversion and bit-preserving double return handling.
- [x] Verify VM/native execution; native pipeline `222/222` remains green.
- [ ] Other callable type permutations beyond the covered dispatch matrix and per-closure lifecycle reclamation remain open.

## Batch 390: captured seven-argument heterogeneous callable ABI (2026-07-13)

- [x] Cover a captured seven-argument cross-module typed callback.
- [x] Preserve one capture slot before the seven mixed callback arguments in native dispatch.
- [x] Verify VM/native execution; native pipeline `222/222` remains green.
- [ ] Other callable type permutations beyond the covered dispatch matrix and per-closure lifecycle reclamation remain open.

## Batch 391: captured seven-argument floating-point callable ABI (2026-07-13)

- [x] Cover a captured seven-`float` cross-module typed callback with a `float` return.
- [x] Preserve the capture-first eight-argument all-floating-point ABI in native dispatch.
- [x] Verify VM execution and the direct native fixture build/run.
- [ ] Complete the full native-pipeline aggregate verification.
- [ ] Other callable type permutations beyond the covered dispatch matrix and per-closure lifecycle reclamation remain open.

## Batch 393: GRA-004 generic type diagnostic parity (2026-07-13)

- [x] Require identical first diagnostics across RD, LL(*), and Hybrid for empty, trailing-comma, and unclosed generic arguments.
- [x] Require identical diagnostics for missing pointer pointees and prefix-nullable types.
- [x] Verify parser 98/98 and LL(*)/RD/Hybrid parity 38 total, 74 passed, 0 failed.
- [ ] Continue GRA-004 semantic substitution, imported ownership, IR/VM/native lifecycle, and broader negative diagnostics.

## Batch 394: GRA-004 applied generic arity diagnostics (2026-07-13)

- [x] Validate generic arity in the applied-type semantic owner.
- [x] Keep the expected/actual arity diagnostic stable and deduplicated.
- [x] Register the native pipeline negative fixture for invalid generic arity.
- [x] Verify zig build, semantic suites, and direct product rejection.
- [ ] Continue GRA-004 imported ownership, defaults/constraints, IR/VM/native lifecycle, and broader negative diagnostics.

## Batch 395: GRA-004 imported applied generic arity diagnostics (2026-07-13)

- [x] Cover an imported `TypeBox<T>` with an invalid two-argument application.
- [x] Preserve the semantic owner diagnostic across the imported type-resolution boundary.
- [x] Register the imported invalid-arity product negative contract.
- [x] Verify `zig build` and direct product rejection; leave the full native-pipeline aggregate pending because no terminal summary was emitted.
- [ ] Continue GRA-004 defaults/constraints, IR/VM/native lifecycle, and broader cross-module negative diagnostics.

## Batch 396: GRA-004 generic type-alias defaults and constraints (2026-07-13)

- [x] Cover partial application of a constrained alias with a defaulted trailing parameter.
- [x] Preserve declaration-time rejection for an invalid alias default constraint.
- [x] Register positive and negative alias-default product contracts.
- [x] Verify VM, native object generation, direct semantic rejection, `zig build`, and grammar contract checks.
- [ ] Continue GRA-004 generic interface defaults, closure/comptime and union/any composition, IR/VM/native lifecycle, and broader cross-module negative diagnostics.

## Batch 397: GRA-004 generic interface defaults and constraints (2026-07-13)

- [x] Retain interface generic parameter constraints/defaults in the semantic type owner.
- [x] Support partial generic-interface application with trailing defaults and applied constraint checks.
- [x] Add positive/negative interface-default product contracts and native pipeline registrations.
- [x] Verify VM, native object generation, direct semantic rejection, `zig build`, and grammar contract checks.
- [ ] Continue GRA-004 imported interface defaults, union/any constraints, closure/comptime combinations, and downstream lifecycle matrices.

## Batch 398: GRA-004 imported generic interface defaults (2026-07-13)

- [x] Preserve imported interface type ownership from the defining module.
- [x] Support named-import partial application with interface defaults and constraints.
- [x] Add positive/negative imported interface product contracts and native registrations.
- [x] Verify VM, native object generation, direct imported rejection, `zig build`, and grammar contract checks.
- [ ] Continue GRA-004 namespace/re-exported defaults, union/any constraints, closure/comptime combinations, and downstream lifecycle matrices.

## Batch 482: GRA-004 namespace/re-exported generic interface defaults (2026-07-13)

This batch advances the supporting GRA-004 lifecycle audit without changing the
authoritative VJLANG-GRAMMAR-* task statuses.

- Added named re-export and namespace module-alias fixtures for the generic
  ImportedContract<T: Comparable = int, U = string> interface.
- Added a re-exported invalid-default fixture and verified that the semantic
  owner reports the precise NonPrimitive constraint diagnostic.
- Verified both positive fixtures through VM execution and native object
  generation, the negative fixture through direct semantic rejection, zig
  build, and the grammar contract checker. The full native-pipeline aggregate
  was not run in this slice.
- This closes the namespace/re-exported generic-interface default ownership
  slice only. GRA-004 remains open for union/any constraint composition,
  closure/comptime combinations, and downstream lifecycle matrices.

## Batch 483: GRA-004 union/any generic-interface constraints (2026-07-13)

This batch advances the supporting GRA-004 lifecycle audit without changing the
authoritative VJLANG-GRAMMAR-* task statuses.

- Added a generic interface whose default parameter is constrained by
  Comparable | Hashable | any, covering union composition and the unconstrained
  any member.
- Verified the valid default and explicit interface application through VM
  execution and native object generation.
- Verified that an invalid bool default is rejected during semantic analysis
  with the precise combined constraint diagnostic. The full native-pipeline
  aggregate was not run in this slice.
- This closes the exercised union/any generic-interface constraint slice only.
  GRA-004 remains open for nullable composition, closure/comptime combinations,
  and downstream lifecycle matrices.

## Batch 484: GRA-004 nullable generic-interface constraints (2026-07-13)

This batch advances the supporting GRA-004 lifecycle audit without changing the
authoritative VJLANG-GRAMMAR-* task statuses.

- Fixed the root constraint-solver gap in src/semantic/type.cpp: nullable
  bounds are compared after removing only the nullable modifier from local type
  copies, while a non-nullable bound explicitly rejects nullable arguments.
- Primitive constraints now compare resolved primitive kinds instead of pointer
  identity, which keeps the nullable-copy path stable.
- Added positive coverage for T: int? with both int and int? applications,
  plus negative coverage for bool defaults and int? defaults under T: int.
- Verified VM execution, native object generation, all direct semantic
  rejections, zig build, and the grammar contract checker. The full
  native-pipeline aggregate was not run in this slice.
- This closes the exercised nullable generic-interface constraint slice only.
  GRA-004 remains open for closure/comptime combinations and downstream
  lifecycle matrices.

## Batch 485: GRA-004 comptime constrained generic closure calls (2026-07-13)

This batch advances the supporting GRA-004 lifecycle audit without changing the
authoritative VJLANG-GRAMMAR-* task statuses.

- Fixed the root semantic gap in src/semantic/type_checker.cpp: EXPR_COMPTIME
  now type-checks its source expression before comptime evaluation and
  materialization, so generic call constraints are not bypassed.
- Added a valid constrained generic closure factory with a default type
  argument, explicit string specialization, closure capture, and comptime
  materialization.
- Added a negative comptime call with bool against a Comparable constraint; it
  now produces one precise generic-constraint diagnostic.
- Verified VM execution, native object generation, direct semantic rejection,
  zig build, and the grammar contract checker. The full native-pipeline
  aggregate was not run in this slice.
- This closes the exercised comptime/generic-closure constraint slice only.
  GRA-004 remains open for broader closure combinations and downstream
  lifecycle matrices.

## Batch 486: GRA-004 interface signature table surface (2026-07-13)

- Semantic interface declarations now own resolved method and field tables,
  including generic type-variable references used by applied interfaces.
- Added `testGenericInterfaceParameterSemanticContract.vj`; parse and semantic
  analysis pass in the main `vj` path.
- IR generation remains an explicit open surface because
  `IR_CALL_INTERFACE` has no lowering and reports `cannot resolve struct field
  'apply'` for the fixture.
- No auxiliary checkbox or authoritative `VJLANG-GRAMMAR-*` status changed.

## Batch 487: GRA-004 syntax/AST/runtime evidence synchronization (2026-07-13)

- Marked the ordered GRA-004 surface item complete after confirming the
  `generic_args`, `generic_type`, `pointer_type`, and `optional_type` contract.
- Positive VM/native-object and imported pointer/reference coverage passed;
  malformed type and invalid generic-arity negatives remained stable.
- Broader composed generic/union/nullable/`any` lifecycle work remains open
  under GAP-033 and is not folded into this checkbox.

## Batch 488: explicit generic closure/comptime and formatter residuals (2026-07-13)

- Closed the explicit generic closure/comptime sub-item after local/imported
  VM fixture verification.
- Closed the explicit generic-call and closure/comptime formatter roundtrip
  sub-item after `zig build test-visualizer` passed 29/29.
- Kept generic union/any composition unchecked because cross-module
  serialization, pattern narrowing, and wider lifecycle evidence remain open.

## Batch 489: generic union/any cross-module evidence synchronization (2026-07-13)

- Verified `testCrossModuleGenericAggregateContract.vj` and
  `testGenericNullableUnionAnyContract.vj` through VM execution.
- Marked cross-module dynamic serialization/mutation as covered in the current
  residual split.
- Kept generic union/any type-pattern narrowing unchecked because named union
  type-pattern syntax has no canonical grammar, AST, or lowering owner.

## Batch 490: generic union type-pattern boundary synchronization (2026-07-13)

- Marked the current literal/wildcard-versus-reserved-query boundary complete
  after parser parity and four reserved-expression negative fixtures passed.
- Kept future named union type-pattern narrowing and lifecycle ownership
  unchecked; no canonical syntax or AST/lowering owner exists yet.

## Batch 491: named union type-pattern design boundary split (2026-07-13)

- Closed the design-boundary sub-item after confirming the current rejected
  syntax and absent grammar/AST/lowering owner.
- Kept canonical type-pattern implementation and the wider lifecycle matrix
  unchecked until a language syntax decision is adopted.

## Batch 492: named type-pattern implementation gate (2026-07-13)

- Confirmed the open implementation item is not actionable code work yet: no
  canonical syntax, `is` token, `PATTERN_TYPE` AST ownership, semantic
  narrowing, or IR/VM/native lowering exists.
- Kept it unchecked behind a mandatory syntax/semantics decision. Acceptance
  must include lexer/parser/AST, narrowing, downstream lifecycle, formatter,
  cross-module behavior, and positive/negative diagnostics.
- Existing literal/wildcard union patterns and reserved-expression rejection
  remain the current contract; no compatibility fallback is permitted.

## Batch 493: named type-pattern surface decision (2026-07-13)

- [x] Adopted `TypeName(binding)` as the canonical named type-pattern surface.
- [x] Preserved `Type::Variant(...)` for enum variants and
  `TypeName { fields }` for typed struct patterns.
- [ ] Implement the AST, semantic narrowing, IR/VM/native, formatter,
  cross-module, and positive/negative lifecycle required by the contract.
- Design source: `docs/design/named-type-pattern.md`.

## Batch 494: named type-pattern runtime identity prerequisite (2026-07-13)

- [x] Confirmed the existing `IR_VARIANT_IS` owner is limited to enum tags.
- [ ] Add and verify a real runtime type-identity owner (planned `IR_TYPE_IS`)
  with VM/native lowering and primitive, alias, struct, union, nullable, and
  cross-module identity coverage.
- [ ] Continue semantic narrowing, payload binding, formatter, and product
  lifecycle coverage after the identity owner is complete.

## Batch 495: named type-pattern runtime identity owner (2026-07-13)

- [x] Implemented the runtime identity infrastructure slice:
  `IR_TYPE_IS`, `BC_TYPE_IS`, VM/native lowering, and scalar/object identity
  mappings.
- [x] Verified `zig build` and `zig build test-vm-debug`.
- [ ] Integrate the owner into named type-pattern AST parsing, semantic
  narrowing, payload binding, formatter, cross-module, and product tests.

## Batch 496: named type-pattern primitive lifecycle (2026-07-13)

- Closed the primitive named-pattern execution slice: `int(binding)` and
  `string(binding)` now parse, bind, narrow, and lower through `IR_TYPE_IS`.
- Preserved `Type::Variant(...)` as the enum-variant owner and retained the
  existing AST lifecycle via an explicit type-pattern flag.
- VM/native positive execution, unknown-type rejection, parser parity,
  formatter/visualizer, grammar, syntax inventory, and AST matrix checks pass.
- Keep the broader named-pattern row open for aliases, unions, nullable values,
  cross-module identity, and complete product lifecycle evidence.

## Batch 497: named type-pattern primitive alias lifecycle (2026-07-13)

- [x] Verify `UserId(binding)` resolves a primitive alias to the underlying
  `int` runtime identity.
- [x] Verify the alias fixture through VM and direct native execution.
- [ ] Continue named-pattern union, nullable, cross-module, and wider
  lifecycle coverage under GAP-033.

## Batch 498: named type-pattern union-subject lifecycle (2026-07-13)

- [x] Verify primitive named patterns select members of `int | string` union
  subjects.
- [x] Verify the union subject fixture through VM and direct native execution.
- [ ] Continue nullable, cross-module, and wider union lifecycle coverage under
  GAP-033.

## Batch 499: named type-pattern nullable-subject lifecycle (2026-07-13)

- Added and registered a `MaybeInt = int?` fixture with `int(number)` and
  `null` arms.
- VM and direct native product paths passed after `zig build`.
- Nullable generic combinations, cross-module identity, and wider nullable or
  union lifecycle combinations remain open under GAP-033.

## Batch 500: named type-pattern cross-module primitive alias lifecycle (2026-07-13)

- Added and registered an exported `ImportedId = int` helper with an importing
  `ImportedId(number)` fixture.
- VM and direct native product paths passed after `zig build`.
- Cross-module struct/union/generic identity and wider lifecycle combinations
  remain open under GAP-033.

## Batch 501: named type-pattern cross-module union-subject lifecycle (2026-07-13)

- Added and registered an exported `ImportedScalar = int | string` helper with
  imported constructors and primitive member patterns.
- VM and direct native product paths passed after `zig build`.
- Cross-module generic/struct payload identity and wider lifecycle combinations
  remain open under GAP-033.

## Batch 502: named type-pattern cross-module struct identity lifecycle (2026-07-13)

- Added and registered an exported `ImportedRecord` struct helper with an
  importing `ImportedRecord(record)` fixture.
- Fixed native tagged-object identity recovery; VM and direct native product
  paths passed after `zig build`.
- Cross-module generic struct payload identity and wider lifecycle combinations
  remain open under GAP-033.

## Batch 503: named type-pattern cross-module generic struct lifecycle (2026-07-13)

- Added and registered an exported `ImportedBox<T>` helper with an importing
  `ImportedBox<int>` fixture using `ImportedBox(box)`.
- Fixed applied generic binding and concrete IR type identity; VM and direct
  native product paths passed after `zig build`.
- Generic nullable/union payload combinations and wider lifecycle combinations
  remain open under GAP-033.

## Batch 504: named type-pattern cross-module generic nullable payload lifecycle (2026-07-13)

- Added and registered `ImportedMaybeBox<T>` with an importing
  `ImportedMaybeBox<int>` fixture.
- Nested `null` and primitive payload matching passed in VM and direct native
  product paths after `zig build`.
- Direct generic nullable-literal constructor identity is covered by Batch 505;
  broader generic union and lifecycle combinations remain open.

## Batch 505: generic nullable-literal constructor identity (2026-07-13)

- Fixed return-context IR lowering to preserve applied generic struct identity
  when a nullable field value cannot infer `T`.
- Direct nullable generic construction and imported named-pattern matching
  passed in VM and native product paths after `zig build`.

## Batch 506: cross-module generic union payload named-pattern lifecycle (2026-07-13)

- Added and registered `ImportedUnionBox<T>` with an importing
  `ImportedUnionBox<int>` fixture carrying `int` and `string` payloads.
- Nested generic named-pattern matching and primitive member narrowing passed
  in VM and direct native product paths after `zig build`.
- Broader generic union/nullable/`any` composition remains open under
  GAP-033.

## Batch 507: cross-module generic nullable-union payload named-pattern lifecycle (2026-07-13)

- Added and registered `ImportedNullableUnionBox<T>` with an importing
  `ImportedNullableUnionBox<int>` fixture carrying `int`, `null`, and
  `string` payloads.
- Nested named-pattern narrowing for all three branches passed in VM and
  direct native product paths after `zig build`.
- Broader generic `any` boxing/serialization and lifecycle combinations
  remain open under GAP-033.

## Batch 508: cross-module generic any payload named-pattern lifecycle (2026-07-13)

- Added and registered `ImportedAnyBox<T>` with an importing
  `ImportedAnyBox<int>` fixture carrying `int`, `string`, and `null`
  through an `any` field.
- Nested named-pattern identity and binding for all three payloads passed in
  VM and direct native product paths after `zig build`.
- Any boxing/serialization, mutation ownership, closure/comptime transport,
  and wider lifecycle combinations remain open under GAP-033.

## Batch 509: cross-module generic any mutation and round-trip lifecycle (2026-07-13)

- Added and registered the mutable-local mutation fixture and imported echo
  path for `ImportedAnyBox<int>`.
- The changed `any` string payload survived the module round trip and nested
  named-pattern matching in VM and direct native product paths after
  `zig build`.
- Broader JSON serialization/conversion, clone/merge ownership, and
  closure/comptime lifecycle combinations remain open under GAP-033.

## Batch 510 surface update: generic any JSON scalar/null round-trip

- [x] Cross-module generic `any` scalar/null values retain named-pattern
  identity after JSON stringify/parse.
- [ ] Struct-level JSON conversion and generic object/array ownership.
- [ ] Clone/merge, closure/comptime transport, and wider lifecycle matrices.

Evidence: `testNamedTypePatternCrossModuleGenericAnyJsonContract.vj`; VM,
native build, and native executable all passed.

## Batch 511 surface update: generic any object/array JSON round-trip

- [x] Cross-module generic `any` object and array payloads retain nested
  dynamic values after JSON stringify/parse.
- [ ] Struct-level JSON conversion and generic object/array ownership.
- [ ] Clone/merge, closure/comptime transport, and wider lifecycle matrices.

Evidence: `testNamedTypePatternCrossModuleGenericAnyAggregateJsonContract.vj`;
VM, native build, and native executable all passed.

## Batch 512 surface update: generic any clone/merge ownership

- [x] Generic `any` object deep clone does not alias the source across the
  cross-module boundary.
- [x] Generic `any` object merge preserves both inputs and isolates the result.
- [ ] Struct-level JSON conversion, closure/comptime transport, and wider
  lifecycle matrices.

Evidence: `testNamedTypePatternCrossModuleGenericAnyCloneMergeContract.vj`;
VM, native build, and native executable all passed.

## Batch 513 surface update: generic any captured-closure transport

- [x] A cross-module captured closure survives storage in a generic `any`
  field and dynamic invocation at the importing boundary.
- [ ] Callable serialization and clone semantics beyond explicit rejection.
- [ ] Closure reclamation, comptime transport, and wider lifecycle matrices.

Evidence: `testNamedTypePatternCrossModuleGenericAnyClosureContract.vj`;
VM, native build, and native executable all passed.

## Batch 514 surface update: generic any closure rejection

- [x] Generic `any` captured closures serialize to the documented empty string
  rather than exposing callable addresses.
- [x] Generic `any` captured closure clone returns `null` and preserves the
  original callable identity.
- [ ] Closure environment reclamation, comptime transport, and wider lifecycle
  matrices.

Evidence: `testNamedTypePatternCrossModuleGenericAnyClosureContract.vj`;
VM, native build, and native executable all passed.

## Batch 515 surface update: comptime generic any closure materialization

- [x] A comptime-created captured closure retains its enclosing generic struct
  identity through cross-module `any` storage and dynamic invocation.
- [ ] Closure environment reclamation, broader struct JSON conversion, and
  wider lifecycle matrices.

Evidence: `testComptimeImportedGenericAnyClosureContract.vj`; VM, native build,
and native executable all passed.

## Batch 516 surface update: typed struct JSON conversion through generic any

- [x] A typed struct stored in a cross-module generic `any` field serializes
  with declared field names and parses back as a JSON object.
- [ ] Closure environment reclamation, broader aggregate ownership, and wider
  lifecycle matrices.

Evidence: `testNamedTypePatternCrossModuleGenericAnyStructJsonContract.vj`;
VM, native build, and native executable all passed.

## Batch 517 surface update: native closure env/shared-cell explicit reclamation

- [x] Native closure environments support explicit retain/release and reclaim
  captured shared cells on the final environment release.
- [ ] Automatic VM/native GC integration, escape analysis, and wider closure
  lifecycle matrices.

Evidence: `tests/runtime/test_native_runtime_strings.cpp` (`11/11`), plus the
cross-module generic closure VM/native product contract.

## Batch 518 surface update: discarded native closure reclamation

- [x] A discarded captured closure releases its native environment owner in the
  lowering path instead of waiting for process-wide cleanup.
- [ ] Returned, stored, argument, and dynamic/`any` closure escape flows.
- [ ] General escape analysis, automatic VM/native GC integration, and wider
  closure lifecycle matrices.

Evidence: `testNativeDiscardedClosureContract.vj`; `zig build`, VM execution,
direct native build, and native executable execution passed.

## Batch 524 surface update: non-escaping callable-parameter reclamation

- [x] A closure passed to a helper whose callable parameter is only loaded once
  and invoked once releases its native environment after the helper call.
- [ ] Callable parameters that are stored, returned, forwarded, or boxed into
  aggregate/dynamic values.
- [ ] General escape analysis, automatic VM/native GC integration, and wider
  closure lifecycle matrices.

Evidence: `testNativeDiscardedClosureContract.vj`; `zig build`, VM execution,
direct native build, and native executable execution passed.

## Batch 523 surface update: dead-local closure reclamation

- [x] A closure stored only into a direct stack-local alloca with no later slot
  use releases its native environment after the store.
- [ ] Local slot reads/escapes, returned closures, aggregate ownership, and
  dynamic/`any` closure flows.
- [ ] General escape analysis, automatic VM/native GC integration, and wider
  closure lifecycle matrices.

Evidence: `testNativeDiscardedClosureContract.vj`; `zig build`, VM execution,
direct native build, and native executable execution passed.

## Batch 522 surface update: discarded returned closure reclamation

- [x] A discarded callable result returned by a function releases its native
  closure environment after the producing call.
- [ ] Returned closures bound to locals, fields, aggregates, arguments, or
  dynamic/`any` values.
- [ ] General escape analysis, automatic VM/native GC integration, and wider
  closure lifecycle matrices.

Evidence: `testNativeDiscardedClosureContract.vj`; `zig build`, VM execution,
direct native build, and native executable execution passed.

## Batch 521 surface update: returned immediate-call closure reclamation

- [x] A captured closure returned by a function releases its native environment
  when the caller's only use is an indirect call.
- [ ] Returned closures bound to locals, fields, aggregates, arguments, or
  dynamic/`any` values.
- [ ] General escape analysis, automatic VM/native GC integration, and wider
  closure lifecycle matrices.

Evidence: `testNativeDiscardedClosureContract.vj`; `zig build`, VM execution,
direct native build, and native executable execution passed.

## Batch 520 surface update: local alloca-backed closure reclamation

- [x] A closure stored in one non-escaping local alloca and loaded exactly once
  for an indirect call releases its native environment after the call.
- [ ] Additional local aliasing, returned, stored, argument, aggregate, and
  dynamic/`any` closure escape flows.
- [ ] General escape analysis, automatic VM/native GC integration, and wider
  closure lifecycle matrices.

Evidence: `testNativeDiscardedClosureContract.vj`; `zig build`, VM execution,
direct native build, and native executable execution passed.

## Batch 519 surface update: immediate native closure call reclamation

- [x] A packed closure whose only use is an indirect call releases its native
  environment immediately after the call.
- [ ] Returned, stored, argument, aggregate, and dynamic/`any` closure escape
  flows.
- [ ] General escape analysis, automatic VM/native GC integration, and wider
  closure lifecycle matrices.

Evidence: `testNativeDiscardedClosureContract.vj`; `zig build`, VM execution,
direct native build, and native executable execution passed.
## Batch 525 surface update: callable forwarding (2026-07-13)

- Closed the bounded recursive forwarding slice of the callable-parameter
  ownership surface.
- Kept parameter storage, return, boxing, unknown-callee forwarding, and
  aggregate escape paths open.
- Evidence: `testNativeDiscardedClosureContract.vj` passes in VM and native
  execution after `zig build`.

## Batch 526 surface update: callable return escape (2026-07-13)

- Covered the returned-callable-parameter ownership boundary.
- Kept unknown callee, indirect escape, aggregate/dynamic callable values, and
  automatic lifecycle integration open.
- Evidence is in `tests/misc/testNativeDiscardedClosureContract.vj`; VM and
  native execution passed.

## Batch 527 surface update: indirect callable escape (2026-07-13)

- Covered the combined indirect-call and return-escape surface.
- Kept unknown external callee, dynamic/aggregate ownership, and automatic
  lifecycle integration open.
- Evidence is in `tests/misc/testNativeDiscardedClosureContract.vj`; VM and
  native execution passed.

## Batch 528 surface update: local callable alias (2026-07-13)

- Covered local aliasing before indirect callable invocation.
- Kept alias-aware ownership optimization, unknown external callee, aggregate/
  dynamic ownership, and automatic lifecycle integration open.
- Evidence is in `tests/misc/testNativeDiscardedClosureContract.vj`; VM and
  native execution passed.

## Batch 529 surface update: alias-aware callable ownership (2026-07-13)

- Closed the bounded one-local-alloca alias summary slice.
- Kept non-alloca alias graphs, unknown external callees, aggregate/dynamic
  ownership, and automatic lifecycle integration open.
- Evidence remains in `tests/misc/testNativeDiscardedClosureContract.vj`;
  VM and native execution passed.

## Batch 530 surface update: multi-hop callable alias (2026-07-13)

- Covered two local alloca alias hops before terminal indirect invocation.
- Kept non-alloca alias graphs, unknown external callee, aggregate/dynamic
  ownership, and automatic lifecycle integration open.
- Evidence is in `tests/misc/testNativeDiscardedClosureContract.vj`; VM and
  native execution passed.

## Batch 531 surface update: cross-module aggregate callable linkage (2026-07-13)

- Closed the missing native linkage slice for closure fields in imported
  `Data/Container` aggregates.
- Kept broader aggregate ownership, unknown external callee handling, and
  automatic lifecycle integration open.
- Evidence: `tests/misc/testCrossModuleFn.vj` passes in VM and native
  execution.

## Batch 532 surface update: Route/handler aggregate (2026-07-13)

- Covered an imported Route aggregate with a callable handler in VM/native
  execution.
- Kept general aggregate GC/ownership, unknown external callee handling, and
  automatic lifecycle integration open.
- Evidence is `tests/misc/testCrossModuleHandler.vj` and its native pipeline
  registration.

## Batch 533 surface update: external callable callee (2026-07-13)

- Covered callable arguments passed to prebuilt Express functions.
- Fixed the stdlib bundle module classification and the fixture's stale
  immutable counter declarations.
- Kept general external escape analysis, aggregate GC/ownership, and automatic
  lifecycle integration open.

## Batch 534 surface update: captured external handler (2026-07-13)

- Covered captured closure transport through a prebuilt external route callee
  and returned aggregate dispatch.
- Kept general external escape analysis, aggregate GC/ownership, and automatic
  lifecycle integration open.
- Evidence remains in `tests/express/testAppRouteBuilderContract.vj`.

## Batch 535 surface update: typed aggregate closure ownership (2026-07-13)

- Closed retain/release for closure values stored in typed dynamic-object fields.
- Kept closure reads, `any`/JSON transport, nested aggregate graphs, and
  automatic general GC integration open.
- Evidence: native runtime 12/12 and captured external Route VM/native fixture.

## Batch 536 surface update: typed aggregate closure field read ownership (2026-07-13)

- Indexed typed-object reads retain registered raw closure environments.
- Automatic release is limited to `IR_TYPE_PTR` reads used only by one indirect
  call; tagged function values are excluded from closure-environment release.
- Native runtime verification passed 13/13. Focused cross-module function-field
  and Route/handler aggregate fixtures passed in VM/native modes and temporary
  `a.out` artifacts were removed.
- `any`/JSON reads, nested aggregate ownership, and the larger route-builder
  native callable ABI path remain open under GAP-033.

## Batch 537 surface update: named dynamic-object closure field read ownership (2026-07-13)

- Named dynamic-object field reads retain registered raw closure environments.
- JSON object lookup over a dynamic-object sidecar inherits the same ownership
  boundary through the named-read helper.
- Native runtime verification passed 14/14. The focused cross-module
  Route/handler aggregate fixture passed in VM/native modes and temporary
  `a.out` was removed.
- True JSON-tree clone/serialization ownership, nested aggregate graphs, and
  general lifecycle integration remain open under GAP-033.

## Batch 538 surface update: JSON wrapper dynamic-sidecar closure lifecycle (2026-07-13)

- JSON wrapper dynamic-sidecar values retain on insertion and named read,
  release on replacement, and release during boxed-object cleanup.
- Callable values remain explicitly non-serializable; clone/stringify conversion
  rejects callable-containing values.
- Native runtime verification passed 15/15. The focused cross-module
  Route/handler aggregate fixture passed in VM/native modes and temporary
  `a.out` was removed.
- True JSON-tree clone/serialization ownership, nested aggregate graphs, and
  general lifecycle integration remain open under GAP-033.

### Batch 539 surface update: JSON sidecar conversion

The JSON wrapper surface now distinguishes serializable dynamic sidecars from
runtime-only callable sidecars. Clone and merge preserve serializable sidecar
keys by folding them into the cloned JSON object; callable values remain an
explicit unsupported boundary. Recursive wrappers and array sidecars are
rejected. Focused native runtime verification passed (`16/16`).

### Batch 540 surface update: nested JSON sidecar ownership

The JSON wrapper surface now has a defined nested-aggregate ownership boundary:
sidecar entries snapshot recursive closure owners at insertion and release the
snapshot when replaced or cleaned up. Registered dynamic-object handles remain
classified as aggregate handles across `any`, not integers or ordinary VM
objects. Cyclic graphs remain guarded; general escape analysis is still open.
Focused runtime and project build verification passed (`17/17`, `zig build`).

### Batch 541: native callable capture-slot lowering (2026-07-13)

- [x] Closure capture storage now uses the real LLVM array type instead of a one-slot `i64` allocation.
- [x] Array GEP lowering uses the correct leading-zero index for capture elements.
- [x] Alloca-loaded captures are not falsely recorded as owned heap cells.
- [x] Native route-builder fixture and contract checks passed.
- [ ] Broader escape/lifecycle analysis remains open under `VJLANG-GAP-033`.

Status is synchronized from the authoritative total audit; this file does not define task status.

### Batch 542: indirect discarded callable-result ownership (2026-07-13)

- [x] Discarded callable results are recognized from the call expression's static return type.
- [x] Indirect function-valued calls are covered instead of being excluded by callee representation.
- [x] The indirect factory captured-closure regression passes in VM/native modes.
- [x] Runtime lifecycle and grammar contract verification passed.
- [ ] Unknown-callee parameter escapes, broader aggregate/dynamic ownership, and automatic VM/native lifecycle integration remain open.

Status is synchronized from the authoritative total audit; this file does not define task status.

### Batch 543: dynamic-object nested JSON ownership (2026-07-13)

- [x] Dynamic-object fields now retain recursive closure ownership snapshots.
- [x] Nested JSON wrappers remain owned by the containing dynamic-object field after inner sidecar replacement.
- [x] Field replacement and dynamic-object cleanup release the corresponding snapshot.
- [x] Native runtime lifecycle verification passed `18/18`.
- [ ] Automatic object/array lifetime integration, unknown-callee parameter escapes, and wider aggregate lifecycle matrices remain open.

Status is synchronized from the authoritative total audit; this file does not define task status.

### Batch 544: dynamic-array recursive ownership (2026-07-13)

- [x] Legacy native dynamic-array elements now retain recursive closure ownership snapshots.
- [x] Push, set, slice, pop, reverse, and cleanup preserve matching ownership boundaries.
- [x] Nested JSON wrapper lifecycle regression passes through insertion, duplication, replacement, pop, and cleanup.
- [x] Native runtime lifecycle verification passed `19/19`.
- [ ] Automatic object/array lifetime integration, boxed-array parity, unknown-callee parameter escapes, and wider aggregate lifecycle matrices remain open.

Status is synchronized from the authoritative total audit; this file does not define task status.

## Batch 545 surface closure (2026-07-13)

- Boxed array surface ownership is closed for the current native runtime path: push, get, set, pop, JSON access, and cleanup now use recursive ownership snapshots.
- JSON wrapper field migration now clears stale dynamic sidecars.
- Focused lifecycle regression and full build/checker verification passed.
- Mainline grammar task ordering and statuses remain governed exclusively by vj-language-grammar-contract-audit.md.

## Batch 546 surface closure (2026-07-13)

- Closed the current external-callee callable escape slice: a captured handler survives external route registration and is dispatched after the creator returns.
- VM/native fixture verification and grammar inventory verification passed.
- Broader unknown-callee ABI, aggregate ownership, and automatic lifecycle rows remain open under GAP-033.
- This supporting file remains subordinate to vj-language-grammar-contract-audit.md.

## Batch 547 surface closure (2026-07-13)

- Closed boxed-array slice ownership parity for the current native runtime surface.
- Slices retain nested dynamic closure ownership independently of the source array and release it at cleanup.
- Boxed reverse/sort parity and broader aggregate lifecycle rows remain open under GAP-033.
- This supporting file remains subordinate to vj-language-grammar-contract-audit.md.

## Batch 548 surface closure (2026-07-13)

- Closed boxed-array reverse/sort ownership parity for the current native runtime surface.
- Sorting and reversing no longer detach recursive closure ownership from its element.
- Broader aggregate lifecycle and automatic reclamation rows remain open under GAP-033.
- This supporting file remains subordinate to vj-language-grammar-contract-audit.md.

## Batch 549 surface closure (2026-07-13)

- Closed boxed-array JSON structural contains parity.
- The boxed and legacy array representations now agree for numeric, string, and JSON value membership.
- Broader aggregate equality/ownership and automatic lifecycle rows remain open under GAP-033.
- This supporting file remains subordinate to vj-language-grammar-contract-audit.md.

## Batch 550 surface closure (2026-07-13)

- Closed nested boxed-array equality parity by routing membership through the
  shared recursive equality owner.
- Positive and negative nested-array membership regressions pass.
- Native runtime `23/23`, project build, inventory regeneration, and grammar
  contract verification passed.
- Broader aggregate equality/ownership and automatic lifecycle rows remain open
  under GAP-033.
- This supporting file remains subordinate to
  vj-language-grammar-contract-audit.md.

## Batch 551 surface closure (2026-07-13)

- Closed the legacy side of nested aggregate equality parity; legacy and boxed
  array membership now use representation-aware recursive equality.
- Positive and negative legacy nested-array membership regressions pass.
- Native runtime `24/24`, project build, inventory regeneration, and grammar
  contract verification passed.
- Broader aggregate equality/ownership and automatic lifecycle rows remain open
  under GAP-033.
- This supporting file remains subordinate to
  vj-language-grammar-contract-audit.md.

## Batch 552 surface closure (2026-07-13)

- Closed the boxed-to-legacy nested aggregate equality boundary.
- Boxed membership now compares embedded legacy handles through the shared
  representation-aware recursive owner.
- Positive and negative cross-representation regressions pass.
- Native runtime `25/25`, project build, inventory regeneration, and grammar
  contract verification passed.
- Interface vtable/IR dispatch and broader lifecycle rows remain open under
  GRA-004/GAP-033.
- This supporting file remains subordinate to
  vj-language-grammar-contract-audit.md.

## Batch 553 surface closure (2026-07-13)

- Closed cyclic boxed/legacy aggregate equality recursion safety.
- Equality preserves same-shape cycles and rejects different cycle shapes.
- Native runtime `26/26`, project build, inventory regeneration, and grammar
  contract verification passed.
- Broader aggregate ownership and automatic lifecycle rows remain open under
  GAP-033; interface vtable/IR dispatch remains open under GRA-004.
- This supporting file remains subordinate to
  vj-language-grammar-contract-audit.md.

## Batch 554 surface closure (2026-07-13)

- Closed raw dynamic-object equality for legacy and boxed array membership.
- Object field order is normalized through field-name matching; nested values use
  the shared cyclic-safe equality context.
- Native runtime `27/27`, project build, inventory regeneration, and grammar
  contract verification passed.
- Broader aggregate ownership/lifecycle and interface dispatch remain open under
  GAP-033/GRA-004.
- This supporting file remains subordinate to
  vj-language-grammar-contract-audit.md.


## Batch 555 surface closure (2026-07-13)

- Closed the cyclic dynamic-object equality regression through the public array
  membership surface.
- Isomorphic self-referential objects compare equal; different field names do
  not compare equal.
- Native runtime `28/28` passed.
- Broader aggregate ownership/lifecycle and interface dispatch remain open under
  GAP-033/GRA-004.
- This supporting file remains subordinate to
  vj-language-grammar-contract-audit.md.


## Batch 556 surface closure (2026-07-13)

- Closed the dynamic-object field matching aliasing defect.
- Named fields remain order independent, but each right-side field can be used
  only once during structural equality.
- Native runtime `29/29`, project build, inventory regeneration, and grammar
  contract verification passed.
- Broader aggregate ownership/lifecycle and interface dispatch remain open under
  GAP-033/GRA-004.
- This supporting file remains subordinate to
  vj-language-grammar-contract-audit.md.


## Batch 557 surface closure (2026-07-13)

- Closed the misleading diagnostic boundary for interface-typed receiver calls.
- The unsupported state is now explicit at IR generation; no struct-method
  fallback or compatibility shim was added.
- Negative product fixture exits `1` with the interface-dispatch diagnostic.
- Interface value representation and IR/VM/native vtable dispatch remain open
  under GRA-004.
- This supporting file remains subordinate to
  vj-language-grammar-contract-audit.md.


## Batch 558 surface closure (2026-07-13)

- Closed the cross-module negative diagnostic boundary for interface-typed
  receiver calls.
- Imported and local calls now share the owning IR diagnostic; no fallback or
  compatibility shim was added.
- Positive interface value representation and IR/VM/native vtable dispatch
  remain open under GRA-004.
- This supporting file remains subordinate to
  vj-language-grammar-contract-audit.md.
## Batch 559 surface update (2026-07-13)

- Interface method-call surface: local interface-typed receivers now have a direct semantic unsupported diagnostic with no return-type cascade.
- Cross-module interface method-call surface: the current imported path remains guarded in IR with the same explicit diagnostic.
- Open surface gap: implement positive interface value/vtable construction and IR/VM/native dispatch paths; imported interface receiver type publication is verified.
- Verification passed with `zig build`, local and cross-module negative fixtures, inventory generation, and the grammar contract checker.

## Batch 560 surface correction (2026-07-13)

- Cross-module interface receiver type publication is verified through the owner semantic table and imported function signature.
- Keep only positive interface value/vtable construction and `IR_CALL_INTERFACE` backend lowering open for this surface.

## Batch 561 surface update (2026-07-13)

- IR lifecycle and side-effect ownership for `IR_CALL_INTERFACE` are now aligned with ordinary calls.
- The remaining surface is unchanged at the runtime boundary: interface value/vtable construction and VM/native lowering remain open.

## Batch 562 surface update (2026-07-13)

- The IR surface now has an explicit interface-call payload and serialization/inspection contract.
- Keep interface value/vtable construction and VM/native dispatch lowering open.

## Batch 563 surface update (2026-07-13)

- Runtime interface wrapper allocation, value tagging/extraction, and VM GC reference traversal are now covered.
- Keep impl-to-vtable synthesis, compiler conversion, and VM/native method dispatch open.

## Batch 564 surface update (2026-07-13)

- Interface method lookup now validates the interface identity and method bounds before exposing a vtable entry.
- Keep impl-to-vtable synthesis, compiler conversion, and VM/native invocation open.

## Batch 565 surface update (2026-07-13)

- Vtable storage now has explicit allocation, bounded entry assignment, and
  destruction semantics.
- Keep compiler conversion, impl-to-vtable synthesis, and VM/native invocation
  open; the runtime storage owner is not a dispatch implementation.
- `zig build` and the focused VM wrapper suite passed (`182/182`).

## Batch 566 surface update (2026-07-13)

- Runtime now executes `BC_CALL_INTERFACE` through vtable lookup and normal
  callable dispatch, including concrete receiver/self injection.
- `zig build test-vm` passed (`45/45`); full build, wrapper tests, and grammar
  checks passed.
- Compiler interface conversion, IR bytecode emission, and impl-to-vtable
  synthesis remain open.

## Batch 567 surface update (2026-07-13)

- IR and bytecode now preserve and emit explicit interface identity, method
  index, and argument count for interface calls.
- `test-ir`, `test-bytecode` (`42/42`), full build, and grammar checks passed.
- Keep semantic interface conversion and impl-to-vtable synthesis open.

## Batch 568 surface update (2026-07-13)

- Documentation example inventory is regenerated from the current fenced-code
  corpus and passes its checker.
- Current inventory totals are 684 fenced blocks, 668 executable candidates,
  and 16 explicit pseudocode blocks.
- Keep generic/union/nullable/`any` composition and generated ambiguity
  expansion open under GAP-033 and GAP-034.

## Batch 569 synchronization note (2026-07-13)

- Interface-call surface: semantic member resolution and `IR_CALL_INTERFACE` generation are implemented; `zig build test-ir` and `zig build` pass.
- Remaining owner gap: `src/codegen/llvm_backend.cpp` has no native lowering for opcode 29, and impl-vtable generation is still open. The surface remains incomplete.
- Status must be read from the total contract audit.

## Batch 570 synchronization note (2026-07-13)

- Interface-call surface: native LLVM lowering and runtime dispatch ownership are now covered by `tests/bugs/testInterfaceNativeCallLowering.vj`.
- Verified with `zig build test-ir`, `zig build`, fixture `vj build`, and the grammar contract checker.
- Remaining interface surface is explicitly open: interface-value construction, impl-to-vtable synthesis, and positive VM/native execution.

## Batch 571 synchronization - interface value construction

The interface surface now has an explicit concrete-value construction path: struct-to-interface arguments emit `IR_INTERFACE_WRAP` with compiler-owned interface identity and implementation method references, followed by bytecode/VM and LLVM native lowering/runtime support. The permanent interface regression passes VM execution and native lowering/build; native executable entry does not invoke the VJ `main` function, so the native runtime and remaining generic/union/nullable/imported-type combinations remain TODO. Status remains subordinate to the total audit.

## Batch 572 synchronization - native interface return ABI correction

The interface surface's positive native path is now executable for concrete struct conversion and static string-return dispatch. The root fix is in LLVM lowering: `IR_CALL_INTERFACE` uses static ABI decoding rather than boxed-`any` decoding. VM and native executable regressions both print `native`; IR, bytecode, build, and grammar gates pass. Remaining TODOs are broader generic/union/nullable/`any` composition, imported implementation ownership, non-string return ABI shapes, wrapper lifecycle, and aggregate/escape integration. This file remains subordinate to the total audit.

## Batch 573 synchronization - interface static return-shape parity

Interface dispatch now has product evidence for four static return shapes: string, int, bool, and float, in both VM and native executable paths. Keep generic/union/nullable/any composition, non-zero argument transport, imported implementation ownership, wrapper lifecycle, and aggregate/escape integration open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 574 synchronization - interface non-zero argument transport

Interface dispatch now has product evidence for primitive explicit arguments: string, int, bool, and float, in both VM and native executable paths. The permanent regression prints matching `native`, `prefix`, `7`, `12`, `true`, `false`, `1.5`, `2.5` output. Keep generic/union/nullable/any composition, imported implementation ownership, wrapper lifecycle, and aggregate/escape integration open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 575 synchronization - generic nullable union any native matrix

The surface corpus for nested generic structs, nullable union values crossing `any`, imported generic aggregates, mutation, and JSON serialization now passes in both VM and native executable paths. Keep the broader generic inference/substitution, operators, closures, narrowing, ownership/lifecycle, and aggregate escape combinations open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 576 synchronization - cross-module nested generic function value

The surface now has VM/native evidence for an imported function value stored in `CallbackBox<fn(Inner<int>) -> Inner<int>>` and invoked with an instantiated generic struct. Keep generic operators/closures, complete inference/substitution, narrowing, ownership/lifecycle, and aggregate escape combinations open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 577 synchronization - canonical generic closure and inference matrix

The surface now has VM/native evidence for canonical union/`any` composition, explicit generic closure calls, multi-arity and heterogeneous closures, and compound struct-literal inference. Keep complete substitution, generic operators, narrowing, broader `any` round trips, ownership/lifecycle, and aggregate escape combinations open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 578 synchronization - generic union nullable any narrowing matrix

The surface now has VM/native evidence for generic `any` mutation/JSON narrowing, nullable unions, cross-module union values, and nested union payload narrowing. Keep complete substitution/inference, generic operators, broader `any` round trips, ownership/lifecycle, and aggregate escape combinations open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 579 synchronization - generic equality constraint ownership

The semantic surface now preserves generic equality through an explicit `Equatable` owner: unresolved type variables pass body checking, while concrete instantiation retains constraint validation. The new int/union/`any` fixture passes VM/native and contract gates. Keep generic arithmetic/operator families, complete inference/substitution, broader `any`, ownership/lifecycle, and aggregate escape combinations open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 580 synchronization - generic comparable operator ownership

The semantic surface now preserves constrained generic comparison through an explicit `Comparable` owner: unresolved type variables pass body checking, while concrete instantiation retains constraint validation. The new int/float `<` fixture passes VM/native and contract gates. Keep generic arithmetic/operator families, complete inference/substitution, broader `any`, ownership/lifecycle, and aggregate escape combinations open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 580 synchronization - generic comparable operator ownership

The semantic surface now preserves constrained generic comparison through an explicit `Comparable` owner: unresolved type variables pass body checking, while concrete instantiation retains constraint validation. The new int/float `<` fixture passes VM/native and contract gates. Keep generic arithmetic/operator families, complete inference/substitution, broader `any`, ownership/lifecycle, and aggregate escape combinations open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 581 synchronization - generic constrained member dispatch remains open

The attempted constrained `Hashable` member surface was not closed. The semantic-only probe failed at runtime because generic receiver dispatch is not yet represented correctly in IR/runtime. The probe was removed; keep this surface open under GAP-033 and defer status to the total audit.

## Batch 582 synchronization - constrained generic interface member dispatch

The generic member-call surface now has a verified custom-interface path: concrete arguments are wrapped at the generic call boundary and constrained member calls lower to interface dispatch. Keep built-in `Hashable`, union/nullable/`any`, imported implementations, substitution, lifecycle, and aggregate escape combinations open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 583 synchronization - union interface constraint member dispatch

The surface now covers a generic member call with two interface constraints sharing `hash()`: semantic lookup, concrete wrapper selection, and IR interface dispatch all pass VM/native verification. Keep nullable/`any`, imported implementations, differing signatures, substitution, lifecycle, and aggregate escape combinations open under GAP-033. This supporting file remains subordinate to the total audit.

## Batch 584 synchronization - nullable narrowing before constrained member dispatch

The surface now covers non-null narrowing of `T?` before a constrained generic interface member call. Keep nullable parameter transport, null wrapper behavior, `any`, imported implementations, substitution, lifecycle, and aggregate escape combinations open under GAP-033. This supporting file remains subordinate to the total audit.
### Batch 585 sync: nullable constrained generic surface

- Surface covered: `T?` generic parameters, nullable narrowing, generic forwarding under equivalent interface constraints, and explicit `<T>(null)` calls.
- Implementation ownership is split correctly between `src/semantic/type_checker.cpp` for constraint/binding validation and `src/ir/ir_builder.cpp` for nullable-inner target resolution and interface wrapping.
- VM/native regression and required contract gates passed. No new surface task is marked complete here; the authoritative audit remains the sole status source, with `VJLANG-GAP-033` next.
## Batch 586 sync: non-zero constrained interface method arguments

- Covered surface: a concrete value satisfying two interface constraints, nullable narrowing, generic forwarding, explicit null type arguments, and a constrained interface member carrying `delta: int`.
- The existing interface call lowering now has direct regression evidence for this composed argument boundary in both VM and native execution.
- No authoritative grammar task status changed; broader GAP-033 ownership, escape, and lifecycle surfaces remain open.
## Batch 587 sync: interface wrapper ownership surface

- Closed the VM-side interface wrapper ownership hole: each interface value owns its vtable, and the vtable is reclaimed with the wrapper object.
- Existing interface dispatch and composed generic nullable interface regression paths remain green after the lifecycle change.
- Native interface wrapper cleanup, aggregate escape ownership, and automatic lifecycle integration remain open under `VJLANG-GAP-033`; no authoritative grammar status changed.
## Batch 588 sync: native interface wrapper ownership surface

- Closed the native wrapper lifetime hole for interface method closures: wrappers register with runtime cleanup and retain/release closure methods symmetrically.
- Added direct lifecycle coverage through `test_native_runtime_interface_lifecycle`.
- Concrete data transport ownership, aggregate escape analysis, and automatic lifecycle integration remain open under GAP-033; no grammar-contract status changed.
## Batch 589 sync: native interface concrete-data ownership

- Closed the native interface wrapper's concrete aggregate closure snapshot boundary: source-field replacement no longer invalidates closures still reachable through the interface receiver.
- Cleanup releases the concrete snapshot together with the wrapper registry entry.
- Concrete allocation lifetime and broader aggregate/unknown-callee escape analysis remain open under GAP-033; no grammar task status changed.
## Batch 590 - Native interface-wrapper ownership surface (2026-07-14)

- Surface updated: native runtime interface-wrapper ownership, LLVM runtime declaration, and native closure-lowering cleanup for unused interface-wrap results.
- Result: explicit release removes the wrapper from the live registry and releases retained closures/concrete aggregate ownership; discarded zero-use wrappers receive compiler-generated release calls.
- `VJLANG-GAP-033` remains unchecked. Escape-sensitive ownership and callee-transfer behavior are not yet closed.
- Verification passed: native runtime `30/30`, VM `45/45`, C++20 VM `182/182`, project build, grammar contract checker, and generic interface-composition VM/native fixture.
## Batch 591 - Native interface call-only ownership surface (2026-07-14)

- Surface updated: native closure-lowering escape analysis for interface parameters and direct interface dispatch receivers.
- Result: a wrapper passed to a known local callee is released after the call only when the callee parameter is proven call-only; closure release logic no longer consumes interface wrappers.
- `VJLANG-GAP-033` remains unchecked. Non-local return/storage/unknown-callee paths remain outside the proof.
- Verification passed: new fixture VM/native execution, native runtime `30/30`, VM `45/45`, C++20 VM `182/182`, and grammar contract checker. The broader native pipeline still has the existing JSON object-keys stack-frame failure.
## Batch 592 - Typed local interface conversion surface (2026-07-14)

- Surface updated: IR lowering for a concrete struct initializer assigned to an explicitly typed interface local.
- Result: declared interface identity and implementation method references are materialized in `IR_INTERFACE_WRAP` before local storage; later interface receivers use the real wrapper in VM/native paths.
- `VJLANG-GAP-033` remains unchecked. Aggregate field/return conversion, imported/module composition, and escape-sensitive ownership remain open.
- Verification passed: project build, IR tests, bytecode `42/42`, new VM/native fixture, existing generic/interface native fixtures, and grammar contract checker.
## Batch 593 - Aggregate interface field surface (2026-07-14)

- Surface updated: struct literal field assignment and nested interface receiver method calls.
- Result: concrete-to-interface conversion is materialized before struct field storage, and nested interface receivers use `IR_CALL_INTERFACE` with the field's interface identity.
- `VJLANG-GAP-033` remains unchecked. Return-value conversion, imported/module aggregate fields, generic compositions, and escape-sensitive lifecycle remain open.
- Verification passed: project build, VM/native fixture, IR, bytecode `42/42`, existing interface ABI fixture, generic interface fixture, and grammar contract checker.

## Batch 594 - Interface-valued return surface (2026-07-14)

- Surface updated: declared interface return conversion and post-return interface dispatch.
- Result: `makeCounter() -> Counter` materializes a native/VM interface wrapper from `CounterBox`; stale semantic `any` no longer erases the concrete IR result ABI.
- `VJLANG-GAP-033` remains unchecked. Imported/module returns, dynamic compositions, and escape-sensitive lifecycle remain open.
- Verification passed: fixture VM/native execution, native interface ABI fixture, IR, bytecode `42/42`, and grammar contract checker.

## Batch 595 - Cross-module interface dispatch surface (2026-07-14)

- Surface updated: local inferred concrete values assigned to interface locals, interface-parameter forwarding, and imported interface/implementation dispatch.
- Result: interface locals retain pointer ABI storage, existing wrappers are not double-wrapped, and the imported helper dispatches successfully in VM/native execution.
- `VJLANG-GAP-033` remains unchecked. Imported interface returns, dynamic compositions, and escape-sensitive lifecycle remain open.
- Verification passed: local/cross-module VM/native fixtures, project build, IR, bytecode `42/42`, and grammar contract checker. Full native pipeline remains blocked by the known JSON object-keys stack-frame failure.

## Batch 596 - Cross-module interface return surface (2026-07-14)

- Surface updated: exported interface-valued function returns and direct method dispatch after import-boundary transport.
- Result: the importing module preserves the interface wrapper and the declared interface method return ABI; stale `any` inference no longer changes a string result to raw integer bits.
- `VJLANG-GAP-033` remains unchecked. Broader generic/dynamic compositions and escape-sensitive lifecycle remain open.
- Verification passed: cross-module/local VM-native fixtures, project build, IR, bytecode `42/42`, and grammar contract checker.

## Batch 597 - Interface-to-`any` round-trip surface (2026-07-14)

- Surface updated: interface wrapper transport through `any`, explicit interface recovery, and post-recovery method dispatch.
- Result: native lowering preserves the recovered variable's declared interface identity and emits interface dispatch rather than dynamic JSON member lookup. The permanent contract passes in VM and native executable modes.
- `VJLANG-GAP-033` remains unchecked. Broader dynamic composition, imported ownership, unknown-callee escape analysis, and automatic lifecycle integration remain open.
- Verification passed: `zig build`, fixture VM execution, and fixture native build/run. The full native pipeline remains subject to the known JSON object-keys stack-frame failure.

## Batch 598 - Nested interface aggregate round-trip surface (2026-07-14)

- Surface updated: interface-valued struct fields nested inside an aggregate that crosses an `any` boundary.
- Result: explicit aggregate recovery now outranks placeholder dynamic inference, so nested field access resolves the declared interface field and emits interface dispatch rather than JSON member lookup.
- `VJLANG-GAP-033` remains unchecked. Broader nested dynamic composition, imported ownership, unknown-callee escape analysis, and automatic lifecycle integration remain open.
- Verification passed: `zig build`, fixture VM execution, and fixture native build/run.

## Batch 599 - Nullable interface `any` round-trip surface (2026-07-14)

- Surface updated: nullable interface values crossing an `any` boundary, followed by non-null interface dispatch and null preservation.
- Result: nullable interface lowering canonicalizes the copied nullable type to the base interface identity, so runtime vtable lookup remains consistent without accepting mismatched ids.
- `VJLANG-GAP-033` remains unchecked. Nullable unions, imported nullable interfaces, broader dynamic composition, and automatic lifecycle integration remain open.
- Verification passed: `zig build`, fixture VM execution, and fixture native build/run.

### Batch 600 surface coverage

- Added interface-as-union-member coverage for the `any` boxing, recovery, and match-narrowing surface.
- Verified both VM and native ABI behavior with `tests/misc/testInterfaceUnionAnyRoundtripContract.vj`.
- The broader generic/union/nullable/`any` surface remains open under `VJLANG-GAP-033`.

### Batch 601 surface coverage

- Added cross-module coverage for nullable interface values, `any` boxing/recovery, and interface method dispatch.
- Verified imported implementation ownership and null preservation on VM and native paths.
- Remaining generic/union/nullable/`any` composition and lifecycle work remains open under `VJLANG-GAP-033`.

### Batch 602 surface coverage

- Added generic interface instantiation coverage from `Counter<int>` to `Transform<int>`, including method dispatch after applied local type recovery.
- Preserved substituted interface implementation ownership and canonicalized interface runtime identity for VM/native lowering.
- Generic interface union members, `any` round trips, and generic pattern narrowing remain open under `VJLANG-GAP-033`.
## Batch 603: union/interface/any representation boundary (2026-07-14)

- Closed the exercised generic interface union-member path through `any`, including type-pattern narrowing and VM/native dispatch.
- Corrected union local ABI selection, canonical interface runtime identity, specialized applied-interface method lookup, and native interface wrapper boxing.
- Remaining work includes wider generic interface return-shape combinations, nullable variants, and complete ownership/lifecycle coverage. No `VJLANG-GRAMMAR-*` status changed.
## Batch 604: generic interface fixed-return ABI boundary (2026-07-14)

- Closed the exercised non-boolean fixed-`int` return path for a generic interface union member after `any` round-trip and pattern narrowing.
- Applied interface method signatures remain specialized for semantic lowering, while runtime dispatch uses canonical interface identity.
- `T -> T` dynamic return ABI, wider argument/return combinations, and lifecycle ownership remain separate open work. No `VJLANG-GRAMMAR-*` status changed.
## Batch 605: generic interface union generic return ABI (2026-07-14)

- Closed the exercised generic interface union `T -> T` return-ABI slice with a root IR/LLVM fix and a formal VM/native fixture.
- Preserved the distinction between applied interface ownership/signature and canonical runtime interface identity.
- Verification passed for the new fixture and Batch 603/604 regression fixtures in both VM and native modes.
- Remaining surface gap: broader generic return/parameter shapes, nullable and cross-module paths, and interface ownership/lifecycle matrices remain open under `VJLANG-GAP-033`.
## Batch 606: generic interface union generic parameter ABI (2026-07-14)

- Closed the exercised aggregate generic-parameter slice with `[int]` passed through `Transform<[int]> | int`, `any`, pattern recovery, and native interface dispatch.
- Verification passed in direct VM and native execution. The full native-pipeline target remains blocked earlier by the pre-existing JSON object-keys failure at `tests/codegen/test_native_pipeline.cpp:413`; broader nullable, imported, return-shape, and lifecycle matrices remain open under `VJLANG-GAP-033`.
## Batch 607: nullable generic interface union parameter ABI (2026-07-14)

- Closed the exercised nullable generic-parameter slice with `Transform<int?> | int`, `any`, pattern recovery, null argument transport, and null return recovery.
- Direct VM/native verification passed; the full native-pipeline target remains blocked earlier by the existing JSON object-keys failure. Broader nullable/imported/lifecycle matrices remain open under `VJLANG-GAP-033`.
## Batch 608: imported nullable generic interface any round trip (2026-07-14)

- Closed the exercised cross-module nullable generic interface slice: exported `Transform<T>`, returned `Transform<int?>?`, imported `any` round trip, and dispatch all passed.
- Direct VM/native verification passed; broader imported generic/union/lifecycle matrices remain open under `VJLANG-GAP-033`, and the full native pipeline remains blocked by the existing earlier JSON object-keys failure.
## Batch 609: imported generic interface union any round trip (2026-07-14)

- Closed the exercised imported generic union slice: exported `Transform<int>`, union construction, `any` round trip, pattern narrowing, and interface dispatch all passed.
- Direct VM/native verification passed; broader imported nullable/generic/lifecycle matrices remain open under `VJLANG-GAP-033`, and the full native pipeline remains blocked by the existing earlier JSON object-keys failure.
## Batch 610: imported nullable generic interface union any round trip (2026-07-14)

- Closed the exercised imported nullable/generic/union/`any` slice with non-null narrowing and generic interface dispatch.
- Direct VM/native verification passed; broader cross-module ownership/lifecycle matrices remain open under `VJLANG-GAP-033`, and the full native pipeline remains blocked by the existing earlier JSON object-keys failure.

## 2026-07-14 Cross-module generic interface field investigation

- Status: **incomplete; no task checkbox changed**.
- Authoritative scan result: all 43 `VJLANG-GRAMMAR-*` entries in `vj-language-grammar-contract-audit.md` are complete; no grammar-contract task was selected or closed in this investigation.
- Supporting queue context: `VJLANG-GAP-033` remains unchecked and is not authoritative for grammar-contract status.
- Temporary probe covered an imported generic aggregate field `Holder<int?>.counter: Transform<int?>`, conversion through `any`, and interface dispatch after recovery.
- The first failure was a real duplicate interface wrapping at the aggregate field boundary; the guarded no-double-wrap change remains in `src/ir/ir_builder.cpp`.
- After that change, the probe still fails because the wrapper stores interface identity `324` while the recovered member call requests identity `331`. This is an unresolved cross-module generic interface identity issue, not a passing verification.
- Temporary debug logging was removed. No completion claim, grammar status change, or supporting-task completion was made.
- Required next step: fix the interface identity ownership at the semantic/IR boundary, then rerun focused VM/native verification before recording completion.

## Batch 611: cross-module generic interface field through `any` (2026-07-14)

- Completed one focused auxiliary `VJLANG-GAP-033` composition slice; the parent GAP-033 checkbox remains open.
- Root cause fixed in `src/semantic/type.cpp` and `src/ir/ir_builder.cpp`: generic interface substitution created allocation-local interface IDs and aggregate lowering could wrap an already wrapped interface value a second time. Runtime identity now belongs to the declared interface owner, and struct literal lowering preserves existing interface wrappers.
- Added `tests/misc/importedGenericInterfaceFieldModuleHelper.vj` and `tests/misc/testImportedGenericInterfaceFieldAnyRoundtripContract.vj`. The fixture exercises `Holder<int?>.counter: Transform<int?>` across an import boundary, aggregate boxing to `any`, explicit aggregate recovery, nullable argument transport, and interface dispatch.
- Registered the fixture in `tests/codegen/test_native_pipeline.cpp`.
- Verification passed: `zig build`, VM fixture execution, native fixture build/execution, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- The full native-pipeline target remains subject to the previously recorded JSON object-keys failure at `tests/codegen/test_native_pipeline.cpp:413`; direct evidence for this fixture is green.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains the sole grammar-contract status authority; broader GAP-033 ownership, escape, and lifecycle matrices remain open.

## Batch 612: cross-module non-null generic interface field parity (2026-07-14)

- Completed the next focused `VJLANG-GAP-033` composition slice; the parent GAP-033 checkbox remains open.
- Extended `tests/misc/importedGenericInterfaceFieldModuleHelper.vj` and `tests/misc/testImportedGenericInterfaceFieldAnyRoundtripContract.vj` with `Holder<int>.counter: Transform<int>` across import, `any` boxing/recovery, and interface dispatch, alongside the existing nullable case.
- Both nullable and non-null generic interface field paths pass in VM and native executable modes, confirming the declaration-owned interface identity fix covers both ABI shapes.
- The fixture remains registered as an independent native pipeline test after correcting the earlier registration placement error.
- Verification passed: VM fixture execution, native fixture build/execution, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- The full `zig build test-native-pipeline` target still stops at the pre-existing JSON object-keys failure at `tests/codegen/test_native_pipeline.cpp:413`, before this fixture.
- No `VJLANG-GRAMMAR-*` checkbox changed; broader GAP-033 lifecycle, escape, and aggregate matrices remain open.

## Batch 613: nested imported generic interface aggregate through `any` (2026-07-14)

- Completed the next focused `VJLANG-GAP-033` composition slice; the parent GAP-033 checkbox remains open.
- Extended the imported helper with `Outer<T> { holder: Holder<T> }` and added a nested `Outer<int> -> any -> Outer<int>` recovery path before dispatching `outerRecovered.holder.counter.apply(13)`.
- VM and native execution passed, covering nested aggregate traversal, declaration-owned interface identity, and non-null generic argument transport without duplicate wrapping.
- Verification passed: VM fixture execution, native fixture build/execution, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The full native pipeline remains blocked before this fixture by the existing JSON object-keys failure at `tests/codegen/test_native_pipeline.cpp:413`; broader GAP-033 lifecycle and escape analysis remain open.

## Batch 614: nested applied generic interface substitution (2026-07-14)

- Closed the exercised nested imported aggregate path: `Outer<int> -> Holder<int> -> Transform<int>` and `any` recovery.
- Preserved concrete applied interface signatures for semantic lowering and explicit generic ABI ownership for native tagged-`any` return decoding.
- Direct VM/native verification and the grammar contract checker passed. `VJLANG-GAP-033` remains open for broader ownership/lifecycle matrices; no grammar-contract status changed.

## Batch 615: nested imported nullable generic interface aggregate (2026-07-14)

## Batch 616: union pattern materialization (2026-07-14)

- Completed the focused VJLANG-GAP-033 union/any composition boundary; no surface-task or authoritative grammar status changed.
- Applied generic struct/interface substitution and concrete applied struct identity lowering now cover anonymous union recovery and Outer(value) binding.
- VM/native fixture execution, zig build, and the grammar contract checker passed; broader ownership/lifecycle matrices remain open.

## Batch 617: named generic union alias recovery (2026-07-14)

- Completed the focused `VJLANG-GAP-033` alias/union composition boundary; no surface-task or authoritative grammar status changed.
- The imported fixture covers `OuterOrInt = Outer<int> | int`, `any` recovery, `Outer(value)` dispatch, and nested generic interface invocation.
- VM/native execution, `zig build`, and the grammar contract checker passed; broader ownership/lifecycle matrices remain open.

## Batch 618: nullable aggregate union alias recovery (2026-07-14)

- Closed the exercised `VJLANG-GAP-033` nullable union/interface-wrapper boundary; no surface-task or authoritative grammar status changed.
- Fixed interface generic substitution metadata preservation for nested nullable aggregate types.
- The formal fixture covers `Outer<int?> | int -> any -> union recovery -> Outer(value)` and null dispatch; VM/native execution, `zig build`, and the grammar contract checker passed.
- Broader GAP-033 ownership/lifecycle matrices and the full native-pipeline JSON object-keys blocker remain open.

- Closed the exercised nullable nested aggregate path: `Outer<int?> -> Holder<int?> -> Transform<int?>`, `any` recovery, and null argument/return dispatch.
- Direct VM/native verification and the grammar contract checker passed.
- Historical Batch 615 note: the `Outer<int> | int` alias was open at that point; Batch 617 subsequently closes the named alias recovery slice.

## Batch 619: unknown-callee closure escape safety (2026-07-14)

- Closed the exercised unknown-callee callable-parameter escape boundary under `VJLANG-GAP-033`; no surface-task or authoritative grammar status changed.
- The permanent fixture proves a captured callback remains valid after transport through an indirect `Forwarder` call and later invocation in VM/native executable modes.
- Project build, grammar contract, discarded-closure, and captured-route regressions passed.
- Broader unknown-callee ABI breadth, automatic reclamation, aggregate ownership, and lifecycle matrices remain open.

## Batch 620: unknown-callee aggregate closure escape safety (2026-07-14)

- Closed the exercised aggregate closure escape boundary under `VJLANG-GAP-033`; no surface-task or authoritative grammar status changed.
- A typed struct containing two captured callbacks survives indirect callable transport and both callbacks remain callable after return in VM/native executable modes.
- Project build and grammar contract verification passed.
- Broader aggregate ownership, automatic reclamation, and unknown-callee ABI matrices remain open.

## Batch 621: unknown-callee closure-array escape safety (2026-07-14)

- Closed the exercised closure-array escape boundary under `VJLANG-GAP-033`; no surface-task or authoritative grammar status changed.
- A typed array containing two captured callbacks survives indirect callable transport, and both entries remain callable after return in VM/native executable modes.
- Project build and grammar contract verification passed.
- Broader automatic reclamation, aggregate ownership, and unknown-callee ABI matrices remain open.

## Batch 622: dynamic JSON sidecar removal ownership (2026-07-14)

- Completed a focused GAP-033 lifecycle boundary without changing any surface-task or authoritative grammar checkbox.
- `vj_builtin_json_object_remove_value` now removes runtime-only dynamic sidecars as well as serializable JSON-tree entries. The native regression confirms deleted closure sidecars are no longer readable and release their recursive ownership immediately.
- Verification passed: `zig build test-native-runtime-strings` (`31/31`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic object/array lifetime, aggregate ownership, unknown-callee ABI, and general escape analysis remain open.

## Batch 623: dynamic sidecar key ownership during replacement (2026-07-14)

- Completed a focused GAP-033 JSON mutation ownership boundary without changing any surface-task or authoritative grammar checkbox.
- Runtime-only sidecar removal now releases registered boxed key strings through the owning registry and clears the vacated ownership slot. Scalar JSON replacement preserves the new value and releases the old closure sidecar.
- Verification passed: `zig build test-native-runtime-strings` (`32/32`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic object/array lifetime, aggregate ownership, unknown-callee ABI, and general escape analysis remain open.

## Batch 624: native aggregate field-name replacement ownership (2026-07-14)

- Completed a focused GAP-033 aggregate field ownership boundary without changing any surface-task or authoritative grammar checkbox.
- Native object field-name replacement now releases the previous name allocation and preserves lookup of the replacement name and existing value.
- Verification passed: `zig build test-native-runtime-strings` (`33/33`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic object/array lifetime, aggregate ownership, unknown-callee ABI, and general escape analysis remain open.

## Batch 625: dynamic aggregate parallel-storage growth (2026-07-14)

- Completed a focused GAP-033 aggregate storage boundary without changing any surface-task or authoritative grammar checkbox.
- Native dynamic-object growth now expands all three parallel stores together and preserves safe field-name assignment/lookup after growth from zero capacity.
- Verification passed: `zig build test-native-runtime-strings` (`34/34`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic object/array lifetime, aggregate ownership, unknown-callee ABI, and general escape analysis remain open.

## Batch 626: legacy and boxed array growth ownership (2026-07-14)

- Completed a focused GAP-033 legacy/boxed array storage boundary without changing any surface-task or authoritative grammar checkbox.
- Both array representations now grow value and recursive ownership storage together, with closure-containing regressions crossing the initial capacity and cleanup verification.
- Verification passed: `zig build test-native-runtime-strings` (`36/36`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic object/array lifetime, aggregate ownership, unknown-callee ABI, and general escape analysis remain open.

## Batch 627: dynamic JSON sidecar table growth (2026-07-14)

- Completed a focused GAP-033 dynamic sidecar storage boundary without changing any surface-task or authoritative grammar checkbox.
- Runtime-only JSON sidecar table growth now guards all parallel allocation sizes; five closure sidecars cross the initial capacity and cleanup releases them after the returned-value ownership is balanced.
- Verification passed: `zig build test-native-runtime-strings` (`37/37`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic object/array lifetime, aggregate ownership, unknown-callee ABI, and general escape analysis remain open.

## Batch 628: dynamic sidecar key failure-path ownership (2026-07-14)

- Surface follow-up: dynamic object sidecar key registration and value-retention failure now share registry-aware ownership rollback.
- The fix is in `src/runtime/vj_native_runtime.cpp`; it prevents stale boxed-key registry entries and cleanup double-free behavior.
- Focused native runtime tests, `zig build`, and the grammar-contract checker passed. This is evidence for open `VJLANG-GAP-033`; it does not alter grammar task status.

## Batch 629: aggregate constructor overflow ownership boundary (2026-07-14)

- Surface follow-up: native aggregate constructors now reject overflowing dynamic-object/array capacities and boxed-string lengths before ownership registration.
- The new constructor-overflow regression, `zig build`, and grammar contract checker passed (`38/38` for native runtime).
- This closes one bounded ownership-failure slice only; it does not close the broader `VJLANG-GAP-033` lifecycle/escape surface and does not change authoritative grammar status.

## Batch 630: boxed string representable-length regression (2026-07-14)

- Surface follow-up: `vj_box_string_value` now has explicit regression coverage for rejecting an `INT64_MAX` length before copying or registry insertion.
- Verification passed: native runtime `39/39`, `zig build`, and the grammar contract checker.
- This is a bounded GAP-033 ownership-failure slice only; authoritative grammar status was unchanged.

## Batch 631: tagged-any dynamic-object ownership parity (2026-07-14)

- Surface follow-up: dynamic-object handles crossing the tagged-int any compatibility representation now preserve nested closure ownership when stored in native aggregates.
- The focused lifecycle regression passed with native runtime `40/40`; `zig build` and the grammar contract checker passed.
- This closes one representation-parity slice only; GAP-033 automatic lifecycle, aggregate ownership, and escape analysis remain open.

## Batch 632: raw object JSON-setter aggregate ownership (2026-07-14)

- Surface follow-up: writing nested aggregates through the raw-object JSON setter now preserves recursive closure ownership and has failure-safe replacement behavior.
- Native runtime `41/41`, `zig build`, and the grammar contract checker passed.
- This closes one bounded GAP-033 setter/ownership slice only; authoritative grammar status was unchanged.

## Batch 633: legacy array JSON-setter aggregate ownership (2026-07-14)

- Surface follow-up: legacy array element replacement through the JSON setter now preserves recursive closure ownership and keeps parallel storage synchronized.
- Native runtime `42/42`, `zig build`, and the grammar contract checker passed.
- This closes one bounded GAP-033 setter/ownership slice only; authoritative grammar status was unchanged.

## Batch 634: JSON array push result propagation (2026-07-14)

- Surface follow-up: JSON array push no longer masks failed native insertion or ownership retention.
- Native runtime `43/43`, `zig build`, and the grammar contract checker passed.
- This is a bounded GAP-033 API failure-propagation slice only; authoritative grammar status was unchanged.

## Batch 635: tagged-any dynamic-object JSON conversion parity (2026-07-14)

- Surface follow-up: tagged-any dynamic objects now preserve object shape during native JSON conversion.
- Native runtime `44/44`, `zig build`, and the grammar contract checker passed.
- This closes one bounded GAP-033 representation/serialization slice only; authoritative grammar status was unchanged.


## Batch 636: Tagged-any dynamic object text conversion (2026-07-14)

- Surface evidence: ordinary native text conversion now agrees with JSON conversion for tagged-any dynamic object identity.
- Root cause was fixed in the native runtime classification order; no workaround path was introduced.
- Verification passed: 45/45 native runtime tests, grammar contract checker, and `zig build`.
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; no `VJLANG-GRAMMAR-*` status changed.


## Batch 637: boxed-array JSON setter ownership parity (2026-07-14)

- Surface evidence: the boxed-array JSON setter path is now covered by the same recursive nested-ownership contract already exercised for raw objects and legacy arrays.
- The regression passed with native runtime 46/46, grammar contract checker, and `zig build`.
- This is a bounded GAP-033 parity slice only; the authoritative audit remains the sole status source and no `VJLANG-GRAMMAR-*` status changed.


## Batch 638: iterator-returned closure ownership (2026-07-14)

- Surface evidence: iterator-returned closures now survive source-array cleanup until the caller releases the result.
- The fix covers both legacy and boxed array storage and passed native runtime 47/47, grammar contract checking, and `zig build`.
- This is a bounded GAP-033 escape/lifecycle slice only; the authoritative audit remains the sole status source and no `VJLANG-GRAMMAR-*` status changed.


## Batch 639: legacy JSON array getter ownership parity (2026-07-14)

- Surface evidence: a closure returned from a legacy JSON array getter remains valid after the source array is cleaned up.
- The fix restores parity with boxed arrays and passed native runtime 48/48, grammar contract checking, and `zig build`.
- This is a bounded GAP-033 escape/lifecycle slice only; the authoritative audit remains the sole status source and no `VJLANG-GRAMMAR-*` status changed.


## Batch 640: JSON value-path array ownership parity (2026-07-14)

- Surface evidence: `json.getValuePath` now has legacy/boxed array parity for indexed traversal and closure ownership.
- The dual-path regression passed with native runtime 49/49, grammar contract checking, and `zig build`.
- This is a bounded GAP-033 composition/lifecycle slice only; the authoritative audit remains the sole status source and no `VJLANG-GRAMMAR-*` status changed.


## Batch 641: JSON value-path runtime sidecar parity (2026-07-14)

- Surface evidence: direct JSON object access and value-path access now agree for runtime-only sidecar keys, including closure ownership.
- The sidecar path regression passed with native runtime 50/50, grammar contract checking, and `zig build`.
- This is a bounded GAP-033 composition/lifecycle slice only; the authoritative audit remains the sole status source and no `VJLANG-GRAMMAR-*` status changed.


## Batch 642: raw dynamic-object JSON value-path parity (2026-07-14)

- Surface evidence: value-path field traversal now agrees with direct raw-object field access for dynamic object handles.
- The raw-object lifecycle regression passed with native runtime 51/51, grammar contract checking, and `zig build`.
- This is a bounded GAP-033 composition/lifecycle slice only; the authoritative audit remains the sole status source and no `VJLANG-GRAMMAR-*` status changed.


## Batch 643: value-path intermediate failure ownership (2026-07-14)

- Surface evidence: failed multi-segment paths now preserve canonical null behavior without leaking intermediate closure ownership.
- The failed-path regression passed with native runtime 52/52, grammar contract checking, and `zig build`.
- This is a bounded GAP-033 lifecycle slice only; the authoritative audit remains the sole status source and no `VJLANG-GRAMMAR-*` status changed.

## Batch 644: nested array-to-object value-path ownership (2026-07-14)

- Surface evidence added for nested value paths from legacy/boxed arrays into raw dynamic-object closure fields (`[0].handler`).
- Final-segment ownership is retained after source cleanup; intermediate segments are not over-retained.
- Verification passed: `zig build test-native-runtime-strings` 53/53, grammar contract checker, and `zig build`.
- Supporting TODO status is non-authoritative. No `VJLANG-GRAMMAR-*` status changed; `VJLANG-GAP-033` remains open.

## Batch 645: generic alias composition substitution (2026-07-14)

- Surface evidence added for generic alias -> applied struct -> nullable array composition, including contextual literal typing and native lowering.
- The semantic layer now preserves alias/struct ownership boundaries and does not reapply applied arguments to materialized fields.
- Verification passed: generic unit/integration/type-alias suites, VM/native fixtures, native runtime 53/53, grammar checker, and `zig build`.
- Supporting TODO status is non-authoritative. No `VJLANG-GRAMMAR-*` status changed; `VJLANG-GAP-033` remains open.

## Batch 646: generic aggregate closure escape through any (2026-07-14)

- Surface evidence added for `CallbackBox<int>` closure-field transport through an explicitly instantiated generic forwarder and `any` recovery.
- Both VM and native product paths succeeded; unsupported uninstantiated higher-order generic inference remains explicitly outside this slice.
- Supporting TODO status is non-authoritative. No `VJLANG-GRAMMAR-*` status changed; `VJLANG-GAP-033` remains open.
## Batch 647: generic callable argument surface (2026-07-14)

- Closed the bounded GAP-033 surface gap for passing an uninstantiated generic function value through a higher-order generic call.
- `forwardBox(identityBox, box)` now specializes the callable argument from the expected function signature and the concrete aggregate argument, including closure fields and `any` recovery.
- Verification passed across VM, native, generic, type-alias, native-runtime, build, and grammar-contract checks. Remaining GAP-033 matrix items and GAP-034 are still open; the total audit remains authoritative.
## Batch 648: cross-module generic callable surface (2026-07-14)

- Added cross-module VM/native evidence for `forward(identity, box)` where both the forwarder and generic function value are imported.
- The evidence covers generic aggregate closure transport and `any` boxing/recovery without explicit type arguments.
- This closes only the bounded GAP-033 module-boundary slice; broader union/nullable/`any`, ownership, ABI, and formatter matrices remain open.
- Focused VM/native verification passed. The aggregate native pipeline remains non-green at the pre-existing `json_object_keys` failure in `tests/codegen/test_native_pipeline.cpp:413`.
## Batch 649: nullable/union generic callable surface (2026-07-14)

- Permanent VM/native fixture now covers `CallbackBox<int?>` and `CallbackBox<int | string>` through imported `forward(identity, box)`.
- Closure fields survive `any` boxing/recovery in both compositions without compatibility workarounds.
- Remaining GAP-033 ownership, ABI, serialization, formatter, and lifecycle matrices stay open.
- Focused VM/native and grammar checks passed; the 249-test aggregate still stops at `tests/codegen/test_native_pipeline.cpp:413` before this test.

## Batch 650: native generic-interface dispatch surface correction (2026-07-14)

- Supporting surface evidence only; the authoritative audit remains the sole status source.
- Dynamic-array IR storage now treats the semantic dynamic-size sentinel as unsized storage rather than converting it to `SIZE_MAX`; the native JSON object-keys baseline is no longer the current blocker.
- Imported generic function and method surfaces now retain declaration-owned generic signatures and receiver ownership across module lookup. Focused VM/native regressions and the grammar checker passed.
- The 249-test native aggregate passes the former JSON cases and reaches `tests/codegen/test_native_pipeline.cpp:3835`, where `testGenericInterfaceUnionAnyRoundtripContract.vj` passes VM but fails native pattern dispatch at runtime.
- Historical Batch 648/649 references to `tests/codegen/test_native_pipeline.cpp:413` remain historical evidence only. `VJLANG-GAP-033` remains open for the native generic interface/union/`any` ABI and lifecycle matrix; `VJLANG-GAP-034` remains open. No `VJLANG-GRAMMAR-*` status changed.

## Batch 651: native generic interface and imported enum surface correction (2026-07-14)

- Supporting surface evidence only; the authoritative audit remains the sole status source.
- Native generic interface returns now retain dynamic ABI semantics when the declaration return is generic, and imported generic declaration ownership is resolved from the owning module symbol table.
- Focused interface, imported generic-field, and generic-enum-shape paths passed VM/native; `zig build` and the grammar checker passed; authority scan remains `43` entries with `0` unchecked.
- The native aggregate's current first failure is `native_pipeline_runs_cross_module_nested_generic_enum_json_nested_fields_contract` at `tests/codegen/test_native_pipeline.cpp:3835`, after the prior JSON and interface cases pass. The failure is `nested generic enum nested JSON array getter mismatch`; GAP-033/GAP-034 remain open and no grammar task status changed.

## Batch 652: native nested generic JSON array surface evidence (2026-07-14)

- Supporting surface evidence only; the authoritative audit remains the sole status source.
- Corrected native variant/`any` payload transport so imported nested generic enum array destructuring sees the same boxed array representation as its guard path. Boxed arrays with an integer-tagged pointer are classified from the live boxed-object registry; legacy dynamic-array integer handles retain their existing ABI.
- The focused native fixture passed, `zig build` passed, and the grammar contract checker passed. The authority scan remains 43 entries with 0 unchecked.
- The 249-test native aggregate now passes the former nested generic JSON-array case and stops at `native_pipeline_rejects_unmaterialized_comptime_inputs` at `tests/codegen/test_native_pipeline.cpp:2763`. GAP-033 remains open for residual composition work; GAP-034 remains open. No grammar task status changed.

## Batch 653 - Product-path comptime diagnostics and imported operator linkage

- Scope: continue the bounded native-pipeline verification slice for grammar-contract evidence. The authoritative audit remains the sole status authority; no `VJLANG-GRAMMAR-*`, `VJLANG-GAP-033`, or `VJLANG-GAP-034` checkbox is changed by this batch.
- Root cause fixed: the legacy `vj run` semantic path skipped `EXPR_COMPTIME` during semantic type resolution, so it could miss the primary compile-time diagnostic that the direct type-checker path emitted. `SemanticAnalyzer` now retains the current program, evaluates pure comptime expressions with the current program and module loader, and reports the same diagnostic contract for unsupported comptime expressions and blocks.
- Root cause fixed: imported struct operator methods used the AST method-name pointer directly as `Symbol::link_name`. Operator names on that path were not a stable normalized linkage name, and native execution could interpret the operator function body text as a variable name. Imported struct methods now reuse the owning module semantic symbol's normalized `link_name` when available.
- Verification passed: `zig build`.
- Verification passed: `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testMethodGenericClosureComptimeInvalid.vj` emitted `comptime evaluation failed: function is not available at compile time` and exited nonzero as the expected negative case.
- Verification passed: `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testImportedOperatorOverloadContract.vj` completed successfully after rebuilding the module graph.
- Verification result: `zig build test-native-pipeline` advanced beyond the earlier unmaterialized-comptime failure and the imported-operator failure. The mutating-operator contract also passed. The current first remaining failure is `native_pipeline_runs_native_typed_union_nullable_catch_contract`, where the generated native executable exits with signal 11; LLDB identifies the immediate invalid handle as `arr_ptr(h=4097)` in `src/runtime/vj_native_runtime.cpp`, indicating the native typed union/nullable catch exception-array handle contract still needs a root-cause fix.
- Status: implementation and focused verification for this batch are complete, but the broader GAP-033/GAP-034 acceptance remains open because the full native pipeline is not green and the next native catch failure is unresolved.

## Batch 654 - Native catch primitive/aggregate ownership boundary

- Scope: continue `VJLANG-GAP-033` composition work from the authoritative audit. No `VJLANG-GRAMMAR-*`, `VJLANG-GAP-033`, or `VJLANG-GAP-034` checkbox is marked complete in this batch.
- Root cause fixed: native catch binding ownership now preserves the declared primitive/named IR or semantic type instead of defaulting every typed catch variable to string.
- Root cause fixed: native dynamic-value ownership traversal no longer treats arbitrary integer payloads as legacy array handles, and no longer probes arbitrary non-NaN floating-point bits as object pointers. Dynamic array/object handles must be registered before traversal.
- Root cause fixed at the runtime boundary: `arr_ptr` and `obj_ptr` now validate registered dynamic handle ownership before dereferencing and checking object magic, preventing raw scalar bits from entering pointer probes.
- Verification passed: `zig build`.
- Verification passed: native int, bool, float, array, union, and nullable catch minimal matrix.
- Verification passed: `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTypedCatchUnionNullableContract.vj`.
- Verification passed: `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTypedCatchPrimitiveValuesContract.vj`.
- Historical pipeline result at that checkpoint: `zig build test-native-pipeline` passed all native exception/catch combinations, primitive values, finally/rethrow cases, destructuring, array literal composition, and the earlier comptime/imported-operator boundaries, then reached `native_pipeline_runs_object_literal_composition_contract`. This is historical evidence, not the current pipeline status.
- Status: this bounded ownership/catch slice is verified, but GAP-033 and GAP-034 remain open pending the current object-literal native failure and the broader supporting-task matrix.
## Current cross-document status snapshot (2026-07-14)

- This document is supporting evidence only; the total audit remains the sole grammar-contract status authority.
- Authority scan: all 43 `VJLANG-GRAMMAR-*` mainline tasks are checked (`43/43`); no grammar-contract checkbox changed.
- `VJLANG-GAP-033` and `VJLANG-GAP-034` remain open. This surface todo has `141/651` unchecked supporting items.
- Last full native-pipeline verification: Batch 657 passed `249/249`. Batches 658-667 changed only async/native-runtime ownership paths and were verified with focused suites; the full native pipeline has not been rerun after those changes, so no newer pipeline result is claimed here.
- Older pipeline failure descriptions remain historical evidence and do not define the current status.
## Batch 655 - Native aggregate storage and array-to-any ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole grammar-contract status authority. No grammar or GAP checkbox changed.
- Closed the native local-slot overlap that corrupted aggregate handles during object-literal composition.
- Closed the array-to-`any` ownership boundary while preserving separate legacy raw-array and boxed-array representations.
- Verified `zig build`, VM/native object-literal and cross-module clone/merge fixtures, and the grammar contract checker.
- The current native-pipeline first failure is `native_pipeline_runs_generic_impl_semantic_contract`, with semantic generic-impl call/comparison errors. GAP-033 and GAP-034 remain open.

## Batch 656 - Generic impl method signature ownership (2026-07-14)

- Supporting surface evidence only; the authoritative audit remains the sole status source.
- Closed the local/imported generic impl member-signature ownership gap by reusing semantic canonical function types rather than AST-rebuilt method types.
- Focused VM/native local, imported, and namespace-imported generic impl fixtures passed; `zig build` and the grammar contract checker passed; authority remains `TOTAL=43 UNCHECKED=0`.
- The 249-test native aggregate passes these generic impl cases and now first stops at `native_pipeline_runs_imported_comptime_generic_method_contract` (`tests/misc/testComptimeImportedGenericMethodContract.vj`). GAP-033/GAP-034 remain open and no grammar task status changed.

## Batch 657 - Imported generic comptime method type ownership (2026-07-14)

- Supporting surface evidence only; the authoritative audit remains the sole status source.
- Closed the imported generic comptime-method type-flag and declaration-ownership gap without compatibility shims.
- Focused VM/native method and generic impl fixtures passed; grammar checker passed; the full native aggregate passed `249/249`; authority remains `TOTAL=43 UNCHECKED=0`.
- GAP-033 and GAP-034 remain open for the remaining supporting surface matrix, and no grammar task status changed.

## Current auxiliary status snapshot after Batch 657 (2026-07-14)

- This document is supporting surface evidence only; the authoritative audit remains the sole grammar-contract status source.
- Surface todo checkbox inventory: `510` checked, `141` unchecked. Mainline authority remains `43/43` checked.
- Batch 657 and native pipeline `249/249` are verified. The earliest still-unclosed surface item is the canonical named type-pattern contract; it remains a deliberate syntax/design boundary and is not implied complete by current literal-pattern coverage.

## Batch 658: async/thread root ownership boundary (2026-07-14)

- Surface audit result: `VjFuture`/`VjAsyncTask` currently carry raw result bits and raw error pointers across executor boundaries, while future reference counting covers only the future object. No aggregate retain/release or worker-thread root registration is exercised by the async suite.
- Verification baseline passed: `zig build test-async` `29/29`, `zig build`, and the grammar contract checker. This is evidence only and does not close the surface gap.
- The async/thread-root and broader aggregate ownership item remains `audit-required`. The next implementation must use the actual VJ/native ownership registry and add aggregate cross-thread coverage; no status checkbox changed.

## Batch 659: async payload ownership contract (2026-07-14)

- Surface evidence: async futures now capture explicit value/error ownership hooks and release retained payloads with the final future reference.
- A separate-thread promise resolver regression passed with the main async suite at `30/30`; `zig build` and the grammar contract checker also passed.
- The async transport lifecycle is no longer an unowned raw-payload boundary. The remaining `audit-required` slice is native registry classification and aggregate-handle integration; no surface checkbox changed.

## Batch 660: native async aggregate registry adapter (2026-07-14)

- Surface evidence: native async hooks now classify registered raw dynamic and boxed aggregate values through the existing registry; cleanup is deferred while a future-held root is live.
- Cross-thread native raw-array integration passed with native runtime `54/54`, async `30/30`, and native pipeline `249/249`; project build and grammar checker also passed.
- The wider aggregate ownership item remains `audit-required` for packed combinator results, errors, task arguments, and nested closure/JSON combinations. No surface checkbox changed.

## Batch 661: future_all packed-result ownership (2026-07-14)

- Surface evidence: packed `future_all` results now have deterministic input ordering and a future-owned destructor; reject paths release the internal buffer.
- Verification passed: async `31/31`, `zig build`, and grammar contract checker.
- Error, task-argument, race/then/catch, and wider aggregate ownership remain `audit-required`; no surface checkbox changed.

## Batch 662: task-argument and error payload ownership (2026-07-14)

- Surface evidence: task argument ownership is now explicit through owned create/spawn APIs; reject errors retain/release across a separate completion thread.
- Verification passed: async `33/33`, `zig build`, and grammar contract checker.
- Native error ABI, aggregate task-argument classification, and race/then/catch combinations remain `audit-required`; no surface checkbox changed.

## Batch 663: native task arguments and combinator ownership (2026-07-14)

- Surface evidence: explicit native task-argument value-bit ownership is now connected to aggregate registry roots; `race` promise/state cleanup and `race/then/catch` payload balance are verified.
- Verification passed: async `34/34`, native runtime `55/55`, `zig build`, and grammar contract checker.
- Cancellation, pending waiter removal, native error ABI, and wider nested aggregate ownership remain `audit-required`; no surface checkbox changed.

## Batch 664: cancellation and pending waiter ownership (2026-07-14)

- Surface evidence: cancellation now delivers terminal notification and pending callback registration owns a future reference until notification.
- Verification passed: async `35/35`, native runtime `55/55`, `zig build`, and grammar contract checker.
- Native error ABI and abandoned-waiter cleanup remain `audit-required`; no surface checkbox changed.

## Batch 665: abandoned callback-owner lifetime (2026-07-14)

- Surface evidence: a pending callback survives caller-side future release because the waiter owns a future reference until notification.
- Verification passed: async `36/36`, native runtime `55/55`, `zig build`, and grammar contract checker.
- Explicit unsubscribe/removal and native error ABI remain `audit-required`; no surface checkbox changed.

## Batch 666: explicit waiter subscription removal (2026-07-14)

- Surface evidence: pending callbacks can now be removed by subscription token; removal after notification is rejected without double-release.
- Verification passed: async `37/37`, native runtime `55/55`, `zig build`, and grammar contract checker.
- Native typed error ABI and wider aggregate/error ownership remain `audit-required`; no surface checkbox changed.

## Batch 667: native typed error wrapper and ABI classification (2026-07-14)

- Surface evidence: registered native async error wrappers now have explicit identity and root ownership; unregistered `void*` values remain opaque and safe.
- Verification passed: native runtime `56/56`, async `37/37`, `zig build`, and grammar contract checker.
- Untyped external errors and wider nested error/aggregate paths remain `audit-required`; no surface checkbox changed.

## Batch 668: nested native typed-error aggregate ownership (2026-07-14)

- Surface evidence: a registered native async error wrapper now retains a dynamic object containing a nested closure across a separate-thread rejection.
- Source-field removal and final promise destruction verify recursive closure retention and reclamation without duplicate release.
- Verification passed: native runtime `57/57`, async `37/37`, `zig build`, and grammar contract checker.
- Untyped external errors and wider composed matrices remain `audit-required`; no surface checkbox changed.

## Batch 669: untyped external error ABI boundary (2026-07-14)

- Surface evidence: unregistered external error pointers remain opaque and non-owning across native async rejection; the runtime never dereferences or releases them.
- Sentinel regression preserves the pointer unchanged and leaves typed-error and aggregate-root registries empty after cleanup.
- Verification passed: native runtime `58/58`, async `37/37`, `zig build`, and grammar contract checker.
- Wider generic/union/nullable/`any` composed matrices remain `audit-required`; no surface checkbox changed.

## Batch 670: async/thread-root surface synchronization (2026-07-14)

- Closed the exercised async/thread-root surface: future payload ownership,
  cross-thread resolution, native registry roots, task arguments,
  combinators, waiter removal, and typed/untyped error cleanup.
- Verification passed: async `37/37` and native runtime `58/58`.
- Broader aggregate ownership and lifecycle combinations remain
  `audit-required`.

## Batch 671: future_all packed aggregate ownership (2026-07-14)

- Closed the exercised `future_all` packed aggregate element ownership path:
  each source value retains its owner through the combined future and is
  released when the packed result is destroyed.
- The public values-pointer ABI remains unchanged.
- Verification passed: native runtime `59/59`, async `37/37`, `zig build`, and
  the grammar contract checker.
- Wider aggregate ownership and lifecycle combinations remain
  `audit-required`.

## Batch 672: derived future aggregate ownership (2026-07-14)

- Closed the exercised aggregate transport paths through `future_race` and
  `future_then`; source release does not reclaim the winner/mapped value before
  the derived future is released.
- Verification passed: native runtime `60/60`, async `37/37`, `zig build`, and
  the grammar contract checker.
- Wider aggregate ownership and lifecycle combinations remain
  `audit-required`.

## Batch 673: future_catch aggregate error/recovery ownership (2026-07-14)

- Closed the exercised typed-error recovery path through `future_catch`:
  registered error roots and aggregate recovery values survive catch handling
  and are reclaimed exactly once.
- Verification passed: native runtime `61/61`, async `37/37`, `zig build`, and
  the grammar contract checker.
- Wider aggregate ownership and lifecycle combinations remain
  `audit-required`.

## Batch 674: future_catch typed-error propagation ownership (2026-07-14)

- Closed the exercised replacement typed-error propagation path through
  `future_catch`; source and replacement error roots survive the correct
  future boundaries and are reclaimed exactly once.
- Verification passed: native runtime `62/62`, async `37/37`, `zig build`, and
  the grammar contract checker.
- Wider aggregate ownership and lifecycle combinations remain
  `audit-required`.

## Batch 675 verification (2026-07-14)

- Verified the imported generic nullable-union array surface through an
  `any` boundary, mutation, and JSON roundtrip in both VM and native paths.
- The focused native pipeline completed with `250/250` passing tests.
- Broader generic/nullable/union array combinations remain audit-required.

## Batch 676 verification (2026-07-14)

- Verified the async aggregate surface when `future_all` rejects after other
  aggregate inputs have completed, including typed aggregate error transport
  and cleanup.
- Native runtime verification passed `63/63`; the full native pipeline passed
  `250/250`.
- Wider aggregate/lifecycle combinations remain audit-required.

## Batch 677 verification (2026-07-14)

- Verified typed aggregate-error transport through `future_race` winner
  selection and `future_then` mapper rejection.
- Native runtime verification passed `64/64`; the full native pipeline passed
  `250/250`.
- Wider async aggregate/lifecycle combinations remain audit-required.

## Batch 678 verification (2026-07-14)

- Verified source typed aggregate-error propagation through `future_then` and
  derived-future ownership after source release.
- Native runtime verification passed `65/65`; the full native pipeline passed
  `250/250`.
- Wider async aggregate/lifecycle combinations remain audit-required.

## Batch 679 verification (2026-07-14)

- Verified the `future_catch` consumed typed aggregate-error surface and
  fallback resolution after source future release.
- Native runtime verification passed `66/66`; the full native pipeline passed
  `250/250`.
- Wider async aggregate/lifecycle combinations remain audit-required.

## Batch 680 verification (2026-07-14)

- Verified cross-thread aggregate resolution through `future_then` and
  derived-future ownership after source and promise release.
- Native runtime verification passed `67/67`; the full native pipeline passed
  `250/250`.
- Wider async aggregate/lifecycle combinations remain audit-required.

## Batch 681 verification (2026-07-14)

- Verified cross-thread aggregate winner selection through `future_race` and
  cleanup of the pending loser after derived-future completion.
- Native runtime verification passed `68/68`; the full native pipeline passed
  `250/250`.
- Wider async aggregate/lifecycle combinations remain audit-required.

## Batch 682 verification (2026-07-14)

- Verified derived-future ownership context inheritance for `future_then` and
  `future_catch` when source and derived promises use different runtime hooks.
- Native runtime verification passed `69/69`; the full native pipeline passed
  `250/250`.
- Wider async aggregate/lifecycle combinations remain audit-required.

## Batch 683 verification (2026-07-14)

- Verified `future_race` derived-future ownership inheritance from the winning
  input across runtime contexts and callback cleanup.
- Native runtime verification passed `70/70`; the full native pipeline passed
  `250/250`.
- Wider async aggregate/lifecycle combinations remain audit-required.

## Batch 684 verification (2026-07-14)

- Completed the `future_all` aggregate ownership surface slice: each packed element inherits and releases the ownership of its originating input future across runtime contexts.
- Verification passed: native runtime `71/71`; full native pipeline `250/250`.
- The authoritative grammar-contract task sequence remains `43/43` checked; broader aggregate ownership lifecycle coverage remains pending.

## Batch 685 verification (2026-07-14)

- Completed the heterogeneous nested aggregate surface slice for `future_all`: nested closure ownership in an object and independent array ownership are both preserved and released across runtime contexts.
- Verification passed: native runtime `72/72`; full native pipeline `250/250`.
- The authoritative grammar-contract task sequence remains `43/43` checked; broader aggregate ownership lifecycle coverage remains pending.

## Batch 686 verification (2026-07-14)

- Completed the `future_all` rejection surface slice: the first rejecting input transfers its ownership context to the aggregate future, preserving nested typed-error aggregates across runtime contexts.
- Verification passed: native runtime `73/73`; full native pipeline `250/250`.
- The authoritative grammar-contract task sequence remains `43/43` checked; broader aggregate ownership lifecycle coverage remains pending.

## Batch 687 verification (2026-07-14)

- Completed the nested task-argument surface slice: an object with a closure survives task scheduling and worker execution, then releases through the result future without a leaked nested closure.
- Verification passed: native runtime `74/74`; full native pipeline `250/250`.
- The authoritative grammar-contract task sequence remains `43/43` checked; broader aggregate ownership lifecycle coverage remains pending.

## Batch 688 verification (2026-07-14)

- Completed the executor-drain surface slice: queued nested task arguments release their object and closure ownership when the executor is destroyed before execution.
- Verification passed: native runtime `75/75`; full native pipeline `250/250`.
- The authoritative grammar-contract task sequence remains `43/43` checked; broader aggregate ownership lifecycle coverage remains pending.

## Batch 689 verification (2026-07-14)

- Completed the cancelled-task surface slice: task result return/throw paths cannot overwrite cancellation, and nested aggregate ownership is released correctly when cancellation wins.
- Verification passed: native runtime `76/76`; full native pipeline `250/250`.
- The authoritative grammar-contract task sequence remains `43/43` checked; broader aggregate ownership lifecycle coverage remains pending.

## Batch 690 verification (2026-07-14)

- Completed the normal `vj_async_throw` surface slice: nested typed-error ownership survives worker rejection and is released through the result future.
- Verification passed: native runtime `77/77`; full native pipeline `250/250`.
- The authoritative grammar-contract task sequence remains `43/43` checked; broader aggregate ownership lifecycle coverage remains pending.

## Batch 691 verification (2026-07-14)

- Completed the cancelled `vj_async_throw` surface slice: cancellation wins without future error registration or nested typed-error ownership leakage.
- Verification passed: native runtime `78/78`; full native pipeline `250/250`.
- The authoritative grammar-contract task sequence remains `43/43` checked; broader aggregate ownership lifecycle coverage remains pending.

## Supporting-audit boundary (2026-07-14)

- Surface evidence is synchronized through Batch 701; the authoritative grammar-contract sequence remains `43/43` checked.
- Batch 692 closed the `future_all` input-cancellation surface. The next async surface work is broader aggregate combinator cancellation and lifecycle coverage.
## Batch 692 verification (2026-07-14)

- Closed the `future_all` cancellation surface slice: source cancellation propagates to the combined future, external aggregate cancellation is terminal, and cancelled aggregate payloads do not invoke resolved-only destruction.
- Root cause and regression are covered by `src/runtime/async.cpp` and `tests/runtime/test_async.cpp`.
- Verification passed: async `39/39`, native runtime `78/78`, native pipeline `250/250`, and the VJ language contract gate.
- Remaining wider aggregate ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 693 verification (2026-07-14)

- Closed the `future_race` cancellation surface slice: a cancelled source is propagated as cancellation instead of a fabricated zero value, and external aggregate cancellation is terminal.
- Root cause and regression are covered by `src/runtime/async.cpp` and `tests/runtime/test_async.cpp`.
- Verification passed: async `41/41`, native runtime `78/78`, native pipeline `250/250`, and the VJ language contract gate.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 700 verification (2026-07-14)

- Advanced the `future_all` cancellation surface with partial nested ownership, external aggregate cancellation, and later source completion.
- Verified cleanup is deferred to the final source callback and remains exactly-once for the nested object/closure and array roots.
- Verification passed: async `47/47`, native runtime `83/83`, and the VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 701 verification (2026-07-14)

- Advanced the `future_then` cancellation surface with a nested object/closure source value resolved after external derived-future cancellation.
- Verified the source aggregate remains owned until source release, the cancelled derived future remains terminal, and all nested roots return to zero without double release.
- Verification passed: native runtime `84/84` and the VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 702 verification (2026-07-14)

- Advanced the `future_catch` cancellation surface with a nested typed-error object/closure source rejected after external derived-future cancellation.
- Verified the source error aggregate remains owned until source release, the cancelled derived future remains terminal, and all nested roots return to zero without double release.
- Verification passed: native runtime `85/85` and the VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 703 verification (2026-07-14)

- Advanced the `future_catch` cancellation surface with a handler-produced recovery aggregate after external derived-future cancellation.
- Verified failed result-state resolution releases the temporary recovery aggregate, source typed-error ownership remains live until source release, and nested roots return to zero without double release.
- Verification passed: native runtime `86/86` and the VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 704 verification (2026-07-14)

- Advanced the `future_race` cancellation surface with an externally-cancelled race followed by a nested object/closure late winner and pending loser.
- Verified the cancelled race does not retain the late winner, source ownership lasts until source release, and loser callback references are cleaned without double release.
- Verification passed: native runtime `87/87` and the VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 705 verification (2026-07-14)

- Advanced the `future_race` cancellation surface with a late nested typed-error winner after external race cancellation.
- Verified failed result rejection releases temporary error ownership, source error ownership lasts until source release, and loser callback references are cleaned without double release.
- Verification passed: native runtime `88/88` and the VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 694 verification (2026-07-14)

- Closed the `future_then`/`future_catch` cancellation surface slice: cancellation is propagated as its own terminal state, mapper/handler execution is skipped, and external derived cancellation remains terminal.
- Root cause and regression are covered by `src/runtime/async.cpp` and `tests/runtime/test_async.cpp`.
- Verification passed: async `45/45`, native runtime `78/78`, native pipeline `250/250`, and the VJ language contract gate.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 695 verification (2026-07-14)

- Closed the returned-future cancellation surface slice for `future_then`/`future_catch`: cancellation is preserved through mapper/handler results instead of being converted to null-error rejection.
- Root cause and regression are covered by `src/runtime/async.cpp` and `tests/runtime/test_async.cpp`.
- Verification passed: async `47/47`, native runtime `78/78`, native pipeline `250/250`, and the VJ language contract gate.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 696 verification (2026-07-14)

- Closed the `future_all` partial-completion cancellation surface slice: partial packed ownership, nested object closure ownership, and cancellation cleanup were verified as exactly-once lifecycle behavior.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; the existing `all_callback` terminal cleanup path in `src/runtime/async.cpp` is the owning implementation.
- Verification passed: async `47/47`, native runtime `79/79`, serial native pipeline `250/250`, and the VJ language contract gate.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 697 verification (2026-07-14)

- Advanced the `future_all` cancellation surface with two already-collected nested aggregates followed by a cancelled final input.
- Verified exactly-once cleanup for the packed object/closure and independent array ownership, including final combined-future release.
- Verification passed: async `47/47`, native runtime `80/80`, and the VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 698 verification (2026-07-14)

- Advanced the `future_race` cancellation surface with a cancelled winner followed by a resolved nested object/closure source.
- Verified the later resolved aggregate and nested closure are not retained by the cancelled race, including final future release balance.
- Verification passed: async `47/47`, native runtime `81/81`, and the VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.

## Batch 699 verification (2026-07-14)

- Advanced the `future_race` cancellation surface with a resolved nested winner followed by cancellation of its pending loser.
- Verified winner aggregate and nested closure ownership survive loser cancellation and are released only with the final race future.
- Verification passed: async `47/47`, native runtime `82/82`, and the VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinator ownership/lifecycle combinations stay open under the supporting audit; the authoritative grammar sequence remains `43/43` checked.
## Batch 706 verification (2026-07-14)

- Advanced the `future_all` cancellation surface with a partial nested object/closure value followed by a late typed-error source rejection.
- Verified failed aggregate rejection releases temporary error ownership and deferred partial cleanup returns all roots to zero without double release.
- Verification passed: native runtime `89/89` and VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinations stay open; authority remains `43/43` checked.

## Batch 707 verification (2026-07-14)

- Advanced the `future_all` cancellation surface with two heterogeneous partial nested aggregates, followed by a late typed-error source rejection.
- Verified packed partial cleanup, source aggregate/error retention, and nested closure lifetime remain balanced through final source and combined-future release.
- Verification passed: native runtime `90/90` and VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinations stay open; authority remains `43/43` checked.

## Batch 708 verification (2026-07-14)

- Advanced the `future_all` cancellation surface with two heterogeneous partial nested aggregates followed by a late successful source resolution.
- Verified late resolution cannot replace the cancelled combined state, packed partial cleanup is balanced, and source nested closure ownership lasts until source release.
- Verification passed: native runtime `91/91` and VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinations stay open; authority remains `43/43` checked.
## Batch 709 verification (2026-07-14)

- Advanced the `future_all` cancellation surface with two heterogeneous partial nested aggregates followed by cancellation of the final pending source.
- Verified late source cancellation cannot replace the cancelled combined state, packed partial cleanup is balanced, and source nested closure ownership lasts until source release.
- Verification passed: native runtime `92/92` and VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinations stay open; authority remains `43/43` checked.

## Batch 710 verification (2026-07-14)

- Advanced the aggregate combinator surface with `future_race` over two heterogeneous late aggregate sources and one pending source after external cancellation.
- Verified the cancelled race state is stable, source aggregate roots remain independently owned until source release, and nested closure cleanup is balanced.
- Verification passed: native runtime `93/93` and VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinations stay open; authority remains `43/43` checked.

## Batch 711 verification (2026-07-14)

- Advanced the aggregate combinator surface with a cancelled `future_then` whose late mapper creates a nested object/closure aggregate.
- Verified mapped temporary ownership and nested closure cleanup are balanced, and the cancelled derived state cannot be overwritten.
- Verification passed: native runtime `94/94` and VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinations stay open; authority remains `43/43` checked.

## Batch 712 verification (2026-07-14)

- Advanced the aggregate combinator surface with a cancelled `future_catch` and a late handler-created nested object/closure recovery aggregate.
- Verified source typed-error ownership is independent from temporary recovery ownership, and nested closure cleanup is balanced.
- Verification passed: native runtime `95/95` and VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinations stay open; authority remains `43/43` checked.

## Batch 713 verification (2026-07-14)

- Advanced the aggregate surface across `future_catch` recovery and `future_all` packing with nested object/closure plus array inputs.
- Verified source cleanup, input release, packed-root retention, and final shared closure reclamation are balanced.
- Verification passed: native runtime `96/96` and VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinations stay open; authority remains `43/43` checked.

## Batch 714 verification (2026-07-14)

- Advanced the aggregate surface across `future_race` winner selection and `future_all` packing with nested object/closure plus array inputs.
- Verified race source cleanup, packed-root retention, and final winner closure reclamation are balanced.
- Verification passed: native runtime `97/97` and VJ language contract gate with native pipeline `250/250`.
- Remaining broader combinations stay open; authority remains `43/43` checked.

## Batch 715 verification (2026-07-14)

- Advanced the aggregate surface in the reverse direction: `future_all` packed object/closure plus array values now cross into `future_race` winner ownership.
- Fixed the owning runtime layer so composite payloads retain/release through reference-counted packed storage rather than entering ordinary native dynamic-value classification.
- Verification passed: native runtime `98/98` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 738 verification (2026-07-14)

- Advanced the aggregate surface with cancelled outer `future_all` and late `future_then` typed-error rejection.
- Verified error wrapper, aggregate state, and nested closure ownership remain balanced across late rejection and pending-sibling cancellation.
- Verification passed: native runtime `121/121` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

- Advanced the aggregate surface with cancelled outer `future_race` and late source rejection flowing through packed `future_catch` recovery.
- Verified source error, packed recovery, pending sibling, and cancelled race roots remain balanced; the recovery closure is reclaimed with its source.
- Verification passed: native runtime `123/123` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 737 verification (2026-07-14)

- Advanced the aggregate surface with typed-error `future_race` rejection recovered through packed `future_catch` into cancelled outer `future_all`.
- Verified error-wrapper, aggregate-root, and nested-closure ownership are all reclaimed exactly once across the complete chain.
- Verification passed: native runtime `120/120` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 736 verification (2026-07-14)

- Advanced the aggregate surface with packed `future_race` flowing through `future_then` into cancelled outer `future_all`.
- Verified nested ownership survives source and intermediate releases, then reclaims all roots and the closure exactly once after pending-sibling cleanup.
- Verification passed: native runtime `119/119` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 735 verification (2026-07-14)

- Advanced the aggregate surface with packed `future_then` flowing through `future_race` into cancelled outer `future_all`.
- Verified nested ownership survives source and intermediate releases, then reclaims all roots and the closure exactly once after pending-sibling cleanup.
- Verification passed: native runtime `118/118` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 734 verification (2026-07-14)

- Advanced the aggregate surface with packed `future_catch` flowing through `future_race` into cancelled outer `future_all`.
- Verified nested ownership survives source and intermediate releases, then reclaims all roots and the closure exactly once after pending-sibling cleanup.
- Verification passed: native runtime `117/117` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 733 verification (2026-07-14)

- Advanced the aggregate surface with outer `future_all` cancellation around a completed packed `future_race` result.
- Verified nested race payload ownership survives intermediate source releases and is reclaimed exactly once when the pending sibling settles.
- Verification passed: native runtime `116/116` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 732 verification (2026-07-14)

- Advanced the aggregate surface with externally cancelled `future_race` and delayed source rejection flowing through packed `future_catch` recovery.
- Verified cancelled race rollback, caught packed ownership, and nested closure reclamation across source, caught, loser, and race releases.
- Verification passed: native runtime `115/115` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 731 verification (2026-07-14)

- Advanced the aggregate surface with externally cancelled `future_race` around a late packed `future_then` result.
- Verified the cancelled race rolls back late packed ownership and preserves nested closure ownership until source and mapped futures are released.
- Verification passed: native runtime `114/114` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 716 verification (2026-07-14)

- Advanced the aggregate surface with nested `future_all` packed values containing an object/closure and array, then packed again with an independent sibling array.
- Verified inner packed reference retention, source cleanup, outer ownership retention, and recursive final reclamation.
- Verification passed: native runtime `99/99` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 717 verification (2026-07-14)

- Advanced aggregate surface ownership through `future_all` to `future_then` mapping with nested object/closure and array payloads.
- Fixed the owning runtime path so mapped composite payloads retain/release through their packed protocol.
- Verification passed: native runtime `100/100` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 718 verification (2026-07-14)

- Advanced aggregate surface ownership through `future_all` to `future_catch` recovery with nested object/closure and array payloads.
- Fixed the owning runtime path so handled and source composite payloads retain/release through their packed protocol.
- Verification passed: native runtime `101/101` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 719 verification (2026-07-14)

- Advanced aggregate surface ownership across chained `future_all -> future_then -> future_all` with nested object/closure and array payloads.
- Verified outer packed retention and recursive final cleanup across the derived future boundary.
- Verification passed: native runtime `102/102` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 720 verification (2026-07-14)

- Advanced aggregate surface ownership across `future_all -> future_then -> future_race` with nested object/closure and array payloads.
- Verified race winner retention, loser cleanup, and final recursive reclamation.
- Verification passed: native runtime `103/103` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 721 verification (2026-07-14)

- Advanced aggregate surface ownership across `future_all -> future_catch -> future_race` with nested object/closure and array recovery payloads.
- Verified race winner retention, source error cleanup, loser cleanup, and final recursive reclamation.
- Verification passed: native runtime `104/104` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 722 verification (2026-07-14)

- Advanced aggregate cancellation surface with a nested packed object/closure plus array and pending sibling.
- Verified cancellation does not prematurely release inner aggregate roots or closure, and final source release remains balanced.
- Verification passed: native runtime `105/105` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 723 verification (2026-07-14)

- Advanced the aggregate cancellation surface with a partial nested packed `future_all` propagating cancellation through an outer `future_race`.
- Verified packed partial cleanup, source-future retention, and nested closure reclamation remain balanced.
- Verification passed: native runtime `106/106` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 724 verification (2026-07-14)

- Advanced the aggregate surface with cancelled `future_then` completion over a nested packed `future_all` source.
- Fixed and verified rollback of composite payload retention when derived resolution loses to cancellation; source release remains balanced.
- Verification passed: native runtime `107/107` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 725 verification (2026-07-14)

- Advanced the aggregate surface with cancelled `future_catch` recovery over a packed `future_all` result.
- Fixed and verified rollback of composite payload retention for both handled and source result paths when derived completion loses to cancellation.
- Verification passed: native runtime `108/108` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 726 verification (2026-07-14)

- Advanced the aggregate surface with a cancelled outer `future_race` receiving a late packed `future_all` winner.
- Fixed and verified rollback of composite winner retention when race completion loses to cancellation.
- Verification passed: native runtime `109/109` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 727 verification (2026-07-14)

- Advanced the aggregate surface with a late packed source result flowing through a cancelled `future_catch`.
- Verified source ownership, cancelled-derived non-retention, and final closure/root reclamation remain balanced.
- Verification passed: native runtime `110/110` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 728 verification (2026-07-14)

- Advanced the aggregate surface with outer `future_all` cancellation and late inner packed aggregate completion.
- Verified inner packed ownership, nested closure retention, and final cleanup remain balanced.
- Verification passed: native runtime `111/111` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 729 verification (2026-07-14)

- Advanced the aggregate surface with outer `future_all` cancellation around packed `future_catch` recovery.
- Verified pending-sibling settlement ordering preserves packed roots and nested closure ownership until final cleanup.
- Verification passed: native runtime `112/112` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 730 verification (2026-07-14)

- Advanced the aggregate surface with outer `future_all` cancellation around packed `future_then` result.
- Verified pending-sibling settlement ordering preserves packed roots and nested closure ownership until final cleanup.
- Verification passed: native runtime `113/113` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 739 verification (2026-07-14)

- Advanced the aggregate surface with cancelled outer `future_all` and late source rejection flowing through packed `future_catch` recovery.
- Verified error wrapper, aggregate roots, and nested closure ownership remain balanced across late rejection and pending-sibling cancellation.
- Verification passed: native runtime `122/122` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 740 verification (2026-07-14)

- Advanced the aggregate surface with cancelled outer `future_race` and late source rejection flowing through packed `future_catch` recovery.
- Verified source error, packed recovery, pending sibling, and cancelled race roots remain balanced; the recovery closure is reclaimed with its source.
- Verification passed: native runtime `123/123` and VJ language contract gate with native pipeline `250/250`.
- Remaining wider generic, union, nullable, `any`, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 741 verification (2026-07-14)

- Advanced the surface gap with typed `Array<Box<T?>>` generic substitution, nullable field access, and return narrowing.
- VM/native execution is covered by `testGenericNullableArrayInferenceContract.vj` and the native pipeline registration.
- Verification passed: direct VM run, native executable build/run, and contract gate with native pipeline `251/251`.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 742 verification (2026-07-14)

- Advanced the surface gap with dynamic `any` access over generic nullable boxed-array values.
- Verified generic field projection and nullable element preservation across VM/native execution.
- Verification passed: direct VM run, native executable build/run, and contract gate with native pipeline `251/251`.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 743 verification (2026-07-14)

- Advanced the surface gap with union payloads inside nullable generic boxed arrays and dynamic `any` access.
- Verified union value projection and nullable `null` preservation across VM/native execution.
- Verification passed: direct VM run, native executable build/run, and contract gate with native pipeline `251/251`.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 744 verification (2026-07-14)

- Advanced the surface gap with an empty context-typed `Array<Box<(int | string)?>>` followed by dynamic `any` access.
- Verified empty aggregate length and declared generic/union/nullable shape across VM/native execution.
- Verification passed: direct VM run, native executable build/run, and contract gate with native pipeline `251/251`.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 745 verification (2026-07-14)

- Advanced the surface gap with a nested context-typed `Array<Array<Box<(int | string)?>>>` followed by dynamic multi-level indexing.
- Verified nested aggregate values and nullable `null` fields across VM/native execution.
- Verification passed: direct VM run, native executable build/run, and contract gate (`128 total, 256 passed, 0 failed`) with native pipeline passing.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 746 verification (2026-07-14)

- Advanced the surface gap with generic return inference from nested `Array<Array<Box<(int | string)?>>>` and subsequent dynamic indexing.
- Verified nested union/nullable values retain their declared shape across VM/native execution and `any` transport.
- Verification passed: direct VM run, native executable build/run, and contract gate with native pipeline `251/251`.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 747 verification (2026-07-14)

- Advanced the surface gap with JSON round-trip for nested `Array<Array<Box<(int | string)?>>>` values carried through `any`.
- Verified nested fields and nullable values retain their shape across VM/native serialization and dynamic parsing.
- Verification passed: direct VM run, native executable build/run, and contract gate with native pipeline passing and `All tests passed`.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 748 verification (2026-07-14)

- Advanced the surface gap with match-guard selection over nested `Array<Array<Box<T?>>>` values instantiated as a nullable union.
- Verified non-null and `null` branches across VM/native execution while preserving the unsupported direct generic-binding return boundary.
- Verification passed: direct VM run, native executable build/run, and contract gate with native pipeline `251/251`.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 749 verification (2026-07-14)

- Advanced the surface gap with `operator+` substitution on generic `Box<Scalar>` values where `Scalar` is a union.
- Verified the returned union field across VM/native execution; nullable generic operator operands remain a separate open boundary.
- Verification passed: direct VM run, native executable build/run, and contract gate with native pipeline passing.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 750 verification (2026-07-14)

- Closed the bounded generic operator surface gap for `Box<Scalar>` and `Box<Scalar?>` by specializing from the declared receiver pattern.
- Verified union and nullable operator results across VM/native execution without dynamic degradation.
- Verification passed: `zig build`, direct VM run, native executable build/run, and contract gate with native pipeline `251/251` and `All tests passed`.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 751 verification (2026-07-14)

- Advanced the surface gap with generic operator dispatch after `any` boxing and recovery to `Box<Scalar>`.
- Verified the union-valued operator result across VM/native execution without dynamic degradation.
- Verification passed: direct VM run, native executable build/run, and contract gate with exit 0; native pipeline and remaining suites completed without failures.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 752 verification (2026-07-14)

- Advanced the surface gap with nullable generic operator dispatch after `any` boxing and recovery to `Box<Scalar?>`.
- Verified the nullable result field across VM/native execution without dynamic degradation.
- Verification passed: direct VM run, native executable build/run, and the 600-second contract gate with exit 0; native pipeline and remaining suites completed without failures.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 753 verification (2026-07-14)

- Advanced the surface gap with constrained equality over nullable `Box<T?>` fields following `any` recovery.
- Verified equal/non-equal and `null` comparisons across VM/native execution without dynamic degradation.
- Verification passed: direct VM run, native executable build/run, and the 600-second contract gate with exit 0; native pipeline and remaining suites completed without failures.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 754 verification (2026-07-14)

- Advanced the surface gap with generic closure capture of nullable `Box<T?>` values and `any` return transport.
- Verified non-null union and `null` captures across VM/native execution without dynamic degradation.
- Verification passed: direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 755 verification (2026-07-14)

- Advanced the surface gap with `any` boxing/recovery of closures capturing nullable `Box<T?>` values.
- Verified recovered closure calls preserve non-null union and `null` values across VM/native execution.
- Verification passed: direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 756 verification (2026-07-14)

- Advanced the surface gap with a nullable generic closure stored in `Box<func() -> any>` and recovered through `any`.
- Verified aggregate-field closure invocation preserves the non-null union capture across VM/native execution.
- Verification passed: direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 757 verification (2026-07-14)

- Advanced the surface gap with the null-capture branch for a nullable generic closure stored in `Box<func() -> any>` and recovered through `any`.
- Verified aggregate-field closure invocation preserves `null` across VM/native execution.
- Verification passed: direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 758 verification (2026-07-14)

- Advanced the surface gap with nullable generic closure boxes in a typed array and recovered dynamic indexing through `any`.
- Verified non-null and `null` closure invocation preserves captured values across VM/native execution.
- Verification passed: direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 759 verification (2026-07-14)

- Advanced the surface gap with cross-module generic closure aggregate fields, nullable/union payloads, `any` boxing/recovery, and zero-capture closure invocation.
- Fixed the contextual lambda function ABI propagation and native dispatch metadata resolution at the owning semantic/IR/runtime layers.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Remaining wider generic, union, nullable, `any`, literal, and lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 760 verification (2026-07-14)

- Advanced the surface gap with cross-module generic `[AnyClosureBox<T?>]` arrays, `any` boxing/recovery, dynamic indexing, and invocation of nullable closure results.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Remaining wider generic, union, nullable, `any`, aggregate ownership, and lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 761 verification (2026-07-14)

- Advanced the surface gap with cross-module `[AnyClosureBox<(int | string)?>]` arrays, `any` boxing/recovery, dynamic indexing, and union/nullable closure invocation.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Remaining wider generic, union, nullable, `any`, aggregate ownership, and lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 762 verification (2026-07-14)

- Advanced the surface gap with typed field mutation after `any` recovery for generic nullable and nullable-union closure arrays, followed by closure invocation.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, aliasing, and broader aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 763 verification (2026-07-14)

- Advanced the surface gap with indirect generic callable transport for nullable and nullable-union closure arrays, followed by `any` recovery, mutation, indexing, and invocation.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Broader unknown-callee signatures, automatic reclamation, aliasing, and aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 764 verification (2026-07-14)

- Advanced the surface gap with nested `[[AnyClosureBox<T?>]]` transport through a cross-module indirect generic callable, `any` recovery, two-level indexing, and closure invocation.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Deeper nested aggregate ownership, automatic reclamation, aliasing, and lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 765 verification (2026-07-14)

- Advanced the surface gap with mutation of a nested recovered `[[AnyClosureBox<T?>]]` field after indirect generic transport and `any` recovery.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, aliasing, and deeper nested aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 766 verification (2026-07-14)

- Advanced the surface gap with JSON clone rejection and callable preservation for nested recovered closure aggregates.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, aliasing, and deeper nested aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 767 verification (2026-07-14)

- Advanced the surface gap with JSON serialization rejection and callable preservation for recovered nested generic closure aggregates.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, aliasing, and deeper nested aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 768 verification (2026-07-14)

- Advanced the surface gap with non-escaping nested closure aggregate parameters, closure-result return through `any`, and callable preservation after consumer completion.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, aliasing, and deeper nested aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 769 verification (2026-07-14)

- Advanced the surface gap with nested nullable-union closure aggregates crossing `any` and a non-escaping consumer, followed by union/`null` invocation.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, aliasing, and deeper nested aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 770 verification (2026-07-14)

- Advanced the surface gap with null-first nested nullable-union closure aggregates through `any` recovery and a non-escaping consumer.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, aliasing, and deeper nested aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 771 verification (2026-07-14)

- Advanced the surface gap with non-escaping discard transport for nested nullable-union closure aggregates and post-discard callable checks.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, aliasing, and deeper nested aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 772 verification (2026-07-14)

- Advanced the surface gap with three repeated non-escaping discard passes over one nested nullable-union closure aggregate and post-pass invocation checks.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, aliasing, and deeper nested aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 773 verification (2026-07-14)

- Advanced the surface gap with captured closure environments in nested aggregates crossing `any` recovery and discard-consumer release.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, aliasing, and deeper nested aggregate lifecycle combinations stay open; authority remains `43/43` checked.
## Batch 774 verification (2026-07-14)

- Advanced the surface gap with independent captured-closure alias escape from a nested aggregate before discard and post-release invocation.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second contract gate with native pipeline `251/251` and no remaining suite failures.
- Automatic reclamation, broader aliasing, and deeper nested aggregate lifecycle combinations stay open; authority remains `43/43` checked.

## Batch 775 verification (2026-07-14)

- [x] Nested aggregate surface now has evidence for two independent callable aliases sharing one captured closure environment.
- [x] Aggregate discard was verified before invoking both aliases and the source callable.
- [x] Focused VM/native checks and the full contract gate passed: 251/251, 0 failed.
- [ ] Continue the GAP-033 lifecycle matrix with broader aliasing, automatic reclamation, and deeper nesting.

## Batch 776 verification (2026-07-14)

- [x] Nested closure lifecycle surface now includes two captured aliases stored in a typed callable array.
- [x] Typed callable-array `any` boxing/recovery and post-discard invocation passed in VM/native modes.
- [x] Full contract gate passed: 251/251, 0 failed.
- [ ] Continue the GAP-033 matrix for automatic reclamation, broader aliasing, and deeper nesting.

## Batch 777 verification (2026-07-14)

- [x] Callable-array surface coverage now includes a cross-module discard consumer and aliases extracted before consumption.
- [x] Both captured aliases remain callable after the consumer releases the array parameter in VM/native modes.
- [x] Full contract gate passed: 251/251, 0 failed.
- [ ] Continue the GAP-033 matrix for automatic reclamation, broader aliasing, and deeper nesting.

## Batch 778 verification (2026-07-14)

- [x] Callable-array surface coverage now includes repeated cross-module discard cycles.
- [x] Alias calls remain valid after three parameter-consumption/release cycles in VM/native modes.
- [x] Full contract gate passed: 251/251, 0 failed.
- [ ] Continue the GAP-033 matrix for automatic reclamation, broader aliasing, and deeper nesting.

## Batch 779 verification (2026-07-14)

- [x] Callable-array surface coverage now includes cross-module return transport and post-discard alias calls.
- [x] Returned callable-array aliases retain their captured environment in VM/native modes.
- [x] Full contract gate passed: 251/251, 0 failed.
- [ ] Continue the GAP-033 matrix for automatic reclamation, broader aliasing, and deeper nesting.

## Batch 780 verification (2026-07-14)

- [x] Callable-array surface coverage now includes release of the cross-module returned aggregate.
- [x] Extracted aliases remain callable after returned-array release in VM/native modes.
- [x] Full contract gate passed: 251/251, 0 failed.
- [ ] Continue the GAP-033 matrix for automatic reclamation, broader aliasing, and deeper nesting.

## Batch 781 verification (2026-07-14)

- [x] Callable-array surface coverage now includes returned-array `any` boxing/recovery and dual release paths.
- [x] Extracted aliases remain callable after typed and dynamic array release in VM/native modes.
- [x] Full contract gate passed: 251/251, 0 failed.
- [ ] Continue the GAP-033 matrix for automatic reclamation, broader aliasing, and deeper nesting.

## Batch 782 verification (2026-07-14)

- [x] Callable-array surface coverage now includes sibling aggregate copying and multi-view release.
- [x] Copied-array aliases remain callable after all related aggregate releases in VM/native modes.
- [x] Full contract gate passed: 251/251, 0 failed.
- [ ] Continue the GAP-033 matrix for automatic reclamation, broader aliasing, and deeper nesting.

## Batch 783 synchronization (2026-07-14)

- Surface covered: indexed extraction from a cross-module `[AnyCallback]` parameter followed by return and invocation after the parameter scope ends.
- Implementation ownership: IR function declaration ABI recovery plus native dynamic aggregate callable retain/release handling.
- VM/native focused checks and the full 251-test language contract gate passed.
- Remaining item: complete automatic reclamation coverage for every escaped callable alias shape.

## Batch 784 verification (2026-07-14)

- Surface covered: tagged callable stored in a legacy array, extracted by index, source array cleanup, and final escaped alias reclamation.
- Lifecycle evidence now observes the live environment count across source ownership and escaped ownership boundaries.
- Focused native runtime tests passed (`124/124`) and the full language contract gate passed (`251/251`).
- Remaining surface: broader alias graphs, nested aggregate reclamation, and general automatic lifecycle integration under `GAP-033`.

## Batch 785 verification (2026-07-14)

- Surface covered: duplicate tagged callable entries, two indexed escaped aliases, source aggregate cleanup, partial alias release, and final reclamation.
- Lifecycle evidence confirms shared environment ownership is balanced across independent aliases.
- Focused native runtime tests passed (`125/125`) and the full language contract gate passed (`251/251`).
- Remaining surface: deeper alias graphs, nested aggregates, and general automatic lifecycle integration under `GAP-033`.

## Batch 786 verification (2026-07-14)

- Surface covered: callable in inner array, outer-array transport, two-level indexed extraction, aggregate cleanup, and final escaped alias reclamation.
- Lifecycle evidence confirms nested aggregate ownership does not invalidate the extracted callable.
- Focused native runtime tests passed (`126/126`) and the full language contract gate passed (`251/251`).
- Remaining surface: deeper nested alias graphs and broader automatic lifecycle integration under `GAP-033`.

## Batch 787 verification (2026-07-14)

- Surface covered: inner/middle/outer legacy arrays, three-level indexed callable extraction, aggregate cleanup, and final escaped alias reclamation.
- Lifecycle evidence confirms the callable survives cleanup of every source aggregate level.
- Focused native runtime tests passed (`127/127`) and the full language contract gate passed (`251/251`).
- Remaining surface: wider nested alias graphs and general automatic lifecycle integration under `GAP-033`.

## Batch 788 verification (2026-07-14)

- Surface covered: boxed array setter, tagged callable storage, boxed array getter, source cleanup, and final escaped alias reclamation.
- Lifecycle evidence confirms boxed-array ownership matches the legacy-array callable escape contract.
- Focused native runtime tests passed (`128/128`) and the full language contract gate passed (`251/251`).
- Remaining surface: broader boxed aggregate alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 789 verification (2026-07-14)

- Surface covered: `any` closure input, unknown callable parameter transport,
  `any` closure return, concrete callback recovery, and post-scope invocation.
- Focused VM/native verification passed; the full language contract gate passed
  (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader
  unknown-callee signatures, aggregate alias graphs, and automatic lifecycle
  integration under `GAP-033`.

## Batch 790 verification (2026-07-14)

- Surface covered: `any` aggregate input containing a callback, unknown
  callable parameter transport, `any` aggregate return, concrete aggregate
  recovery, and post-scope callback invocation.
- Focused VM/native verification passed; the full language contract gate passed
  (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader
  unknown-callee signatures, aggregate alias graphs, and automatic lifecycle
  integration under `GAP-033`.

## Batch 791 verification (2026-07-14)

- Surface covered: `any` aggregate input containing a callback array, unknown
  callable parameter transport, `any` aggregate return, concrete recovery, and
  post-scope invocation of both callbacks.
- Focused VM/native verification passed; the full language contract gate passed
  (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader
  unknown-callee signatures, aggregate alias graphs, and automatic lifecycle
  integration under `GAP-033`.

## Batch 792 verification (2026-07-14)

- Surface covered: `any` closure aggregate input, two-parameter unknown
  callable transport, scalar-argument preservation, `any` return, concrete
  recovery, and post-scope callback invocation.
- Focused VM/native verification passed; the full language contract gate passed
  (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader
  unknown-callee signatures, aggregate alias graphs, and automatic lifecycle
  integration under `GAP-033`.

## Batch 793 verification (2026-07-14)

- Surface covered: `any` closure aggregate input, variadic unknown callable
  transport, fixed and tail argument preservation, `any` return, concrete
  recovery, and post-scope callback invocation.
- Focused VM/native verification passed; the full language contract gate passed
  (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader
  unknown-callee signatures, aggregate alias graphs, and automatic lifecycle
  integration under `GAP-033`.

## Batch 794 verification (2026-07-14)

- Surface covered: tagged callable object-field storage, `any`-tagged getter
  escape, source-field removal, object cleanup, and final escaped-alias release.
- Focused native runtime verification passed (`129/129`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader
  aggregate alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 795 verification (2026-07-14)

- Surface covered: shared tagged callable storage in two object fields, two
  getter escapes, source-field removal, object cleanup, one-alias release, and
  final shared-environment reclamation.
- Focused native runtime verification passed (`130/130`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader alias
  graphs and automatic lifecycle integration under `GAP-033`.

## Batch 796 verification (2026-07-14)

- Surface covered: inner tagged callable storage, outer dynamic-object
  transport, two-level getter extraction, inner-field removal, nested cleanup,
  and final escaped-alias release.
- Focused native runtime verification passed (`131/131`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: deeper alias
  graphs and automatic lifecycle integration under `GAP-033`.

## Batch 797 verification (2026-07-14)

- Surface covered: inner tagged callable storage, middle/outer object
  transport, three-level getter extraction, inner-field removal, nested cleanup,
  and final escaped-alias release.
- Focused native runtime verification passed (`132/132`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: deeper alias
  graphs and automatic lifecycle integration under `GAP-033`.

## Batch 798 verification (2026-07-14)

- Surface covered: inner tagged callable storage, three nested object
  transports, four-level getter extraction, inner-field removal, nested cleanup,
  and final escaped-alias release.
- Focused native runtime verification passed (`133/133`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: deeper alias
  graphs and automatic lifecycle integration under `GAP-033`.

## Batch 799 verification (2026-07-14)

- Surface covered: self-referential object storage, callable field ownership,
  field getter escape, cycle cleanup, and final escaped-alias release.
- Focused native runtime verification passed (`134/134`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 817 verification (2026-07-14)

- Surface covered: eighteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`152/152`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 800 verification (2026-07-14)

- Surface covered: self-referential object storage, two fields sharing one
  callable, two getter-extracted aliases, cycle cleanup, ordered alias release,
  and final environment reclamation.
- Focused native runtime verification passed (`135/135`); the full contract
  gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 801 verification (2026-07-14)

- Surface covered: two-node object cycle construction, outer-to-inner callable
  extraction, direct inner-node extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`136/136`); the full contract
  gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 802 verification (2026-07-14)

- Surface covered: three-node object cycle construction, outer-to-middle-to-
  inner callable extraction, direct inner-node extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`137/137`); the full contract
  gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 803 verification (2026-07-14)

- Surface covered: four-node object cycle construction, outer-to-middle-to-
  inner-to-leaf callable extraction, direct leaf extraction, full cycle
  cleanup, ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`138/138`); the full contract
  gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 804 verification (2026-07-14)

- Surface covered: five-node object cycle construction, outer-to-leaf callable
  extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`139/139`); the full contract
  gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 805 verification (2026-07-14)

- Surface covered: six-node object cycle construction, outer-to-leaf callable
  extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`140/140`); the full contract
  gate passed (`251/251`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 806 verification (2026-07-14)

- Surface covered: seven-node object cycle construction, outer-to-leaf callable
  extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`141/141`); the full contract
  gate passed (`256/256`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 807 verification (2026-07-14)

- Surface covered: eight-node object cycle construction, outer-to-leaf callable
  extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`142/142`); the full contract
  gate passed (`256/256`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 808 verification (2026-07-14)

- Surface covered: nine-node object cycle construction, outer-to-leaf callable
  extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`143/143`); the full contract
  gate passed (`256/256`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 809 verification (2026-07-14)

- Surface covered: ten-node object cycle construction, outer-to-leaf callable
  extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`144/144`); the full contract
  gate passed (`256/256`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 810 verification (2026-07-14)

- Surface covered: eleven-node object cycle construction, outer-to-leaf callable
  extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`145/145`); the full contract
  gate passed (`256/256`, `FULL_GATE_RC=0`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 811 verification (2026-07-14)

- Surface covered: twelve-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`146/146`); the full contract
  gate passed (`256/256`), with module tests also reporting all tests passed.
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 812 verification (2026-07-14)

- Surface covered: thirteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`147/147`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 813 verification (2026-07-14)

- Surface covered: fourteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`148/148`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 814 verification (2026-07-14)

- Surface covered: fifteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`149/149`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 815 verification (2026-07-14)

- Surface covered: sixteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`150/150`); the full contract
  gate passed (`256/256`), with product-path checks also passing.
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 816 verification (2026-07-14)

- Surface covered: seventeen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`151/151`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 818 verification (2026-07-14)

- Surface covered: nineteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`153/153`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 819 verification (2026-07-14)

- Surface covered: twenty-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`154/154`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 820 verification (2026-07-14)

- Surface covered: twenty-one-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`155/155`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 821 verification (2026-07-14)

- Surface covered: twenty-two-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`156/156`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 822 verification (2026-07-14)

- Surface covered: twenty-three-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`157/157`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 823 verification (2026-07-14)

- Surface covered: twenty-four-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`158/158`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 824 verification (2026-07-15)

- Surface covered: twenty-five-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`159/159`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 825 verification (2026-07-15)

- Surface covered: twenty-six-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`160/160`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 826 verification (2026-07-15)

- Surface covered: twenty-seven-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`161/161`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 827 verification (2026-07-15)

- Surface covered: twenty-eight-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`162/162`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 828 verification (2026-07-15)

- Surface covered: twenty-nine-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`163/163`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 829 verification (2026-07-15)

- Surface covered: thirty-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`164/164`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 830 verification (2026-07-15)

- Surface covered: thirty-one-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`165/165`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 831 verification (2026-07-15)

- Surface covered: thirty-two-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`166/166`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 832 verification (2026-07-15)

- Surface covered: thirty-three-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`167/167`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 833 verification (2026-07-15)

- Surface covered: thirty-four-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`168/168`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 834 verification (2026-07-15)

- Surface covered: thirty-five-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`169/169`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 835 verification (2026-07-15)

- Surface covered: thirty-six-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`170/170`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 836 verification (2026-07-15)

- Surface covered: thirty-seven-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`171/171`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 837 verification (2026-07-15)

- Surface covered: thirty-eight-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`172/172`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 838 verification (2026-07-15)

- Surface covered: thirty-nine-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`173/173`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 839 verification (2026-07-15)

- Surface covered: forty-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`174/174`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 840 verification (2026-07-15)

- Surface covered: forty-one-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`175/175`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 841 verification (2026-07-15)

- Surface covered: forty-two-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`176/176`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 842 verification (2026-07-15)

- Surface covered: forty-three-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`177/177`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 843 verification (2026-07-15)

- Surface covered: forty-four-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`178/178`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 844 verification (2026-07-15)

- Surface covered: forty-five-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`179/179`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 845 verification (2026-07-15)

- Surface covered: forty-six-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`180/180`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 846 verification (2026-07-15)

- Surface covered: forty-seven-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`181/181`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 847 verification (2026-07-15)

- Surface covered: forty-eight-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`182/182`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 848 verification (2026-07-15)

- Surface covered: forty-nine-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered
  alias release, and final environment reclamation.
- Focused native runtime verification passed (`183/183`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 849 verification (2026-07-15)

- Surface covered: fifty-node object cycle construction, outer-to-leaf callable
  extraction, direct leaf extraction, full cycle cleanup, ordered alias release,
  and final environment reclamation.
- Focused native runtime verification passed (`184/184`); the full contract
  gate passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 850 verification (2026-07-15)

- Surface covered: fifty-one-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`185/185`); the full contract gate
  passed (`256/256`).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 851 verification (2026-07-15)

- Surface covered: fifty-two-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`186/186`); the full contract gate
  passed (`256/256` native pipeline tests; `38 total, 74 passed, 0 failed`
  final parity gate).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 852 verification (2026-07-15)

- Surface covered: fifty-three-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`187/187`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 853 verification (2026-07-15)

- Surface covered: fifty-four-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`188/188`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 854 verification (2026-07-15)

- Surface covered: fifty-five-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`189/189`); the full contract gate
  passed (`256/256` native pipeline tests; `38 total, 74 passed, 0 failed`
  final parity gate).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 855 verification (2026-07-15)

- Surface covered: fifty-six-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`190/190`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 856 verification (2026-07-15)

- Surface covered: fifty-seven-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`191/191`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 857 verification (2026-07-15)

- Surface covered: fifty-eight-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`192/192`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 858 verification (2026-07-15)

- Surface covered: fifty-nine-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`193/193`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 859 verification (2026-07-15)

- Surface covered: sixty-node object cycle construction, outer-to-leaf callable
  extraction, direct leaf extraction, full cycle cleanup, ordered alias release,
  and final environment reclamation.
- Focused native runtime verification passed (`194/194`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 860 verification (2026-07-15)

- Surface covered: sixty-one-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`195/195`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 861 verification (2026-07-15)

- Surface covered: sixty-two-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`196/196`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 862 verification (2026-07-15)

- Surface covered: sixty-three-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`197/197`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 863 verification (2026-07-15)

- Surface covered: sixty-four-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`198/198`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 864 verification (2026-07-15)

- Surface covered: sixty-five-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`199/199`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 865 verification (2026-07-15)

- Surface covered: sixty-six-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`200/200`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 866 verification (2026-07-15)

- Surface covered: sixty-seven-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`201/201`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 867 verification (2026-07-15)

- Surface covered: sixty-eight-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`202/202`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 868 verification (2026-07-15)

- Surface covered: sixty-nine-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`203/203`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 869 verification (2026-07-15)

- Surface covered: seventy-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`204/204`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 870 verification (2026-07-15)

- Surface covered: seventy-one-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`205/205`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 871 verification (2026-07-15)

- Surface covered: seventy-two-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`206/206`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 872 verification (2026-07-15)

- Surface covered: seventy-three-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`207/207`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 873 verification (2026-07-15)

- Surface covered: seventy-four-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`208/208`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 874 verification (2026-07-15)

- Surface covered: seventy-five-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`209/209`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 875 verification (2026-07-15)

- Surface covered: seventy-six-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`210/210`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 876 verification (2026-07-15)

- Surface covered: seventy-seven-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`211/211`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 877 verification (2026-07-15)

- Surface covered: seventy-eight-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`212/212`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 878 verification (2026-07-15)

- Surface covered: seventy-nine-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`213/213`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 879 verification (2026-07-15)

- Surface covered: eighty-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`214/214`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 880 verification (2026-07-15)

- Surface covered: eighty-one-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`215/215`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 881 verification (2026-07-15)

- Surface covered: eighty-two-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`216/216`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 882 verification (2026-07-15)

- Surface covered: eighty-three-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`217/217`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 883 verification (2026-07-15)

- Surface covered: eighty-four-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`218/218`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 884 verification (2026-07-15)

- Surface covered: eighty-five-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`219/219`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 885 verification (2026-07-15)

- Surface covered: eighty-six-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`220/220`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 886 verification (2026-07-15)

- Surface covered: eighty-seven-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`221/221`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 887 verification (2026-07-15)

- Surface covered: eighty-eight-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`222/222`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 888 verification (2026-07-15)

- Surface covered: eighty-nine-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`223/223`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 889 verification (2026-07-15)

- Surface covered: ninety-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`224/224`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 890 verification (2026-07-15)

- Surface covered: ninety-one-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`225/225`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 891 verification (2026-07-15)

- Surface covered: ninety-two-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`226/226`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 892 verification (2026-07-15)

- Surface covered: ninety-three-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`227/227`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 893 verification (2026-07-15)

- Surface covered: ninety-four-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`228/228`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 894 verification (2026-07-15)

- Surface covered: ninety-five-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`229/229`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 895 verification (2026-07-15)

- Surface covered: ninety-six-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`230/230`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 896 verification (2026-07-15)

- Surface covered: ninety-seven-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`231/231`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 897 verification (2026-07-15)

- Surface covered: ninety-eight-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`232/232`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 898 verification (2026-07-15)

- Surface covered: ninety-nine-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`233/233`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 899 verification (2026-07-15)

- Surface covered: one-hundred-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`234/234`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 900 verification (2026-07-15)

- Surface covered: one-hundred-one-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`235/235`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 901 verification (2026-07-15)

- Surface covered: one-hundred-two-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`236/236`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 902 verification (2026-07-15)

- Surface covered: one-hundred-three-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`237/237`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 903 verification (2026-07-15)

- Surface covered: one-hundred-four-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`238/238`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 904 verification (2026-07-15)

- Surface covered: one-hundred-five-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`239/239`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 905 verification (2026-07-15)

- Surface covered: one-hundred-six-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`240/240`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 906 verification (2026-07-15)

- Surface covered: one-hundred-seven-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`241/241`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 907 verification (2026-07-15)

- Surface covered: one-hundred-eight-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`242/242`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 908 verification (2026-07-15)

- Surface covered: one-hundred-nine-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`243/243`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 909 verification (2026-07-15)

- Surface covered: one-hundred-ten-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`244/244`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 910 verification (2026-07-15)

- Surface covered: one-hundred-eleven-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`245/245`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 911 verification (2026-07-15)

- Surface covered: one-hundred-twelve-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`246/246`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 912 verification (2026-07-15)

- Surface covered: one-hundred-thirteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`247/247`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 913 verification (2026-07-15)

- Surface covered: one-hundred-fourteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`248/248`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 914 verification (2026-07-15)

- Surface covered: one-hundred-fifteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`249/249`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 915 verification (2026-07-15)

- Surface covered: one-hundred-sixteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`250/250`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 916 verification (2026-07-15)

- Surface covered: one-hundred-seventeen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`251/251`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 917 verification (2026-07-15)

- Surface covered: one-hundred-eighteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`252/252`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 918 verification (2026-07-15)

- Surface covered: one-hundred-nineteen-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`253/253`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic
  alias graphs and automatic lifecycle integration under `GAP-033`.
## Batch 919 verification (2026-07-15)

- Surface covered: one-hundred-twenty-node object cycle construction, outer-to-leaf
  callable extraction, direct leaf extraction, full cycle cleanup, ordered alias
  release, and final environment reclamation.
- Focused native runtime verification passed (`254/254`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 920 verification (2026-07-15)

- Surface covered: one-hundred-twenty-one-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`255/255`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 921 verification (2026-07-15)

- Surface covered: one-hundred-twenty-two-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`256/256`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 922 verification (2026-07-15)

- Surface covered: one-hundred-twenty-three-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`257/257`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 923 verification (2026-07-15)

- Surface covered: one-hundred-twenty-four-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`258/258`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 924 verification (2026-07-15)

- Surface covered: one-hundred-twenty-five-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`259/259`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 925 verification (2026-07-15)

- Surface covered: one-hundred-twenty-six-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`260/260`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 926 verification (2026-07-15)

- Surface covered: one-hundred-twenty-seven-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`261/261`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 927 verification (2026-07-15)

- Surface covered: one-hundred-twenty-eight-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`262/262`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 928 verification (2026-07-15)

- Surface covered: one-hundred-twenty-nine-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`263/263`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 929 verification (2026-07-15)

- Surface covered: one-hundred-thirty-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`264/264`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.
## Batch 930 verification (2026-07-15)

- Surface covered: one-hundred-thirty-one-node object cycle construction,
  outer-to-leaf callable extraction, direct leaf extraction, full cycle cleanup,
  ordered alias release, and final environment reclamation.
- Focused native runtime verification passed (`265/265`); the full contract gate
  passed (`256/256` native pipeline tests with downstream suites green).
- No authoritative grammar status changed. Remaining surface: broader cyclic alias
  graphs and automatic lifecycle integration under `GAP-033`.

## Batch 931 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-thirty-two-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `266/266` passed.
- Full contract verification: native pipeline `256/256` passed; downstream contract suites passed.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 932 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-thirty-three-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `267/267` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 933 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-thirty-four-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `268/268` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 934 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-thirty-five-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `269/269` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 935 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-thirty-six-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `270/270` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 936 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-thirty-seven-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `271/271` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 937 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-thirty-eight-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `272/272` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 938 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-thirty-nine-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `273/273` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 939 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-forty-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `274/274` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 940 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-forty-one-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `275/275` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 941 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-forty-two-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `276/276` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 942 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-forty-three-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `277/277` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 943 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-forty-four-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `278/278` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 944 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-forty-five-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `279/279` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.

## Batch 945 synchronization (2026-07-15)

- Added regression evidence for a one-hundred-forty-six-node cyclic dynamic-object graph with callable extraction through graph and direct paths.
- Focused native runtime verification: `280/280` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` item was changed.
## Batch 946 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred forty-seven nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `281/281` passed. Full contract verification: `256/256` native pipeline tests passed with downstream suites green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 947 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred forty-eight nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `282/282` passed. Full contract verification: `256/256` native pipeline tests passed with downstream contract/product-path suites green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 948 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred forty-nine nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `283/283` passed. Full verification: `256/256` native pipeline tests and `44/44` final downstream contract checks passed with product-path checks green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 949 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred fifty nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `284/284` passed. Full contract verification: `256/256` native pipeline tests passed with downstream contract/product-path suites green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 950 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred fifty-one nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `285/285` passed. Full contract verification: `256/256` native pipeline tests passed with downstream contract/product-path suites green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 951 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred fifty-two nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `286/286` passed. Full contract verification: `256/256` native pipeline tests passed with downstream contract/product-path suites green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 952 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred fifty-three nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `287/287` passed. Full contract verification: `256/256` native pipeline tests passed with downstream contract/product-path suites green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 953 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred fifty-four nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `288/288` passed. Full contract verification: `256/256` native pipeline tests passed with downstream contract/product-path suites green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 954 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred fifty-five nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `289/289` passed. Full contract verification: `256/256` native pipeline tests passed with downstream contract/product-path suites green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 955 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred fifty-six nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `290/290` passed. Full contract verification: `256/256` native pipeline tests passed with downstream contract/product-path suites green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 956 synchronization (2026-07-15)

- Extended the cyclic callable escape graph regression to one hundred fifty-seven nodes, including outer-to-leaf and direct leaf extraction paths.
- Focused verification: `291/291` passed. Full contract verification: `256/256` native pipeline tests passed with downstream contract/product-path suites green.
- `VJLANG-GAP-033` remains open; no `VJLANG-GRAMMAR-*` status is changed.
## Batch 958 synchronization (2026-07-15)

- Closed the next bounded evidence slice for `multi-cycle / intersecting-cycle callable escape ownership` with a shared object node and two outer alias paths.
- Focused verification: `293/293` passed. Full contract verification: `256/256` native pipeline tests passed with downstream contract/product-path suites green.
- Same-shape `N + 1` growth is not treated as a new task; `VJLANG-GAP-033` remains open for the next structural class.

## Batch 959 synchronized evidence (2026-07-15)

- Surface covered: imported callable aliases retained through object, nested-object, and array aggregate paths.
- Focused verification: `257/257` native pipeline tests passed. Full contract gate: `128 total, 256 passed, 0 failed`; product path passed.
- This evidence advances the cross-module ownership class without changing the `43/43` authoritative grammar status.
- Remaining GAP-033 work must use a distinct structural class rather than another larger same-shape graph.

## Batch 960 synchronized evidence (2026-07-15)

- Surface covered: async lifecycle rooting of a callable reachable through a shared-node intersecting cycle.
- Focused native runtime result: `294/294` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- Async-root ownership and final runtime cleanup are recorded as separate boundaries; broader automatic graph reclamation remains open under GAP-033.
- Next structural surface: mixed scalar/aggregate/callable payload ownership. Do not open a same-shape node-count batch.

## Batch 961 synchronized evidence (2026-07-15)

- Surface covered: mixed callable, scalar, nested dynamic-object, and dynamic-array payload ownership on the shared intersecting-cycle boundary.
- Focused native runtime result: `295/295` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- This closes the direct mixed payload slice while leaving broader mixed/automatic lifecycle combinations open under GAP-033.
- Next structural surface: async/concurrent release ordering for shared mixed payload roots. Do not use same-shape `N+1` growth.

## Batch 962 synchronized evidence (2026-07-15)

- Surface covered: async race ownership ordering for shared mixed callable, scalar, nested-object, and dynamic-array payloads.
- Focused native runtime result: `296/296` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- Race winner/cancelled loser cleanup is bounded and complete; future_all multi-source partial/late release remains open under GAP-033.
- Next structural surface: future_all multi-source partial-cancellation and late-resolution ordering. Do not use same-shape `N+1` growth.

## Batch 963 evidence sync (2026-07-15)

- Completed the planned `future_all` multi-source partial-cancellation and late-resolution slice for shared mixed callable/scalar/nested-object/dynamic-array roots.
- Focused native runtime: `297/297` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline: `257/257`.
- The total audit remains authoritative at `43/43` `VJLANG-GRAMMAR-*` tasks complete.
- Next structural slice: cross-combinator concurrent settlement/release ordering across `future_all`, `future_then`, and `future_catch`; do not advance by `N+1` graph size.

## Batch 964 evidence sync (2026-07-15)

- Completed the bounded cross-combinator concurrent settlement/release-ordering slice for shared mixed callable/scalar/nested-object/dynamic-array roots across `future_all`, `future_catch`, and `future_then`.
- Focused native runtime: `298/298` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline: `257/257`.
- The total audit remains authoritative at `43/43` `VJLANG-GRAMMAR-*` tasks complete.
- The next structural slice must come from a newly documented async ownership boundary or earliest remaining GAP-033 evidence gap; do not advance by `N+1` graph size.

## Batch 965 evidence sync (2026-07-15)

- Completed the bounded executor task-argument/derived-future cancellation ownership slice for shared mixed callable/scalar/nested-object/dynamic-array roots.
- Focused native runtime: `299/299` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline: `257/257`.
- The total audit remains authoritative at `43/43` `VJLANG-GRAMMAR-*` tasks complete.
- Next structural slice: automatic reclamation of an unrooted dynamic object graph after async roots are released; do not advance by `N+1` graph size.

## Batch 966 evidence sync (2026-07-15)

- Completed the bounded automatic reclamation boundary triggered when the last async value root is released from an intersecting-cycle mixed payload graph.
- Focused native runtime: `299/299` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline: `257/257`.
- The total audit remains authoritative at `43/43` `VJLANG-GRAMMAR-*` tasks complete.
- Next structural slice: earliest remaining non-async aggregate escape/lifecycle boundary; do not advance by `N+1` graph size.
## Batch 967 evidence (2026-07-15)

- Native interface concrete aggregate ownership is now reclaimed when the last interface wrapper is released; the focused mixed graph lifecycle test passed.
- Verification: focused `300/300`; full contract `128 total, 256 passed, 0 failed`; native pipeline `257/257`.
- Grammar authority remains `43/43` complete; this surface todo is supporting evidence only.

## Batch 967 follow-up rule (2026-07-15)

- Select the next distinct non-async aggregate escape/lifecycle boundary. Do not advance by same-shape `N + 1` graph growth.

## Batch 968 evidence (2026-07-15)

- Surface covered: native closure calls returning a dynamic aggregate with nested cyclic object and closure ownership.
- Returned-root lifecycle verification passed `301/301`; full contract passed `128 total, 256 passed, 0 failed`, including native pipeline `257/257`.
- Grammar authority remains `43/43`; this surface todo is supporting evidence only.

## Batch 968 follow-up rule (2026-07-15)

- Select the next distinct non-async ownership surface, currently unknown-callee aggregate escape unless a higher-priority scope is documented. Do not advance by graph size.

## Batch 969 evidence (2026-07-15)

- Surface covered: mixed `any` unknown-callee return transport for callback, scalar, nested struct, and nested array payloads.
- Focused native pipeline: `258/258`; full contract: `128 total, 256 passed, 0 failed`; native pipeline in the full gate: `258/258`.
- Grammar authority remains `43/43`; this surface todo is supporting evidence only.

## Batch 969 follow-up rule (2026-07-15)

- Select the next distinct typed unknown-callee or stored aggregate ownership surface. Do not advance by graph size.

## Batch 970 evidence (2026-07-15)

- Surface covered: typed unknown-callee return transport for callback, scalar, nested struct, and nested array payloads.
- Focused native pipeline: `259/259`; full contract: `128 total, 256 passed, 0 failed`; native pipeline in the full gate: `259/259`.
- Grammar authority remains `43/43`; this surface todo is supporting evidence only.

## Batch 970 follow-up rule (2026-07-15)

- Select the next distinct stored aggregate ownership or non-async lifecycle surface. Do not advance by graph size.

## Batch 971 evidence (2026-07-15)

- Surface covered: returned aggregate stored in object/array/JSON slots, including owner release on replacement/removal and owner transfer through `array_pop`.
- Focused native runtime: `302/302`; focused native pipeline: `259/259`; full contract: `128 total, 256 passed, 0 failed`.
- Grammar authority remains `43/43`; this surface todo is supporting evidence only.

## Batch 971 follow-up rule (2026-07-15)

- Select the earliest distinct non-async aggregate lifecycle surface under `VJLANG-GAP-033`; do not advance by graph size.

## Batch 972 evidence (2026-07-15)

- Surface covered: typed mixed aggregate passed through an unknown callable parameter, stored by the callee, and read after the call returns.
- Focused native runtime: `302/302`; focused native pipeline: `260/260`; full contract: `128 total, 256 passed, 0 failed`.
- Grammar authority remains `43/43`; this surface todo is supporting evidence only.

## Batch 972 follow-up rule (2026-07-15)

- Select the earliest distinct non-async aggregate lifecycle surface under `VJLANG-GAP-033`; do not advance by graph size.
## Batch 973 surface update (2026-07-15)

- Closed the distinct direct known-callee typed aggregate argument-to-storage
  surface with runtime root registration around direct `IR_CALL` lowering.
- Evidence: focused native pipeline `260/260`, native runtime `302/302`, full
  contract `128 total, 256 passed, 0 failed`.
- Grammar authority remains `VJLANG-GRAMMAR-001..043`, `43/43`; this file is
  supporting evidence only.
- Broader aggregate ownership, aliasing, and automatic VM/native lifecycle
  integration remain open under `VJLANG-GAP-033`.

## Batch 973 follow-up rule (2026-07-15)

- Select the earliest distinct non-async aggregate lifecycle surface under
  `VJLANG-GAP-033`; do not advance by same-shape graph growth.

## Batch 974 surface update (2026-07-15)

- Closed the distinct direct known-callee typed aggregate return-to-storage
  surface with returned-root registration around direct `IR_CALL` results.
- Evidence: focused native pipeline `262/262`, native runtime `302/302`, full
  contract `128 total, 256 passed, 0 failed`.
- The previous Batch 973 `260/260` count was corrected because its direct
  fixture had not been registered in the runner; both direct fixtures are now
  executed and pass.
- Grammar authority remains `VJLANG-GRAMMAR-001..043`, `43/43`; this file is
  supporting evidence only.
- Broader returned-root release policy, aggregate aliasing, and automatic
  VM/native lifecycle integration remain open under `VJLANG-GAP-033`.

## Batch 974 follow-up rule (2026-07-15)

- Select the earliest distinct non-async aggregate lifecycle surface under
  `VJLANG-GAP-033`; do not advance by same-shape graph growth.

## Batch 975 surface update (2026-07-15)

- Closed the distinct returned-root-to-storage ownership-transfer surface.
- Storage APIs now transfer a matching returned root after creating the stored
  owner; the stored sidecar releases that owner when the slot is replaced or
  cleared.
- Evidence: native runtime `302/302`, native pipeline `262/262`, full contract
  `128 total, 256 passed, 0 failed`.
- Grammar authority remains `VJLANG-GRAMMAR-001..043`, `43/43`; this file is
  supporting evidence only.
- Broader aggregate aliasing and complete VM/native lifecycle integration remain
  open under `VJLANG-GAP-033`.

## Batch 975 follow-up rule (2026-07-15)

- Select the earliest distinct non-async aggregate lifecycle surface under
  `VJLANG-GAP-033`; do not reopen returned-to-storage transfer or advance by
  same-shape graph growth.

## Batch 976 surface update (2026-07-15)

- Closed the distinct multi-slot aggregate alias ownership surface.
- Stored-root ownership now has per-aggregate counts keyed by `value_bits`; a
  second storage alias remains rooted after the first slot is cleared, and the
  final slot releases the last stored owner.
- Evidence: native runtime `302/302`, native pipeline `262/262`, full contract
  `128 total, 256 passed, 0 failed`.
- Grammar authority remains `VJLANG-GRAMMAR-001..043`, `43/43`; this file is
  supporting evidence only.
- Broader nested alias graphs and complete VM/native lifecycle integration
  remain open under `VJLANG-GAP-033`.

## Batch 976 follow-up rule (2026-07-15)

- Select the earliest distinct non-async aggregate lifecycle surface under
  `VJLANG-GAP-033`; do not reopen multi-slot alias counting or advance by
  same-shape graph growth.

## Batch 977 surface update (2026-07-15)

- Aggregate lifecycle surface: nested aggregate aliases across independent storage slots are now retained and released by recursive aggregate identity counts.
- No `VJLANG-GRAMMAR-*` surface item changed status. The next scope remains the earliest distinct non-async lifecycle boundary under `VJLANG-GAP-033`, excluding another same-shape nested alias expansion.

## Batch 978 surface update (2026-07-15)

- Aggregate lifecycle surface: post-storage mutation and late independent child alias discovery are now covered through dynamic traversal of current stored root graphs.
- No `VJLANG-GRAMMAR-*` surface item changed status. The next scope remains the earliest distinct non-async lifecycle boundary under `VJLANG-GAP-033`, excluding another same-shape reachability expansion.
## Batch 979 surface update (2026-07-15)

- Aggregate lifecycle surface: clone/merge-produced aggregate results now have an explicit returned-root-to-storage ownership boundary.
- No `VJLANG-GRAMMAR-*` surface item changed status. The next scope remains the earliest distinct non-async lifecycle boundary under `VJLANG-GAP-033`, excluding another same-shape clone/merge expansion.
## Batch 980 surface update (2026-07-15)

- Aggregate lifecycle surface: JSON parse-created aggregate results now have an explicit returned-root-to-storage ownership boundary.
- No `VJLANG-GRAMMAR-*` surface item changed status. The next scope remains the earliest distinct non-async lifecycle boundary under `VJLANG-GAP-033`, excluding another same-shape parse/storage expansion.

## Batch 981 surface update (2026-07-15)

- Aggregate lifecycle surface: JSON object/array getter and path extraction now preserve aggregate child ownership when the result crosses a returned or storage boundary.
- Scalar and closure extraction remain on their existing sidecar ownership path; no `VJLANG-GRAMMAR-*` surface item changed status.
- The next scope remains the earliest distinct non-async lifecycle boundary under `VJLANG-GAP-033`, excluding another same-shape JSON child extraction expansion.

## Batch 982 surface update (2026-07-15)

- Aggregate lifecycle surface: JSON/boxed array slices now preserve aggregate and closure ownership when results cross returned and storage boundaries.
- No `VJLANG-GRAMMAR-*` surface item changed status. The next scope remains the earliest distinct non-async lifecycle boundary under `VJLANG-GAP-033`, excluding another same-shape array-slice expansion.

## Batch 983 surface update (2026-07-15)

- Aggregate lifecycle surface: `json.objectKeys` now preserves its derived key-array result when it crosses returned and storage boundaries.
- No `VJLANG-GRAMMAR-*` surface item changed status. The next scope remains the earliest distinct non-async lifecycle boundary under `VJLANG-GAP-033`, excluding another same-shape object-key enumeration expansion.

## Batch 984 surface update (2026-07-15)

- Aggregate lifecycle surface: typed JSON object/array accessor and path fallback results now preserve ownership when newly created aggregates cross returned and storage boundaries.
- Existing aggregate hits and caller-owned constructors retain their prior semantics; no `VJLANG-GRAMMAR-*` surface item changed status.
- The next scope remains the earliest distinct non-async lifecycle boundary under `VJLANG-GAP-033`, excluding another typed accessor fallback or same-shape `N + 1` expansion.
## Batch 985 surface update (2026-07-15)

- Aggregate lifecycle surface: VM pending exception payloads now remain rooted through GC, including recursively reachable nested aggregates and chained exception payloads.
- No `VJLANG-GRAMMAR-*` surface item changed status. The next scope remains the earliest distinct non-async lifecycle boundary under `VJLANG-GAP-033`, excluding pending-exception rooting and same-shape `N + 1` expansion.
- Evidence: focused VM exception `22/22`; native pipeline `262/262`; full contract exit `0`; grammar authority `43/43`.

## Batch 986 lifecycle surface update (2026-07-15)

- The iterator lifecycle surface now roots its nested collection through GC: `VjIterator::collection` is marked by `vm_mark_object()`.
- Added regression coverage in `tests/vm/test_vm.cpp`; no grammar task status changed.
- Verification passed: VM `46/46`, grammar `43/43`, native pipeline `262/262`, and full contract exit `0`.
- The next scope is the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding same-shape iterator-rooting variants.

## Batch 987 lifecycle surface update (2026-07-15)

- Native iterator aggregate collection ownership is now explicit: the native iterator retains the collection graph at creation and releases it on close or runtime cleanup.
- Regression coverage confirms iteration remains valid after the returned collection root is released, and cleanup reclaims the collection.
- No `VJLANG-GRAMMAR-*` status changed. Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`; do not add same-shape `N + 1` graph variants.
## Batch 988 synchronization (2026-07-15)

- Native closure capture aggregate ownership is now explicit as a completed distinct runtime boundary: direct aggregate captures receive an independent recursive runtime root and release it with the closure environment.
- No grammar-contract status changed.
- Verification passed: native runtime `312/312`, grammar checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, and full contract exit `0`.
- Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`; do not add same-shape `N + 1` graph variants.
## Batch 989 synchronization (2026-07-15)

- Native closure cells now retain and release recursive ownership for their current aggregate value, and promoted mutable-capture stores route through the runtime ownership operation.
- This is evidence for the native closure-cell mutation surface only; no `VJLANG-GRAMMAR-*` status changed.
- Verification passed: focused native runtime `313/313`, grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, full contract exit `0`.
- Next: earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`; do not add same-shape `N + 1` variants.

## Batch 990 synchronization (2026-07-15)

- Stored object/array slots now perform the no-root cleanup boundary after releasing their previous aggregate ownership and completing replacement or removal.
- Regression coverage confirms clearing the final stored alias reclaims the graph without an explicit runtime cleanup call.
- No `VJLANG-GRAMMAR-*` status changed. Verification passed: native runtime `313/313`, grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, and all three full language contract dependencies exited `0`.
- Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`; do not reopen stored-owner automatic cleanup or add same-shape `N + 1` graph variants.

## Batch 991 synchronization (2026-07-15)

- Native landing-pad exception arrays now retain their pending aggregate graph through cleanup and release it at normal catch/finally completion or explicit clear; unmatched rethrow carries the owner forward.
- No `VJLANG-GRAMMAR-*` status changed. Verification passed: native runtime `314/314`, grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, and all three full language contract dependencies exited `0`.
- Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`; do not reopen native pending-exception ownership or add same-shape `N + 1` graph variants.

## Batch 992 synchronization (2026-07-15)

- Closed the current interface-wrapper concrete aggregate ownership evidence slice under GAP-033.
- Interface roots are now a separate lifecycle class: automatic cleanup waits for live interfaces, explicit runtime cleanup can destroy them, and final interface release reclaims the mixed concrete graph.
- Verification: native runtime `314/314`; grammar authority `43/43`; detailed grammar checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; language, module/inheritance, and editor grammar dependencies all exited `0`.
- No grammar checkbox changed. Continue only with the next distinct non-async lifecycle class; do not add `N + 1` graph variants.
## Batch 993 evidence (2026-07-15)

- Surface gap advanced: interface values embedded in aggregate storage now have explicit nested-owner retention and mutation-safe cleanup.
- Verification passed: native runtime `315/315`, grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`.
- Keep the next selection on the earliest distinct GAP-033 lifecycle boundary; do not treat this as closure of GAP-033.

## Batch 994 surface-gap evidence (2026-07-15)

- Advanced the interface lifecycle surface from direct aggregate storage to returned interface values crossing function/module boundaries.
- Returned interface wrappers now have explicit returned-root retention and storage-transfer release ordering.
- Verification passed: native runtime `316/316`, grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`.
- Keep GAP-033 open and select the next distinct lifecycle class; do not expand this boundary by same-shape `N + 1` variants.

## Batch 995 surface-gap evidence (2026-07-15)

- Advanced the interface lifecycle surface from interface wrapper/function returns to aggregate results produced by interface dispatch.
- Dispatch results now receive exactly one returned-root owner before cleanup or storage transfer.
- Verification passed: native runtime `317/317`, grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`.
- Keep GAP-033 open and select the next distinct lifecycle class; do not create same-shape `N + 1` variants.

## Batch 996 surface-gap evidence (2026-07-15)

- Advanced the non-async lifecycle surface with variadic unknown-callee aggregate argument escape coverage.
- A mixed aggregate containing a nested array and callback survives `any...` packing, callee storage, and post-forwarder callback invocation.
- Existing lowering/runtime ownership was sufficient; no workaround or compatibility shim was added.
- Verification passed: native runtime `317/317`, native pipeline `263/263`, detailed grammar `128 total / 256 passed / 0 failed`, full language contract exit `0`.
- No `VJLANG-GRAMMAR-*` status changed. Continue with the earliest distinct non-async lifecycle class under `VJLANG-GAP-033`; do not reopen variadic aggregate escape or add same-shape `N + 1` variants.

## Batch 997 surface-gap evidence (2026-07-15)

- Advanced the non-async lifecycle surface with automatic reclamation after the final native closure environment owner is released.
- The shared no-root cleanup boundary now runs after final closure release, while nested dynamic-object mutation protects its active raw handle until ownership release and compaction finish.
- Verification passed: native runtime `318/318`, native pipeline `263/263`, detailed grammar `128 total / 256 passed / 0 failed`, full language contract exit `0`.
- No `VJLANG-GRAMMAR-*` status changed. Continue with the earliest distinct lifecycle class under `VJLANG-GAP-033`; do not reopen closure final-owner reclamation or add same-shape `N + 1` variants.

## Batch 998 surface-gap evidence (2026-07-15)

- Advanced the non-async lifecycle surface with automatic reclamation after the final native closure-cell owner is released.
- A captured cell's recursive aggregate ownership remains live while the cell is captured and is reclaimed when the final environment releases that owner; no explicit global cleanup is required.
- Verification passed: native runtime `319/319`, native pipeline `263/263`, detailed grammar `128 total / 256 passed / 0 failed`, grammar authority `43/43`, and full language contract execution completed without observed failures.
- No `VJLANG-GRAMMAR-*` status changed. Continue with the earliest distinct lifecycle class under `VJLANG-GAP-033`; do not reopen closure-cell or closure-environment final-owner reclamation or add same-shape `N + 1` variants.

## Batch 999 surface-gap evidence (2026-07-15)

- Advanced the non-async aggregate lifecycle surface with raw `VjDynObject` runtime-only closure sidecar replacement and removal.
- The raw JSON object setter/remover now use a transaction guard that prevents automatic cleanup from reclaiming the active object before mutation completion.
- Regression coverage: `test_native_runtime_raw_dynamic_object_closure_replacement_transaction`.
- Verification passed: native runtime `320/320`, grammar authority `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and full language contract with no observed failures.
- No `VJLANG-GRAMMAR-*` status changed. Keep `VJLANG-GAP-033` open and select the next distinct lifecycle class without same-shape `N + 1` expansion.

## Batch 1000 surface-gap evidence (2026-07-15)

- Advanced the non-async aggregate lifecycle surface with raw legacy `VjDynArray` runtime-only closure sidecar replacement.
- The legacy JSON array setter now uses a transaction guard that prevents automatic cleanup from reclaiming the active raw array before replacement mutation completes.
- Regression coverage: `test_native_runtime_raw_dynamic_array_closure_replacement_transaction`.
- Verification passed: native runtime `321/321`, grammar authority `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and full language contract with no observed failures.
- No `VJLANG-GRAMMAR-*` status changed. Keep `VJLANG-GAP-033` open and select the next distinct lifecycle class without same-shape `N + 1` expansion.

## Batch 1001 surface-gap evidence (2026-07-15)

- Advanced the non-async lifecycle surface with VM host-call aggregate returned-root ownership after a value leaves the VM stack.
- The VM now marks returned heap values until stack transfer or explicit host release, closing the GC window without increasing aggregate graph size.
- Regression coverage: `vm_returned_aggregate_root` in `tests/vm/test_vm.cpp`.
- Verification passed: focused VM `47/47`, grammar authority `43/43`, detailed grammar `128 total / 256 passed`, native pipeline `263/263`, and full language contract exit `0`.
- No `VJLANG-GRAMMAR-*` status changed. Keep `VJLANG-GAP-033` open and select the next distinct lifecycle class; do not reopen VM returned-root ownership or add same-shape `N + 1` variants.

## Batch 1002 surface-gap evidence (2026-07-15)

- Advanced the non-async lifecycle surface with VM reset release of host-call aggregate returned roots.
- VM reset now removes all VM-owned returned roots before the reset state becomes observable, closing the stale-root lifecycle boundary without increasing aggregate graph size.
- Regression coverage: `vm_reset_releases_returned_aggregate_root` in `tests/vm/test_vm.cpp`.
- Verification passed: focused VM `48/48`, grammar authority `43/43`, detailed grammar `128 total / 256 passed`, native pipeline `263/263`, and full language contract exit `0`.
- No `VJLANG-GRAMMAR-*` status changed. Keep `VJLANG-GAP-033` open and select the next distinct lifecycle class; do not reopen VM reset returned-root release or add same-shape `N + 1` variants.

## Batch 1003 surface-gap evidence (2026-07-15)

- Surface/lifecycle boundary fixed: `vj_vm_reset()` now releases the pending exception aggregate owner through `vj_vm_clear_exception()`.
- Regression: `vm_reset_releases_pending_exception_aggregate`; focused VM suite `49/49` passed.
- Full contract gate passed: grammar sequence `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, exit `0`.
- No grammar checkbox changed. The total audit is authoritative; `VJLANG-GAP-033` remains open and the next boundary must be distinct rather than a same-shape `N + 1` expansion.

## Batch 1004 surface-gap evidence (2026-07-15)

- Lifecycle surface covered: VM reset removes a stack-rooted iterator and its collection becomes reclaimable at the next GC.
- Regression: `vm_reset_releases_iterator_collection_root`; focused VM suite `50/50` passed.
- Full contract gate passed: grammar sequence `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, exit `0`.
- No grammar checkbox changed. The total audit is authoritative; `VJLANG-GAP-033` remains open and the next boundary must be structurally distinct rather than a same-shape `N + 1` expansion.

## Batch 1005 surface-gap evidence (2026-07-15)

- Lifecycle surface covered: VM reset removes a stack-rooted closure and the closure's closed upvalue plus captured aggregate become reclaimable at the next GC.
- Regression: `vm_reset_releases_closure_upvalue_aggregate_root`; focused VM suite `51/51` passed.
- Full contract gate passed: grammar sequence `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, exit `0`.
- No grammar checkbox changed. The total audit is authoritative; `VJLANG-GAP-033` remains open and the next boundary must be structurally distinct rather than a same-shape `N + 1` expansion.

## Batch 1006 surface-gap evidence (2026-07-15)

- Lifecycle surface covered: VM reset removes a stack-rooted object and its nested aggregate field graph becomes reclaimable at the next GC.
- Regression: `vm_reset_releases_object_field_aggregate_root`; focused VM suite `52/52` passed.
- Full contract gate passed: grammar sequence `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, exit `0`.
- No grammar checkbox changed. The total audit is authoritative; `VJLANG-GAP-033` remains open and the next boundary must be structurally distinct rather than a same-shape `N + 1` expansion.
## Batch 1007 surface-gap evidence (2026-07-15)

- Lifecycle surface covered: VM reset removes a stack-rooted interface and its concrete object plus nested aggregate payload become reclaimable at the next GC.
- Regression: `vm_reset_releases_interface_concrete_aggregate_root`; focused VM suite `53/53` passed.
- Full contract gate passed: grammar sequence `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, exit `0`.
- No grammar checkbox changed. The total audit is authoritative; `VJLANG-GAP-033` remains open and the next boundary must be structurally distinct rather than a same-shape `N + 1` expansion.

## Batch 1008 surface-gap evidence (2026-07-15)

- Lifecycle surface covered: an active VM call frame is the sole root for a closure, whose closed upvalue retains a captured aggregate during GC; removing the frame makes the full chain collectible.
- Regression: `vm_gc_preserves_call_frame_closure_aggregate_root`; focused VM suite `54/54` passed.
- Full contract gate passed: grammar sequence `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, exit `0`.
- No grammar checkbox changed. The total audit is authoritative; `VJLANG-GAP-033` remains open and the next boundary must be structurally distinct rather than a same-shape `N + 1` expansion.

## Batch 1009 surface-gap evidence (2026-07-15)

- Lifecycle surface covered: a VM global binding is the sole root for a nested aggregate during GC; replacing the binding with `null` makes the graph collectible at the next GC.
- Regression: `vm_gc_preserves_global_aggregate_root`; focused VM suite `55/55` passed.
- Full contract gate passed: grammar sequence `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, exit `0`.
- No grammar checkbox changed. The total audit is authoritative; `VJLANG-GAP-033` remains open and the next boundary must be structurally distinct rather than a same-shape `N + 1` expansion.

## Batch 1010 surface-gap evidence (2026-07-15)

- Lifecycle surface covered: VM stdlib middleware-error external state is the sole owner of aggregate details after stack escape; releasing the returned read root and clearing the record makes the details collectible at the next GC.
- Regression: `vm_gc_preserves_middleware_error_details_root`; focused VM suite `56/56` passed.
- Full contract gate passed: grammar sequence `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, exit `0`.
- No grammar checkbox changed. The total audit is authoritative; `VJLANG-GAP-033` remains open and the next boundary must be structurally distinct rather than a same-shape `N + 1` expansion.
## Batch 1011 surface-gap evidence (2026-07-15)

- Lifecycle surface covered: VM current pending exception is the sole root for a nested aggregate during GC; clearing the exception makes the graph collectible at the next GC.
- Regression: `vm_gc_preserves_pending_exception_aggregate_root`; focused VM suite `57/57` passed.
- Full contract gate passed: grammar sequence `43/43`, detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, exit `0`.
- No grammar checkbox changed. The total audit is authoritative; `VJLANG-GAP-033` remains open and the next boundary must be structurally distinct rather than a same-shape `N + 1` expansion.
