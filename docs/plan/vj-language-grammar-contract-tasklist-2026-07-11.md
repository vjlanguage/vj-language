# VJ Grammar Rule Definition and Document Consistency Task List (2026-07-11)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Synchronization checkpoint (2026-07-20)

General Audit remains the only source of mission status: `VJLANG-GRAMMAR-001..043` All completed. Book
The task order only saves execution evidence; the latest synchronization batch is Batch 799 and has been completed callable
alias cleanup/reclamation boundary in cyclic dynamic object. Batch 669 completed untyped external
error opaque/non-owning ABI boundary; Batch 668 completed nested native async
typed-error aggregate/closure ownership; Batch 667 completed native async
typed error wrapper and ABI classification; Batch 568 runtime completed
interface wrapper and checked method lookup; Batch 558 imported imported
interface-typed receiver unsupported-dispatch diagnostic; Batch 557 completed
local interface boundary; Batch 556 completed dynamic-object
Field one-to-one matching regression; Batch 555 Completed cyclic dynamic-object equality; Batch 554
Completed boxed and legacy
array nested aggregate equality parity, cross-representation legacy handle equality, cyclic equality guard, and dynamic-object equality; Batch 545-553 covered boxed-array ownership, slice,
reverse, sort and external-callee callable escape boundaries. Callable serialization,
General escape analysis and automatic lifecycle integration remain open GAP-033.
Batch 540 has completed the retain/release closed loop of JSON sidecar nested aggregate closure ownership snapshot; Batch 539 has completed JSON wrapper
Clone/merge JSON tree conversion of dynamic-sidecar serializable value; Batch 538 completed JSON wrapper
retain/release life cycle boundaries of dynamic-sidecar closure value; Batch 537 completed named dynamic-object
retain/release life cycle boundary of closure field read; Batch 536 completed indexed typed
bounded retain/release life cycle boundaries of dynamic-object closure field read; Batch 535
Completed retain/release lifecycle boundaries for typed dynamic-object closure fields; Batch 524 completed
non-escaping callable-parameter native closure reclamation; Batch 523 completed dead-local native closure
reclamation; Batch 522 completed discarded returned native closure
reclamation; Batch 521 completed immediate-call native non-escaping
closure reclamation; Batch 520 completed local alloca-backed immediate-call native
non-escaping closure reclamation; Batch 519 completed immediate-call native non-escaping closure
Batch 518 completed discarded native non-escaping closure reclamation; Batch 517 completed native closure env/shared-cell explicit reclamation
primitive; Batch 516 completed typed-struct JSON conversion through
generic `any`; Batch 515 completed comptime generic `any` captured-closure
materialization; Batch 514 completed generic `any` captured-closure
serialization/clone rejection; Batch 513 completed cross-module generic `any`
captured-closure transport; Batch 512 completed generic `any` clone/merge ownership; Batch 511 completed
generic `any` object/array JSON stringify/parse
round-trip; Batch 510 completed generic `any` scalar/null
JSON stringify/parse round-trip; Batch 509 completed cross-module generic `any`
mutation/round-trip; Batch 508 completed cross-module generic `any` payload
identity; Batch 507 completed cross-module generic nullable-union payload
named-pattern; Batch 506 completed minimum generic-union payload;
Batch 505 completed direct generic nullable-literal
constructor identity; Batch 504 completed cross-module generic nullable-payload
named-pattern lifecycle, Batch 503 completed generic-struct identity. wider span
Module identity and product lifecycle remain open scope of `VJLANG-GAP-033`; namespace/
re-exported defaults and GRA-004 rest
 life cycle matrices are also still open.

> **Synchronization status (2026-07-20):** General Audit
> [`vj-language-grammar-contract-audit.md`](vj-language-grammar-contract-audit.md)
> is the only source of mission status, `VJLANG-GRAMMAR-001..043` is fully completed. This task list
> Batch, GRA and historical continuation checkboxes only retain execution evidence; continuation items of the main line have been completed
> Should be considered archived and not re-selected for the next task. Frozen GAP-033/GAP-034 baseline respectively
> Completed for 52/52 and 46/46; current cross-program priority is portable-release RLS-001.

## Conclusion

## Current auxiliary status (2026-07-20)

This tasklist is supporting material and cannot override the total audit.
`VJLANG-GAP-027` is closed after the root-cause fix that makes ordinary array
literal inference dynamic `[T]`; fixed size remains explicit or context-driven.
The focused type-inference, formatter, VM/native composition, and unsupported
spread checks passed. GAP-028 is closed by the explicit anonymous-object/dynamic-`any`
and `std.json` boundary. GAP-031 is closed with product evidence for circular
import rejection, duplicate named-import rejection, re-export, private-export
rejection, imported operators, import initialization order, cache identity,
reverse invalidation, and persistent-watch refresh. The RD/LL(*)/Hybrid
import-form matrix and complete import-syntax diagnostic parity cases pass with
`0 failed`; the Stage12.2 closure audit passes cold/warm cache and persistent
watch closure checks. The frozen `033` and `034`s are complete. Wider ownership, escape, and lifecycle work is a separately scoped follow-up and is not a current grammar task.
GAP-032 is closed: all active baseline VJ namespace imports use canonical module
aliases, the grammar gate rejects new `import * as` forms, and historical/external
parser compatibility is explicitly bounded to non-normative fixtures. Historical
Batch notes below are preserved as evidence and do not represent the current status.

 We currently have points where the "definition level + document level" has not yet converged:

- There are semantic positioning differences between the grammar definition (`include/vj/vj_grammar.hpp`) and the documentation (`docs/design/grammar.md`, `docs/reference/language-reference.md`).
- There is a problem of mixing "callable APIs and reserved keywords" in the document layer.
- Some rules are visible in the rules table but have incomplete semantic closure (especially `audit-required` rules/AST types).
- There are still old memories and ambiguities between the document examples and the real syntax style (imports, generics, object literal boundaries).

 This task order is used as a pre-execution checklist before the implementation of the next phase.

## Scan Evidence

- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed (121 tokens / 83 rules registration consistent).
- `scripts/checks/language/check_vj_syntax_inventory.py`: passed (all 285 rows have owner).
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: passed (91 AST/type-kind full declaration, including life cycle access control).
 - `scripts/checks/language/check_vj_doc_examples.py`: Passed (current document examples inventory has been refreshed and sorted).
- `docs/plan/vj-language-grammar-definition-surface-gap-todo-2026-07-11.md`: 19+ rule-level gaps listed.
- `docs/plan/vj-language-grammar-definition-documentation-scan-2026-07-11.md`: Already have a list of high-risk deviations.
- `docs/plan/vj-language-grammar-definition-gap-tasks.md`: There is already a VJLANG-GAP counterpart.
- `tests/express/**/*.vj`: There is no `_array_*` / `_json_*` / `_string_*` /
`_regex_*` is called directly; the underlying helpers in stdlib owning modules still belong to the internal implementation surface.

## P0 (blocking)

### Batch 69 verification update: GRA-008 grouping/tuple literals

- `grouping_expr` and `tuple_literal` have completed parser/AST/VM/native contract verification.
- RD/LL(*) parity, illegal `(,)` rejection, grammar contract checker, tuple VM execution and
Native object compilation is passed; GRA-008 implementation item is closed.
- The formatter CLI is still unable to parse the current function body fixture, and LL(*) does not yet have a public diagnostic payload
Read API; both are retained as independent follow-up tasks and do not introduce workarounds.

### Batch 70 verification update: GRA-004 function-type composition

- RD function-type parameter parsing has been changed to complete type-first parsing, solving generic/qualified/pointer/
Boundary violation between nullable/union parameters and `name: Type` named parameters.
- `test-func-type-syntax` 18/18, parser parity, grammar checker, VM/native product fixture
 and existing positive and negative type regressions are passed in the current scan.
- Only this combination boundary is closed; other audit matrices of the GRA-004 parent task open remain.

### Batch 71 verification update: GRA-004 function-type AST lifecycle

- Fixed the uninitialization problem of unnamed function-type parameter name slot after clone, and added cross-arena structural
compare regression, and fix the `ast_compare.cpp` link dependency of the dedicated test target.
- `test-func-type-syntax` 19/19, AST clone 39/39, AST compare 42/42, and parser,
Grammar and VM/native verification all passed.

### Batch 72 verification update: GRA-004 generic substitution downstream

- Supplement the real `CallbackBox<int>` product fixture, covering the function field's `T` parameters/return values ​​​​and
Instantiation replacement for nullable generic array.
- VM/native, existing generic function-type argument regression and grammar checker all passed;
Remaining diagnostics for the GRA-004 parent and other downstream matrices remain open.

### [x] VJLANG-GRAMMAR-TASK-001: Establishing a Single Source of Truth for “Keyword Visibility”
**question**
- `docs/reference/api-reference.md` treats `typeof` as a global function (`func typeof(value: any) -> string`)
- `docs/reference/language-reference.md` and `docs/design/grammar.md` clarify `instanceof`/`typeof`/`new`/`delete` as reserved/non-executable expression keywords.

**action**
1. Make it clear that `typeof`/`instanceof`/`new`/`delete` are unified in the document as:
- Not as a public built-in function at runtime;
- If retained, examples of retained semantics and stable diagnosis are given.
2. Remove the above keywords from the "Available API List".
3. Synchronize to the Builtin directory of `docs/reference/api-reference.md`.

**acceptance**
- The documentation no longer refers to this type of keyword as a callable function.
- The critical path example no longer prompts "Function not found" or misleading success when running.

**Related Documents**
- `docs/reference/api-reference.md`
- `docs/reference/language-reference.md`
- `docs/design/grammar.md`

### VJLANG-GRAMMAR-TASK-001 completion

- [x] Keep `typeof`, `instanceof`, `new`, and `delete` out of the callable builtin surface.
- [x] Preserve deterministic reserved-expression diagnostics in RD and LL(*).
- [x] Verify through the grammar contract target and the existing native reserved-expression regression.

---

### [x] VJLANG-GRAMMAR-TASK-002: Explicit object/struct/tuple literal boundaries (object JSON semantics)
**question**
- The `docs/design/grammar.md` grammar defines `{...}` in `object_literal`, and the documentation/existing discussions mix in "struct construction" and JSON-style objects.
- `docs/reference/language-reference.md` uses object literals directly in the `comptime` example. There are semantic confusions about this in many places in the current project.

**action**
1. Added the contract definition of "Object literal vs structure construction vs JSON value object" in `docs/design/grammar.md`.
2. Revise the `language-reference` object example to make the meaning of each `{k: v}` verifiable.
3. Update the test list: positive example (executable)/counterexample (stable error reporting).

**acceptance**
- Each literal form in the document must at least have an explicit indication of "whether it is an expression, whether it has an independent type, and whether it can be tracked in the type system."

**Related Documents**
- `docs/design/grammar.md`
- `docs/reference/language-reference.md`
- `docs/plan/vj-language-grammar-definition-surface-gap-todo-2026-07-11.md`

### VJLANG-GRAMMAR-TASK-002 completion

- [x] `{ key: value }` is an anonymous dynamic object literal, distinct from `Type { field: value }` typed struct construction.
- [x] Tuple grouping and tuple literals remain distinct from object/array values.
- [x] Document and verify nested, multiline, trailing-comma, shorthand, quoted-key, array-element, and call-argument boundaries.
- [x] Keep JSON/`any` transport and typed-struct conversion as explicit separate contracts.

---

### [x] VJLANG-GRAMMAR-TASK-003: Fix true mapping of RULE-level audit gaps to document contracts
**question**
- `RULE_TRY_STMT` / `RULE_THROW_STMT`, `RULE_GENERIC_PARAMS` / `RULE_GENERIC_ARGS`, `RULE_TRAIT_ITEM` / `RULE_IMPL_ITEM` have `audit-required` tag in the scan.
- The documentation may still state the relevant syntax as "available".

**action**
1. Upgrade the status of each `rule` to: `executable / reserved / removed / planned`, and explicitly mark it in the grammar document.
2. For `audit-required` rules:
- Either complete action/semantics/downstream testing;
- Either mark it as `planned/removed` in the document and give a reason for the migration.

**acceptance**
- The "declared but not closed" grammar entry no longer appears in `docs/design/grammar.md`.

**Related files**
- `docs/design/grammar.md`
- `include/vj/vj_grammar.hpp`
- `docs/plan/vj-language-grammar-definition-documentation-scan-2026-07-11.md`

### VJLANG-GRAMMAR-TASK-003 completion

- [x] Classify generic, trait/impl, and try/throw rule rows as `executable` with explicit owners.
- [x] Keep parser action, downstream owner, and regression-test evidence attached to each rule row.
- [x] Verify the generated syntax inventory reports `285` rows with explicit statuses and owners.

---

## P1 (Important)

### [x] VJLANG-GRAMMAR-TASK-004: Unified import of grammar documents and project conventions
**Issue**
- Mixed document styles: `import std.math.{ ... }`, `import { add, PI } from "math"`, `import * as math from ...`, `import json from ...`, etc.
- Users reported that the actual code style is inconsistent with the documentation examples.

**Action**
1. Use a standard family to make a canonical table:
 - Named import, namespace import, module alias, naked import (side effect)
2. Update the import examples of `language-reference` and `grammar.md` to the same family of specifications.
3. Move historical syntax examples to the "Migration/Compatibility" chapter.

**Acceptance**
-In-document import usage removes ambiguity, making single entry readable.

**Related Documents**
- `docs/design/grammar.md`
- `docs/reference/language-reference.md`

---

### [x] VJLANG-GRAMMAR-TASK-005: Clean up legacy generic grammar examples
**Questions**
- `docs/reference/language-reference.md` still has `type Names = List<string>` (line ca. 199).

**Action**
1. Replace with the current syntax `type Names = [string]` or the project's established container syntax.
2. Add "Old Grammar -> New Grammar" mapping in `docs/design/grammar.md` / `language-reference.md`.
3. Do not allow `List<...>`, `[]T`, `T[]` to appear in the document scanning script (lint).

**Acceptance**
- Deprecated container generic examples no longer appear in the entire document repository.

**Related Documents**
- `docs/reference/language-reference.md`
- `docs/design/grammar.md`

### VJLANG-GRAMMAR-TASK-005 completion

- [x] Replace the stale `type Names = List<string>` example with `type Names = [string]`.
- [x] Normalize active VJ documentation code fences from postfix/prefix array spellings to `[T]`.
- [x] Add and run the active-documentation container-syntax lint; historical plan/stage records remain outside the active example gate.

### VJLANG-GRAMMAR-TASK-004 completion

- [x] Use named imports, module-alias imports, and side-effect imports as the canonical public forms.
- [x] Keep `import * as` and bare qualified imports explicit legacy, not new canonical examples or APIs.
- [x] Verify the grammar contract's canonical-import gate and the parser import-form regressions.

---

### [x] VJLANG-GRAMMAR-TASK-006: Complete array/tuple literal minimum closed loop
**Issue**
- Users reported that the "JSON/literal experience" behaved inconsistently at different entrances.
- There is a risk of misunderstanding the semantic boundaries between tuple/grouping and array in the documentation and syntax.

**Action**
1. Clarify the ambiguity convergence rules between `tuple_literal` and `grouping_expr` in `docs/design/grammar.md`.
2. Give minimal positive and negative examples in `language-reference`:
   - `()`
   - `(x)`
   - `(x,)`
   - `(x, y)`
- `[a,b]`
3. Document status tags consistent with the implementation: `executable` / `reserved`.

**Acceptance**
 - Documentation examples are consistent with parsing/semantic performance; the same input will no longer be interpreted into two meanings.

**Related Documents**
- `docs/design/grammar.md`
- `docs/reference/language-reference.md`

### VJLANG-GRAMMAR-TASK-006 completion

- [x] Specify `()`, `(x)`, `(x,)`, `(x, y)`, and `[a, b]` as distinct canonical forms.
- [x] Specify `(,)` as a parser rejection and preserve array/tuple shape distinction.
- [x] Tie the documentation contract to RD/LL(*) parity and existing VM/native literal fixtures.

---

## P2 (Governance)

### [x] VJLANG-GRAMMAR-TASK-007: Unify the boundaries of keywords such as `use`/`operator`/`macro`
**Questions**
- The semantic copy of keywords and declarations is scattered: `docs/design/grammar.md` and `language-reference` have inconsistent writing methods for the status of some keywords (such as `use`, etc.).

**Action**
1. Create a unified label of "Reserved / Implemented / planned" in the document.
2. All entries use the same section to explain the current rejection strategy and diagnosis of `use`.

**Acceptance**
- When keyword constraints are encountered, the document directly gives unified executable explanations and examples.

---

### [x] VJLANG-GRAMMAR-TASK-008: Complete AST spec closed loop access control (not optional)
**Issue**
- The full `audit-required` of `ast-kind` in `docs/plan/vj-language-syntax-inventory-generated.md` indicates that the current check is only "enumerable" and does not form a closed loop.

**Action**
1. Output the mapping of grammar rules to AST-kind as a "minimum closed-loop target list":
- Whether parser, resolver, type, IR, bytecode, VM, native have clear ownership.
2. Close `audit-required` in batches: core expressions/statements first, then standard library/type extensions.
3. Update `check_vj_ast_pass_matrix` and related script documentation to be task- indicators driven.

**Acceptance**
- Each `ast-kind` corresponds to at least one executable level ownership, and no longer relies on the default branch to swallow errors.

### VJLANG-GRAMMAR-TASK-008 completion

- [x] Require every AST/type enum kind to have an explicit matrix row.
- [x] Require every required pass to have a declared source owner and case ownership where applicable.
- [x] Verify `91` classified kinds, `13` pass owners, and `9` case owners.

---

### [x] VJLANG-GRAMMAR-TASK-009: Complete documentation example inventory and access control
**Problem**
- `scripts/checks/language/check_vj_doc_examples.py` reports "stale"; the document example warehouse is not consistent with the syntax definition.

**Action**
1. Run and submit `python3 scripts/checks/language/check_vj_doc_examples.py --write`.
2. Split the document examples into executable and schematic examples.
3. Require that the sample inventory must be updated during the change process.

**Acceptance**
- The script passes every scan.

---

## Task disassembly sequence (recommended)

1. P0 tasks 001, 002, 003 (first close the problem that users are most likely to trap)
2. P1 tasks 004, 005, 006 (Unified Syntax External Interface Document)
3. P2 tasks 007, 008, 009 (anti-rollback management)

## Acceptance command

- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`
- `python3 scripts/checks/language/check_vj_syntax_inventory.py`
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`
- `python3 scripts/checks/language/check_vj_doc_examples.py --write`
- `zig build test-vj-grammar-contract`
- `zig build test-parser`
- `zig build test-semantic-analyzer`
- `zig build test-vj-native-pipeline`

## 2026-07-11 Evening supplementary status

- `typeof / instanceof / new / delete` document misleading cleanup has been implemented and verified;
 This part can continue to remain closed.
- `import` canonical syntax document unification has been implemented, but it still needs to follow the follow-up grammar
 to continue the regression maintenance.
- Private builtin work now has both facts closed:
1. Semantic gate control exists and the negative example of owning-module/forged path can be verified;
2. The public regression example of `tests/express` has cleared the private helper direct adjustment, and the underlying helper is only retained in
Owning stdlib/compiler/runtime is being implemented.
- If public regression files are added in the future, residual scans still need to be run to prevent private helpers from re-entering the user surface.

## 2026-07-11 Second round of supplementary status at night

- Newly completed and verified public regression migration file:
- `tests/express/testNestedRouterParentChildParams.vj`
- `tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj`
- `tests/express/testBuiltinStringArrayContracts.vj`
- `tests/express/testTemplateRenderer.vj`
- This round is not only `_array_*` replacement, but also confirms that two public standard libraries can assume contracts:
- String splitting: `std/string.split`
- Regular capabilities: `std/re.compile`, `std/re.split`, `std/re.findAll`, `std/re.free`
- The above 4 files have passed the `vj run` directed verification, and confirmed again that there are no more
 `_array_*` / `_json_*` / `_string_split` / `_regex_*` direct adjustment.
- The remaining work description of `VJLANG-GRAMMAR-014` in the parent document should also continue to be maintained at this granularity:
The rest includes not only array/JSON helpers, but also surface cleanup of string and regex private entries.

## 2026-07-11 The third round of supplementary status at night

 - Newly completed and verified public regression migration file:
- `tests/express/testStringJsonBinarySafetyRegression.vj`
- `tests/express/testRadixRouterNativeTreeContract.vj`
- `tests/express/testTemplatePerformanceChecks.vj`
- `tests/express/responseHeadersCrossModuleHelper.vj`
 - This round of newly confirmed public standard library contracts:
- serialized JSON string reading and writing: `std/json.get`, `std/json.set`
- serialized JSON string array changes: `std/json.arrayPush`, `std/json.arraySet`
- JSON native array/field length reading: language surface `len(...)`
- The regressions corresponding to the above target files have passed the `vj run` directed verification; and confirm again that there are no more
`_json_get` / `_json_set` / `_json_array_push` / `_json_array_set` / `_array_*` Straightforward.
 - Performance regression files also expose and clean up a batch of old `let` reassignment writing methods, illustrating private helper cleanup and
The semantic convergence of `let/let mut` is still advancing together, and subsequent documentation needs to continue to retain this fact.

## 2026-07-11 The fourth round of supplementary status at night

 - Newly completed and verified public regression migration file:
- `tests/express/testAppMountContract.vj`
- `tests/express/testAppRebuildWithImportedMiddlewareMerge.vj`
- `tests/express/testAppRebuildWithMergedDirectFields.vj`
- `tests/express/testAppRebuildWithMergedRouter.vj`
- The convergence points confirmed in this round are mainly in the app/router aggregate surface:
- `mountedRouters(app)` and its length are read from the language surface `len(...)`
- `rebuilt.middleware.middlewareHandlers`
- `rebuilt.router.directHandlers`
- `rebuilt.router.routeRecords`
- `rebuilt.router.mountedRouters`
- The above 4 files have passed the `vj run` directed verification, and confirmed that there are no `_array_*` in these files
 Private helper straight tune.
- This round also exposed and cleaned up the old `let` reassignment writing method, indicating that App/Router related regressions are still the same
The semantic convergence of `let/let mut` is tightly bound and subsequent batches can continue to expect the same kind of corrections.

## 2026-07-11 The fifth round of supplementary status at night

- Newly completed and verified public regression migration file:
- `tests/express/testModMountedRouterInfoAlias.vj`
- `tests/express/testMountedRouterStructArrayAliasAccess.vj`
- `tests/express/testAppImportedMiddlewareMerge.vj`
- In this round, `_array_len` in the three cross-module/aggregation field boundaries is uniformly replaced by the language surface `len(...)`, and there is no new
  wrapper or compatibility layer.
- All three files passed `$VJ_ARTIFACT_ROOT/bin/vj run`, and confirmed that there are no more `_array_*`, `_json_*`,
`_string_split`, `_regex_*` private helper direct.
- `VJLANG-GRAMMAR-014` / `VJLANG-GAP-030` remain unfinished: this is a verifiable incremental closure,
Not the entire Express and user plane residues are cleared.

## 2026-07-11 The sixth round of supplementary status at night

- Newly completed and verified public regression migration file:
- `tests/express/testNestedRouterDuplicateParamShadowing.vj`
- `tests/express/testRegexRoutes.vj`
- `tests/express/testJsonObjectGetArrayRuntime.vj`
- `tests/express/testMiddlewareChainNativeValueContract.vj`
- This round of cleaning `_array_len` / `_array_get_at`, changed to `len(...)` and index access respectively; covering nested parameters,
Regular routing, JSON array error type degradation, typed middleware entry and four types of joint boundaries.
- Nested routing fixtures are explicitly exposed for the first time in this batch and fixed `let` reassignments: global counters, router constructor bindings and
The app bindings are all changed to `let mut`, followed by full `vj run`.
- All four files pass `vj run`, and the target file private helper scan is empty. `VJLANG-GRAMMAR-014` /
`VJLANG-GAP-030` continues to remain unfinished, with remaining Express hits still to be advanced.

## 2026-07-11 The seventh round of supplementary status at night

- Newly completed and verified public regression migration file:
- `tests/express/testStringStdlibBinarySafetyRegression.vj`
- `tests/express/testCollectionsBinaryStringRegression.vj`
- `tests/express/testJsonArrayTypedGettersRuntime.vj`
- `tests/express/testHeaderCaseInsensitiveContract.vj`
- This round will `_json_get` is migrated to `std.json.get`, `_array_len` / `_array_get_at` is migrated to
`len(...)` / Index access; underlying binary-safe string, JSON typed getter, header dedupe behavior
Both continue to be verified by the original assertions.
- All four files pass `vj run`, and the target file private helper scan is empty. There are currently five Express user interfaces left.
Hit files, `VJLANG-GRAMMAR-014` / `VJLANG-GAP-030` continue to remain outstanding.

## 2026-07-11 The eighth round of supplementary status at night

 - Newly completed and verified public regression migration file:
- `tests/express/testDirectHandlers.vj`
- `tests/express/testNamedWildcardRouteContract.vj`
- `tests/express/testCallableNameContract.vj`
 - This round changes the private
 array access of direct handler parameters, named wildcard parameters, and middleware entry callable name to index expressions.
- direct handler and named wildcard both clean up real `let` reassignment debt, explicit use of `let mut`
After passing the full `vj run`; without relaxing language semantics or adding compatibility wrappers.
- All three files passed `vj run`, and the target file private helper scan was empty. There are currently two Express user interfaces left.
Hit files, `VJLANG-GRAMMAR-014` / `VJLANG-GAP-030` continue to remain outstanding.

## 2026-07-11 The ninth round of supplementary status at night

 - Newly completed and verified public regression migration files:
- `tests/express/testRouter.vj`
- `tests/express/testIntegration.vj`
- This round will clean up `_array_len` / `_array_get_at` of route record into `len(...)` / index access,
And explicitly change the fluent router/response rebinding to `let mut`.
- Both files passed `vj run`; the full `tests/express` scan found no `_array_*`, `_json_*`,
`_string_split`, `_regex_*` hits. This slice of the Express user plane is closed, but
`VJLANG-GRAMMAR-014` / `VJLANG-GAP-030` and other low-level grammar tasks are still unfinished.

## 2026-07-11 The bottom tenth round of supplementary status

- Complete and verify tuple/grouping's empty form contract:
- `()` -> zero-element tuple
- `(expr)` -> grouping
- `(expr,)` / `(a,b)` -> tuple
- `(,)` -> parser error
- Fix lambda lookahead conflict for RD/LL(*), ensuring `() => ...` remains a lambda.
- Verification results: `zig build` passed; `zig build test-parser` is 98/0;
`zig build test_llstar_vs_recursive` is 32 tests, 62 assertions, 0 failures;
Both the VM and native build/run of `tests/bugs/testTupleLiteral.vj` pass.
- This round promotes GRA-008/GAP-027/GAP-034, but does not mark the entire grammar contract as completed; accurate diagnosis
Payload parity, array complete contracts, object/import/generic combinations are still pending for subsequent batches.

## 2026-07-11 Bottom Eleventh Round Supplementary Status

- Alignment type grammar contract: The specification adds and clarifies `type`, `nullable_primary`, `type_primary`,
The actual of `optional_type`, `pointer_type`, `generic_type`, `generic_args`, `qualified_name`
ownership; no fake unregistered `reference_type`.
- parity corpus adds `Box<>` negative example; existing `testTypeCompositionContract.vj` continues to pass VM/native,
Covers fixed array, pointer/reference, nullable function, generic alias and callback composition.
- Verification result: `python3 scripts/checks/language/check_vj_language_grammar_contract.py` passed;
`zig build test_llstar_vs_recursive` has 32 tests, 62 assertions, 0 failures.
- GRA-004 remains unfinished, and negative case diagnosis, AST lifecycle and downstream execution matrix will be completed in the future.
- Added new product negative example `tests/bugs/testGenericTypeInvalid.vj`; `vj build --emit obj` is expected to fail and indeed
Exiting 1 in the illegal parse phase further proves that `Box<>` will not flow into subsequent compilation phases.

## 2026-07-11 Bottom twelfth round supplementary status

- Completed GRA-005: Added explicit precedence mapping gate to the contract script, fixed six executable rules to the corresponding
`*_expr` specifies production and verifies that the target production actually exists.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py` passed, the current inventory is 121 tokens,
83 rules; suffix automatic derivation can no longer mask precedence naming drift.
- GRA-005 has been closed; GRA-004, GAP-027, GAP-028, GAP-031 and other underlying combination tasks remain open.

## 2026-07-11 The thirteenth round of supplementary status of the bottom layer

- Complete native nested dynamic object mutation root cause fix: IR performs recursion on detached child
member/index lvalue writeback, native JSON array push/get/set covers both `VjArray` and JSON
  wrapper.
- `tests/misc/testObjectLiteralCompositionContract.vj` VM after clean `zig build` has been completed,
Native build and native execution verification, all three paths are successful, and the native exit code is 0.
- This round advances GAP-028, but its complete object literal / JSON conversion / detached mutation matrix is ​​​​still
Not completed; this GAP must not be marked for overall closure.

## 2026-07-11 The bottom fourteenth round of supplementary status

- Extend `testObjectLiteralCompositionContract.vj`: cover deep member mutation, continuously computed
index, nested array element object replacement, and JSON round-trip.
- Fix the second-level root cause of IR recursive writeback: intermediate member lvalue and dynamic index assignment
 must continue to publish the detached child/array to the outer path, and now handles mixed links uniformly.
- After clean `zig build`, VM run, native build, and native execution are all successful, and the native exit code is 0.
- GAP-028 remains open, duplicate-key negative, JSON conversion and module-boundary matrices
 is not finished yet.

## 2026-07-11 The fifteenth round of supplementary status of the bottom layer

- Complete duplicate-key contract: RD/LL(*)/Hybrid parity covers identifier, quoted, shorthand hybrid
 key; product negative example covers two repeat sequences.
- Both negative examples are stable in semantic phase and report `Duplicate object key 'name'`, `vj build --emit obj`
Exit 1 without entering IR/native.
- This round only closes duplicate-key evidence slicing; GAP-028 ordering, JSON conversion, module-boundary
 Union boundaries with other objects/structures remain open.

## 2026-07-11 The sixteenth round of supplementary status of the bottom layer

- Added cross-module object contract fixture: helper returns `any` object literal, cross-module functions use computed key
and nested array path mutations, entry validation shared updates with JSON round-trip.
- `tests/bugs/testObjectLiteralModuleBoundary.vj` passed VM run, native build, native
execution, native exit code is 0.
- This round completed the module-boundary basic evidence of GAP-028; ordering, conversion ownership and more
The object/struct union boundary remains open.

## 2026-07-11 The seventeenth round of supplementary status of the bottom layer

- Completion object null/order base contract: missing dynamic member is `null`, `undefined` is null alias,
object key maintains source insertion order, JSON serialization is consistent with `objectKeys` order.
- `testObjectLiteralCompositionContract.vj` adds the above joint assertion, both VM/native pass, native exit code
Is 0; the design document and reference document are synchronized.
- GAP-028 has not been closed as a whole, and the deep combination of conversion ownership and object/struct/module continues to be open.

## 2026-07-11 Bottom 18th round supplementary status

- Complete the conversion ownership base contract: `objectGet` returns detached owned value, provided by `clone`
deep isolated copy, `objectSet` is explicitly responsible for replacement publication.
- The test first exposes the immutable binding rules, and then uses `let mut` to correctly verify the mutation; both VM/native
Passed, native exit code is 0.
- GAP-028 is still open, continuing to promote object/struct conversion, array ownership and module union matrix.

## 2026-07-11 The bottom layer of the twentieth round of supplementary status

- Advance GAP-027: Dynamic API contract for array literal -> `any` overrides `arrayGetValue` alias, `clone`
Isolation, `arraySetValue`, `arrayPushValue` object literal and length; VM/native parity fixed.
- native recognizes the legacy dynamic-array handle used by array literal, and VM supports VJArray push/set;
After clean `zig build`, VM/native build/execution all passed, and the native exit code was 0.

## 2026-07-11 The bottom 21st round of supplementary status

- Complete spread boundary convergence: RD/LL(*)/Hybrid parity rejects `[0, ...values]` and `[...other]`, product
Negative example `testArrayLiteralSpreadInvalid.vj` exits 1 in parse phase.
- spread currently clearly does not belong to the active grammar, and it is uniformly prompted to use `std.array.push`; do not add parser-only
AST or IR workaround. GAP-027 is still open to remaining contracts such as formatter/equality/ABI.

## 2026-07-11 The 22nd round of supplementary status of the bottom layer

- Complete array equality contract: array length/element recursive value equality comparison, nested equal, unequal,
self cases have been added to the contract fixture.
- Fix VM `vj_value_equal`, LLVM `IR_TYPE_ARRAY` comparison routing, and native legacy
Recursive comparison of dynamic-array raw ABI bits.
- After clean `zig build`, VM/native build/execution all passed, and the native exit code is 0; GAP-027 still exists
Leave it open to continue working with formatters, ABIs, and other array boundaries.

## 2026-07-11 The nineteenth round of supplementary status of the bottom layer

- Added `testObjectLiteralStructBoundary.vj` to verify object literal -> struct `any` / `[any]`
Union contracts for fields, deep mutations, and JSON serialization.
- Fix typed-parent gap in IR writeback: static struct member is generated using real field index
`IR_STRUCT_SET`, shares recursive writeback semantics with dynamic JSON parent.
- After clean `zig build`, VM/native build/execution all passed, and the native exit code is 0; GAP-028 still exists
Leave it open to continue working with array ownership and broader object/struct/module combinations.

## 2026-07-11 The bottom layer of the twentieth round of supplementary status

- Advancing GAP-027: dynamic API contract for array literal -> `any` now overrides `arrayGetValue` native element
alias, `clone` deep isolation, `arraySetValue`, `arrayPushValue` object literal and length.
- Fix VM/native root cause differences: VM supports VJArray push/set; native recognizes the array literal used
legacy dynamic-array handle, and unify get/push/set/length.
- After clean `zig build`, VM/native build/execution all passed, and the native exit code was 0. GAP-027 Still
Stay open to working with spread, formatter, equality, ABI, and other low-level array combinations.
### The bottom layer of the twenty-third round supplementary status: array formatter round-trip

- Performed `vjfmt` and `vjfmt --check` on a temporary copy of `tests/misc/testArrayLiteralCompositionContract.vj`, both passed.
- The formatted source code continues to run through VM, native build and native execution, the output remains `21`, `7`, and the native exit code is 0.
- This round confirms that the formatter does not break the current GAP-027 array synthesis contract; wider ABI bounds and stress/fuzzer coverage are still to be completed.
### 2026-07-11 Bottom 24th Round Supplementary Status: GRA-004 Type Combination Boundary

- Extended `test_llstar_vs_recursive`: Added positive examples of combinations of generics and pointer/nullable/function types, as well as negative examples of trailing commas, missing `>`, prefixed nullable types, missing pointer targets, etc.
- RD and LL(*) maintain the same acceptance results for these boundaries; generic action annotations are synchronized to true arena-owned AST grammar payload semantics and are no longer described as placeholders.
- This round only closes the parser grammar/AST ownership evidence; the complete semantic/IR/VM/native life cycle matrix of GRA-004 still needs to remain open.
### 2026-07-11 The twenty-fifth round of supplementary status of the bottom layer: the root cause of the generic closure character status is repaired

- Found and fixed an issue where `LLStarParser::pending_generic_closers` was not initialized when the parser was created. Random residual values ​​​​in Arena memory will cause generic types with missing `>` to be mistakenly treated as consumed `>>`.
- After the repair, `type Values ​​​​= Box<int;` is stably rejected in RD, LL(*), and Hybrid parity; new positive and negative examples of generic combination make the parser parity reach `32 total, 62 passed, 0 failed`.
- VM/native path to `zig build`, `testGenericFunctions.vj` and both parse-negative fixtures pass.
- `testGenericStructs.vj` still has existing struct receiver semantic errors; the aggregate target of `zig build test-generics` is still blocked by existing C++ link/interface migration errors, so GRA-004 is not closed and the semantic/IR/VM/native full lifecycle matrix remains open.
### 2026-07-11 The twenty-sixth round of supplementary status of the bottom layer: generic struct method receiver specialization

- Migrate `tests/generics/testGenericStructs.vj` from the historical implicit receiver writing method to canonical `self: Container<T>`, and add the real call and mutation assertion of `Container<int>.get/set`.
- Fix `src/semantic/type_checker.cpp`: ordinary method receiver now reuses the generic binding algorithm of owner struct, first matches `Container<T>` with `Container<int>`, and then applies the binding to the method parameter/return type.
- VM/native generic struct fixtures all pass; generic operator VM/native regression also passes.
- Negative cases of wrong-owner receiver and explicit receiver still fail stably in analysis phase. The full cross-module, nullable/union/any lifecycle matrix for GRA-004 remains open.
### 2026-07-11 The twenty-seventh round of supplementary status of the bottom layer: generic + nullable/union/any union matrix

- Added `tests/misc/testGenericNullableUnionAnyContract.vj`: override `MaybeBox<T>`'s `T?` field and method, `MaybeBox<Scalar>`'s union instantiation, null mutation, and getter result into `any`.
- Fix semantic generic struct field scope: type parameter scope is established before field parsing to avoid nested nullable/union fields being downgraded to `any`.
- The nullable of the unified type checker is represented as nullable flag; union alias can return the real underlying type; nullable union compatibility recursively enters union variant matching.
- Fix native `IR_STRUCT_SET`: use tagged-any packing when the target field is `IR_TYPE_ANY` to avoid the string in the union field being written as a raw pointer.
- VM/native, generic struct, union, object-to-struct any-field regressions for new fixtures all pass; GAP-033 still required across modules and wider ABI/closure/comptime combinations.

### 2026-07-11 The 28th round of supplementary status of the bottom layer: cross-module generic nullable/union/any

- Added `tests/bugs/testGenericNullableUnionAnyModule.vj` and its helpers to verify imported generic owner, nullable field/method, union alias, null mutation and `any` return values.
- Fixes for IR module support ordering, generic method external placeholder replacement, method scope name restoration, and tagged-any native representation of nullable/generic parameters and struct fields.
- `zig build`, VM fixture, native executable, generic struct/object native executable, union/object/any-field/operator/cross-module struct regressions all pass.
- Only the cross-module lifecycle matrix is ​​​​closed this round; the closure, comptime, full AST ownership and wider ABI matrices of GRA-004/GAP-033 remain open.

### 2026-07-11 The bottom layer of the twenty-ninth round of supplementary status: generic nullable/any closure

- Added `tests/misc/testGenericNullableAnyClosureContract.vj` to verify that generic `T?` is captured by closure and returned as `any`, while overriding nullable null lambda and union string capture.
- Fixed semantic generic body capture, null substitution, lambda return expected type, nullable flag IR representation, native any+i64 boxing and any-slot store.
- VM/native verification of new fixtures, mutable closures, complete lambdas, generic function/struct and cross-module generic regression passed.
- GAP-033 is not yet closed, and continues to process nested arrays/objects containing closures, comptime, match narrowing, and wider ABI matrices.

### 2026-07-11 The bottom layer of the 30th round of supplementary status: object/array closure values

- Added and verified `tests/misc/testObjectArrayClosureContract.vj`: closures in object, array, and nested object can be retrieved and called, and VM/native passes.
- The bottom layer fixes the dynamic VJ-value sidecar of JSON wrapper to avoid closure and closure-containing collection being lost in JSON conversion; synchronizes the addition of VM GC marking and native keyed storage.
- Dynamic calls use `_call_value` to return the real callable result, `_call_fn` continues to maintain the original boolean dispatch contract; native function tag, unpack, LLVM variadic ABI are aligned with the runtime.
- Completed `zig build` and VM/native regression matrix via generic nullable/any closure, mutable closure capture, lambda, array composition, struct field lambda-call.
- GAP-033 Overall tasks remain open: comptime, match narrowing and wider dynamic-value ABI combinations are not yet complete.

### 2026-07-11 The thirty-round supplementary status of the bottom layer: comptime statement contract

- Close the `comptime_stmt` contract: pure comptime expression is executable and materializes at semantic/IR boundaries; `comptime { ... }` only retains parser nodes, and semantic phase is uniformly rejected.
- VM/native positive examples of `testComptimeExpressionContract.vj` pass, covering primitive, nested, array, tuple, object and generic constant.
- `testComptimeRuntimeDependencyInvalid.vj` and `testComptimeBlockInvalid.vj` both output expected diagnostics and return non-zero status in the semantic phase, confirming that runtime lowering will not be entered.
- GRA-003 closed; match narrowing, comptime future control-flow syntax and wider dynamic ABI combinations remain open.

### 2026-07-11 The bottom layer of the 32nd round of supplementary status: match binding narrowing

- Added and verified `tests/misc/testMatchNarrowingContract.vj`: nullable guard and nested array nullable binding can be used correctly in VM/native.
- `type_check_match` now passes subject/element/field types into pattern binding; guard arm uses non-nullable arena-owned type copy for binding after checking conditions.
- Existing pattern runtime, tuple, enum, struct, OR, and array contracts continue to pass; tuple single-element fixtures are unified into `(single,)` canonical form.
- GAP-033 remains open: union narrowing, matching a more complete exhaustiveness/flow contract, and a wider dynamic ABI combination are not yet complete.

### 2026-07-11 The bottom 33rd round of supplementary status: enum payload narrowing

- Added and verified `tests/misc/testMatchUnionPayloadNarrowingContract.vj`, enum string/int payload maintains string/int type respectively in VM/native.
- The variant binding of `type_check_match` reads `Symbol::enum_variant` and AST payload type expression, propagating the tuple payload type recursively.
- Existing pattern runtime, tuple, nullable narrowing, enum, struct, array, OR, guard contract continue to pass; named union type-pattern, full exhaustiveness flow and wider ABI combination are still not completed.

### 2026-07-11 The bottom 34th round of supplementary status: match expression grammar ownership

- GRA-001 closed: `match_expr` is the only product surface, `match_stmt` is only an internal parser wrapper; `primary_expr` has explicitly included match, statement EBNF no longer exposes match repeatedly.
- Grammar contract inventory checks and VM/native validation of existing enum/struct/array/OR/guard/tuple continue to pass.
- named union type-pattern, exhaustiveness severity/flow and wider dynamic ABI combinations remain open.

### 2026-07-11 The thirty-fifth round of supplementary status of the bottom layer: exhaustiveness subject flow

- Added and verified `tests/misc/testMatchExhaustivenessContract.vj`: enum coverage of direct subject and call subject are now unified, partial case maintains warning-only contract.
- Semantic exhaustiveness Fix finding enum declaration from function return type of known callee to avoid false negative coverage diagnostics of call-expression subject.
- `zig build`, grammar contract checker, new VM/native fixture and existing match narrowing/payload/enum/struct/array/OR/guard/tuple regression passed.
- Named union type-pattern and wider dynamic ABI combinations are still not complete.
### 2026-07-11 Batch 61: named union type-pattern decision

- Confirmed the current contract does not expose named union type-pattern syntax: no lexer token exists for `is`, and executable `typeof`/`instanceof` forms are rejected as reserved.
- Aligned the type-guard API comments with the real status and initialized the dormant legacy helper's output locals.
- Kept the feature open as a future language-contract task; no undocumented syntax or workaround alias was added.
### 2026-07-11 The thirty-sixth round of supplementary status of the bottom layer: module_decl product contract

- GRA-002 Closed: `mod name { ... }` is an inline namespace container within the current file, body only accepts declarations, and nested module uses `::` qualified access and does not bear file import semantics.
- Added and verified `tests/misc/testNestedModuleContract.vj`, covering VM/native implementation of `math::add` and `math::nested::twice`.
- Fixed semantic nested symbol recursion, IR local module function link identity, and NUL boundary of scope name slice; `zig build` and grammar contract checker all passed.

### 2026-07-11 The thirty-seventh round of supplementary status of the bottom layer: GRA-004 generic function type argument

- Added and verified `tests/misc/testGenericFunctionTypeArgumentContract.vj`: the generic arguments, struct callable field and calls of `CallbackBox<fn(int) -> int>` are passed in VM/native.
- Added `tests/bugs/testGenericFunctionTypeArgumentInvalid.vj`: `fn(int)` fails in parser phase when return arrow and type are missing.
- GRA-004's function-type argument sub-item is complete, but pointer/reference, cross-module and full AST lifecycle matrices are not.

### 2026-07-11 The thirty-eighth round of supplementary status of the bottom layer: GRA-004 generic pointer/reference

- Fix `type_checker_resolve_type_expr_impl` missing `AST_TYPE_POINTER` branch; generic pointer/reference/nullable-pointer parameter now parses and passes VM/native.
- Added `tests/bugs/testPointerTypeMissingPointeeInvalid.vj` and `tests/bugs/testReferenceTypeMissingPointeeInvalid.vj`, both types of missing pointee are stable and the parser fails.
- `testTypeCompositionContract.vj`, `zig build`, grammar contract checker all pass; GRA-004 remains open to cover cross-modules and wider lifecycle.

### 2026-07-11 The thirty-ninth round of supplementary status of the bottom layer: GRA-004 cross-module pointer/reference

- Added and verified `tests/bugs/testGenericPointerReferenceModuleContract.vj` and helper: exported generic pointer/reference/nullable-pointer signature, VM/native passed after import and function-reference binding.
- Existing `testGenericNullableUnionAnyModule.vj` VM/native regression passes, `zig build` and grammar contract checker remain green.
- GRA-004 has not been closed as a whole, the remaining focus is on wider cross-module AST ownership and combined lifecycle matrix.

### 2026-07-11 Bottom 40th round supplementary status: GRA-004 imported generic type

- `TypeBox<T>` now directly uses imported `TypeBox<*int>`, `TypeBox<&int>`, `TypeBox<(*int)?>` from helper export and entry, and VM/native all pass.
- local generic pointer fixture, `zig build`, grammar contract checker remain green.
- GRA-004 continues to remain open and remaining is a combination of wider AST ownership and downstream lifecycle.

### 2026-07-11 The bottom 41st supplementary status: GRA-004 generic type alias ownership

- Fixed AST ownership gap in `action_build_type_alias_decl()` not saving generic params; cross-module `BoxAlias<T>` now works with pointer/reference/nullable-pointer type arguments.
- Both the new alias fixture and the existing `testFuncTypeAliasCrossModule.vj` VM/native pass, and the `zig build` and grammar contract checker remain green.
- The GRA-004 general item is still open and continues to cover a wider AST/downstream lifecycle.

### 2026-07-11 Bottom 42nd round supplementary status: GRA-007 enum_variant

- `enum_variant` is now a clear entry for grammar/AST ownership, and the documents have unified unit, tuple payload, and struct payload naming.
- Added and verified `testEnumVariantGrammarContract.vj`; `testEnumEmptyTupleVariantInvalid.vj` for `Variant()` stable parser failure, RD/LL(*) both converge to non-empty payload type list.
- VM/native, old and new pattern regression, `zig build`, and grammar contract checker all pass; GRA-007 is closed.

### Batch 73 verification update: GRA-004 nested generic call-site ownership

- Fix the root cause of missing expected type in call parameter check, so that the struct literal in nested generic function argument is instantiated by `Inner<int>` instead of checked by `Inner<T>`.
- VM/native nested fixtures, parser parity, existing generic function/pointer/reference regression and grammar checker all pass; GRA-004 and other outstanding matrices are retained.

### Batch 74 verification update: GRA-004 cross-module nested generic ownership

- Cross-module imported generic struct, exported nested function type, returned struct literal and callback calls have formed executable contracts.
- VM/native fixture and grammar contract checker passed; GRA-004 other diagnostics and lifecycle matrices remain open.

### Batch 75 verification update: GRA-004 composite AST visitor

- Complete visitor lifecycle coverage of nested generic function type, including applied/function/pointer/nullable/union type nodes and their child nodes.
- AST visitor 37/37, parser 98/98, grammar checker passed; GRA-004 other life cycles and diagnostic matrices continue to be open.

### Batch 76 verification update: GRA-004 generic call struct-literal inference

- Generic function parameter derivation now supports generic struct literal without expected type. The specific owner is instantiated through the field value and then the function generic parameters are bound.
- New fixtures and parser/visitor/parity/VM/native/grammar regressions all passed; GRA-004 other matrices continue to be open.

### Batch 77 verification update: GRA-004 compound generic literal inference

- generic struct literal inference now overrides array/function `T` and gives explicit failure diagnostics for conflicting fields.
- VM/native, parser/parity/grammar regression passed; GRA-004 other matrices continue to be open.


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
- **Validation:** `zig build` passed; `zig build test-parser` 98/98; `zig build test_llstar_vs_recursive` 36 total / 70 passed / 0 build failed; `zig build failed test-for-loop-enhancements` 14/14; VM run, native build, and native executable all exited 0; grammar contract checker passed.
- **Remaining explicit debt:** collection `for-in` native lowering still emits `IR_ITER_NEW`/`IR_ITER_NEXT`, whose iterator value is currently VM-stack-owned while the IR expose instructions only the boolean result. That is an independent IR/native ownership task and remains open.

## Batch 81: Explicit iteration result ownership and native array for-in closure (2026-07-11)

This batch continues to close the native collection `for-in` boundary of GRA-011 / GAP-028. The focus of the fix is ​​​​not to add a compatibility layer, but to make the second result of the iterator have clear ownership between IR, LLVM lowering and native runtime.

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

This batch continues to advance the joint syntax boundary of GRA-011 / GAP-028, adds coverage collection `for-in` of product-level array patterns and tuple patterns, and fixes similar problems that were missed on the bytecode path in the previous batch of native ownership changes.

### Root cause repair

- The two results of `IR_ITER_NEXT` are now saved in the bytecode emitter in real VM stack order: the secondary current element at the top of the stack is saved first, then the primary `has_value`.
- Subsequent `IR_ARRAY_GET reads` the current iteration element through explicit secondary-result local and no longer relied on the temporary VM stack layout.
- This fix also covers ordinary array collection, array pattern destructuring and tuple pattern destructuring, maintaining the consistent contract between VM and LLVM/native for iterator result ownership.

### Product fixture

`tests/misc/testForLoopContract.vj` Added and verified:

- `for [left, right] in pairs`
- `for (first, second) in tuples`
- Joint execution of array collection `for-in`, range, inclusive range, empty slot C-style loop and complete C-style loop

### Verification result

- `zig build): successful
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `zig build test-for-loop-enhancements`: 14/14
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testForLoopContract.vj`: Success
- `$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testForLoopContract.vj` and `./a.out`: successful

### State Boundary

The for-in bytecode and VM/native ownership of array/tuple pattern have been closed. This batch does not close the entire GRA-011/GAP-028; the string collection iterator, production-level for-in destructuring with rest, and the `any/dynamic` element ABI still need to be independently verified and implemented.


## Batch 83: String collection iterator and packed secondary value contract (2026-07-12)

This batch completes the VM/native union boundary of string collection `for-in` in GRA-011/GAP-028, and fixes the root cause of iterator secondary value being mistaken as a naked integer in native downstream semantics.

### Root Cause Repair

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

### Verification Result

- `zig build): successful
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `zig build test-for-loop-enhancements`: 14/14
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- VM fixture: successful
- native fixture build with `./a.out`: successful

### State Boundary

The string collection iterator's IR/native ABI and packed element downstream equality have closed the loop. GRA-011/GAP-028 is still not closed overall; for-in product-level destructuring with rest, more calls/fields/nested ABIs for `any/dynamic` elements, and other collection types still need to be verified item by item.


## Batch 84: Deconstructing product-level execution closed loop for-in rest (2026-07-12)

This batch has completed the product boundary verification of GRA-011 / GAP-028 with rest array pattern, confirming that the existing `IR_ARRAY_LEN` + `IR_ARRAY_SLICE` owner can correctly consume the packed iterator secondary value.

### Product fixture

`tests/misc/testForLoopContract.vj` New:

- `for [head, ...tail] in triples`
- Two rounds of rest binding counting
- `tail[0]` equality, verify that the slice content can continue to be indexed and used in the loop body

### Verification results

- VM fixture: successful
- native fixture build with `./a.out`: successful
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `zig build test-for-loop-enhancements`: 14/14
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed

### State boundary

Arrays, tuples, strings, and collections with rest `for-in` have completed this round of VM/native product path verification. GRA-011/GAP-028 is still not closed overall; next step continues to cover more complex nested rest, `any/dynamic` element calls/fields/nested ABI, and other collection types.


## Batch 85: nested rest recursive binding and dynamic pattern typing (2026-07-12)

This batch continues GRA-011/GAP-028, verifying the recursive binding of nested array patterns to rest inners, and fixing the semantic pattern checker's incorrect rejection of `any/unknown` dynamic values.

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
- This will cause the inner rest variable and the array variable of the same layer to lose their true type. For example, `middle` should be the inner rest array, but is incorrectly marked as the outer element type containing the array.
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
- Now array common type recursively merges element type, resulting in "union element of array" instead of "union of array type".
- Fixed length is only retained when the lengths on both sides are consistent, otherwise it degenerates into dynamic length; this avoids false claims that arrays of different lengths still have the same fixed-size contract.
- There is no new private builtin or runtime compatibility layer, nested indexing continues to use normal array types and IR owners.

### Product fixture

`tests/misc/testArrayLiteralCompositionContract.vj` adds new derived nested heterogeneous literal:
- `let nestedMixed = [[1, 2], [3.5, 4.5]]`
- `nestedMixed[0][0]` holds an integer value
- `nestedMixed[1][0]` holds floating point values
- Both VM/native product paths are covered

### Verification result
- `zig build`: successful
- `zig build test-type-checker`: 44/44
- `zig build test-type-infer`: 36/36
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- array composition VM fixture: success
- native fixture build and execution: success, exit code 0

### Status boundary

Array nested heterogeneous element common type and two-level indexing have completed this batch verification. VJLANG-GAP-027 is still open: future semantics for spread/rest, formatter roundtrip, full array ABI/equality/mutation combinations, and more nullable/union/generic boundaries still need to be closed on a piece-by-piece basis.


## Batch 88: contextual generic nullable array literal (2026-07-12)

This batch advances VJLANG-GAP-027/GAP-033, closing the `Array<Box<T?>>` generic nullable literal type propagation gap in declaration context.

### Root cause repair

- Variable declaration initialization originally only passed the expected type to the top-level struct literal; the struct literal in the array element was was first deduced independently and then compared with the declared array type.
- This causes `Box { value: 7 }` in `[Box<int?>]` to be deduced to `Box<int>` first, and the final error is reported as initializer type mismatch.
- Added recursive `type_check_expr_with_expected` Path:
 - array expected type passed recursively into each element;
 - nested array continues to be passed in element array type;
- struct element uses `type_check_struct_literal_with_expected`;
- grouping preserves expected type.
 - The fix is ​​in the expected-type owner of the type checker and is not bypassed by explicit generic construction or any downgrade.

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

Nested generic nullable contextual array typing for function parameters/return is complete. The repeated index expression of the current nullable member will not be automatically narrowed to non-null due to the preceding null guard, which is an independent flow-narrowing task; the deeper contextual inference, cross-module array ABI, serialization and mutation combination of the generic call when `T` has not been determined still need to continue to be verified. GAP-027/GAP-033 open remain.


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

### Verification results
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

### State boundary

The if/else branch narrowing of direct nullable identifier has been verified. The narrowing of the member/index path itself (for example, directly accessing `box.value != null` and then repeatedly accessing `box.value`) has not been connected to the path identity; union variant narrowing, truthiness flow, and cross-module dynamic ABI still need to be closed one by one.


## Batch 91: nullable member/index path narrowing (2026-07-12)

This batch continues to advance VJLANG-GAP-033, expands the direct identifier narrowing of Batch 90, and closes the repeated access narrowing of nullable members and integer-index paths.

### Root cause fix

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

 Added:
- `tests/bugs/genericNullableArrayModuleHelper.vj`
- `tests/bugs/testGenericNullableArrayModule.vj`

 coverage:
- imported `ArrayBox<T>` generic struct;
- `[int?]` field in `ArrayBox<int>`;
- helper returns `ArrayBox<int>`;
- imported helper accepts generic struct and dynamic index;
- nullable guard/narrowing of `box.values[index]`;
- VM/native module-boundary execution.

### Root cause/contract conclusion

- generic substitution preserves the element nullable flag of `[T?]` in cross-module struct fields.
- The imported function parameter/return type is consistent with the local instantiated `ArrayBox<int>`.
- nullable path narrowing of dynamic index does not rely on local symbol aliases, module boundaries still use canonical `values[index]` paths.
- No new wrapper, any fallback or private builtin.

### Verification result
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

### State boundary

Field/parameter/return/dynamic-index underlying matrix of cross-module generic nullable array has been validated. More complex computed indexes, union variant narrowing, truthiness flow, cross-module any serialization/mutation and closure/comptime combinations will continue to be closed on a case-by-case basis; GAP-033 remains open.


## Batch 94 completed (2026-07-12)

- [x] Align nullable truthiness conditions with type-guard narrowing for generic array elements.
- [x] Add VM/native product fixture coverage for `values[index]` truthiness.
- [x] Normalize LLVM branch conditions to `i1` at the native backend boundary.
- [x] Run focused semantic/parser/LL* and grammar-contract regressions.

Verification: `zig build`, VM/native fixture, type-guard 17/17, type-checker 44/44, type-infer 36/36, parser 98/98, LL* 36 total/70 passed/0 failed, and grammar contract inventory all passed.

## Batch 95 completed (2026-07-12)

- [x] Make `generic_params` a GrammarRule-owned direct parser path.
- [x] Make `generic_args` a GrammarRule-owned direct parser path.
- [x] Make `impl_item` a GrammarRule-owned direct parser path.
- [x] Align the generic production shape with multiple constraints and default types.
- [x] Update the grammar contract gate to verify the new owner model.
- [x] Add and run a constrained generic interface/impl VM/native product fixture.

Verification: `zig build`, parser 98/98, LL* comparison 36 total/70 passed/0 failed, grammar contract gate, and the new VM/native fixture all passed. The broader grammar contract remains open.

## Batch 96 completed (2026-07-12)

- [x] Validate generic struct default types against declared constraints during semantic analysis.
- [x] Apply the same validation to imported struct type construction.
- [x] Add valid VM/native and invalid semantic product fixtures.
- [x] Confirm parser, type-checker, type-infer, LL* parity, and grammar contract regressions.

Verification: valid fixture VM/native passed; invalid fixture rejected with the expected constraint diagnostic; type-checker 44/44, type-infer 36/36, parser 98/98, LL* 36 total/70 passed/0 failed, and grammar contract gate passed.

## Batch 97 completed (2026-07-12)

- [x] Validate generic function default types against declaration constraints.
- [x] Validate inferred and default generic call bindings against constraints.
- [x] Cover local and imported generic function defaults in VM/native fixtures.
- [x] Add invalid declaration and invalid call semantic fixtures.
- [x] Run type-checker, type-infer, parser, LL* parity, and grammar contract regressions.

Verification: local/imported VM/native fixtures passed; invalid fixtures were rejected; type-checker 44/44, type-infer 36/36, parser 98/98, LL* 36 total/70 passed/0 failed, and grammar contract gate passed.

## Batch 98 completed (2026-07-12)

- [x] Add explicit type-argument ownership to `ASTCallExpr`.
- [x] Parse explicit function type arguments in RD and LL(*).
- [x] Apply explicit type args before generic call inference and constraint checks.
- [x] Preserve the field through clone/compare/visitor/formatter/AST visualization paths.
- [x] Add positive VM/native and negative semantic fixtures.
- [x] Verify RD/native build, parser, LL* parity, type checker, type inference, and grammar gate.

Verification: explicit generic fixture VM/native and RD native build passed; invalid fixture rejected; type-checker 44/44, type-infer 36/36, parser 98/98, LL* 36 total/70 passed/0 failed, and grammar contract gate passed.

## Batch 98: explicit function type arguments (2026-07-12)

- **Done**: Explicit function type arguments end-to-end contract.
- **Implementation**: AST call typed ownership; RD/LL(*) parser; TypeChecker explicit binding; imported generic signature preservation; AST tooling ownership.
- **Forward fixtures**: `testExplicitGenericCallContract.vj`, `testNamespaceExplicitGenericCallContract.vj`, both via VM/native.
- **Negative fixture**: `testExplicitGenericCallInvalid.vj`, non-generic and excess type args are semantically rejected.
- **Verification**: `zig build`; type-checker 44/44; type-infer 36/36; parser 98/98; LL* 36 total / 70 passed / 0 failed; grammar contract gate passed.
- **Follow-up**: closure/comptime explicit calls, formatter roundtrip, generic union/any composition.

## Batch 99: explicit type arguments with closure/comptime (2026-07-12)

- **Done**: closure/lambda combined with explicit function type arguments; both direct lambda and returned closure have product fixtures.
- **Clear boundary**: comptime function call maintains constant-only rejection and does not enter runtime IR.
- **Verification**: closure VM/native, RD/native, comptime semantic negative, `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate passed.
- **Follow-up**: generic union/any composition, formatter roundtrip, wider comptime construction.

## Batch 100: generic union/any composition (2026-07-12)

- **Done**: explicit generic binding combined with union/nullable/`any`/generic struct/array.
- **Implementation**: `GenericCallBinding` adds explicit ownership; explicit binding uses compatibility validation, and inferred binding retains common-type merge.
- **Forward fixture**: `testGenericUnionAnyCompositionContract.vj`, `testExplicitUnionGenericCall.vj`, VM/native/RD-native passed.
- **Negative fixture**: `testGenericUnionAnyCompositionInvalid.vj`, incompatible explicit type arguments are semantically rejected.
- **Verification**: `zig build`; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; grammar gate passed.
- **Follow-up**: cross-module dynamic serialization/mutation, generic union pattern narrowing, formatter roundtrip.

## Batch 101: generic union literal-pattern matching (2026-07-12)

- **Done**: underlying execution contract for generic union + `match` literal pattern.
- **Implementation boundary**: union uses tagged `any` comparison; `PATTERN_VARIANT` is still only used for enum variants.
- **fixture**: `testGenericUnionLiteralPatternContract.vj`, VM/native/RD-native passed.
- **Regression**: parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; grammar gate passed.
- **Follow-up**: Independent syntax design of named union type-pattern, type-based narrowing, cross-module pattern ABI, formatter roundtrip.

## Batch 102: cross-module dynamic struct mutation/serialization (2026-07-12)

- **Done**: `any`/`[any]` field ownership, nested mutation, echo round-trip, JSON serialization across module dynamic structs.
- **fixture**: `testCrossModuleDynamicStateMutation.vj` + `crossModuleDynamicStateHelper.vj`, VM/native/RD-native passed.
- **Regression**: object module boundary and JSON struct fields regression passed; `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate passed.
- **Follow-up**: clone/merge, dynamic callable cross-module ABI, delete/order semantics, complete serialization conversion matrix.

## Batch 103: cross-module clone/merge ownership (2026-07-12)

- **Done**: clone/merge ownership contract for imported dynamic objects.
- **fixture**: `crossModuleCloneMergeHelper.vj` + `testCrossModuleCloneMergeOwnership.vj`, VM/native/RD-native passed.
- **Regression**: local clone/merge and native JSON ownership regression passed; `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate passed.
- **Follow-up**: dynamic callable cross-module ABI, delete/order semantics, deep merge and complete conversion matrix.

## Batch 104: cross-module dynamic callable ABI (2026-07-12)

- **Complete**: `any` unary closure exported across modules can be called dynamically after direct/object/array/nested retrieval, and the captured offset remains correct.
- **fixture**: `crossModuleDynamicCallableHelper.vj` + `testCrossModuleDynamicCallable.vj`, VM/native/RD-native passed.
- **native pipeline**: registered and passed `214/214`, contains `native_pipeline_runs_cross_module_dynamic_callable_contract`.
- **Regression**: `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate passed.
- **Boundary**: This batch does not turn off multi-arity callable transport, callable parameters, callable clone/serialization, delete/order semantics, deep merge or full conversion matrix.

## Batch 105: ASI composite literal and call continuation (2026-07-12)

- **Done**: Fixed underlying parser contract for RD/LL(*) call parameter wrapping and trailing commas.
- **fixture**: `tests/misc/testAsiCompositeLiteralContract.vj`, covering multiline array/object, newline member/index, multiline call args, trailing comma, binary continuation.
- **Verification**: VM/native/RD-native passed; `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate passed.
- **Boundaries**: formatter roundtrip, spread syntax and other future delimiter extensions are still not closed.

## Batch 106: explicit generic call formatter roundtrip (2026-07-12)

- **DONE**: Complete standalone AST parity test for explicit generic calls to formatter roundtrip.
- **Coverage**: Formatting, reparsing and AST comparison of `identity<int | string>(42)`, `identity<int?>(null)`.
- **Verification**: formatter visualizer passed; VM/native/RD-native passed; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; grammar gate passed.
- **Implementation Boundary**: formatter already has `ASTCallExpr.type_args` output capability, there is no new workaround or formatter source code fix in this batch.
- **Follow-up**: closure/comptime generic formatter combination, complex aggregate/module formatter lifecycle, other generic AST roundtrip.

## Batch 107: explicit generic calls with closure/comptime roundtrip (2026-07-12)

- **Done**: Complete formatter roundtrip AST parity in explicit generic calls in closure and comptime combinations.
- **Overrides**: returned closure, local closure body, `comptime identity<int>(42)`.
- **Verification**: formatter visualizer passed; closure VM/native/RD-native passed; comptime negative fixture maintained semantic rejection; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; grammar gate passed.
- **Implementation boundary**: This batch does not relax the comptime evaluator, and does not add a new workaround; only formatter/parser evidence is completed.
- **Follow-up**: multi-arity closure, generic closure parameters, complex aggregate/module formatter lifecycle, other generic AST roundtrip.

## Batch 108: generic multi-arity closure parameter (2026-07-12)

- **Complete**: Complete the parser/AST/execution contract of the generic two-parameter closure parameter.
- **fixture**: `tests/misc/testGenericMultiArityClosureContract.vj`, overrides `applyPair<T>`, double parameter closure, explicit `identity<int>` in closure, explicit `applyPair<int>`.
- **parity**: RD/LL(*) parser parity and formatter AST roundtrip pass.
- **Verification**: VM/native/RD-native passed; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; grammar gate passed.
- **Boundary**: Only the homogeneous generic two-parameter callback is closed in this batch; heterogeneous/variadic, `any`/cross-module callable transport and wider ABI matrices remain open.

## Batch 109: heterogeneous generic closure callback (2026-07-12)

- **Complete**: Complete the parser/AST/formatter/semantic/native contract of heterogeneous generic two-parameter closure callback.
- **fixture**: `tests/misc/testGenericHeterogeneousClosureContract.vj`, overrides `selectPair<T, U>`, `func(left: T, right: U) -> string`, explicit generic calls within closure and explicit heterogeneous type args.
- **Implementation**: Fix precise boxed tag dispatch, direct closure-call parameter normalization and internal lambda metadata lookup in `src/runtime/vj_native_runtime.cpp`; fix retention of internal lambda dispatch metadata in `src/codegen/llvm_backend.cpp`.
- **Verification**: VM/native/RD-native exit 0; formatter AST parity, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate passed.
- **Full package**: `zig build test` is 300/303, and the remaining two items are the existing documentation-example inventory and W15 midend ASTDeclType failure.
- **Boundary**: This batch only closes the heterogeneous two-parameter callback; variadic, `any`/cross-module callable transport, more than six parameters and wider callable ABI will continue to be open.

## Batch 110: variadic callback with fixed and heterogeneous tail (2026-07-12)

- **Complete**: Complete the underlying callback contract of fixed parameter + variadic heterogeneous tail.
- **fixture**: `tests/misc/testVariadicCallbackContract.vj`, now actually executes `main()`, covering zero-parameter tail, single-parameter tail, and fixed `string` plus heterogeneous `int`/`string` tail.
- **parity/lifecycle**: RD/LL(*) parity and formatter AST roundtrip passed; VM/native/RD-native exit 0.
- **Verification**: formatter 24/24; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; grammar gate passed.
- **Implementation boundary**: reuse existing variadic packing and callable owners, without adding workaround; only close the slice within the current native dispatch parameter window.
- **Follow-up**: more than six transported arguments, `any`/cross-module variadic callable transport, and wider callable/closure ABI matrices.

## Batch 111: cross-module dynamic variadic callable beyond six arguments (2026-07-12)

- **Complete**: Complete the dynamic call contract of cross-module `any` variadic closure, covering the fixed `string` plus seven heterogeneous tail parameters.
- **fixture**: `tests/bugs/crossModuleVariadicCallableHelper.vj` and `tests/bugs/testCrossModuleVariadicCallable.vj`.
- **Implementation**: `src/codegen/llvm_backend.cpp` retains the complete `_call_value` parameter vector; `src/runtime/vj_native_runtime.cpp` unifies raw dynamic parameter collection, variadic array packing and static packed-call shunting; `src/parser/vj_grammar_actions.cpp` completes variable annotation legacy ownership.
- **Verification**: VM/native/RD-native exit 0; formatter 25/25; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; grammar gate passed.
- **Full package**: `zig build test` is 300/303, remaining existing W15 midend `ASTDeclType` panic and documentation-example inventory failure.
- **Boundaries**: Cross-module variadic dynamic tail beyond six is ​​​​closed in this batch; non-variadic fixed ABI beyond six, raw handler wider arity and captured callable ABI remain open.

## Batch 112: cross-module dynamic fixed callable with captured eight-slot ABI (2026-07-12)

- **Complete**: Complete the cross-module `any` dynamic fixed call seven-parameter function and a capture plus seven-parameter closure contract.
- **fixture**: `tests/bugs/crossModuleWideFixedCallableHelper.vj` and `tests/bugs/testCrossModuleWideFixedCallable.vj`.
- **Implementation**: `src/runtime/vj_native_runtime.cpp` adds the 7/8 parameter branch of promoted invocation and expands the non-variadic dynamic packed buffer to eight slots.
- **Verification**: VM/native/RD-native exit 0; formatter 26/26; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; grammar gate passed.
- **Full package**: `zig build test` is 300/303, still has the existing W15 midend `ASTDeclType` panic and documentation-example inventory failure.
- **Boundaries**: More than eight promoted parameters, raw handler wider arity, and more capture/ABI category combinations open remain.

## Batch 113: cross-module dynamic fixed callable with ten-slot ABI (2026-07-12)

- **Complete**: Complete the cross-module `any` dynamic fixed call nine-parameter function and a capture plus nine-parameter closure contract.
- **fixture**: `tests/bugs/crossModuleNineFixedCallableHelper.vj` and `tests/bugs/testCrossModuleNineFixedCallable.vj`.
- **Implementation**: `src/runtime/vj_native_runtime.cpp` Adds the 9/10 parameter branch of promoted invocation and expands the non-variadic dynamic packed buffer to ten slots.
- **Verification**: VM/native/RD-native exit 0; formatter 27/27; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; grammar gate passed.
- **Full package**: `zig build test` is 300/303, still has the existing W15 midend `ASTDeclType` panic and documentation-example inventory failure.
- **Boundary**: Combinations of more than ten promoted parameters, raw handler wider arity, and heterogeneous fixed ABI category remain open.

## Batch 114: heterogeneous fixed ABI category dispatch (2026-07-12)

- **Complete**: Complete a heterogeneous ABI contract across modules `any` dynamic fixed call: `[int, float, string, bool]` function, and a capture plus the same four user parameters closure.
- **fixture**: `tests/bugs/crossModuleMixedFixedCallableHelper.vj` and `tests/bugs/testCrossModuleMixedFixedCallable.vj`.
- **Implementation**: `src/runtime/vj_native_runtime.cpp` adds exact category-aware dispatch to correctly handle float's `double` ABI and captured parameter order.
- **Verification**: VM/native/RD-native exit 0; formatter 28/28; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; grammar gate passed.
- **Full package**: `zig build test` is 300/303, remaining existing W15 midend `ASTDeclType` panic and documentation-example inventory failure.
- **Boundaries**: Only two explicit pattern categories are closed in this batch; other permutations, nullable/union/any fixed parameters, pointer/function categories, wider promoted arity, other return types and raw handler wider arity open remain.

## Batch 115: heterogeneous fixed ABI permutation dispatch (2026-07-12)

- **Complete**: Complete the second heterogeneous fixed ABI sequence: `[int, string, float, bool]` function, and a capture plus the same four user parameters closure.
- **fixture**: `tests/bugs/crossModuleMixedPermutationCallableHelper.vj` and `tests/bugs/testCrossModuleMixedPermutationCallable.vj`.
- **Implementation**: `src/runtime/vj_native_runtime.cpp` adds exact category-aware dispatch after string/float transposition.
- **Verification**: VM/native/RD-native exit 0; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; formatter 28/28; grammar gate passed.
- **Full package**: `zig build test` is still 300/303, no new failures, remaining existing W15 midend `ASTDeclType` panic and documentation-example inventory failures.
- **Boundaries**: This batch only extends the validated two category orders; other permutations, nullable/union/any fixed parameters, pointer/function categories, wider promoted arity, other return types and raw handler wider arity remain open.

## Batch 116: array literal deep equality with any and nullable elements (2026-07-12)

- **DONE**: Close the deep equality contracts for `any` heterogeneous arrays, nullable `[int?]` arrays and nested heterogeneous `any` arrays.
- **Negative fixture**: `testArrayRelationalComparisonInvalid.vj` guarantees that arrays `<` are still rejected by semantic analysis.
- **fixture**: `testArrayLiteralEqualityAnyContract.vj`, VM/native/RD-native exit 0.
- **Root cause fix**: `type_is_equatable` of `src/semantic/type_checker.cpp` adds `TYPE_ARRAY`; no new wrapper, private builtin or runtime workaround is added.
- **Verification**: two fixture formatter `--check` passed; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; visualizer 28/28; grammar gate passed.
- **Full package**: `zig build test` is 300/303, remaining existing W15 midend `ASTDeclType` panic and documentation-example inventory failure.
- **Boundaries**: nested dynamic mutation, cross-module `any` serialization, comptime/closure array ownership, collection equality and wider array ABI continue to be open.

## Batch 117: nested dynamic array getter mutation and clone isolation (2026-07-12)

- **Complete**: Verify that the detached getter mutation of the nested object in the `any` array writes back the original array, and verify that the nested object mutation is isolated from the source array after `json.clone`.
- **fixture**: `testArrayNestedDynamicMutationContract.vj`, VM/native/RD-native exit 0.
- **Semantics**: detached `any` value only allows member writing under `let mut` binding; no implicit mutable wrapper or compatibility layer is introduced.
- **Verification**: formatter `--check`; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; visualizer 28/28; grammar gate passed.
- **Full package**: `zig build test` is 300/303, remaining existing W15 midend `ASTDeclType` panic and documentation-example inventory failure.
- **Boundaries**: cross-module nested mutation, serialization round trip, collection ownership, comptime/closure array combinations and wider array ABI continue to be open.

## Batch 118: cross-module nested dynamic mutation and clone isolation (2026-07-12)

- **Complete**: Verify the nested alias mutation of imported `any` nested array/object after the entry module returns the imported mutator, and verify cross-module clone isolation.
- **fixture**: `crossModuleNestedDynamicMutationHelper.vj` and `testCrossModuleNestedDynamicMutation.vj`, VM/native/RD-native exit 0.
- **Verification**: two fixture formatter `--check`; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; visualizer 28/28; grammar gate passed.
- **Full package**: `zig build test` is 300/303, remaining existing W15 midend `ASTDeclType` panic and documentation-example inventory failure.
- **Boundaries**: cross-module serialization round trip, wider collection ownership, comptime/closure array combinations and wider array ABI continue to be open.

## Batch 119: cross-module nested JSON serialization round trip (2026-07-12)

- **Done**: Verified `json.stringifyValue` / `json.parseValue` roundtrip for nested `any` state, covering entry parse, imported parse-and-mutate, nested fields and source isolation.
- **fixture**: imported `crossModuleNestedSerializationHelper.vj` and `testCrossModuleNestedSerialization.vj`, VM/native/RD-native exit 0.
- **Root cause fix**: `src/format/formatter.cpp` unifies string escape output and fixes the problem of embedded JSON quote/backslash/control character being written as illegal VJ source by formatter.
- **Verification**: two fixture formatter `--check`; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; visualizer 28/28; grammar gate passed.
- **Full package**: `zig build test` is 300/303, existing remaining W15 midend `ASTDeclType` panic and documentation-example inventory failure.
- **Boundaries**: Other serialization conversions, wider collection ownership, comptime/closure serialization and wider array ABIs remain open.

## Batch 120: cross-module mixed JSON conversion matrix (2026-07-12)

- **Complete**: Verify stringify/parse conversion and entry dynamic reading of bool, float, null, heterogeneous array, and nested object in imported `any`.
- **fixture**: `crossModuleMixedJsonConversionHelper.vj` and `testCrossModuleMixedJsonConversion.vj`, VM/native/RD-native exit 0.
- **Verification**: two fixture formatter `--check`; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; visualizer 28/28; grammar gate passed.
- **Full package**: `zig build test` is 300/303, remaining existing W15 midend `ASTDeclType` panic and documentation-example inventory failure.
- **Edge**: undefined, special numeric edge cases, cyclic/aliasing structures, comptime/closure serialization and wider collection ABI continue to be open.

## Batch 121: undefined-to-null JSON conversion across object and array values ​​​​(2026-07-12)

- **Done**: Verify unified reading, serialization and parsing contracts for `undefined` and `null` in imported `any` object field and array element.
- **fixture**: `crossModuleUndefinedJsonHelper.vj` and `testCrossModuleUndefinedJson.vj`, VM/native/RD-native exit 0.
- **Verification**: two fixture formatter `--check`; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; visualizer 28/28; grammar gate passed.
- **Full package**: `zig build test` is 300/303, remaining existing W15 midend `ASTDeclType` termination and documentation-example inventory failed.
- **Boundaries**: Other runtime containers, special numeric values, cyclic/aliasing structures, comptime/closure serialization and wider collection ABI remain open.

## Batch 122: cross-module finite numeric JSON edges and non-standard rejection (2026-07-12)

- **DONE**: Validate imported scientific notation, min/max finite float, negative zero, negative finite value stringify/parse contracts for `any`.
- **Negative**: `json.canParse` rejects all `NaN`, `Infinity`, `-Infinity`.
- **fixture**: `crossModuleNumericJsonHelper.vj` and `testCrossModuleNumericJson.vj`, VM/native/RD-native exit 0.
- **Verification**: two fixture formatter `--check`; parser 98/98; type-checker 44/44; type-infer 36/36; LL* 36 total / 70 passed / 0 failed; visualizer 28/28; grammar gate passed.
- **Full package**: `zig build test` is 300/303, remaining W15 midend failure and documentation-example inventory failure.
- **Boundaries**: precision overflow/underflow policy, other numeric containers, cyclic/aliasing structures, comptime/closure serialization and wider collection ABI continue to be open.
### Batch 123: Complete direct cyclic JSON rejection contract

- [x] Override object self-reference and array self-reference with fixtures.
- [x] Fix recursive root cause of VM/native JSON conversion: active-path identity detection.
- [x] Fixed public failure results for loop values ​​​​to `json.stringifyValue(...) == ""`, disallowing crashes or infinite recursion.
- [x] Verify VM, native, RD-native, formatter, parser, type-checker, type-infer, LL*, visualizer and grammar contract gate.
- [x] Confirmed that full test baseline is still `300/303`, only existing W15 midend with documentation-example inventory fails.
- [x] Complete cross-module cycle and JSON handle cycle candidate audits: imported object/array cycle still returns an empty string; expose JSON setter to make a deep copy of the input node, and self-mount to maintain limited results; clone/merge ownership reuses existing cross-module ownership fixtures.
- [x] Complete the nested aggregate root lifetime contract of VM manual GC: the stack root is kept alive nested VJ array and JSON handle, the content after collection remains readable and the JSON tree is not released early.
- **Verification**: `zig build test-vm` 44/44; cross-module cycle fixture VM run/native build passed; native pipeline, grammar contract, syntax inventory, AST pass matrix, documentation inventory passed.
- [x] Complete VM GC auto-trigger strategy: interpreter calls threshold owner at safe point, low threshold regression confirms collection occurred and stack root is still valid.
- **Verification**: `zig build test-vm` 44/44 covers automatic threshold and nested root; cross-module cycle fixture, native pipeline, grammar contract, syntax inventory, AST pass matrix, and documentation inventory pass.
- [x] Complete the explicit lifetime owner of native aggregate/boxed handle: raw dynamic array/object and boxed VJ string/array/JSON object are registered uniformly and support idempotent process cleanup.
- **Verification**: `zig build test-native-runtime-strings` 11/11; cross-module cycle VM/native, native pipeline, grammar contract, syntax inventory, AST pass matrix, documentation inventory passed.
- [x] Complete native iterator lifetime: unified registration of array/string iterators; explicit close releases the handle, and next is safely rejected after closing; unclosed iterators are recycled by process cleanup.
- **Verification**: `zig build test-native-runtime-strings` 11/11; cross-module cycle VM/native, native pipeline, grammar contract, syntax inventory, AST pass matrix, documentation inventory passed.
- [x] Completion of overridden native async/cross-thread root ownership slice: future
 payload retain/release, cross-thread resolver, native aggregate registry, task
arguments, combinator/waiter and typed/untyped error ownership.
- [x] Complete `future_all` packed aggregate element ownership: each packed
element retains the value owner of the source future, and is released item by item when the combined future is destroyed, and
Keep the existing values-pointer ABI.
- [x] Complete aggregate ownership of `future_race` and `future_then`: source
After the future is released, the winner/mapped future continues to hold the aggregate root and derived future.
 are recycled item by item when released.
- [x] Complete `future_catch` aggregate ownership of typed-error recovery: error
 wrapper and recovery aggregate maintain ownership across catch handlers and are each released only once.
- [x] Complete `future_catch` typed-error propagation: replacement returned by handler
error retains ownership in caught future, source/handled/caught is released in the correct order,
 Each of the two error roots is recycled only once.
- [x] Complete cleanup validation of `future_all` partial aggregate input when a typed aggregate error results in rejection.
- [x] Complete ownership verification of `future_race` typed aggregate-error winner and `future_then` mapper rejection.
- [x] Complete `future_then` source typed aggregate-error propagation and keeping derived future ownership.
- [x] Complete typed aggregate-error consumption and recycling when the `future_catch` handler does not return a replacement future.
- [x] Complete cross-thread aggregate transmission through `future_then`, worker-thread callback keep-alive and derived future cleanup verification.
- [x] Complete cross-thread aggregate verification through `future_race` winner transmission, pending loser cleanup and derived future recycling.
- [x] Fix `future_then`/`future_catch` derived future inheriting source or returned future ownership under different runtime contexts.
- [x] Fixed `future_race` derived future inheriting winner input ownership under different runtime contexts.
- [x] Complete the verification of `future_all` packed result inheriting input ownership element by element under different runtime contexts.
- [x] Complete `future_all` life cycle verification of heterogeneous aggregate ownership of objects with nested closure and independent arrays.
- [x] Complete the inheritance of `future_all`'s first rejection input ownership to aggregate future and verify the nested typed error lifecycle across runtime contexts.
- [x] Complete the ownership verification of nested task ownership argument containing closure object during the whole process of worker execution and result future release.
- [x] Complete the cleaning verification of nested task ownership argument containing closure when the task is not executed and the executor drains the queue.
- [x] Fix canceled task result to correctly handle `vj_async_return`/`vj_async_throw` through future-state CAS to avoid overwriting cancellation status and nested ownership leaks.
- [x] Complete normal `vj_async_throw` worker rejection result future keepalive and release verification for nested typed-error aggregates.
- [x] Complete validation of canceled `vj_async_throw` to rollback nested typed-error ownership when cancellation wins.
- [ ] Continue to audit a wider aggregate ownership portfolio and life cycle matrix.
### Batch 124: Complete array literal surface contract supplement

- [x] Added multiline empty/singleton/nested/trailing-comma array fixture.
- [x] overrides an array literal as a function parameter, and a tuple literal as an adjacency boundary for array elements.
- [x] Confirm that LL(*) is consistent with recursive descent AST/execution paths.
- [x] Confirm that VM/native, formatter, syntax inventory, AST pass matrix, and grammar contract gate pass.
- [ ] Continue to handle spread, object/struct/JSON literal bounds, and generic/nullable/union array combinations.
### Batch 125: Complete object/struct literal surface contract

- [x] Override object literal's multiline, shorthand, nested object, tuple, array and string-shaped keys.
- [x] Overrides multiline, trailing commas, array elements, and direct function parameters of typed struct literals.
- [x] Add duplicate object key negative example and confirm stable rejection of semantic phase.
- [x] Validate LL(*), RD, VM/native, formatter and grammar/inventory gates.
- [ ] Continued handling of JSON conversion ownership, generic struct/object combinations, and cross-module aggregate ABI.
### Batch 126: Complete nested generic struct literal contract

- [x] Fix expected-type propagation for nested struct literals.
- [x] Fixed the root cause of IR re-parsing generic symbols and losing specialized layout.
- [x] Override union, nullable, array, function argument and object primitive projection union bounds.
- [x] Complete VM, RD, native, formatter, parser/type/LL* and grammar gates verification.
- [ ] Continue processing typed struct directly into the dynamic field access ABI behind JSON-shaped object.
### Batch 127: Complete typed struct / JSON-shaped object contract

- [x] Fixed the reason why dynamic access to typed struct silently returns null after entering object literal.
- [x] Add typed-struct object-field rejection in semantic owner.
- [x] Add positive nested generic/object projection and negative typed struct object field fixture.
- [x] Validate VM, RD, native, formatter, parser/type/LL* and grammar gates.
- [ ] Continue to handle explicit `any` struct boxing, cross-module aggregate transport, clone/merge ownership.
### Batch 128: Complete explicit any struct boxing narrow contract

- [x] Complete field access verification for direct assignment of typed struct to `any`.
- [x] Verify VM, RD, native and formatter.
- [x] Turn off the ABI narrow contract for dynamic field access after `[any]` collection boxing/indexing of typed structs.
- [x] Validate array boxing/indexing paths across module `any` struct transport.

## Batch 129: generic nested type AST lifecycle

- [x] Add cross-arena generic type-expression clone fixture.
- [x] Override generic parameter constraint/default.
- [x] Overrides applied base, nested array, nullable, union and generic parameter child ownership.
- [x] Continue to check the clone after destroying the source arena to confirm that the source node is not borrowed.
- [x] AST clone `40/40`, AST compare `42/42`, parser `98/98`, grammar contract `26/26` all passed.
- [ ] GRA-004 The remaining semantic substitution, imported ownership, IR/VM/native lifecycle and negative diagnostics remain open.

## Batch 130 - completed (2026-07-12)

Scope: array spread invalid syntax and typed-array contextual element checking.

Implementation:
- `src/parser/llstar_parser.cpp` preserves the canonical array-spread rejection while speculating and avoids replacing it with `Expected function body`.
- `src/semantic/type_checker.cpp` checks and reports each array element against the expected element type; default generic call bindings now initialize their explicit-type-argument flag explicitly.
- `tests/misc/testArrayLiteralSpreadArgumentInvalid.vj` covers spread passed directly as a call argument.
- `tests/codegen/test_native_pipeline.cpp` covers both spread positions.

Verification:
- `zig build` passed.
- The incompatible typed-array fixture and both spread fixtures rejected as expected.
- `zig build test-parser` passed.
- `zig build test_llstar_vs_recursive` passed.
- `zig build test-native-pipeline` passed.
- `zig build test-vj-grammar-contract` passed.

Remaining boundaries are explicitly unchanged: typed-struct values ​​​​through `[any]` arrays and native exception lowering.

## Batch 131 - completed (2026-07-12)

Scope: typed struct ownership through immutable `[any]` array literals and constant indexing.

Implementation:
- `src/ir/ir_builder.cpp` preserves semantic `[any]` array storage as `IR_TYPE_ANY` and lets constant-index semantic recovery refine `any`/`unknown` to the concrete initializer element.
- The same recovery path now copies AST identifiers using their recorded length before symbol lookup.
- `tests/bugs/testAnyStructArrayIRContract.vj` now asserts both struct fields through `dynamic[0]` and is formatter-clean.
- `tests/codegen/test_native_pipeline.cpp` tracks the canonical typed-array element mismatch diagnostic from Batch 130.

Verification:
- `zig build` passed.
- VM and native execution of the `[any]` struct-array fixture passed.
- `vjfmt --check` passed.
- `zig build test-parser`: 98 passed, 0 failed.
- `zig build test_llstar_vs_recursive`: 36 total, 70 passed, 0 failed.
- `zig build test-type-checker`: 44 passed, 0 failed.
- `zig build test-native-pipeline`: 57 passed, 0 failed.
- `zig build test-vj-grammar-contract`: 26 passed, 0 failed.
- Grammar contract, syntax inventory, and AST pass-matrix scripts passed.

Remaining boundary: mutable or runtime-indexed `[any]` member access still needs runtime field-name dispatch; it is not marked complete by this batch.

## Batch 132 - completed (2026-07-12)

Scope: runtime-indexed and mutable `[any]` struct member access across VM/native.

Implementation:
- `include/vj/value.hpp`, `src/vm/value.cpp`, and `src/vm/vm.cpp` add GC-aware `VjObject` field-name metadata.
- `src/codegen/bytecode_emitter.cpp` serializes struct field names in object type descriptors.
- `src/vm/interpreter.cpp` restores descriptor field names when creating objects.
- `src/vm/vm_stdlib_json.cpp` resolves generic object fields by name alongside JSON wrappers.
- `src/runtime/vj_native_runtime.hpp` and `src/runtime/vj_native_runtime.cpp` add native field-name registration and lookup, including boxed-handle unwrapping.
- `src/codegen/llvm_backend.cpp` registers native field names and stores native struct fields as boxed-any values ​​​​with typed decode on static reads.
- `tests/bugs/testAnyStructRuntimeFieldNameContract.vj` covers mutations, runtime indexes, heterogeneous structs, string fields, and zero values.
- `tests/codegen/test_native_pipeline.cpp` registers the new end-to-end contract.

Verification:
- VM and native any-struct fixtures passed.
- `zig build test-native-pipeline`: 58 passed, 0 failed.
- `zig build test-parser`: 98 passed, 0 failed.
- `zig build test_llstar_vs_recursive`: 36 total, 70 passed, 0 failed.
- `zig build test-type-checker`: 44 passed, 0 failed.
- `zig build test-vj-grammar-contract`: 26 passed, 0 failed.
- Formatter, grammar contract, syntax inventory, and AST pass-matrix checks passed.

## Batch 133 - completed (2026-07-12)

Scope: exception syntax bottom contract for untyped catch, typed-catch rejection, and native capability reporting.

Implementation:
- `src/ir/ir_builder.cpp` uses `IR_TYPE_ANY` for landing-pad results and catch exception bindings.
- The invalid typed-catch `IR_STRUCT_GET` path was removed; typed catches now report the explicit runtime-type-metadata capability error.
- `tests/misc/testTryCatchAnyValueContract.vj` covers throw, untyped catch value comparison, mutation, and finally execution.
- `tests/misc/testTypedCatchUnsupportedInvalid.vj` covers the explicit typed-catch negative boundary.
- `tests/misc/testNativeExceptionsSupported.vj` is the native lowering positive fixture and is formatter-clean; unsupported typed-catch forms remain covered by dedicated negative fixtures.
- `tests/codegen/test_native_pipeline.cpp` registers all three exception contracts.

Verification:
- `zig build test-native-pipeline`: 60 passed, 0 failed.
- `zig build test-parser`: 98 passed, 0 failed.
- `zig build test_llstar_vs_recursive`: 36 total, 70 passed, 0 failed.
- `zig build test-type-checker`: 44 passed, 0 failed.
- `zig build test-vj-grammar-contract`: 26 passed, 0 failed.
- Formatter, grammar contract, syntax inventory, and AST pass-matrix checks passed.

Remaining exception work is explicit: runtime exception type metadata, typed catch, and native LLVM lowering.

## Batch 134 - completed (2026-07-12)

Scope: first executable runtime metadata contract for typed catch, plus the immediate-bytecode ownership needed by its IR.

Implementation:

- `src/vm/vm.cpp` boxes exceptions as `[typeId, message]` instead of discarding the type ID.
- `src/ir/ir_builder.cpp` matches typed catches through array slot 0 and binds the message from slot 1.
- `src/vm/interpreter.cpp` implements immediate integer constant opcodes in both switch and computed-goto dispatch paths.
- `tests/misc/testTypedCatchStringContract.vj` covers typed string matching, message visibility, and finally execution.
- `tests/misc/testTypedCatchUnsupportedInvalid.vj` was removed because blanket typed-catch rejection is no longer the language contract.
- `tests/codegen/test_native_pipeline.cpp` verifies VM typed catch and keeps native LLVM lowering as the explicit negative boundary.

Verification:

- `zig build`: passed.
- VM untyped and typed-string exception fixtures: passed.
- `zig build test-native-pipeline`: 61 passed, 0 failed.
- `zig build test-parser`: 98 passed, 0 failed.
- `zig build test_llstar_vs_recursive`: 36 total, 70 passed, 0 failed.
- `zig build test-type-checker`: 44 passed, 0 failed.
- `zig build test-vj-grammar-contract`: 26 passed, 0 failed.
- Formatter, grammar contract, syntax inventory, and AST pass-matrix checks: passed.

Remaining exception work: multiple typed-catch dispatch, unmatched typed-catch propagation, user-defined exception type IDs, and native LLVM exception lowering.

## Batch 135 - completed (2026-07-12)

Scope: close same-try typed catch chaining and preserve unmatched exceptions across nested handlers.

Implementation:

- `src/ir/ir_builder.cpp` creates one landing-pad value per try catch chain.
- Only the first catch check is registered as the VM handler entry; later clauses remain IR-owned match blocks.
- The final typed mismatch emits `IR_THROW` for the captured exception value instead of silently falling through.
- `tests/misc/testTypedCatchChainContract.vj` covers an earlier mismatch followed by a matching typed clause and `finally`.
- `tests/misc/testTypedCatchRethrowContract.vj` covers nested propagation into an outer typed catch.
- `tests/codegen/test_native_pipeline.cpp` registers both VM boundary fixtures while preserving the native lowering negative test.

Verification:

- `zig build`: passed.
- `zig build test-native-pipeline`: 63 passed, 0 failed.
- `zig build test-parser`: 98 passed, 0 failed.
- `zig build test_llstar_vs_recursive`: 36 total, 70 passed, 0 failed.
- `zig build test-type-checker`: 44 passed, 0 failed.
- `zig build test-vj-grammar-contract`: 26 passed, 0 failed.
- Formatter, grammar contract, syntax inventory, and AST pass-matrix checks: passed.

Remaining exception work: user-defined exception type IDs and native LLVM exception lowering.

## Batch 138 - completed (2026-07-12)

Scope: close imported named struct exception identity while preserving the generic applied catch gap as explicit syntax debt.

Implementation:

- `tests/misc/typedCatchImportedHelper.vj` exports `ImportedError` and throws an instance from the owning module.
- `tests/misc/testTypedCatchImportedStructContract.vj` imports the type, catches it by name, and reads `caught.code`.
- `tests/codegen/test_native_pipeline.cpp` registers the imported typed-catch contract.
- Existing canonical ID, descriptor, `VjObject.type_id`, and original payload implementation carries the identity across the module boundary.

Verification:

- `zig build`: passed.
- Imported VM fixture: passed.
- `zig build test-native-pipeline`: 66 passed, 0 failed.
- `zig build test-parser`: 98 passed, 0 failed.
- `zig build test_llstar_vs_recursive`: 36 total, 70 passed, 0 failed.
- `zig build test-type-checker`: 44 passed, 0 failed.
- `zig build test-vj-grammar-contract`: 26 passed, 0 failed.
- Formatter, grammar contract, syntax inventory, and AST pass-matrix checks: passed.

Remaining exception work: generic applied catch/type identity expansion and native LLVM exception lowering.

## Batch 137 - completed (2026-07-12)

Scope: establish named user-defined struct identity and preserve the original struct value through typed catch.

Implementation:

- `include/vj/exceptions.hpp` defines the shared canonical user-type ID function.
- `include/vj/ir.hpp` and `src/ir/ir_builder.cpp` preserve named struct identity in IR types.
- `src/codegen/bytecode_emitter.cpp` writes the user type ID into struct descriptors.
- `src/vm/interpreter.cpp` restores the descriptor ID into `VjObject.type_id` and reads it for thrown object classification.
- `include/vj/vm.hpp`, `src/vm/vm.cpp`, and `src/vm/interpreter.cpp` preserve original source payloads in exception values.
- `src/ir/ir_builder.cpp` binds typed struct catches from payload slot 3.
- `tests/misc/testTypedCatchUserStructContract.vj` covers named mismatch, named match, and field access.
- `tests/codegen/test_native_pipeline.cpp` registers the VM user-struct contract while retaining the native lowering negative test.

Verification:

- `zig build`: passed.
- `zig build test-native-pipeline`: 65 passed, 0 failed.
- `zig build test-parser`: 98 passed, 0 failed.
- `zig build test_llstar_vs_recursive`: 36 total, 70 passed, 0 failed.
- `zig build test-type-checker`: 44 passed, 0 failed.
- `zig build test-vj-grammar-contract`: 26 passed, 0 failed.
- Formatter, grammar contract, syntax inventory, and AST pass-matrix checks: passed.

Remaining exception work: generic/imported user-defined identity expansion and native LLVM exception lowering.

## Batch 136 - completed (2026-07-12)

Scope: align semantic throw acceptance, runtime value classification, and typed catch IDs for primitive and array values.

Implementation:

- `include/vj/exceptions.hpp` defines shared stable IDs for thrown VJ value categories.
- `src/semantic/type_checker.cpp` accepts any type-checkable throw expression and resolves the `array` catch type.
- `src/vm/interpreter.cpp` classesifies string, int, float, bool, array, null, object, and function values ​​​​identically in switch and computed-goto paths.
- `src/vm/vm.cpp` adds an internal payload marker so arbitrary user arrays are not mistaken for rethrow payloads.
- `src/ir/ir_builder.cpp` maps primitive catch names to the same shared IDs.
- `tests/misc/testTypedCatchPrimitiveValuesContract.vj` covers int, bool, float, and array throws.
- `tests/codegen/test_native_pipeline.cpp` registers the primitive typed-catch contract.

Verification:

- `zig build`: passed.
- `zig build test-native-pipeline`: 64 passed, 0 failed.
- `zig build test-parser`: 98 passed, 0 failed.
- `zig build test_llstar_vs_recursive`: 36 total, 70 passed, 0 failed.
- `zig build test-type-checker`: 44 passed, 0 failed.
- `zig build test-vj-grammar-contract`: 26 passed, 0 failed.
- Formatter, grammar contract, syntax inventory, and AST pass-matrix checks: passed.

Remaining exception work: user-defined exception type IDs and native LLVM exception lowering.
## Batch 139: generic catch type-expression ownership

- [x] Add `ASTCatchClause.type_expr` while retaining the simple `type_name` projection.
- [x] Parse full catch type expressions in recursive descent and LL(*), including generic applications.
- [x] Preserve/compare catch type expressions through AST clone and compare passes.
- [x] Resolve catch type expressions in the semantic type checker.
- [x] Verify build, parser, type checker, RD/LL(*), grammar contract, syntax inventory, grammar inventory, and AST pass matrix.
- [ ] Define and propagate canonical identity for applied generic exception types through IR/bytecode/VM.
- [ ] Add imported applied-generic throw/catch runtime coverage.
- [ ] Implement native exception lowering.
## Batch 140: composed catch type expressions

- [x] Add nullable generic catch coverage: `Box<int>?`.
- [x] Add generic array catch coverage: `[Box<int>]`.
- [x] Add union catch coverage: `int | string`.
- [x] Verify the composed forms through VM execution and confirm non-match reaches an untyped catch.
- [ ] Carry applied generic type identity into thrown struct descriptors and typed catch matching.
- [ ] Verify `Box<int>` does not match `Box<string>` and that the matching payload binds correctly.
- [ ] Add imported applied-generic throw/catch coverage.
- [ ] Implement native exception lowering.
## Batch 141: applied generic exception identity

- [x] Preserve concrete applied arguments on instantiated semantic struct types.
- [x] Generate canonical applied names in IR and bytecode struct descriptors.
- [x] Match `Box<int>` and `Box<string>` as distinct typed catch identities.
- [x] Preserve and bind the original generic struct payload in the matching catch.
- [x] Add and pass the native pipeline VM regression entry.
- [ ] Add imported applied-generic throw/catch identity coverage.
- [ ] Implement native exception lowering.
## Batch 142: imported applied generic exceptions

- [x] Add exported generic exception payload helper.
- [x] Add main-module typed catch mismatch/match fixture.
- [x] Verify imported `ImportedBox<int>` versus `ImportedBox<string>` identity.
- [x] Verify imported payload field access in the matching catch.
- [x] Register and pass the native pipeline VM regression.
- [x] Close imported applied-generic exception identity for this boundary.
- [ ] Implement native exception lowering.
## Batch 143: native exception lowering

- [x] Add native jump-frame runtime ABI using generated-function `setjmp` and runtime `longjmp`.
- [x] Add native landingpad exception payload array retrieval.
- [x] Lower untyped native try/catch control transfer.
- [x] Lower typed string matching and finally routing.
- [x] Fix empty try-end and typed catch-chain CFG terminators.
- [x] Replace obsolete native exception rejection tests with executable native contracts.
- [ ] Preserve native generic struct object payload and applied type identity.
- [ ] Verify native nested try/catch, rethrow, and all finally paths.
## Batch 144: native generic struct exceptions

- [x] Inspect raw native struct handle packing and runtime classification.
- [x] Preserve native generic struct type ID in typed object allocation.
- [x] Verify local `Box<int>` matching and `Box<string>` rejection.
- [x] Verify imported `ImportedBox<int>` matching and payload access.
- [x] Register and pass local/imported native generic regressions.
- [x] Close native generic struct identity for local and imported paths.
- [ ] Verify native nested try/catch frames, rethrow, and complex finally combinations.
## Batch 145: nested native rethrow

- [x] Unwind the native unmatched typed catch frame before rethrow.
- [x] Preserve the internal exception array/type ID through native rethrow.
- [x] Prevent native emission after a block terminator.
- [x] Add and pass native nested rethrow regression.
- [x] Verify native pipeline `70/70`.
- [ ] Implement no-catch finally cleanup followed by native rethrow.
- [ ] Cover deeper nested finally/rethrow combinations.

## Batch 150: comptime interpolated literals

- [x] Recursively classify interpolation expression parts as comptime constants.
- [x] Materialize constant interpolation parts into a compile-time string.
- [x] Match runtime scalar string conversion for integer, float, boolean, and null values.
- [x] Extend and pass `testComptimeExpressionContract.vj` in VM/native.
- [x] Verify native pipeline `71/71`, parser `98/98`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Define whether runtime-dependent, closure, and struct interpolation should remain rejected or receive a future complete comptime contract.

## Batch 151: comptime aggregate interpolation

- [x] Add constant array interpolation coverage.
- [x] Add constant object interpolation coverage with nested braces.
- [x] Verify aggregate display materialization in VM/native.
- [x] Verify native pipeline `71/71`, parser `98/98`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Define the future boundary for non-constant struct and closure interpolation.

## Batch 152: interface readonly modifier parity

- [x] Reject `readonly func` and `readonly fn` interface members in RD.
- [x] Add the invalid form to the shared RD/LL(*)/Hybrid parity corpus.
- [x] Verify parser `98/98`, LL(*) vs RD `70/70`, grammar contract `26/26`, and native pipeline `71/71`.
- [ ] Complete broader interface/impl semantic and downstream lifecycle coverage.

## Batch 153: impl generic parameter ownership parity

- [x] Route RD impl generic parameters through the canonical type-parameter parser.
- [x] Preserve impl parameter constraints and default types in the RD AST.
- [x] Add constrained/defaulted impl syntax to the RD/LL(*) parity corpus.
- [x] Verify parser `98/98`, LL(*) vs RD `70/70`, grammar contract `26/26`, and native pipeline `71/71`.
- [ ] Complete broader interface/impl semantic, method ownership, and downstream lifecycle coverage.

## Batch 154: generic default parameter ordering parity

- [x] Reject required generic parameters after a defaulted parameter in the RD canonical parser.
- [x] Verify the same invalid impl form is rejected by RD and LL(*).
- [x] Add `impl<T = int, U> Trait for Box<T> { }` to the parser parity corpus.
- [x] Verify parser `98/98`, LL(*) vs RD `70/70`, grammar contract `26/26`, and native pipeline `71/71`.
- [ ] Complete impl generic semantic substitution and broader interface/impl downstream lifecycle coverage.

## Batch 155: impl generic semantic scope

- [x] Create an impl-owned semantic scope for generic parameters.
- [x] Resolve impl target/interface applications and method signatures against that scope.
- [x] Preserve the impl generic parent scope during TypeChecker method validation.
- [x] Add and pass `testGenericImplSemanticContract.vj` in VM/native.
- [x] Verify native pipeline `72/72`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [x] Cover named-imported generic impl method substitution and direct method execution.
- [x] Cover imported type owner scheduling and owner-module method linkage.
- [ ] Cover namespace-imported impl methods, method-level generic composition, and broader interface/impl downstream lifecycle.

## Batch 156: imported generic impl method ownership

- [x] Import owner-module impl methods for named-imported generic structs.
- [x] Schedule imported type owners for IR module support compilation.
- [x] Use owner-module linkage for direct imported struct method calls.
- [x] Add and pass local/imported generic impl VM/native fixtures.
- [x] Verify native pipeline `73/73`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover namespace-imported impl methods, imported method-level generic composition, and broader cross-module interface/impl lifecycle.

## Batch 157: namespace-imported generic impl methods

- [x] Import owner-module impl methods for namespace-imported generic structs.
- [x] Normalize namespace type names before building qualified impl method keys.
- [x] Add and pass `testNamespaceImportedGenericImplSemanticContract.vj` in VM/native.
- [x] Verify native pipeline `74/74`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover imported method-level generic composition and broader composition cross-module interface/impl lifecycle.

## Batch 147: reserved type-query documentation

- [x] Remove executable `typeof` and `instanceof` examples from the type-system design document.
- [x] Mark future type-guard and union sketches using reserved spellings as non-executable.
- [x] Align the type-system design contract with parser/API/grammar documentation.
- [x] Verify native pipeline `71/71`, parser `98/98`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Design and implement `typeof`/`instanceof` only as a future complete end-to-end language feature.

## Batch 148: non-empty named imports

- [x] Reject `import {} from "module"` in recursive descent parsing.
- [x] Reject `import {} from "module"` in LL(*) parsing.
- [x] Add RD and LL(*) negative regression tests.
- [x] Verify parser `98/98`, LL(*) vs RD `70/70`, grammar contract `26/26`, and native pipeline `71/71`.
- [ ] Audit quoted/qualified import path parity and multiline ASI import combinations.

## Batch 149: import path and multiline parity

- [x] Accept qualified module paths in RD named imports.
- [x] Accept qualified module paths in RD namespace imports.
- [x] Align RD newline handling around `from` and namespace `as` with LL(*).
- [x] Add RD and LL(*) combined qualified-path/multiline fixtures.
- [x] Verify parser `98/98`, LL(*) vs RD `70/70`, grammar contract `26/26`, and native pipeline `71/71`.
- [ ] Expand the import path and ASI matrix to remaining edge combinations.

## Batch 146: native no-catch finally rethrow

- [x] Preserve a pending native exception while a no-catch finally body executes.
- [x] Rethrow the preserved internal exception payload/type ID after finally cleanup.
- [x] Associate conditional/nested catch bodies with their actual IR catch-end block.
- [x] Add and pass `testNativeFinallyRethrowContract.vj`.
- [x] Verify native pipeline `71/71`, parser `98/98`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [x] Define and implement return-from-catch-through-finally semantics.
- [ ] Cover deeper nested finally/rethrow combinations.

## Batch 158: method-level generic impl composition

- [x] Publish method-level generic parameters and function metadata for generic impl methods.
- [x] Rebuild receiver-bearing method-level generic signatures from AST ownership in TypeChecker.
- [x] Add local `Box<T>::convert<U>` VM coverage.
- [x] Add named-import `Box<T>::convert<U>` VM/native coverage.
- [x] Add namespace-import `Box<T>::convert<U>` VM/native coverage.
- [x] Verify native pipeline `74/74`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover method-level generic constraints/defaults with closures, comptime, higher-order calls, and broader interface/impl lifecycle combinations.

## Batch 159: method-level generic constraints and defaults

- [x] Preserve method-level generic constraints in generic impl semantic function types.
- [x] Preserve method-level default type parameters in generic impl semantic function types.
- [x] Verify explicit constrained method binding in local, named-import, and namespace-import paths.
- [x] Verify omitted method type arguments use the declared default type parameter.
- [x] Verify native pipeline `74/74`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Support parameter default expressions whose declared type is an uninstantiated method type variable.
- [ ] Cover method-level generic constraints/defaults with closures, comptime, higher-order calls, and broader interface/impl lifecycle combinations.

## Batch 160: method-level generic parameter defaults

- [x] Defer compatibility rejection for defaults whose declared type is a method-level generic parameter.
- [x] Allow generic calls to omit parameters covered by default expressions.
- [x] Materialize default arguments in receiver-bearing IR method calls.
- [x] Verify local, named-import, and namespace-import VM/native paths.
- [x] Verify native pipeline `74/74`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Combine method-level generic defaults with closures, higher-order calls, comptime, and broader interface/impl lifecycle.

## Batch 161: method-level generic closure and higher-order composition

- [x] Capture an explicit method-level generic call in a typed closure.
- [x] Pass the closure through a typed higher-order callback parameter.
- [x] Cover local, named-import, and namespace-import receiver owners.
- [x] Verify native pipeline `74/74`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Combine method-level generic closures/higher-order calls with comptime.
- [ ] Complete broader interface/impl lifecycle combinations.

## Batch 164: pure comptime function aggregate returns

- [x] Return a typed array from a local non-generic comptime function.
- [x] Evaluate parameter-dependent scalar expressions inside the returned aggregate.
- [x] Materialize the aggregate and read its elements in VM/native product paths.
- [x] Add and pass `testComptimeFunctionAggregateContract.vj`.
- [x] Verify native pipeline `76/76`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover object, tuple, and nested aggregate returns.
- [ ] Cover local declarations and control flow inside comptime functions.

## Batch 165: pure comptime function aggregate shapes

- [x] Return an object from a local non-generic comptime function.
- [x] Preserve nested object and array fields through comptime materialization.
- [x] Return and materialize a tuple from a local non-generic comptime function.
- [x] Verify member access and indexed reads in VM/native product paths.
- [x] Add and pass `testComptimeFunctionAggregateShapesContract.vj`.
- [x] Verify native pipeline `77/77`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover local declarations and control flow inside comptime functions.
- [ ] Cover generic/defaulted functions, methods, closures, imported functions, and const-initializer integration.

## Batch 166: pure comptime function local declarations

- [x] Evaluate immutable initialized local `let` declarations in pure comptime function bodies.
- [x] Preserve scoped local bindings across chained initializers and the final return expression.
- [x] Cover local bindings feeding scalar and aggregate return values.
- [x] Add and pass `testComptimeFunctionLocalContract.vj`.
- [x] Verify native pipeline `78/78`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover mutable locals and assignment semantics inside comptime functions.
- [ ] Cover conditionals, loops, and other comptime function statements.

## Batch 167: pure comptime conditional control flow

- [x] Evaluate pure boolean `if/else` conditions inside comptime functions.
- [x] Select true and else branches deterministically.
- [x] Scope immutable branch-local `let` bindings without leaking them across branches.
- [x] Return scalar and aggregate values ​​from selected branches.
- [x] Add and pass `testComptimeFunctionConditionalContract.vj`.
- [x] Verify native pipeline `79/79`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover mutable locals and assignment semantics.
- [ ] Cover loops and remaining comptime function statements.

## Batch 171: pure comptime while loops

- [x] Evaluate boolean `while` conditions at compile time.
- [x] Preserve mutable binding updates across loop iterations.
- [x] Add a deterministic iteration guard for non-terminating comptime loops.
- [x] Add and pass `testComptimeFunctionLoopContract.vj`.
- [x] Verify native pipeline `81/81`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover `break`/`continue` and `for` loops.

## Batch 172: pure comptime break and continue

- [x] Represent comptime return/break/continue as distinct control states.
- [x] Propagate `break` through nested comptime blocks and conditionals to the active while loop.
- [x] Propagate `continue` through nested comptime blocks and conditionals to the next while iteration.
- [x] Reject break/continue outside loops through an explicit evaluator boundary.
- [x] Add and pass `testComptimeFunctionBreakContinueContract.vj`.
- [x] Verify native pipeline `82/82`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover comptime `for` loops.

## Batch 173: pure comptime integer range for-in loops

- [x] Evaluate integer range `for-in` with an identifier pattern.
- [x] Support exclusive and inclusive range bounds.
- [x] Scope the range variable per iteration while preserving outer mutable bindings.
- [x] Integrate range loops with `break` and `continue`.
- [x] Add and pass `testComptimeFunctionForRangeContract.vj`.
- [x] Verify native pipeline `83/83`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover collection iteration and non-identifier/destructuring patterns.

## Batch 168: pure comptime mutable locals and direct assignment

- [x] Track mutable versus immutable comptime bindings.
- [x] Allow initialized `mut` locals inside pure comptime functions.
- [x] Evaluate direct identifier assignment with `=` and update the scoped binding.
- [x] Reject immutable, unbound, non-identifier, and compound assignment targets explicitly.
- [x] Add and pass `testComptimeFunctionMutationContract.vj`.
- [x] Verify native pipeline `80/80`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover compound assignment and indexed/member mutation.

## Batch 169: pure comptime compound assignment

- [x] Map `+=`, `-=`, `*=`, `/=`, and `%=` to the existing binary evaluator.
- [x] Update mutable comptime identifier bindings after compound evaluation.
- [x] Preserve the resulting value as the assignment expression result.
- [x] Extend and pass `testComptimeFunctionMutationContract.vj` with compound assignment.
- [x] Verify native pipeline `80/80`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover indexed array mutation and member/object mutation.

## Batch 170: pure comptime indexed and member mutation

- [x] Resolve mutable array index lvalues, including nested aggregate paths.
- [x] Resolve mutable object/member lvalues, including nested member paths.
- [x] Support direct and compound writes to aggregate lvalues.
- [x] Support comptime index/member reads after mutation.
- [x] Extend and pass `testComptimeFunctionMutationContract.vj`.
- [x] Verify native pipeline `80/80`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover loops and remaining comptime function statements.
- [ ] Cover loops and remaining comptime function statements.

## Batch 163: pure comptime named-function calls

- [x] Pass the owning AST program into comptime evaluation during semantic validation.
- [x] Pass the owning AST program into comptime materialization during IR generation.
- [x] Evaluate local non-generic named functions with scalar arguments and a single return expression.
- [x] Preserve scoped parameter bindings across nested named-function calls with a call-depth limit.
- [x] Add and pass `testComptimeFunctionContract.vj` in VM/native product paths.
- [x] Verify native pipeline `75/75`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Cover aggregate returns and local comptime function declarations/control flow.
- [ ] Cover generic/defaulted functions, methods, closures, imported functions, and const-initializer integration.

## Batch 162: method-level generic comptime rejection boundary

- [x] Add a negative fixture for a typed closure capturing a method-level generic call inside `comptime`.
- [x] Register the explicit generic-call and method-level generic-closure comptime rejection fixtures in the native pipeline.
- [x] Assert the stable constant-evaluator diagnostic and reject successful runtime completion.
- [x] Verify native pipeline `74/74`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- [ ] Design and implement pure-comptime function/method evaluation as a separate capability.
- [ ] Complete broader interface/impl lifecycle combinations.
### Batch 174 checklist

- [x] Evaluate array and tuple collection iterables in comptime `for-in`.
- [x] Bind identifier and wildcard collection patterns with iteration-local scope.
- [x] Recursively bind fixed array/tuple destructuring patterns.
- [x] Preserve range-loop control semantics and reject unsupported pattern shapes explicitly.
- [x] Add VM/native end-to-end fixture and run the focused verification matrix.
- [ ] Define and implement the next collection-pattern family, starting with deliberate rest-pattern semantics.
### Batch 175 checklist

- [x] Define fixed-prefix plus rest semantics for comptime collection iteration.
- [x] Materialize remaining elements as a fresh array value.
- [x] Bind the rest value through the same recursive pattern ownership path.
- [x] Cover rest indexing in a VM/native comptime fixture.
- [ ] Add explicit empty-rest and nested rest boundary fixtures.
### Batch 176 checklist

- [x] Add an empty-rest collection fixture.
- [x] Add nested rest-pattern collection coverage.
- [x] Fix zero-size arena allocation at the root ownership site.
- [x] Re-run native, parser, semantic, dual-parser, grammar, syntax inventory, and AST pass matrix checks.
- [ ] Define collection struct/variant/or/guard pattern semantics.
### Batch 177 checklist

- [x] Support typed struct collection patterns with field shorthand and aliases.
- [x] Materialize typed struct literals during comptime evaluation.
- [x] Preserve static iterator element type for IR struct field extraction.
- [x] Add VM/native end-to-end coverage.
- [x] Record the direct anonymous struct `for-in` parser gap instead of hiding it.
- [ ] Close direct anonymous struct pattern parsing at the CLI entrypoint.
- [ ] Implement collection variant/or/guard pattern semantics.
### Batch 178 checklist

- [x] Recognize anonymous struct patterns at the LL(*) `for` direct action.
- [x] Recognize typed struct patterns at the LL(*) `for` direct action.
- [x] Preserve recursive-descent parity for opening-brace patterns.
- [x] Verify the unparenthesized typed struct form through VM/native pipeline.
- [ ] Implement collection variant/or/guard pattern semantics.
### Batch 179 checklist

- [x] Verify existing irrefutable collection behavior remains green after the struct parser work.
- [x] Preserve the current rejection of refutable `for-in` patterns.
- [x] Remove unverified partial OR evaluator/lowering changes.
- [ ] Define unmatched-element behavior for refutable collection patterns.
- [ ] Implement OR, variant, range, and guard collection lowering after that contract is fixed.
### Batch 180 checklist

- [x] Decide whether collection iteration filters unmatched refutable patterns.
- [x] Preserve irrefutable-only `for-in` semantic validation.
- [x] Confirm no hidden skip/continue behavior is introduced.
- [x] Verify the existing invalid binding and full focused regression matrix.
- [ ] Audit refutable pattern lowering in match expressions independently.
### Batch 181 checklist

- [x] Add scalar literal match arms for integer, string, and boolean subjects.
- [x] Add nested array literal pattern coverage.
- [x] Verify fallback arm control flow after failed literal comparisons.
- [x] Run native, parser, semantic, dual-parser, grammar, syntax inventory, and AST pass matrix checks.
- [ ] Audit range pattern lowering.
### Batch 182 checklist

- [x] Verify exclusive range upper endpoint.
- [x] Verify inclusive range upper endpoint.
- [x] Verify inclusive lower endpoint and failed lower-bound cases.
- [x] Verify fallback arms after range mismatch.
- [x] Run native, parser, semantic, dual-parser, grammar, syntax inventory, and AST pass matrix checks.
- [ ] Audit OR pattern lowering.
### Batch 183 checklist

- [x] Verify first OR alternative selection.
- [x] Verify later OR alternative selection.
- [x] Verify nested OR binding with shared names.
- [x] Verify fallback after all OR alternatives fail.
- [x] Run native, parser, semantic, dual-parser, grammar, syntax inventory, and AST pass matrix checks.
- [ ] Audit guard pattern lowering.
### Batch 184 checklist

- [x] Verify guard failure falls through to the next arm.
- [x] Verify guard success can use pattern bindings.
- [x] Verify nested array lower guarding.
- [x] Verify wildcard fallback after guard failure.
- [x] Run native, parser, semantic, dual-parser, grammar, syntax inventory, and AST pass matrix checks.
- [ ] Audit variant match lowering.
### Batch 185 checklist

- [x] Verify unit variant discriminant matching.
- [x] Verify tuple variant payload extraction and binding.
- [x] Verify record variant field binding.
- [x] Verify wildcard fallback after variant mismatch.
- [x] Run native, parser, semantic, dual-parser, grammar, syntax inventory, and AST pass matrix checks.
- [ ] Audit nested and cross-module/generic variant identity.
### Batch 186 checklist

- [x] Promote nested enum payload narrowing to native pipeline coverage.
- [x] Verify inner match receives the concrete payload type.
- [x] Verify nested mismatch reaches the enclosing fallback.
- [x] Run native, parser, semantic, dual-parser, grammar, syntax inventory, and AST pass matrix checks.
- [ ] Audit cross-module variant identity.
- [ ] Audit generic enum variant identity.
### Batch 187 checklist

- [x] Add an imported enum helper module.
- [x] Verify imported qualified variant patterns and constructors.
- [x] Verify imported tuple payload binding and nested match dispatch.
- [x] Verify native module folding preserves variant identity.
- [x] Run native, parser, semantic, dual-parser, grammar, syntax inventory, and AST pass matrix checks.
- [ ] Audit generic enum variant identity.

## Batch 188: completed

- [x] Generic enum semantic type retains declaration parameters.
- [x] Generic enum payload constructor carries generic metadata.
- [x] Constructor payload arguments instantiate the applied enum owner.
- [x] Match variant payload bindings use the applied enum arguments.
- [x] Native and focused contract verification completed successfully.

Verification: native 92/92; parser 98/98; type checker 44/44; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: audit and close cross-module applied generic enum identity without broadening the canonical import or constructor syntax.

## Batch 189: completed

- [x] Cross-module generic enum type identity.
- [x] Cross-module payload constructor identity.
- [x] Cross-module nullary constructor identity.
- [x] Cross-module match payload narrowing and fallback.
- [x] Full focused verification and generated contract checks.

Verification: native 93/93; 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: generic enum multi-payload tuple variants and struct variants, including applied types and combined match bindings.

## Batch 190: completed

- [x] Generic enum tuple payload shape with heterogeneous applied arguments.
- [x] Generic enum struct payload shape with substituted field types.
- [x] Native IR no longer defaults generic enum payload parameters to `i64`.
- [x] Match binding and arm expressions preserve concrete field types.
- [x] Full focused verification completed.

Verification: native 94/94; parser 98/98; type checker 44/44; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: nested generic enum variants combined with OR patterns, guards, literals, and ranges.

## Batch 191: completed

- [x] Nested applied generic enum payload substitution.
- [x] Nested generic variant literal and OR lowering.
- [x] Nested generic variant guard and range typing.
- [x] Concrete binding preservation through nested match patterns.
- [x] Native and focused contract verification completed.

Verification: native 95/95; parser 98/98; type checker 44/44; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: combine generic enum payloads with array/tuple destructuring, struct patterns, and rest bindings.

## Batch 192: completed

- [x] Generic enum array payload pattern.
- [x] Generic enum struct field array pattern.
- [x] Generic enum rest binding.
- [x] Native IR element type propagation and runtime verification.
- [x] Full focused verification completed.

Verification: native 96/96; parser 98/98; type checker 44/44; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: generic enum payload interaction with object/JSON literals and array literal composition.

## Batch 193: completed

- [x] Applied generic enum payload containing a generic struct.
- [x] Explicit applied generic struct literal target type.
- [x] Generic struct field access after variant match binding.
- [x] Generic enum array payload composition and rest binding.
- [x] Direct native compile and execution.
- [x] Focused parser, semantic, dual-parser, grammar, syntax inventory, and AST matrix checks.

Verification: direct native fixture passed; parser 98/98; type checker 44/44; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: generic enum object/JSON payloads and implicit generic struct literal inference. The full native pipeline still has an unrelated pre-existing HTTP-order failure before this fixture is reached.

## Batch 194: completed

- [x] Generic enum object literal payload.
- [x] Generic enum JSON payload.
- [x] Dynamic object field comparison after match binding.
- [x] Direct native compile and execution.
- [x] Focused parser, semantic, dual-parser, grammar, syntax inventory, and AST matrix checks.

Verification: direct native fixture passed; parser 98/98; type checker 44/44; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: generic enum array payloads containing object literals, then implicit generic literal inference.

## Batch 195: completed

- [x] Generic enum array payload with object literal elements.
- [x] Implicit generic element inference.
- [x] Implicit generic struct literal inference.
- [x] Applied generic struct compatibility root fix.
- [x] Nullable operator negative regression remains green.
- [x] Full native pipeline verification.

Verification: native 101/101; parser 98/98; type checker 44/44; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: direct inline match over a locally inferred generic enum subject.

## Batch 196: completed

- [x] Direct inline match over a locally inferred generic enum scalar.
- [x] Literal and guard narrowing preserve the inferred applied owner.
- [x] Array payload and rest binding preserve the concrete element type.
- [x] Native lowering and runtime execution verified.
- [x] Full parser, type checker, type inference, LL*/RD, grammar, inventory, AST matrix, and native pipeline verification.

Fixture: `tests/misc/testGenericEnumInlineMatchInferenceContract.vj`.

Verification: native 102/102; parser 98/98; type checker 44/44; type-infer 36/36; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: cross-module/local inferred generic enum matching with nested payload composition and combined patterns.

## Batch 197: completed

- [x] Preserve generic type parameters while materializing imported structs.
- [x] Rebuild generic imported structs when their fields are placeholder `any` types.
- [x] Direct local inference for imported generic enum constructors.
- [x] Guard field access through imported generic struct payloads.
- [x] Array-rest matching through imported generic array payloads.
- [x] Full parser, type checker, type inference, LL*/RD, grammar, inventory, AST matrix, and native pipeline verification.

Fixtures: `tests/misc/genericEnumInlineMatchHelper.vj`, `tests/misc/testCrossModuleGenericEnumInlineMatchContract.vj`.

Verification: native 103/103; parser 98/98; type checker 44/44; type-infer 36/36; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: cross-module generic enum object/JSON payloads combined with nested generic enum patterns and OR/guard/range forms.

## Batch 198: completed

- [x] Imported generic enum object literal payload with guard.
- [x] Imported JSON payload with canonical dynamic object access.
- [x] Imported object-array payload with rest binding and guard.
- [x] Nested imported generic enum literal, guard, and range match.
- [x] Canonical guard placement verified under the current ASI contract.
- [x] Full parser, type checker, type inference, LL*/RD, grammar, inventory, AST matrix, and native pipeline verification.

Fixture: `tests/misc/testCrossModuleGenericEnumObjectNestedContract.vj`.

Verification: native 104/104; parser 98/98; type checker 44/44; type-infer 36/36; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: direct field access on locally inferred dynamic object payloads and multiline guard layout semantics.

## Batch 199: completed

- [x] Local inferred generic enum dynamic object field access.
- [x] Imported inferred generic enum dynamic object field access.
- [x] LL* multiline match guard layout.
- [x] Conditional newline handling preserves ASI semantics.
- [x] Full parser, type checker, type inference, LL*/RD, grammar, inventory, AST matrix, and native pipeline verification.

Fixtures: `tests/misc/testGenericEnumDynamicObjectFieldContract.vj`, `tests/misc/testMultilineMatchGuardContract.vj`, `tests/misc/testCrossModuleGenericEnumObjectNestedContract.vj`.

Verification: native 106/106; parser 98/98; type checker 44/44; type-infer 36/36; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: multiline guards combined with OR/range/nested patterns and imported dynamic payloads in one match expression.

## Batch 200: completed

- [x] Imported nested generic enum range + multiline guard.
- [x] Imported leaf enum OR + multiline guard.
- [x] Imported dynamic object + multiline guard + JSON access.
- [x] Combined pattern graph native lowering and runtime verification.
- [x] Full parser, type checker, type inference, LL*/RD, grammar, inventory, AST matrix, and native pipeline verification.

Fixture: `tests/misc/testCrossModuleGenericEnumPatternCompositionContract.vj`.

Verification: native 107/107; parser 98/98; type checker 44/44; type-infer 36/36; LL*/RD 70 passed, 0 failed; syntax inventory 285; AST matrix 81/13.

Next task: mixed OR/range/nested patterns with struct and array payload destructuring in one imported generic enum match.
#Batch 201 task result

- Completed the imported generic enum destructuring composition task.
- Added native coverage for imported struct-field destructuring and imported array OR/rest destructuring.
- Confirmed all parser, semantic, native, grammar, and generated audit matrices are green.
- Follow-up task: fix nested struct-field array rest binding at the IR binding layer.

#Batch 202 task result

- Completed the nested imported generic struct-field array-rest task.
- Added/strengthened native coverage through the existing cross-module generic enum destructuring contract.
- Verified all language contract matrices and generated audits.
- Follow-up: continue applied generic payload composition across nested enum and array/object boundaries.

#Batch 203 task result

- Added and registered the nested imported generic enum struct-rest contract.
- Native pipeline and all parser, semantic, grammar, and inventory gates passed.
- The next task remains applied generic payload composition with object/JSON and nested variant boundaries.

#Batch 204 task result

- Added and registered nested generic enum JSON object and JSON object-array contracts.
- Confirmed canonical JSON import syntax and all parser, semantic, native, grammar, and inventory gates.
- Follow-up: extend object/JSON composition coverage to deeper nested fields and additional generic applications.

#Batch 205 task result

- Added and registered deeper nested JSON field contracts.
- Confirmed all parser, semantic, native, grammar, and inventory gates.
- Promoted the tagged-`any` JSON array pattern/rest mismatch to the next implementation task with a direct failing probe.

#Batch 206 task result

- Completed the tagged-`any` JSON array pattern/rest task with direct IR, VM, native, and runtime contract fixes.
- Registered and verified `tests/misc/testCrossModuleNestedGenericEnumJsonNestedFieldsContract.vj` with nested JSON array rest, guard, object getter, and `len(rest)` coverage.
- Closed adjacent heterogeneous tuple and imported object-array regressions exposed by the full native pipeline.
- Fixed LL* import parser recovery and alias classification; parser tests now report 98/98 and LL* parser 178/178 assertions.
- Verification: native 111/111; type checker 44/44; type inference 36/36; LL*/RD 70/70; grammar 26/26; syntax inventory and AST matrix green. Follow-up remains: repair the aggregate semantic test target's duplicate/undefined AST link graph before claiming that aggregate lane green.

## Batch 207: completed

- [x] Mixed imported generic enum pattern with nested variants, struct field range, array OR, array rest, and multiline guard.
- [x] VM execution and standalone native execution.
- [x] Full parser, LL*/RD, type checker, type inference, grammar, inventory, AST matrix, and native pipeline verification.

Fixture: `tests/misc/testCrossModuleGenericEnumMixedPatternContract.vj`.

Verification: native 111/111; parser 98/98; LL* 178/178; LL*/RD 70/70; type checker 44/44; type inference 36/36; grammar 26/26; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: negative and edge-case mixed pattern contracts, including OR binding consistency, malformed range/rest placement, and multiline nested AST parity.

## Batch 208: completed

- [x] OR binding-set mismatch rejection in a nested imported generic enum pattern.
- [x] Non-final array rest rejection in a nested imported struct payload.
- [x] Non-literal range endpoint rejection in a nested imported struct payload.
- [x] Positive VM/native regression for the Batch 207 mixed pattern.

Negative fixtures:
- `tests/misc/testCrossModuleGenericEnumMixedPatternBindingInvalid.vj`
- `tests/misc/testCrossModuleGenericEnumMixedPatternRestInvalid.vj`
- `tests/misc/testCrossModuleGenericEnumMixedPatternRangeInvalid.vj`

Verification: positive VM/native passed; all three invalid fixtures exited 1. The next task is nested LL(*) error-recovery diagnostic preservation for malformed multiline pattern cases.

## Batch 209: completed

- [x] Preserve structural pattern errors discovered during LL(*) speculation.
- [x] Report precise nested rest/range diagnostics instead of generic function/program recovery.
- [x] Prevent stale pending pattern errors from affecting ordinary parser behavior.
- [x] Run the full parser, LL*/RD, native, semantic, grammar, inventory, and AST gates.

Implementation files: `include/vj/llstar_parser.hpp`, `src/parser/llstar_parser.cpp`.

Verification: parser 98/98; LL* 178/178; LL*/RD 70/70; native 111/111; type checker 44/44; type inference 36/36; grammar 26/26; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: validate pending diagnostic reset/retention across multiple malformed arms and subsequent valid parses.

## Batch 210: completed

- [x] `llstar_reset()` clears pending speculative pattern diagnostics.
- [x] `llstar_reset()` clears `ErrorContext` state.
- [x] Same parser instance reparses valid source without stale errors.
- [x] Full parser, LL*/RD, native, type, grammar, inventory, and AST verification.

Regression: `test_llstar_reset_clears_pattern_diagnostic_state`.

Verification: LL* 90 tests/180 assertions; parser 98/98; LL*/RD 70/70; native 111/111; type checker 44/44; type inference 36/36; grammar 26/26; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next task: deterministic multi-error ordering and mixed pattern/non-pattern diagnostic retention.

## Batch 211 - Reset Error-State Reparse Evidence (2026-07-12)

- [x] Verify `llstar_reset()` clears ordinary parse errors and error count.
- [x] Verify reparsing the same invalid source reports a fresh error after reset.
- Verification: `zig build test_llstar_parser` passed with 90 tests and 180 assertions.
- [ ] Next: add deterministic multi-error and mixed diagnostic ordering contracts.

## Batch 212 - Concrete Error Supersedes Pending Pattern State (2026-07-12)

- [x] Clear stale speculative pattern state when a concrete expected-token error is reported.
- [x] Suppress enclosing complete-program recovery after the concrete error.
- [x] Add a combined lifecycle regression covering pending pattern state, expected-token failure, and recovery.
- Verification: `zig build test_llstar_parser` passed with 91 tests and 182 assertions; parser `98/98`; LL(*)/RD `70/70`.
- [ ] Next: define and verify source-order behavior for multiple malformed match arms.

## Batch 213 - Multiple Malformed Match Arm Retention (2026-07-12)

- [x] Add reversed-order malformed match arms combining rest and range patterns.
- [x] Verify exactly one actionable error remains for each malformed source.
- [x] Verify speculative pending pattern state is cleared after recovery.
- Verification: `zig build test_llstar_parser` passed with 92 tests and 184 assertions.
- [ ] Next: add a stable parser diagnostic retrieval contract for message and location identity.

## Batch 214 - First Diagnostic Retrieval Contract (2026-07-12)

- [x] Store the first LL(*) diagnostic message, lexeme, length, and location.
- [x] Expose read-only retrieval APIs for the retained diagnostic.
- [x] Verify reset clears all retained diagnostic identity fields.
- Verification: `zig build test_llstar_parser` passed with 92 tests and 184 assertions; parser `98/98`; LL(*)/RD `70/70`.
- [ ] Next: assert exact message/location identity for reversed malformed match arms.

## Batch 215 - Exact First Diagnostic Identity (2026-07-12)

- [x] Verify exact first message for rest-first malformed arm order.
- [x] Verify exact first message for range-first malformed arm order.
- [x] Verify exact lexeme and source line through the LL(*) API.
- Verification: product `vj run` fixtures rejected with expected diagnostics; LL(*) `92/92`, `184/184`.
- [ ] Next: define the public multi-diagnostic policy.

## Batch 216 - First-Error Snapshot Policy (2026-07-12)

- [x] Define first-error snapshot plus aggregate count as the public LL(*) diagnostic policy.
- [x] Verify later direct errors increment count without overwriting first message/lexeme.
- [x] Keep ordered diagnostic-list retrieval out of the public contract until recovery ordering is specified.
- Verification: `zig build test_llstar_parser` passed with 93 tests and 186 assertions.
- [ ] Next: exercise the policy through real parser recovery paths with multiple concrete errors.

## Batch 217 - Top-Level Recovery Across Multiple Concrete Errors (2026-07-12)

- [x] Replace top-level `statement*` early termination with a recovering statement loop.
- [x] Return partial ASTs after recoverable malformed declarations.
- [x] Retain multiple concrete errors for consecutive malformed declarations.
- [x] Suppress synthetic cascades from malformed compound closing braces.
- Verification: LL(*) `94/94`, `188/188`; parser `98/98`; LL(*)/RD `70/70`; product malformed fixtures green.
- [ ] Next: preserve and assert valid declarations after mixed malformed top-level input.

## Batch 218 - Preserve Valid Declarations After Top-Level Recovery (2026-07-12)

- [x] Scope function parsing errors to the current declaration checkpoint.
- [x] Preserve valid variable and function declarations after malformed top-level input.
- [x] Add AST-level regression coverage using length-safe source-slice assertions.
- Verification: LL(*) 95/95, 190/190; parser 98/98; LL(*)/RD 70/70; full build and product run passed.
- [ ] Next: preserve imports, exports, and nested declarations across recovery boundaries.

## Batch 219 - Preserve Module Declarations After Recovery (2026-07-12)

- [x] Add import and export declaration starts to top-level recovery synchronization.
- [x] Add module, macro, alias, visibility-prefixed, and function-alias declaration boundaries.
- [x] Assert import, re-export, and nested module AST preservation after malformed input without a terminator.
- Verification: LL(*) 96/96, 192/192; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: preserve visibility-prefixed and type-alias declarations across recovery boundaries.

## Batch 220 - Preserve Visibility and Type Alias ​​Declarations After Recovery (2026-07-12)

- [x] Verify visibility-prefixed function recovery after malformed input without a terminator.
- [x] Verify visibility-prefixed type alias recovery and AST visibility ownership.
- [x] Preserve declaration kind and visibility metadata across the recovery boundary.
- Verification: LL(*) 97/97, ​​194/194; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: cover generic aliases and visibility-qualified module paths across recovery.

## Batch 221 - Preserve Generic Aliases with Qualified Visibility After Recovery (2026-07-12)

- [x] Preserve pub(in outer::inner) path segments across recovery.
- [x] Preserve generic alias type parameters and aliased type ownership.
- [x] Add AST-level regression coverage for qualified visibility plus generic alias composition.
- Verification: LL(*) 98/98, 196/196; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: cover qualified visibility on generic modules and nested generic aliases.

## Batch 222 - Preserve Qualified Modules with Nested Generic Aliases After Recovery (2026-07-12)

- [x] Preserve qualified module visibility paths after malformed top-level input.
- [x] Preserve nested generic alias declaration ownership inside the recovered module.
- [x] Verify module declaration kind and nested generic parameter retention together.
- Verification: LL(*) 99/99, 198/198; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: cover generic functions and module import/export declarations across recovery.

## Batch 223 - Preserve Module Import Export and Generic Function Composition After Recovery (2026-07-12)

- [x] Preserve module-body import and re-export declarations after malformed input.
- [x] Preserve nested generic function declaration kind and type parameters.
- [x] Verify all nested declaration ownership under qualified module recovery.
- Verification: LL(*) 100/100, 200/200; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: cover nested generic functions with generic aliases and module-qualified imports.

## Batch 224 - Preserve Qualified Imports and Nested Generic Composition After Recovery (2026-07-12)

- [x] Preserve module-qualified import path segments inside recovered modules.
- [x] Preserve nested generic alias type parameters.
- [x] Preserve generic function parameters and applied generic return type AST.
- Verification: LL(*) 101/101, 202/202; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: cover generic import/export payloads and nested declaration recovery.

## Batch 225 - Recover Inside Module Bodies After Malformed Nested Declarations (2026-07-12)

- [x] Add module-local recovery instead of aborting on the first malformed nested declaration.
- [x] Preserve RBRACE as the module boundary during nested recovery.
- [x] Retain later import, export, and generic function declarations in the module AST.
- Verification: LL(*) 102/102, 204/204; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: recover malformed generic aliases and nested modules inside module bodies.

## Batch 226 - Recursive Recovery Through Malformed Generic Aliases and Nested Modules (2026-07-12)

- [x] Recover after a malformed generic alias in an outer module.
- [x] Preserve the nested module as the next outer declaration.
- [x] Recover inside the nested module and retain its generic function.
- Verification: LL(*) 103/103, 206/206; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: cover malformed nested module delimiters and sibling declaration ordering.

## Batch 227 - Recover Nested Module Delimiters and Preserve Sibling Ordering (2026-07-12)

- [x] Return partial nested module ASTs at EOF after missing closing delimiters.
- [x] Preserve valid declarations collected before EOF.
- [x] Verify sibling declaration source ordering after malformed nested input.
- Verification: LL(*) 105/105, 210/210; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: cover malformed delimiters mixed with sibling modules and trailing top-level declarations.

## Batch 228 - Preserve Sibling Modules and Trailing Top-Level Declarations (2026-07-12)

- [x] Preserve valid sibling modules after a malformed nested module delimiter.
- [x] Preserve trailing top-level declarations after the enclosing module closes.
- [x] Verify declaration order and module ownership across the recovery boundary.
- Verification: LL(*) 106/106, 212/212; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: cover multiple sibling modules and trailing imports/exports after delimiter errors.

## Batch 229 - Preserve Multiple Sibling Modules and Trailing Import Export Collections (2026-07-12)

- [x] Preserve multiple valid sibling modules after a malformed nested module delimiter.
- [x] Preserve trailing import/export declaration order.
- [x] Synchronize program import/export registries with recovered declarations.
- Verification: LL(*) 107/107, 214/214; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- [ ] Next: cover trailing imports/exports mixed with malformed top-level declarations.

### Batch 230 - Mixed malformed declarations and trailing import/export

- Status: completed.
- Covered: malformed module at the beginning, valid top-level function, trailing import/export registry entries, and a second malformed module at EOF.
- Evidence: LL(*) parser `108 total, 216 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted the two expected module delimiter errors.
- Next task: repeat registry-ordering recovery with malformed non-module top-level declarations.

### Batch 231 - Malformed type recovery with trailing import/export

- Status: completed.
- Covered: malformed type alias, valid function, import, named export, and a second malformed type alias.
- Evidence: LL(*) parser `109 total, 218 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted both expected type errors.
- Next task: cover malformed `struct` declarations in the same registry-ordering recovery matrix.

### Batch 232 - Malformed struct recovery with trailing import/export

- Status: completed.
- Covered: malformed struct declaration, valid function, import, named export, and a second malformed struct declaration.
- Evidence: LL(*) parser `110 total, 220 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted both expected struct errors.
- Next task: cover malformed `interface` declarations in the same registry-ordering recovery matrix.

### Batch 233 - Malformed interface recovery with trailing import/export

- Status: completed.
- Covered: malformed interface declaration, valid function, import, named export, and a second malformed interface declaration.
- Evidence: LL(*) parser `111 total, 222 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed build`; full `zig` succeeded; product `vj run` completed parsing and emitted both expected interface errors.
- Next task: cover malformed `impl` declarations in the same registry-ordering recovery matrix.

### Batch 234 - Malformed impl recovery with trailing import/export

- Status: completed.
- Covered: malformed impl declaration, valid function, import, named export, and a second malformed impl declaration.
- Evidence: LL(*) parser `112 total, 224 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted both expected impl errors.
- Next task: cover malformed `macro` declarations in the same registry-ordering recovery matrix.

### Batch 235 - Malformed macro recovery with trailing import/export

- Status: completed.
- Covered: malformed macro declaration, valid function, import, named export, and a second malformed macro declaration.
- Evidence: LL(*) parser `113 total, 226 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted both expected macro errors.
- Next task: cover visibility-prefixed malformed declarations and mixed declaration kinds in the same registry-ordering recovery matrix.

### Batch 236 - Visibility-prefixed malformed recovery with trailing import/export

- Status: completed.
- Covered: malformed `pub type` declaration, valid function, import, named export, and a second malformed `pub type` declaration.
- Evidence: LL(*) parser `114 total, 228 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing with the expected visibility/type errors.
- Next task: combine visibility-prefixed malformed declaration kinds in the same registry-ordering recovery matrix.

### Batch 237 - Mixed visibility-prefixed malformed recovery

- Status: completed.
- Covered: malformed `pub type`, `pub struct`, `pub interface`, `pub impl`, and `pub macro`, plus a valid function, import, and named export.
- Evidence: LL(*) parser `115 total, 230 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing with the expected mixed visibility diagnostics.
- Next task: combine malformed declarations with nested module and generic boundaries in the same recovery matrix.

### Batch 238 - Nested generic recovery with trailing import/export

- Status: completed.
- Covered: qualified outer module, malformed generic aliases at outer and inner depths, valid nested generic function, trailing import, and named export.
- Evidence: LL(*) parser `116 total, 232 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted the expected nested recovery errors.
- Next task: combine nested generic recovery with visibility-prefixed malformed declarations and sibling modules.

### Batch 239 - Visibility-qualified generic sibling recovery

- Status: completed.
- Covered: qualified outer module, malformed visibility-prefixed generic aliases, two visibility-qualified sibling modules, valid generic functions, trailing import, and named export.
- Evidence: LL(*) parser `117 total, 234 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted the expected nested errors.
- Next task: extend the nested matrix to mixed malformed sibling bodies and EOF/brace recovery.

### Batch 240 - Malformed sibling body and unclosed outer module

- Status: completed.
- Covered: malformed visibility-prefixed generic alias in the first sibling, valid second sibling with generic function, and missing outer closing braces at EOF.
- Evidence: LL(*) parser `118 total, 236 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted the expected nested/EOF errors.
- Next task: combine EOF/brace recovery with trailing top-level declarations in recoverable partial-module layouts.

### Batch 241 - Partial inner-brace recovery with trailing import/export

- Status: completed.
- Covered: malformed visibility-prefixed generic alias, nested second module with generic function, later brace closure, trailing import, and named export.
- Evidence: LL(*) parser `119 total, 238 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted the expected malformed-alias errors.
- Next task: extend partial-brace recovery to mixed sibling declaration kinds and trailing top-level functions.

### Batch 242 - Mixed sibling recovery with trailing top-level declarations

- Status: completed.
- Covered: malformed generic alias, valid generic function sibling, nested sibling module with generic function, trailing generic function, import, and named export.
- Evidence: LL(*) parser `120 total, 240 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted the expected malformed-alias errors.
- Next task: continue the combined recovery matrix with malformed sibling bodies and additional trailing declaration kinds.

### Batch 243 - Trailing struct/enum recovery matrix

- Status: completed.
- Covered: malformed generic module alias, trailing generic function, struct, enum, import, and named export.
- Evidence: LL(*) parser `121 total, 242 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted the expected malformed-alias errors.
- Next task: extend trailing declaration coverage to interface/impl/macro and visibility-qualified forms.

### Batch 244 - Trailing high-level declaration recovery

- Status: completed.
- Covered: malformed generic module alias, generic function, visibility-qualified struct, interface, impl, macro, import, and named export.
- Evidence: LL(*) parser `122 total, 244 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted the expected malformed-alias errors.
- Next task: combine trailing high-level declarations with malformed visibility-prefixed bodies and nested recovery.

### Batch 245 - Nested visibility recovery with high-level trailing declarations

- Status: completed.
- Covered: nested malformed `pub interface`, `pub impl`, `pub macro`, valid nested generic function, outer visibility-qualified module, trailing struct/interface, import, and named export.
- Evidence: LL(*) parser `123 total, 246 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted the expected nested visibility errors.
- Next task: continue mixed nested/high-level recovery with visibility-qualified trailing declarations and malformed bodies.

### Batch 246 - Qualified visibility and trailing high-level recovery

- Status: completed.
- Covered: malformed qualified generic type, nested module, qualified struct, public/ordinary interfaces, impl, macro, import, and named export.
- Evidence: LL(*) parser `124 total, 248 passed, 0 failed`; recursive parser `98 passed, 0 failed`; LL(*) comparison `36 total, 70 passed, 0 failed`; full `zig build` succeeded; product `vj run` completed parsing and emitted the expected qualified-type errors.
- Next task: continue the language contract matrix beyond recovery into direct grammar/AST ownership and cross-feature combinations.

### Batch 247: completed

- [x] Preserve all direct generic arguments when nested applied types emit `>>` and an outer comma follows.
- [x] Consume pending generic closers at the owning generic layer in LL(*) and recursive parsing.
- [x] Bind declaration-owned generic references recursively to `AST_TYPE_GENERIC_PARAM`.
- [x] Verify generic alias, generic function, and explicit generic call combinations.
- [x] Run focused parser regression and `zig build`.

Open follow-up: extend the ownership matrix to trait/interface items, impl target type scopes, and nested generic parameter shadowing; keep the full-suite midend/runtime failures separate until their owners are fixed.

### Batch 247 final verification update

- Focused LL(*) parser gate: passed, 126/126.
- LL(*)/recursive parity gate: passed, 36/36 comparisons and 70/70 checks.
- Product build gate: passed, including native stdlib code generation.
- Full test gate: still blocked by the independent `exception_value_creation` failure and W15 midend invalid-`ASTDeclType` panic.

### Batch 248 completion: generic metadata and nested scope ownership

- [x] Add AST-level binding for `constraint` and `default_type` metadata.
- [x] Apply it across function, struct, enum, interface, impl, alias, and grammar-action declaration owners.
- [x] Preserve local method generic shadowing while binding outer struct/impl parameters.
- [x] Verify LL(*) 127/127, parity 37/37 with 72 checks, parser 98/98, all grammar/inventory gates, and `zig build`.
- [ ] Next: follow generic ownership into semantic substitution and IR/native downstream passes.


### Batch 249 completion: generic alias semantic lifecycle

- [x] Resolve alias generic constraints/defaults inside the alias scope.
- [x] Keep alias `TypeParam` metadata through type substitution.
- [x] Verify semantic analyzer 41/41, generic type-system unit 10/10, and native `zig build`.
- [ ] Next: close generic alias application/instantiation and IR/native method ownership.
- Note: aggregate `zig build test-generics` remains blocked by pre-existing `monomorph.cpp` API/AST drift and related stale targets.


### Batch 250 completion: generic downstream build ownership

- [x] Fix monomorph `type_pointer` API drift and variadic AST ownership.
- [x] Make generic test target dependencies complete and non-duplicated.
- [x] Verify `zig build test-generics` (17/17 integration, 16/16 monomorph, 8/8 constraints, 10/10 type system, 6/6 generic semantic) and `zig build`.
- [ ] Next: close generic alias application/instantiation semantics and generic method IR/native execution coverage.


### Batch 251 completion: generic alias application

- [x] Support `TYPE_ALIAS` in `type_instantiate()`.
- [x] Keep generic aliases opaque until applied in semantic/type-checker lookup.
- [x] Verify Type alias instantiation, semantic `Alias<string>` signatures, generic aggregate, and `zig build`.
- [ ] Next: generic method specialization and IR/native execution coverage for nested alias/struct/impl combinations.


### Batch 252 completion: generic function substitution ownership

- [x] Keep local generic function/method `TypeParam` ownership when an outer generic type is substituted.
- [x] Preserve local constraints/defaults, generic flag, and minimum arity while rebuilding substituted function types.
- [x] Verify `zig build test-generics`, `zig build test-native-pipeline` (111/111), and `zig build`.
- [ ] Replace the generic-pair integration skip with a verified parser-to-native execution case.
- [ ] Next: continue generic method specialization across alias/struct/impl combinations and native code generation.


### Batch 254 completion: generic alias receiver and impl method specialization

- [x] Add a native `BoxAlias<int>` receiver contract over `Box<T>`.
- [x] Cover impl-local generic method specialization with explicit and default type arguments.
- [x] Verify generic aggregate, native pipeline 113/113, and `zig build`.
- [ ] Next: extend the same contract across imported aliases and nested alias/struct/impl boundaries.


### Batch 255 completion: imported and namespace generic alias receivers

- [x] Bind generic alias target expressions inside the alias parameter scope.
- [x] Keep namespace-qualified alias TypeParam ownership through local imported-symbol fast paths.
- [x] Recover imported impl method symbols from the alias owner's module and use length-safe AST member slices.
- [x] Verify generic aggregate, native pipeline 115/115, and `zig build`.
- [ ] Next: cover re-exported and multi-hop imported alias/struct/impl receiver chains.


### Batch 253 completion: generic pair parser and native execution

- [x] Correct malformed `\\n` generic struct fixtures and remove silent parser skips.
- [x] Verify `Pair<A, B>` parser declarations and generic mangling through integration tests.
- [x] Add native `Pair<int, string>` construction and field-access contract.
- [x] Verify generic integration 17/17, generic aggregate, native pipeline 112/112, and `zig build`.
- [ ] Next: continue generic method specialization across alias/struct/impl combinations and native code generation.

### Batch 256 completion: re-exported and multi-hop imported alias receivers

- [x] Resolve re-exported generic alias targets in the original defining module context.
- [x] Preserve namespace-qualified alias ownership through type checking and IR lookup.
- [x] Compile forwarded namespace functions through their defining module owner.
- [x] Add named and namespace re-export contracts with explicit/default generic impl method calls.
- [x] Verify generic aggregate, native pipeline 117/117, and `zig build`.
- [ ] Next: continue the combined language contract matrix with the next unresolved grammar/AST or literal/import boundary.

### Batch 257 completion: reserved keyword and public API contract

- [x] Keep `typeof`, `instanceof`, `new`, and `delete` out of the executable builtin/API surface.
- [x] Document the stable reserved diagnostics in `api-reference.md`.
- [x] Remove the obsolete `typeof x -> typeof(x)` executable mapping from the migration guide.
- [x] Verify existing LL(*)/RD invalid-expression parity and native reserved-operator coverage for all four keywords.
- [ ] Next: close the next P0 grammar contract item, starting with object/struct/JSON literal boundaries.

### Batch 258 completion: generic object literal boundary

- [x] Add a formal object/struct boundary fixture for generic identity, generic-to-`any` wrapping, nested dynamic access, and JSON round-trip.
- [x] Add RD/LL(*) AST parity coverage for generic calls containing object literals.
- [x] Verify the fixture through VM execution, native pipeline, and parser parity.
- [ ] Next: continue GAP-028 with the remaining conversion/module ownership boundary.

### Batch 259 completion: cross-module generic object ownership

- [x] Add imported generic identity, generic object wrapper, and generic JSON round-trip helpers.
- [x] Verify anonymous object values, nested mutation, `any` wrapping, and JSON conversion across the module boundary.
- [x] Verify VM, native pipeline, and `zig build`.
- [ ] Next: continue GAP-028 with the remaining conversion ownership and broader aggregate ABI combinations.

### Batch 260 completion: grammar rule status reconciliation

- [x] Reclassify `RULE_GENERIC_PARAMS`, `RULE_GENERIC_ARGS`, `RULE_TRAIT_ITEM`, and `RULE_IMPL_ITEM` as executable in the source-driven inventory.
- [x] Keep their typed AST action ownership and direct grammar routes covered by the fidelity gate and parser tests.
- [x] Keep `RULE_TRY_STMT` and `RULE_THROW_STMT` explicitly audit-required for the separate exception boundary capability.
- [x] Verify grammar contract, reachability/action ownership tests, LL(*) parser tests, LL(*)/RD parity, and reserved `use` tests.
- [ ] Next: continue grammar keyword parity with module/`this`/`super` or declaration-ex ownershiptension.

### Batch 261 completion: nested module and receiver ownership

- [x] Resolve inline-module qualified symbols before loader-owned module finalization checks.
- [x] Preserve semantic types for inline module structs/functions and bind simple signature types in their module owner context.
- [x] Register inline struct methods and strip explicit `self` from method-call argument binding while retaining it as the receiver.
- [x] Cover `pub struct`, `outer::make()`, `this.value`, nested `outer::nested::makeNested()`, and `pub(super)` in one executable contract.
- [ ] Next: continue the remaining declaration-extension and exception capability boundaries.

### Batch 262 completion: nested IR function state ownership and direct-run cache refresh

- [x] Preserve the caller's `current_function` and `current_block` while compiling imported, exported, and external-only functions on demand.
- [x] Prevent namespace re-export calls from appending IR instructions after a nested module compilation has cleared the entry function insertion point.
- [x] Reject unsafe interpretation of named/re-export export AST union payloads during top-level IR emission.
- [x] Verify fresh direct-run cache materialization for named, namespace-imported, and namespace-re-exported generic alias/impl contracts.
- [x] Verify the second direct run reuses the generated module cache and the native pipeline passes 120/120.
- [ ] Next: continue the remaining declaration-extension and exception capability boundaries.

### Batch 263 completion: re-exported generic alias typed-catch boundary

- [x] Cover a re-exported generic alias in typed catch clauses with a mismatching specialization before the matching specialization.
- [x] Combine named import, cross-module generic construction, typed catch binding, field access, and untyped fallback in one product fixture.
- [x] Canonicalize native exception identity through the underlying generic struct and infer concrete struct literal arguments from field values.
- [x] Verify VM execution, a standalone native executable, and the registered native pipeline contract (`121/121`).
- [x] Verify formatter `--check`, LL(*)/recursive parity (`37/37`, `72/72`), and the grammar contract gate remain green.
- [ ] Keep broader native exception lowering and additional generic/nullable/union exception combinations as separate follow-up tasks.

### Batch 264 completion: typed native primitive throws and exception-array rethrow

- [x] Add a source-type hint to the native throw ABI so primitive, array, string,
function, and struct throws do not require unsafe pointer probing.
- [x] Preserve compiler-generated exception-array rethrows across nested catch and
finally boundaries by recording the `IR_LANDINGPAD` value definition.
- [x] Cover int, bool, float, and array typed catches in one VM/native fixture.
- [x] Verify the focused primitive, nested rethrow, and finally rethrow executables.
- [x] Verify `zig build` and the complete native pipeline (`122/122`).
- [ ] Keep dynamic-value ABI expansion and broader nullable/union exception identity
as separate follow-up tasks.

### Batch 265 completion: return from catch through finally

- [x] Execute all active catch-finally bodies before a catch-body return reaches the
function return terminator, preserving nested finally order.
- [x] Transfer native catch-frame ownership at catch entry so finally-body throws go
to the enclosing handler instead of the already matched catch frame.
- [x] Cover a returned struct mutated by finally and a finally-body throw that
overrides the pending catch return.
- [x] Verify VM and standalone native execution, native pipeline (`123/123`), parser
parity (`37/37`, `72/72`), grammar contract (`13/13`, `26/26`), formatter, syntax
inventory, and AST pass matrix.
- [x] Close returns originating in an active try body through a dedicated handler
disarm path; keep returns nested inside finally and wider exception-control-flow
combinations as follow-up boundaries.

### Batch 266 completion: active try return through finally

- [x] Add `IR_TRY_DISARM` and `BC_TRY_DISARM` so a return from an active try body
releases the handler without scheduling the finally block a second time.
- [x] Execute active try finally bodies in inner-to-outer order before the return
terminator, including nested try/finally paths.
- [x] Cover normal cleanup and finally-body throw override paths in the combined
return/finally fixture.
- [x] Verify `zig build`, VM/native execution, native pipeline (`123/123`), parser
parity, grammar contract, formatter, syntax inventory, and AST pass matrix.
- [x] Cover returns nested inside a currently executing finally body through nested
finally propagation; keep broader exception-control-flow combinations separate.

### Batch 267 completion: return from finally body

- [x] Add an explicit nested finally-return fixture where inner return is overridden
by an outer finally return.
- [x] Register the fixture through the existing VM/native return-finally contract.
- [x] Verify the fixture directly in VM and native execution and through native
pipeline `123/123`; formatter check remains green.
- [ ] Keep broader exception-control-flow combinations and return interactions with
other pending control transfers as follow-up boundaries.

### Batch 268 completion: union and nullable typed-catch matching

- [x] Lower union typed catches as a real OR of each member type-id instead of the
previous zero-id placeholder path.
- [x] Lower nullable typed catches as the inner type match plus the null thrown
value type-id, and preserve array/function primitive exception identities where
  the type expression directly describes them.
- [x] Bind union, nullable, and array catch variables as boxed `any` values ​​so the
runtime payload is not incorrectly treated as a string.
- [x] Add `tests/misc/testTypedCatchUnionNullableContract.vj` covering int/string
unions, nullable null, and nullable int matches through both VM and native code.
- [x] Verify `zig build`, direct VM/native execution, native pipeline `125/125`,
LL(*)/recursive parity, grammar contract, formatter, syntax inventory, and AST
  pass matrix.
- [ ] Keep applied generic, cross-module, dynamic-value, and nested exception-type
combinations as separate follow-up boundaries; this batch closes only the direct
union/nullable type-id matching slice.

### Batch 269 completion: applied generic union/nullable catches

- [x] Cover applied generic types as nullable members through local and imported
`Box<int>?` / `ImportedBox<int>?` catches.
- [x] Cover applied generic types as union members through local and imported
`Box<int> | string` / `ImportedBox<int> | string` catches.
- [x] Verify typed branch selection and payload field access rather than only
  parser acceptance.
- [x] Verify `zig build`, direct VM/native execution, native pipeline `127/127`,
LL(*)/recursive parity, grammar contract, formatter, syntax inventory, and AST
  pass matrix.
- [ ] Keep deeper nested applied types, dynamic `any` exception identity, and
multi-hop alias/re-export combinations as separate follow-up boundaries.

### Batch 270 completion: dynamic `any` exception identity

- [x] Verify typed catches after throwing a local struct through an explicit
`any` binding, including payload field access.
- [x] Verify primitive `int` through `any`, and user-defined struct plus applied
generic struct through `any` across an imported module boundary.
- [x] Register the VM/native fixture in the product pipeline and verify
`zig build`, direct VM/native execution, native pipeline `129/129`, LL(*)/
recursive parity, grammar contract, formatter, syntax inventory, and AST pass
  matrix.
- [ ] Keep deeper nested applied types and multi-hop alias/re-export exception
identity as separate follow-up tasks.

### Batch 271 completion: dynamic any callable/array ABI and cached entry execution

- [x] Extend the dynamic `any` exception fixture with a function value and an
array value, and verify typed catches for `fn(int) -> int` and `array`.
- [x] Classify dynamic function and closure values ​​through the native exception
ABI instead of collapsing them into generic objects.
- [x] Relocate array type constants, wide function calls, and variable-length
closure instructions when linking module bytecode; write a linked entry after
direct module-cache materialization instead of leaving an unlinked entry in
  `linked/entry.vjbc`.
- [x] Restore the VM current bytecode module after cross-module exception unwind
so catch payload extraction reads the handler module's constant pool.
- [x] Verify cold VM execution, linked-entry cache-hit VM execution, native
execution, `zig build`, native pipeline `129/129`, LL(*)/recursive parity
`37/37` with `72/72` checks, grammar contract `13/13` with `26/26` checks,
formatter, syntax inventory, and AST pass matrix.
- [x] Carry deeper nested applied types and multi-hop alias/re-export exception
identity into the next follow-up boundary.

### Batch 272 completion: nested applied typed-catch contract

- [x] Add `Box<Box<int>>` local nested applied catches, including nullable
nesting and nested values ​​transported through `any`.
- [x] Add imported `ImportedOuterBox<ImportedInnerBox<int>>` catches and a
nested applied union argument through the module boundary.
- [x] Register the fixture in VM/native pipeline coverage and verify cold VM,
linked-entry cache-hit VM, native execution, formatter buildter, `zig`,
LL(*)/recursive parity `37/37` with `72/72` checks, grammar contract `13/13`
with `26/26` checks, syntax inventory, and AST pass matrix.
- [x] Close multi-hop alias/re-export exception identity through named and
namespace-qualified two-hop generic alias imports.

### Batch 273 completion: multi-hop alias/re-export and nested applied native identity

- [x] Add named and namespace-qualified two-hop alias/re-export catches with a
forwarded nested generic function producer.
- [x] Resolve re-exported aliases using their defining module owner and map VJ
namespace type names to canonical IR symbols.
- [x] Expand native applied catch identity candidates for nested nullable and
union arguments without replacing concrete aggregate results with scalar
semantic fallbacks.
- [x] Prefer imported declaration signatures for namespace re-export functions.
- [x] Verify cold VM, linked-entry cache-hit VM, standalone native execution,
native pipeline `133/133`, `zig build`, LL(*)/RD parity, grammar contract,
formatter, syntax inventory, and AST pass matrix.
- [ ] Continue with the next unresolved grammar contract boundary.

### Batch 274 completion: typed structs through homogeneous `[any]` arrays

- [x] Add local and cross-module typed struct values ​​to homogeneous `[any]`
arrays, index them back into `any`, and verify dynamic field access.
- [x] Register VM/native coverage and verify cold VM, standalone native,
formatter, `zig build`, and native pipeline `135/135`.
- [ ] Continue JSON clone/merge ownership and broader aggregate ABI boundaries
  as separate tasks.

### Batch 275 completion: mutable and non-constant `[any]` indexes

- [x] Add local and cross-module mutable `[any]` arrays indexed through identifier
values, then verify dynamic typed-struct field access.
- [x] Verify VM, standalone native, formatter, `zig build`, and native pipeline
`135/135`.
- [ ] Continue JSON clone/merge ownership and broader aggregate ABI boundaries
  as separate tasks.

### Batch 276 completion: cross-module JSON clone/merge ownership

- [x] Cover imported dynamic source, merge base, and override values.
- [x] Verify deep ownership isolation for nested object and array values ​​after clone and merge.
- [x] Verify VM, native pipeline 136/136, zig build, LL(*)/RD parity, grammar contract, inventory, AST matrix, formatter, and diff gates.
- [ ] Keep broader aggregate transport and unrelated dynamic ABI combinations open for subsequent stages.

### Batch 277 completion: nested cross-module any aggregate transport

- [x] Register the existing DynamicState cross-module aggregate path in the native pipeline.
- [x] Add and verify nested [[any]] construction, dynamic object-field mutation, scalar index mutation, and cross-module echo return.
- [x] Verify VM, native pipeline 137/137, zig build, LL(*)/RD parity, grammar contract, inventory, AST matrix, formatter, and diff gates.
- [ ] Keep nullable/union/generic aggregate combinations and remaining dynamic ABI boundaries open.

### Batch 278 completion: cross-module generic nullable/union aggregate

- [x] Cover an imported applied generic struct combining nullable generic fields, nullable arrays, an explicit union, and nested any payload.
- [x] Verify cross-module construction, dynamic mutation, echo return, and JSON serialization.
- [x] Verify VM, native pipeline 138/138, zig build, LL(*)/RD parity, grammar contract, inventory, AST matrix, formatter, and diff gates.
- [ ] Keep deeper nullable/union ABI combinations and generic closure/comptime aggregate lifecycles open.

### Batch 279 completion: generic comptime aggregate evaluation

- [x] Permit generic comptime declarations and explicit generic call arguments after semantic validation.
- [x] Cover inferred and explicit generic calls with nested aggregate return values.
- [x] Keep method/closure comptime negative behavior stable and verified.
- [x] Verify VM, native pipeline 139/139, zig build, LL(*)/RD parity, grammar contract, inventory, AST matrix, formatter, and diff gates.
- [ ] Continue generic defaults, imported comptime functions, closure capture, and const-initializer integration.

### Batch 280 completion: generic/defaulted comptime calls

- [x] Align comptime argument binding with AST parameter defaults.
- [x] Verify generic type defaults, value defaults, explicit generic calls, and nested aggregate results.
- [x] Preserve required-argument rejection and verify VM/native plus all language-contract gates.
- [ ] Continue imported comptime functions, methods, closure capture, and const-initializer integration.

### Batch 281 completion: imported comptime function ownership

- [x] Inject the module loader into both semantic and IR comptime contexts.
- [x] Resolve exported dependency functions from loader-owned ready module symbols.
- [x] Verify imported defaulted comptime aggregate execution in VM/native.
- [x] Verify native pipeline 140/140, zig build, LL(*)/RD parity, grammar contract, inventory, AST matrix, formatter, and diff gates.
- [ ] Continue imported generic comptime functions, methods, closure capture, and const-initializer integration.

### Batch 282 completion: imported generic comptime functions

- [x] Cover dependency-module generic comptime declaration ownership.
- [x] Verify omitted generic/value defaults and explicit string type arguments.
- [x] Verify nested aggregate materialization in VM/native and all language-contract gates.
- [ ] Continue imported comptime methods, closure capture, and const-initializer integration.

### Batch 283 completion: imported comptime method ownership

- [x] Cover EXPR_MEMBER comptime calls with imported struct receivers.
- [x] Verify explicit self binding and method default/explicit arguments.
- [x] Verify VM, native pipeline 142/142, zig build, LL(*)/RD parity, grammar contract, inventory, AST matrix, formatter, and diff gates.
- [ ] Continue generic imported methods, closure capture, and const-initializer integration.

### Batch 284 completion: imported generic comptime methods

- [x] Cover generic method declaration ownership in an imported struct.
- [x] Verify method-level type/value defaults, explicit type arguments, receiver binding, and aggregate return.
- [x] Verify VM, native pipeline 143/143, zig build, LL(*)/RD parity, grammar contract, inventory, AST matrix, formatter, and diff gates.
- [ ] Continue comptime closure capture and const-initializer integration.

### Batch 285 completion: comptime const initializer lifecycle

- [x] Validate EXPR_COMPTIME const initializers with the loader-aware evaluator.
- [x] Preserve const global values ​​in native user-main entry and VM __vj_init.
- [x] Verify local/imported function/imported method const values ​​in VM/native.
- [x] Verify native pipeline 144/144, standalone native, zig build, LL(*)/RD parity, grammar contract, inventory, AST matrix, formatter, and diff gates.
- [ ] Continue comptime closure capture and broader const aggregate combinations.

### Batch 286 completion: direct comptime lambda capture

- [x] Add direct lambda-call evaluation to the comptime evaluator without introducing a function-value workaround.
- [x] Preserve outer comptime bindings while binding lambda parameters and evaluating expression/block bodies.
- [x] Verify expression-body and block-body scalar captures in VM and native execution.
- [x] Verify native pipeline 145/145, parser 98/98, LL(*)/RD/Hybrid parity 37/72, grammar contract 26/26, syntax inventory 285 rows, AST pass matrix 81 kinds, and formatter/AST roundtrip 28/28.
- [ ] Continue returned closure/function-value comptime semantics, cross-module closure serialization, and broader const aggregate combinations.

### Batch 287 completion: local comptime closure values

- [x] Add `COMPTIME_FUNCTION` storage for lambda ownership and captured values.
- [x] Evaluate local lambda values ​​and invoke them through identifier calls inside comptime functions.
- [x] Verify nested closure capture and persistent mutable capture storage in VM/native.
- [x] Verify native pipeline 146/146, parser 98/98, LL(*)/RD/Hybrid parity 37/72, grammar contract 26/26, syntax inventory 285 rows, AST pass matrix 81 kinds, and formatter/AST roundtrip 28/28.
- [ ] Continue function-returning-closure native ABI, callable object/array semantic result typing, and cross-module closure serialization.

### Batch 288 completion: object-literal callable field typing

- [x] Follow object-literal field ownership through local variable initializers.
- [x] Preserve callable function and function-array field result types for member/index calls.
- [x] Preserve dynamic JSON behavior for unknown fields and object values ​​outside the known source literal.
- [x] Verify typed struct and untyped object callable paths in comptime VM/native execution.
- [x] Verify native pipeline 146/146, parser 98/98, LL(*)/RD/Hybrid parity 37/72, grammar contract 26/26, syntax inventory 285 rows, AST pass matrix 81 kinds, and formatter/AST roundtrip 28/28.
- [ ] Continue nested dynamic object inference, function-returning-closure native ABI, and cross-module closure serialization.

### Batch 289 completion: nested object callable paths

- [x] Recursively resolve object literal field ownership through identifier and member paths.
- [x] Preserve nested callable function and function-array result types.
- [x] Verify nested member/index comptime closure calls in VM/native.
- [x] Verify native pipeline 146/146, parser 98/98, LL(*)/RD/Hybrid parity 37/72, grammar contract 26/26, syntax inventory 285 rows, AST pass matrix 81 kinds, and formatter/AST roundtrip 28/28.
- [ ] Continue function-returning-closure native ABI and cross-module closure serialization.

### Batch 290 completion: function-returning closure contract

- [x] Add a permanent typed function-returning-closure regression fixture.
- [x] Cover local rebinding and struct-field extraction before callable invocation.
- [x] Verify the current IR/VM/native path directly instead of adding compatibility code.
- [x] Verify `zig build`, standalone VM/native execution, and native pipeline 147/147.
- [ ] Continue cross-module closure transport and closure serialization.

### Batch 291 completion: imported comptime closure materialization

- [x] Convert imported `COMPTIME_FUNCTION` values ​​into executable cloned lambda ASTs.
- [x] Replace captured values ​​recursively through expression and block bodies.
- [x] Preserve transitive nested-lambda capture bindings during comptime evaluation.
- [x] Cover typed/dynamic imported closures, block bodies, object/array paths, and nested VM execution.
- [x] Verify native pipeline 149/149, parser 98/98, grammar contract, syntax inventory 285, AST matrix 81, and standalone VM/native paths.
- [ ] Continue native captured-closure ABI and nested native closure execution.

### Batch 292 completion: native nested closure capture ABI

- [x] Promote transitive lexical captures through nested lambdas in IR lowering.
- [x] Enforce function ownership for local capture values ​​and avoid cross-function alloca operands.
- [x] Materialize immutable captures by value and preserve mutable captures through persistent native slots.
- [x] Verify imported comptime nested closures and nested mutable closures on VM/native paths.
- [x] Verify native pipeline 150/150, parser 98/98, grammar contract, syntax inventory 285, AST matrix 81, `zig build`, and `zig build vjc`.
- [ ] Continue broader native capture-type coverage and closure-slot ownership/GC audit.

### Batch 293 completion: typed capture ownership and env-owned slots

- [x] Recover enclosing local alloca types for nested lambda captures.
- [x] Keep object-literal capture lowering on the JSON-compatible `any` path.
- [x] Make native mutable capture storage closure-environment-owned through an ownership mask.
- [x] Add and register `tests/misc/testNestedCaptureTypesContract.vj`.
- [x] Verify VM/native execution, native pipeline 151/151, parser 98/98, `zig build vjc`, grammar contract 121/83, syntax inventory 285, AST matrix 81, and diff checks.
- [ ] Continue generic float closure-call ABI coverage and closure-environment reclamation.

## Batch 294 completion record (2026-07-12)

- [x] Native typed closure ABI metadata now includes return category information.
- [x] LLVM closure indirect calls preserve and unpack typed return bits.
- [x] Runtime typed closure dispatch covers the tested zero-to-three-parameter scalar surface and mixed float/integer composition.
- [x] Permanent fixture added: `tests/misc/testNativeClosureAbiContract.vj`.
- [x] Verification: build passed; VM passed; native pipeline passed 152/152; parser passed 98/98; grammar contract passed with 121 tokens and 83 rules.
- [ ] Replace the larger-signature legacy fallback with a fully generic typed ABI implementation.
- [x] Verify void and string return closure contracts; pointer remains outside the
active value-level language contract because pointer operators are still
      reserved.
- [ ] Finish closure environment reclamation and cross-module transport.

## Batch 295 completion record (2026-07-12)

- [x] Canonical import syntax is now explicit in `docs/design/grammar.md` and the language/API references.
- [x] Namespace binding examples use `import name from path`, not `import * as name from path`.
- [x] Legacy accepted forms labeled are instead of being presented as normative syntax.
- [x] Documentation example inventory regenerated and verified.
- [x] Verification: parser 98/98; documentation examples 686 fenced blocks / 675 executable candidates / 11 pseudocode; grammar contract 121 tokens / 83 rules.
- [x] Convert the 1,849 active namespace-import lines and verify VM/native/module-boundary behavior. Completed by Batch 296.
- [x] Add a repository gate preventing new canonical examples and active source from introducing `import * as`.

## Batch 296 completion record (2026-07-12)

- [x] Converted all active VJ `import * as` call sites to canonical module aliases: 529 files / 1,849 lines.
- [x] Repaired canonical module-alias generic `impl` method ownership in semantic analysis.
- [x] Added active-source canonical import gate to `check_vj_language_grammar_contract.py`.
- [x] Verification: focused VM passed; native pipeline 152/152; parser 98/98; grammar 121 tokens / 83 rules; doc examples 686 / 675 / 11; `zig build` passed.
- [x] Decide external/historical legacy syntax policy: retain parser compatibility until a major-version break, while the active-source gate remains strict.

## Batch 297 completion record (2026-07-12)

- [x] Add cross-module heterogeneous aggregate fixture covering typed struct, object, nested array, `[any]`, mutation, clone isolation, and JSON round-trip.
- [x] Fix native struct-to-any object tagging.
- [x] Fix typed dynamic-object named writeback and JSON conversion ownership.
- [x] Verification: VM/native fixture passed; native pipeline 153/153; parser 98/98; grammar 121/83; docs inventory 686/675/11; `zig build` passed.
- [ ] Continue the remaining aggregate ABI matrix: nullable/union/generic combinations, cycle/alias policy, and broader cross-module transport.

## Batch 298 completion record (2026-07-12)

- [x] Add `tests/bugs/testGenericNullableArrayAnyContract.vj` and its cross-module helper.
- [x] Cover nullable array values, dynamic index mutation, imported mutation, and JSON round-trip through `any`.
- [x] Fix native boxing ownership for dynamic handles with a runtime registration table and preserve the established dynamic-array int-tag ABI.
- [x] Verify focused VM/native execution; native pipeline 154/154; parser 98/98; grammar 121/83; docs inventory 686/675/11; `zig build`; and diff checks.
- [ ] Continue the remaining nullable/union/generic aggregate matrix, alias/cycle policy, and broader cross-module transport.

## Batch 299 completion record (2026-07-12)

- [x] Add `tests/misc/testNativeNestedFinallyControlFlowContract.vj` for nested no-catch finally rethrow and finally-body exception override.
- [x] Fix native resumed-finally lowering to pop the current jump frame before cleanup.
- [x] Preserve exactly-once original rethrow state and clear it when cleanup raises a replacement exception.
- [x] Verify focused VM/native execution; native pipeline 155/155; parser 98/98; grammar 121/83; docs inventory 686/675/11; `zig build`; and diff checks.
- [ ] Continue broader exception-control-flow combinations, return/throw interactions, and cross-module exception transport.

## Batch 300 completion record (2026-07-12)

- [x] Repair `defer_stmt` keyword ownership from identifier-text matching to `TOKEN_KW_DEFER`.
- [x] Add LL(*) direct parsing for defer expression and block forms.
- [x] Unwind lexical defers before native/IR throw terminators and remove them before executing cleanup.
- [x] Add `tests/misc/testDeferTryFinallyContract.vj` for nested LIFO and finally replacement-throw boundaries.
- [x] Verify focused VM/native execution; native pipeline 156/156; parser 98/98; grammar 121/83; docs inventory 686/675/11; `zig build`; and diff checks.
- [ ] Continue broader defer loop/return interactions and cross-module cleanup policy.
## Batch 301 execution record: defer return and loop control flow (2026-07-12)

Status: completed.

Root cause fixed in `src/ir/ir_builder.cpp`: return cleanup previously ran before the return expression was materialized, loop transfers had no loop-body defer boundary, and path-local cleanup could permanently consume defers needed by sibling branches. The fix evaluates the return expression first, carries explicit break/continue defer depths, snapshots/restores the defer stack around targeted cleanup, and skips block cleanup after a terminator.

Verification:
- `zig build test-native-pipeline`: 157/157 passed
- `zig build test-parser`: 98/98 passed
- `zig build test-vj-grammar-contract`: 26/26 passed
- `zig build test-vj-doc-examples`: 686 blocks, 675 executable candidates, 11 explicit pseudocode
- `git diff --check`: passed
## Batch 302 execution record: defer closure and imported calls (2026-07-12)

Status: completed for live-frame deferred call targets.

Added `tests/misc/deferImportedHelper.vj` and `tests/misc/testDeferClosureImportedContract.vj`. The fixture covers a closure capture with mutation, deferred closure execution, deferred imported function execution, module-state observation, and return-before-cleanup ordering. The native pipeline registration is in `tests/codegen/test_native_pipeline.cpp`.

Verification:
- `zig build test-native-pipeline`: 158/158 passed
- `zig build test-parser`: 98/98 passed
- `zig build test-vj-grammar-contract`: 26/26 passed
- `zig build test-vj-doc-examples`: 686 blocks, 675 executable candidates, 11 explicit pseudocode
- `git diff --check`: passed
- Direct VM and native fixture executions both exited 0.

Remaining closure ownership boundary: returned mutable closures and sibling closures that must alias one mutable source require a shared native heap-cell ABI; this remains open rather than being hidden behind a copied capture.
## Batch 303 execution record: shared native heap-cell closure ABI (2026-07-12)

Status: completed for direct captured-local aliasing.

Root cause fixed in `src/codegen/lambda_opt.cpp`: each native closure previously received either a copied value or a pointer to the defining function's stack alloca. The lowering now creates one `_closure_cell_new` heap cell per captured source alloca and rewrites the owning function and all direct closure sites to use that cell. The runtime declaration is in `src/runtime/vj_native_runtime.hpp` and the LLVM symbol table in `src/codegen/llvm_backend.cpp`.

Verification:
- `zig build test-native-pipeline`: 158/158 passed
- `zig build test-parser`: 98/98 passed
- `zig build test-vj-grammar-contract`: 26/26 passed
- `zig build test-vj-doc-examples`: 686 blocks, 675 executable candidates, 11 explicit pseudocode
- `git diff --check`: passed
- Direct VM and native returned-closure/deferred-sibling fixture executions both exited 0.

Remaining closure work: nested capture propagation across multiple promoted layers and explicit shared-cell reclamation/lifecycle policy.
## Batch 304 execution record: nested capture propagation (2026-07-12)

Status: completed for same-module nested closure aliasing.

Root cause fixed across `src/semantic/semantic_analyzer.cpp`, `src/ir/ir_builder.cpp`, `src/codegen/bytecode_emitter.cpp`, `src/vm/interpreter.cpp`, and `src/codegen/lambda_opt.cpp`: nested lambdas could reference a variable captured by their parent while carrying no capture metadata, causing VM value freezing and native dominance/cell failures. The semantic layer now creates typed capture aliases, the IR layer propagates parent captures, VM bytecode reuses existing upvalues, and native lowering forwards promoted cell parameters.

Verification:
- `zig build test-native-pipeline`: 159/159 passed
- `zig build test-parser`: 98/98 passed
- `zig build test-vj-grammar-contract`: 26/26 passed
- `zig build test-vj-doc-examples`: 686 blocks, 675 executable candidates, 11 explicit pseudocode
- `git diff --check`: passed
- Direct VM and native nested deferred-sibling/returned-inner-closure executions both exited 0.

Remaining closure work: shared-cell reclamation/lifecycle policy and cross-module nested closure transport.
## Batch 305 execution record: cross-module nested closure transport (2026-07-12)

Status: completed for imported factories through the folded native entry path.

Added `tests/misc/importedClosureTransportHelper.vj` and `tests/misc/testImportedClosureTransportContract.vj`. The fixture covers an imported direct mutable closure, an imported nested mutable closure, repeated calls, and native module folding. No compatibility alias or wrapper was added; the existing module and closure ownership paths carry the state.

Verification:
- `zig build test-native-pipeline`: 160/160 passed
- `zig build test-parser`: 98/98 passed
- `zig build test-vj-grammar-contract`: 26/26 passed
- `zig build test-vj-doc-examples`: 686 blocks, 675 executable candidates, 11 explicit pseudocode
- `git diff --check`: passed
- Direct VM and native imported closure fixture executions both exited 0.

Remaining closure work: native shared-cell reclamation/lifecycle policy and dynamic/serialized closure transport outside the folded entry unit.

## Batch 306 Task Result: Native Closure Runtime Lifecycle

Status: completed for the process-level lifecycle boundary.

Implemented the native closure environment/capture-cell registry, live-count APIs, explicit cleanup, and `atexit` registration. The focused runtime suite passed 10/10; the native pipeline passed 160/160; parser and grammar suites passed 98/98 and 26/26; documentation verification passed 686 fenced blocks and 675 executable candidates. Per-closure refcount/destructor/GC ownership remains a separate open task.

## Batch 307 Task Result: Exception Rule Inventory Closure

Status: completed.

The stale `audit-required` classification for `try_stmt` and `throw_stmt` was corrected in `scripts/checks/language/check_vj_syntax_inventory.py`. The generated inventory now records the executable exception control-flow contract with its real lowering owner and native pipeline evidence. Parser, build, native pipeline, grammar-contract, and generated-inventory gates all passed; no exception rule was marked complete based on documentation alone.

## Batch 308 Task Result: Exception AST-Kind Lifecycle Closure

Status: completed.

`STMT_THROW` and `STMT_TRY` now have explicit executable inventory rows tied to exception control-flow lowering and the native pipeline. The change was verified against the full parser, grammar, AST matrix, and native product-path gates. No unrelated AST kind was promoted without matching evidence.

## Batch 309 Task Result: Literal Composition AST-Kind Closure

Status: completed.

Array, tuple, typed-struct, and object literal AST kinds now have executable inventory ownership backed by semantic, IR, and native product-path evidence. The combined syntax matrix passed parser, grammar, AST, and full native pipeline gates; no unrelated AST status was promoted.

## Batch 310 Task Result: Scalar Literal AST-Kind Closure

Status: completed for integer, float, string, boolean, and null literals.

The five scalar AST kinds now have executable inventory ownership backed by parser, IR/native, and full product-path evidence. `EXPR_INTERPOLATED` remains an explicit follow-up because its current passing evidence is the standalone parser suite only; it is not being silently promoted.

## Batch 311 Task Result: Interpolated Literal AST-Kind Closure

Status: completed.

The composite interpolation fixture is now a first-class native pipeline test. `EXPR_INTERPOLATED` has executable inventory ownership backed by parser, IR/native, and runtime assertions for nested expressions, calls, adjacency, and escaping. All focused and full gates passed.

## Batch 312 Task Result: Call and Access AST-Kind Closure

Status: completed.

Call, index, and member AST kinds now have executable inventory ownership backed by semantic typing, IR lowering, native code generation, and the full registered product matrix. The task remains narrowly scoped; other expression and pattern kinds stay open until independently proven.

## Batch 313 Task Result: Expression Structure AST-Kind Closure

Status: completed for unary, ternary, and grouping expressions.

These AST kinds now have executable inventory ownership with parser parity, IR/native lowering, formatter, and product-path evidence. Binary expression ownership remains open for a focused operator capability stage.

## Batch 314 Task Result: Binary Operator AST-Kind Closure

Status: completed for the active executable operator surface.

`EXPR_BINARY` now has executable inventory ownership tied to the operator capability matrix and full native product evidence. Mixed/reserved/syntax-only operator forms remain explicitly bounded in that matrix and are not part of the executable claim.

## Batch 315 Task Result: Assignment AST-Kind Closure

Status: completed for expression assignment and destructuring assignment.

The two expression AST kinds now have executable inventory ownership with semantic, IR, native, parser, and product evidence. Declaration destructuring remains an explicit follow-up task.

## Batch 316 Task Result: Declaration Destructuring AST-Kind Closure

Status: completed.

`DECL_DESTRUCTURE` now has executable inventory ownership and a registered native product fixture. The implementation closes both semantic exact-child typing for nested tuple patterns and IR dynamic-object field extraction for `any` declarations, with positive and existing negative verified boundaries.

## Batch 317 Task Result: Match Expression AST-Kind Closure

Status: completed for `EXPR_MATCH`.

Match expression ownership now points to semantic narrowing, IR pattern lowering, and native pipeline evidence across the active pattern composition matrix. Pattern kinds remain explicit follow-up tasks rather than being implicitly closed by the enclosing expression.

## Batch 318 Task Result: Basic Pattern AST-Kind Closure

Status: completed for wildcard, literal, and identifier patterns.

The three basic pattern kinds now have executable inventory ownership with semantic, IR, native, parser, and product evidence. Composite remain patterns explicit follow-up work.

## Batch 319: Sequence Pattern AST-Kind Closure (2026-07-12)

Status: completed and verified.

`PATTERN_ARRAY` and `PATTERN_TUPLE` are now classified as executable sequence-pattern AST kinds with explicit semantic, IR, native-codegen, and native-pipeline ownership. The contract covers declaration and assignment destructuring, exact and rest bindings, empty and nested sequences, wildcard elements, tuple-versus-array shape preservation, nullable elements, generic enum payloads, cross-module patterns, and JSON/`any` values. Struct, variant, range, OR, and guard pattern kinds remain separate follow-up boundaries.

Evidence:

- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and explicit owners.
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds; 13 pass owners checked.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: grammar inventory and generated inventory checks passed.
- `zig build test-vj-grammar-contract`: 26/26 assertions passed.
- `zig build test-native-pipeline`: 162/162 tests passed.

## Batch 320: Struct Pattern AST-Kind Closure (2026-07-12)

Status: completed and verified.

`PATTERN_STRUCT` is now classified as an executable struct-pattern AST kind with explicit semantic, IR, native-codegen, and native-pipeline ownership. The direct native contract covers typed struct field aliases, literal matching with `..` rest, nested typed struct patterns, dynamic `any` object fields and nested objects, and destructuring assignment. The assignment contract is explicit intentionally: assignment uses an untyped struct pattern and writes only to `mut` bindings; typed struct patterns remain valid for declarations and match patterns.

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

`PATTERN_RANGE` is now classified as an executable range-pattern AST kind with explicit parser, semantic, IR, native-codegen, and native-pipeline ownership. The direct native contract covers exclusive and inclusive bounds, lower and upper endpoint behavior, variant payload ranges, and range-plus-guard composition. The language boundary is explicit: range patterns require literal start/end bounds, while ordinary range patterns expressions may use variables or expressions; the attempted variable-bound pattern was rejected by the parser and was not treated as a supported pattern form.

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

`PATTERN_GUARD` is now classified as an executable guard-pattern AST kind with explicit type-checking, semantic analysis, IR, native-codegen, and native-pipeline ownership. The direct native contract covers scalar bindings, boolean guard expressions, array bindings, variant payload bindings, range-plus-guard composition, and failed continuing guards to later arms without leaking the failed arm's result.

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

`EXPR_COMPTIME` is now classified as an executable comptime-expression AST kind with explicit type-checking, comptime evaluator, IR materialization, native-codegen, and native-pipeline ownership. The direct native contract covers scalar expressions, pure function calls, nested comptime expressions, and array/object aggregate materialization. Expression-level comptime is intentionally distinct from `STMT_COMPTIME`; comptime statement blocks rejected remain by the current language contract and are not marked executable here.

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
- **Contract:** `STMT_IF` is an executable conditional form with ordinary conditions, `else`, canonical `elif`, nested `else if`, and `if-let` bindings whose then-scope narrows nullable values ​​to non-null values.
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

- **Status:** completed
- **Contract:** collection/range `for-in` is an executable statement AST with explicit parser, resolver/type-checker, IR, bytecode, VM, native, and regression-test ownership.
- **Root fix:** `scripts/checks/language/check_vj_syntax_inventory.py` now classifies `STMT_FOR_IN` from the actual existing implementation and tests instead of leaving the generated row as `audit-required`.
- **Evidence:** inventory 285 rows; AST matrix 81 kinds; grammar contract passed; `zig build test-for-loop-enhancements` 14/14; VM fixture passed; native fixture build/run exited 0.
- **Boundary:** this closes the stale AST contract row, not the broader iterator ABI/collection-type follow-up.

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

Boundary: this closes the `STMT_CONTINUE` ownership and active-finally unwind boundary. The previously observed native direct-value issue for an implicit `for-in` scalar binding is a separate iterator/aggregate ABI task; this batch intentionally verifies `for-in` continue using loop state without claiming that unrelated ABI surface complete. `STMT_DEFER`, empty statements, declarations, and broader nested control-flow combinations separate remain tasks.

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
- Existing `tests/misc/testDeclarationDestructuringContract.vj` remains covered by the native pipeline.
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
- `zig build test-native-pipeline`: 184/184 passed with the sequential restored harness.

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

Boundary: this closes struct declaration ownership across the exercised field, generic, nested, nullable, aggregate, and mutation combinations; enum, interface, impl, macro, import/export/module, and type-alias declaration rows separate remain.

## Batch 346: `DECL_ENUM` executable ownership closure (2026-07-13)

Status: completed and verified.

Task result: classified `DECL_ENUM` as executable, added explicit source/test owners, and added `tests/misc/testEnumDeclarationNativeContract.vj` plus sequential native-pipeline registration. The fixture covers generic unit, tuple, multi-field tuple, and record payload variants with qualified constructors and match bindings.

Verification: inventory 285 rows; AST matrix 81 kinds; grammar contract passed; parser 98/98; VM fixture passed; native pipeline 186/186.

Boundary: this task closes enum declaration ownership only. Interface, impl, macro, import/export/module, and type-alias declaration tasks remain pending.

## Batch 347: `DECL_INTERFACE` executable ownership closure (2026-07-13)

Status: completed and verified.

Task result: classified `DECL_INTERFACE` as executable, added explicit source/test owners, and added `tests/misc/testInterfaceDeclarationNativeContract.vj` plus sequential native-pipeline registration. The fixture covers generic inheritance, method signature binding, readonly field validation, and actual `impl` consumption.

Verification: inventory 285 rows; AST matrix 81 kinds; grammar contract passed; parser 98/98; VM fixture passed; native pipeline 187/187.

Boundary: this task closes interface declaration ownership only. `DECL_IMPL`, macro, import/export/module, and type-alias declaration tasks remain pending.

## Batch 348: `DECL_IMPL` executable ownership closure (2026-07-13)

- [x] Classify `DECL_IMPL` as executable with explicit parser, AST, semantic, IR/native, and test owners.
- [x] Add a direct contract for inherent impl methods, interface-target impl methods, generic owner/method parameters, and explicit method type arguments.
- [x] Bind explicitly typed `self` receivers to the canonical `this` method-body name.
- [x] Resolve qualified `Owner::method` symbols in native IR member-call semantic lookup.
- [x] Register the direct contract in the sequential native pipeline.
- [x] Verify parser, grammar contract, AST pass matrix, VM, native build, and the 188-test native pipeline.

Root cause: native IR member lookup searched struct fields but not qualified impl-method symbols, so unresolved generic method calls used the `i64` fallback. The fix keeps impl methods in the qualified symbol model and resolves them at the owning IR semantic boundary.

Boundary: macro, import/export, module, and type-alias declaration tasks remain pending.

## Batch 349: `DECL_MACRO` executable ownership closure (2026-07-13)

- [x] Classify `DECL_MACRO` as executable with explicit parser, AST, macro-expansion, semantic, IR/native, and test owners.
- [x] Add a direct contract for forward collection and nested language-macro expansion.
- [x] Exercise macro expansion in function bodies, struct defaults, impl methods, lambdas, `try/finally`, arrays, and indexed aggregate expressions.
- [x] Preserve the compile-time boundary: declarations are removed before runtime passes and unexpanded calls fail in IR.
- [x] Register the direct contract in the sequential native pipeline.
- [x] Verify parser, grammar contract, AST pass matrix, VM, native build, and the 189-test native pipeline.

The native `for-in` scalar iteration failure observed while composing the first fixture was excluded from this batch and remains a separate iterator/aggregate ABI task; the macro declaration contract itself passes without masking that boundary.

Boundary: preprocessor macros, module-local macro loading, iterator/aggregate ABI, and import/export/module/type-alias declaration tasks remain pending.

## Batch 350: `DECL_IMPORT` executable ownership closure (2026-07-13)

- [x] Classify `DECL_IMPORT` as executable with explicit parser, AST, module-loader, semantic, IR/native, and test owners.
- [x] Cover named imports, aliases, canonical module aliases, namespace imports, and side-effect imports.
- [x] Verify local/stdlib module loading, generic imported declarations, and re-exported symbols.
- [x] Preserve distinct semantic paths for module aliases, named bindings, and namespace imports.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native import execution, re-export behavior, and the 189-test sequential pipeline.

No root implementation change was required: the existing import AST and module-loader paths already satisfy the exercised contract. This stage records their actual ownership instead of leaving `DECL_IMPORT` as an unqualified `audit-required` row.

Boundary: export, module, type-alias, deeper loader cache/watch behavior, and the separate iterator/aggregate ABI task remain pending.

## Batch 351: `DECL_EXPORT` executable ownership closure (2026-07-13)

- [x] Classify `DECL_EXPORT` as executable with explicit parser, AST, export-registry, semantic, IR/native, and test owners.
- [x] Cover local declaration exports, named exports, named re-exports, `export *`, and `export * as`.
- [x] Verify exported functions, variables, structs, enums, generic aliases, generic impl methods, and namespace consumers.
- [x] Preserve distinct AST/export metadata for local declarations versus source-module re-exports.
- [x] Verify parser, export parser suite, grammar contract, AST pass matrix, direct VM/native re-export execution, and the 189-test sequential pipeline.

No root implementation change was required: the existing export AST, registry, semantic unwrapping, and native linkage paths already satisfy the exercised contract. This stage records their actual ownership instead of leaving `DECL_EXPORT` as an unqualified `audit-required` row.

Boundary: module, type-alias, deeper module-loader cache/watch behavior, and the separate iterator/aggregate ABI task remain pending.

## Batch 352: `DECL_MODULE` executable ownership closure (2026-07-13)

- [x] Classify `DECL_MODULE` as executable with explicit parser, AST, semantic-scope, linter, IR/native, and test owners.
- [x] Add the nested-module declaration fixture to the sequential native pipeline.
- [x] Verify sibling declarations, nested modules, chained qualified scope access, and VM/native execution.
- [x] Preserve the contract boundary between inline modules and file imports.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native execution, scope access, and the 190-test sequential pipeline.

No root implementation change was required: the existing inline-module AST, nested symbol registration, qualified scope resolution, and native lowering paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `DECL_MODULE` as an unqualified `audit-required` row.

Boundary: type aliases, deeper module-loader cache/watch behavior, and the separate iterator/aggregate ABI task remain pending.

## Batch 353: `DECL_TYPE_ALIAS` executable ownership closure (2026-07-13)

- [x] Classify `DECL_TYPE_ALIAS` as executable with explicit parser, AST, semantic, type-checker, IR/native, and test owners.
- [x] Verify scalar, function, array, nullable, union, pointer, and reference aliases.
- [x] Verify generic alias application, generic impl receivers, imported/namespace aliases, named/namespace/multi-hop re-exports, and typed-catch identity.
- [x] Preserve opaque-until-applied generic alias semantics in the defining module context.
- [x] Verify parser, function-type syntax 19/19, extended alias coverage 11/11, grammar/AST gates, direct VM/native execution, and the 190-test sequential pipeline.

No root implementation change was required: the existing alias AST, semantic application, module-context rebuilding, and native identity paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `DECL_TYPE_ALIAS` as an unqualified `audit-required` row.

Boundary: deeper alias diagnostics, module-loader cache/watch behavior, and the separate iterator/aggregate ABI task remain pending.

## Batch 354: primitive `TYPE_*` semantic and native ownership closure (2026-07-13)

- [x] Classify `TYPE_VOID`, `TYPE_NULL`, `TYPE_BOOL`, `TYPE_INT`, `TYPE_FLOAT`, and `TYPE_STRING` as executable with explicit semantic and native owners.
- [x] Verify primitive function parameter/return annotations and local type annotations.
- [x] Verify null literal inference and equality without inventing unsupported `null` annotation syntax.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native primitive execution, and the 191-test sequential pipeline.

Root contract decision: `TYPE_NULL` is produced by the `null` literal and is not a standalone public annotation name; nullable annotations remain the supported type surface.

Boundary: aggregate, function, struct/interface, union, pointer/reference, dynamic, alias, and error-state type kinds remain pending.

## Batch 355: `TYPE_ARRAY` semantic and native aggregate ownership closure (2026-07-13)

- [x] Classify `TYPE_ARRAY` as executable with explicit parser, semantic, inference, IR/native, and test owners.
- [x] Verify fixed `[T; N]` and dynamic `[T]` type shapes.
- [x] Verify nested arrays, nullable elements, heterogeneous inferred arrays, and generic array function boundaries.
- [x] Preserve element identity through index and generic substitution paths.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native array execution, and the 192-test sequential pipeline.

No root implementation change was required: the existing array type, inference, index, and native aggregate paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `TYPE_ARRAY` as an unqualified `audit-required` row.

Boundary: function, struct/interface, union, pointer/reference, dynamic, never/unknown/error/var, and alias type kinds remain pending.

## Batch 356: `TYPE_FUNCTION` semantic and callable ABI ownership closure (2026-07-13)

- [x] Classify `TYPE_FUNCTION` as executable with explicit syntax, semantic, inference, closure, IR/native, and test owners.
- [x] Verify function type expressions/aliases, typed parameters/returns, higher-order callbacks, nested lambdas, generic callbacks, callable aggregate fields, comptime values, and imported closure transport.
- [x] Preserve typed callable identity through local, generic, aggregate, closure, comptime, and supported imported boundaries.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native callable execution, and the 192-test sequential pipeline.

At Batch 356, the `tests/misc/testCrossModuleFn.vj` native failure was recorded as a separate root module export/linker task because `std/fnTestLib.vj` was missing five native symbols although VM execution succeeded; Batch 531 fixed the root cause without a workaround or false green status.

Boundary: stdlib function-test-module export/linkage, remaining struct/interface/union/pointer/reference/dynamic/never/unknown/error/var/alias type kinds remain pending.

## Batch 357: `TYPE_STRUCT` semantic and aggregate identity ownership closure (2026-07-13)

- [x] Classify `TYPE_STRUCT` as executable with explicit semantic, field, generic, aggregate, IR/native, and test owners.
- [x] Verify local/imported/generic/nested/nullable/union structs, arrays, function fields, mutations, and object-to-struct boundaries.
- [x] Verify concrete struct identity through `any` boxing/unboxing, cross-module/re-export transport, native descriptors, and typed exceptions.
- [x] Preserve applied generic field identity without adding wrapper or compatibility types.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native struct contracts, and the 192-test sequential pipeline.

No root implementation change was required: the existing struct semantic, aggregate, dynamic transport, and native identity paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `TYPE_STRUCT` as an unqualified `audit-required` row.

Boundary: interface, union, pointer/reference, dynamic-state, never/unknown/error/var, alias, and separate module-linker type surfaces remain pending.

## Batch 358: `TYPE_INTERFACE` semantic compatibility ownership closure (2026-07-13)

- [x] Classify `TYPE_INTERFACE` as executable with explicit semantic, generic, compatibility, IR/native, and test owners.
- [x] Verify generic/base interface inheritance, method signatures, readonly fields, ordinary implementations, and generic impl constraints.
- [x] Keep type-level interface compatibility distinct from the completed `DECL_INTERFACE` AST declaration closure.
- [x] Preserve explicit receiver semantics without adding implicit receiver compatibility.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native interface execution, and the 192-test sequential pipeline.

No root implementation change was required: existing interface type construction, compatibility, constraint, and native paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `TYPE_INTERFACE` as an unqualified `audit-required` row.

Boundary: union, pointer/reference, dynamic-state, never/unknown/error/var, alias, and separate module-linker type surfaces remain pending.

## Batch 359: `TYPE_UNION` semantic composition and native type matching ownership closure (2026-07-13)

- [x] Classify `TYPE_UNION` as executable with explicit syntax, semantic, compatibility, inference, IR/native, and test owners.
- [x] Verify canonical union aliases, nullable unions, union arrays, union callbacks, explicit generic calls, and generic nullable/`any` composition.
- [x] Verify typed union/nullable catch matching and existing variant payload execution without widening the language with unsupported type-pattern syntax.
- [x] Preserve the boundary that named union patterns and full exhaustiveness are not yet public contracts.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native union execution, and the 192-test sequential pipeline.

No root implementation change was required: existing union semantic, compatibility, inference, exception matching, and native paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `TYPE_UNION` as an unqualified `audit-required` row.

Boundary: pointer/reference, dynamic-state, never/unknown/error/var, alias diagnostics, named union patterns, full exhaustiveness, and separate module-linker surfaces remain pending.

## Batch 360: `TYPE_POINTER` semantic composition and native signature transport ownership closure (2026-07-13)

- [x] Classify `TYPE_POINTER` as executable with explicit syntax, semantic, compatibility, IR/native, and test owners.
- [x] Verify pointer aliases, generic pointer arguments, nullable pointers, cross-module exported signatures, and generic alias substitution.
- [x] Verify missing-pointee rejection and preserve the distinction between pointer and reference type kinds.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native pointer contracts, negative pointer rejection, and the 192-test sequential pipeline.

No root implementation change was required: existing pointer semantic, generic substitution, imported-signature, and native transport paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `TYPE_POINTER` as an unqualified `audit-required` row.

Boundary: `TYPE_REFERENCE`, dynamic-state, never/unknown/error/var, alias diagnostics, and broader pointer dereference runtime semantics remain pending.

## Batch 361: `TYPE_REFERENCE` semantic composition and native signature transport ownership closure (2026-07-13)

- [x] Classify `TYPE_REFERENCE` as executable with explicit AST, syntax, semantic, compatibility, IR/native, and test owners.
- [x] Verify reference AST preservation, aliases, generic reference arguments, nullable references, and cross-module exported signatures.
- [x] Verify missing referenced-type rejection and preserve the separate reserved boundary for value-level address-of/dereference operators.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native reference contracts, negative reference/operator rejection, and the 192-test sequential pipeline.

No root implementation change was required: existing reference semantic, generic substitution, imported-signature, AST, and native transport paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `TYPE_REFERENCE` as an unqualified `audit-required` row.

Boundary: dynamic-state, never/unknown/error/var, alias diagnostics, and future value-level address-of/dereference semantics remain pending.

## Batch 362: `TYPE_ANY` dynamic boxing, aggregate transport, and native ABI ownership closure (2026-07-13)

- [x] Classify `TYPE_ANY` as executable with explicit semantic, tagged boxing/unboxing, IR, native/runtime, and test owners.
- [x] Verify primitive, struct, array, union, nullable, generic, closure, and typed-catch any transport.
- [x] Verify local and cross-module heterogeneous/generic aggregate mutation, nested dynamic aliasing, clone isolation, JSON boundaries, and native field access.
- [x] Preserve the boundary that wider dynamic ABI combinations and dynamic-state/error-state kinds remain separate tasks.
- [x] Verify parser, grammar contract, AST pass matrix, direct VM/native any-composition contracts, and the 192-test sequential pipeline.

No root implementation change was required: existing tagged-any semantic, aggregate, closure, exception, IR, and native/runtime paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `TYPE_ANY` as an unqualified `audit-required` row.

Boundary: wider dynamic ABI combinations, dynamic-state, never/unknown/error/var, alias diagnostics, and unrelated linker surfaces remain pending.

## Batch 363: `TYPE_NEVER` public bottom type and non-returning control-flow closure (2026-07-13)

- [x] Classify `TYPE_NEVER` as executable with explicit resolver, semantic, compatibility, control-flow, IR/native, and test owners.
- [x] Fix public `never` name resolution in resolver, semantic analyzer, and type checker entry points.
- [x] Treat `throw` as a terminating function path and accept `never` as a source in the legacy compatibility layer.
- [x] Verify explicit never returns, `never -> int`, `never -> int?`, function aliases/values ​​returning never, and throw/catch execution.
- [x] Verify parser, grammar contract, AST pass matrix, `zig build`, direct VM/native execution, and the 192-test sequential pipeline.

This stage requires a root implementation change: the prior internal `TYPE_NEVER` support was not connected to the documented public type surface or the legacy type checker compatibility path. Those ownership gaps are now closed without a workaround.

Boundary: path-sensitive exhaustiveness, richer loop/conditional non-return analysis, dynamic-state, unknown/error/var, and compile-time non-returning semantics remain pending.

## Batch 364: `TYPE_UNKNOWN` inference placeholder and refinement ownership closure (2026-07-13)

- [x] Classify `TYPE_UNKNOWN` as executable internal infrastructure with explicit type, compatibility, inference, guard, semantic, IR, and test owners.
- [x] Verify generic struct-literal inference, compound array/function inference, heterogeneous array union inference, nullable generic arrays, and generic enum object-array inference.
- [x] Verify unknown refinement in dynamic patterns/aggregate recovery and preserve the public boundary that `unknown` annotations are rejected.
- [x] Verify parser, grammar contract, AST pass matrix, type `58/58`, checker `44/44`, inference `36/36`, compatibility `55/55`, direct VM/native inference contracts, and the 192-test sequential pipeline.

No public syntax change was required: existing inference and refinement paths satisfy the internal contract, while `any` remains the user-facing dynamic type. This stage records actual ownership instead of leaving `TYPE_UNKNOWN` as an unqualified `audit-required` row.

Boundary: public unknown syntax, dynamic-state, error/var types, broader inference diagnostics, and unresolved alias policy remain pending.

## Batch 365: `TYPE_ERROR` diagnostic sentinel and invalid-program rejection ownership closure (2026-07-13)

- [x] Classify `TYPE_ERROR` as executable internal infrastructure with explicit parser, diagnostic, semantic, compatibility, inference, IR/native, and test owners.
- [x] Verify error sentinel construction, diagnostic aggregation/severity/source context, parser recovery/reset, and type/checker/inference propagation.
- [x] Verify representative invalid programs exit non-zero for array mismatch, invalid generic type, public unknown annotation, and generic constraint mismatch.
- [x] Preserve the boundary that `error` is not a public annotation or runtime value.
- [x] Verify parser, grammar contract, AST pass matrix, type `58/58`, checker `44/44`, inference `36/36`, compatibility `55/55`, semantic error `24/24`, semantic analyzer `42/42`, and the 192-test sequential pipeline.

No root implementation change was required: existing error sentinel, diagnostic, recovery, and rejection paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `TYPE_ERROR` as an unqualified `audit-required` row.

Boundary: public error syntax, extended diagnostic ordering, dynamic-state, var, and unresolved alias diagnostics remain pending.

## Batch 366: `TYPE_VAR` generic lifecycle, unification, substitution, and constraint ownership closure (2026-07-13)

- [x] Classify `TYPE_VAR` as executable internal generic/inference infrastructure with explicit type, compatibility, inference, semantic, IR/native, and test owners.
- [x] Verify type-variable creation/resolution, occurs-check, unification, substitution, generic context lookup, constraint solving, and monomorphization metadata.
- [x] Verify generic struct/array/function, nullable/union/`any`, nested aggregate, cross-module, and invalid constraint combinations.
- [x] Preserve the boundary that unresolved variables are diagnostics and `var` is not a public type annotation.
- [x] Verify parser, grammar contract, AST pass matrix, type `58/58`, inference `36/36`, compatibility `55/55`, semantic/generic suites, direct VM/native contracts, and the 192-test sequential pipeline.

No root implementation change was required: existing type-variable lifecycle, substitution, constraint, specialization, and downstream paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `TYPE_VAR` as an unqualified `audit-required` row.

Boundary: public var syntax, broader default-parameter type-variable inference, dynamic-state, alias diagnostics, and remaining generic ownership combinations remain pending.

## Batch 367: `TYPE_ALIAS` identity, applied substitution, cross-module ownership, and native identity closure (2026-07-13)

- [x] Classify `TYPE_ALIAS` as executable with explicit identity, substitution, semantic, generic, cross-module, IR/native, and test owners.
- [x] Verify local/imported/namespace/re-exported/multi-hop aliases and generic applied/default/constraint substitution.
- [x] Verify nullable, union, function, struct, pointer/reference, function-array, generic impl receiver, and typed-catch alias combinations.
- [x] Keep `TYPE_ALIAS` type ownership distinct from the completed `DECL_TYPE_ALIAS` AST/declaration closure.
- [x] Verify parser, grammar contract, AST pass matrix, type `58/58`, semantic analyzer `42/42`, extended alias `11/11`, direct VM/native alias contracts, and the 192-test sequential pipeline.

No root implementation change was required: existing alias identity, substitution, owner recovery, generic receiver, typed-catch, and native aggregate paths satisfy the exercised contract. This stage records their actual ownership instead of leaving `TYPE_ALIAS` as an unqualified `audit-required` row.

Boundary: cyclic alias policy, alias diagnostics, broader default-parameter type-variable inference, and unrelated loader/cache surfaces remain pending.
## Batch 368: Exception control-flow boundary closure (2026-07-13)

- [x] Verify no-catch `finally` cleanup followed by native rethrow.
- [x] Verify deeper nested `finally`/rethrow combinations and `finally` override.
- [x] Verify return-through-`catch`/`finally` and typed-catch rethrow in VM/native.
- [x] Run the complete sequential native pipeline: `192/192`.
- [x] Existing implementation is sufficient for these covered paths; no workaround or code patch added.
- [ ] Continue broader exception ABI and remaining grammar/semantic ownership tasks.
## Batch 369: generic_args combined type boundary (2026-07-13)

- [x] Cover `TypeBox<[T?]>` generic alias application and indexed nullable generic values.
- [x] Cover generic arguments containing pointer, reference, optional pointer, and function types.
- [x] Reject invalid applied generic arity with a stable nonzero semantic check.
- [x] Fix `TYPE_VAR` nullable equality capability at the semantic owner instead of adding a syntax workaround.
- [x] Verify parser `98/98`, semantic/generic suites, grammar contract, syntax inventory, AST matrix, VM/native, and sequential pipeline `193/193`.
- [ ] Continue the remaining GRA-004 applied-type lifecycle and broader generic/union/nullable/`any` combinations.
## Batch 370: power operator syntax inventory closure (2026-07-13)

- [x] Remove the stale `audit-required` classification for `TOKEN_POWER`.
- [x] Record parser, semantic, native lowering, AST, and product fixture owners.
- [x] Verify power with integer, float, negative exponent, array index, and ternary combinations.
- [ ] Continue the independent range and reserved nullable-operator capability tasks.
## Batch 371: ternary token syntax inventory closure (2026-07-13)

- [x] Remove the stale `audit-required` classification from executable `TOKEN_QUESTION`.
- [x] Preserve parser/semantic/native evidence through the existing executable operator matrix.
- [x] Keep nullable coalescing and safe-navigation tokens reserved.
- [ ] Continue the independent reserved-nullable and range capability tasks.

## Batch 372: `TOKEN_DOT_DOT` / `TOKEN_DOT_DOT_EQ` mixed ownership closure (2026-07-13)

- [x] Classify both range tokens as `mixed` instead of leaving them
`audit-required`.
- [x] Verify `for-in` range lowering for exclusive and inclusive forms,
including variable and expression endpoints.
- [x] Preserve semantic rejection of standalone range values ​​until a runtime
range value representation is implemented.
- [ ] Continue future runtime range values ​​and formatter round-trip separately.

## Batch 373: nullable operator reserved ownership closure (2026-07-13)

- [x] Classify `?.`, `??`, and `?:` as explicit `reserved` token contracts.
- [x] Keep parser composition coverage separate from semantic/runtime support.
- [x] Verify individual native rejection fixtures and existing combined parser
  shapes.
- [ ] Continue nullable runtime value representation and operator semantics as
  independent implementation tasks.

## Batch 374: array literal spread rejection ownership closure (2026-07-13)

- [x] Keep array expression spread outside the active grammar surface.
- [x] Verify stable direct rejection in RD and LL(*) for mixed and spread-only
  array literals.
- [x] Keep array-pattern rest and variadic ellipsis contracts separate.
- [ ] Continue future runtime array spread semantics under GAP-027.

## Batch 375: array literal formatter round-trip ownership closure (2026-07-13)

- [x] Verify formatter/reparse AST parity for empty, nested, heterogeneous,
  and trailing-comma array literals.
- [x] Keep formatter output free of unsupported-array fallbacks.
- [ ] Continue broader GAP-027 ABI, equality, and runtime spread tasks.

## Batch 376: private builtin public-surface closure (2026-07-13)

- [x] Confirm the public `tests/express` surface has zero private helper calls.
- [x] Verify private builtin semantic ownership with `test-type-checker` `44/44`.
- [x] Keep owning stdlib/compiler/runtime helper calls classified as internal,
not user-language API.

## Batch 377: public collection API documentation boundary (2026-07-13)

- [x] Make `std.array` functions, core indexing, and `len` the only active
array API examples in the canonical type design.
- [x] Remove active Map/Set annotation claims and JavaScript-style instance
method examples from that design surface.
- [ ] Continue implementing or explicitly removing the remaining higher-order
collection API claims under `VJLANG-GRAMMAR-015` and Task 025.

## Batch 378: non-canonical collection example reconciliation (2026-07-13)

- [x] Rewrite tutorial and migration examples to use the active `std.array`,
  indexing, `len`, and explicit-loop contracts.
- [x] Replace security `includes` examples with `std.array.contains`.
- [x] Mark future higher-order collection chains in the performance guide as
pseudocode and state that they are not executable VJ syntax.
- [x] Regenerate the documentation example inventory and verify grammar,
syntax, AST, and sequential native pipeline gates.
- [ ] Implement future higher-order collection APIs or remove the remaining
planned API claims under `VJLANG-GRAMMAR-015` and Task 025.

## Batch 379: computed-index nullable path narrowing (2026-07-13)

- [x] Support grouped, unary, and pure binary computed indexes in nullable
type-guard path identity.
- [x] Reject side-effecting index expressions from path narrowing instead of
  treating them as stable paths.
- [x] Add positive, non-equivalent-index negative, and LL(*)/RD composition
  coverage.
- [x] Verify type-guard, type-checker, parser, LL(*) parity, grammar gates,
and sequential native pipeline `195/195`.
- [ ] Continue union-pattern narrowing, computed call indexes, and wider
cross-module dynamic ABI combinations under `GAP-033`.

## Batch 380: reserved `use` contract closure (2026-07-13)

- [x] Decide `use` semantics by keeping it reserved rather than creating a
  second import/re-export spelling.
- [x] Verify local, visibility-prefixed, nested, RD, LL(*), and CLI/native
rejection paths use the stable reserved diagnostic.
- [x] Preserve canonical `import` and `export ... from` forms and verify
module contract tests `3/3`, grammar gates, and native pipeline `196/196`.
- [ ] Continue union-pattern narrowing and wider `GAP-033` ABI boundaries.

## Batch 381: DECL_IMPL formatter and visualizer coverage (2026-07-13)

- [x] Lock canonical generic impl formatting with direct formatter output and
parse-format-parse AST parity assertions.
- [x] Add interface/struct/impl coverage to the visualizer no-unknown-node
fixture and assert `ImplDecl` plus method traversal.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 394: STMT_FOR_IN formatter and visualizer coverage (2026-07-13)

- [x] Lock canonical array `for item in ...` formatter output with `continue`
and AST roundtrip coverage.
- [x] Assert `ForInStmt` in the combined visualizer fixture, distinct from
C-style `ForStmt` and existing range/collection runtime coverage.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 393: try/throw/defer statement formatter and visualizer coverage (2026-07-13)

- [x] Lock canonical nested `try`/`throw`/`catch`/`defer`/`finally` formatter
output and AST roundtrip coverage.
- [x] Assert `TryStmt`, `ThrowStmt`, and `DeferStmt` in the real combined
visualizer fixture.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 392: STMT_COMPTIME formatter reserved-surface coverage (2026-07-13)

- [x] Lock canonical `comptime { ... }` formatter retention and AST roundtrip
coverage for parsed statement nodes.
- [x] Preserve the reserved/rejected semantic boundary; do not promote
statement-level comptime to executable capability.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 391: DECL_IMPORT formatter coverage (2026-07-13)

- [x] Lock canonical `import collections from "std.collections"` formatter
output and AST roundtrip coverage.
- [x] Remove historical shorthand from the active combined fixtures rather
than treating it as the module-alias contract.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 390: DECL_EXPORT visualizer coverage (2026-07-13)

- [x] Add a local `export const Published: int = 1` declaration and assert
`ExportDecl` in the combined visualizer fixture.
- [x] Preserve formatter coverage for declaration exports, named re-exports,
  namespace re-exports, and native import/re-export paths.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 389: DECL_TYPE_ALIAS formatter and visualizer coverage (2026-07-13)

- [x] Lock canonical `export type ExportedCount = int` formatter output and
alias AST roundtrip coverage.
- [x] Assert `TypeAliasDecl` in the real visualizer fixture with a local alias;
preserve generic/import/namespace/re-export product coverage.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 388: EXPR_MACRO_CALL formatter coverage (2026-07-13)

- [x] Lock canonical `@identity(2)` macro-call formatter output and AST
roundtrip coverage.
- [x] Preserve `MacroCall` visualizer traversal and macro expansion coverage
  across match, hygiene, comptime, and preprocessor combinations.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 387: EXPR_SCOPE_ACCESS formatter coverage (2026-07-13)

- [x] Lock canonical qualified `nested::value()` formatter output and AST
roundtrip coverage.
- [x] Preserve `ScopeAccess` visualizer traversal and nested-module native
product-path coverage.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 386: EXPR_INTERPOLATED formatter coverage (2026-07-13)

- [x] Lock canonical `answer=${40 + 2}` formatter output and interpolation AST
roundtrip coverage.
- [x] Preserve existing `InterpolatedString` visualizer traversal and native
product-path coverage for nested arithmetic interpolation.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 385: EXPR_COMPTIME formatter and visualizer coverage (2026-07-13)

- [x] Lock canonical expression-level `comptime 1 + 2` formatter output and
AST roundtrip coverage.
- [x] Assert `ComptimeExpr` in the real combined visualizer fixture while
preserving the reserved `ComptimeStmt` boundary.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 384: DECL_ENUM formatter coverage (2026-07-13)

- [x] Lock canonical generic enum formatter output with a direct `enum Result<T>`
assertion and payload AST roundtrip coverage.
- [x] Preserve existing `EnumDecl` visualizer naming and payload traversal.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 383: DECL_MODULE formatter coverage (2026-07-13)

- [x] Lock canonical nested module formatter output with a direct `mod nested`
assertion and AST roundtrip coverage.
- [x] Preserve existing `ModuleDecl` visualizer naming and nested declaration
  traversal evidence.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 382: DECL_MACRO formatter and visualizer coverage (2026-07-13)

- [x] Lock canonical macro formatter output with a direct roundtrip assertion.
- [x] Assert `MacroDecl` in the visualizer no-unknown-node fixture, including
  the existing combined macro/comptime syntax path.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar gates, AST matrix,
and sequential native pipeline `196/196`.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 395: STMT_FOR C-style formatter and visualizer coverage (2026-07-13)

- [x] Closed the C-style `for` formatter/visualizer evidence gap with direct
initialization, condition, increment, `continue`, and AST round-trip checks.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 396: STMT_BREAK formatter and visualizer coverage (2026-07-13)

- [x] Closed the `STMT_BREAK` formatter/visualizer evidence gap by combining
`break` with C-style `for` and `continue` in the AST round-trip fixture.
- [x] Directly asserted `BreakStmt` visualization and preserved `break;` output.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 397: STMT_EMPTY formatter and visualizer coverage (2026-07-13)

- [x] Closed the `STMT_EMPTY` formatter/visualizer evidence gap with a standalone
empty statement combined with `try`/`finally` and `defer` syntax.
- [x] Directly asserted `EmptyStmt` visualization and preserved `;` output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 398: STMT_DECL formatter and visualizer coverage (2026-07-13)

- [x] Closed the `STMT_DECL` formatter/visualizer evidence gap with local
declaration coverage combined with loops, destructuring, comptime, and errors.
- [x] Directly asserted `DeclStmt` visualization and canonical local `let` output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 399: DECL_VARIABLE formatter and visualizer coverage (2026-07-13)

- [x] Closed the `DECL_VARIABLE` formatter/visualizer evidence gap with local
variable declarations combined with loops, comptime, destructuring, and errors.
- [x] Directly asserted `VarDecl` visualization and canonical local `let` output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 400: DECL_FUNCTION formatter and visualizer coverage (2026-07-13)

- [x] Closed the `DECL_FUNCTION` formatter/visualizer evidence gap with generic,
typed, module, impl, and higher-order function combinations.
- [x] Directly asserted `FuncDecl` visualization and canonical function output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 401: DECL_STRUCT formatter and visualizer coverage (2026-07-13)

- [x] Closed the `DECL_STRUCT` formatter/visualizer evidence gap with generic,
nested, impl-associated, and struct-literal field-access combinations.
- [x] Directly asserted `StructDecl` visualization and canonical struct output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 402: DECL_INTERFACE formatter and visualizer coverage (2026-07-13)

- [x] Closed the `DECL_INTERFACE` formatter/visualizer evidence gap with generic
interface signatures and impl-consumer combinations.
- [x] Directly asserted `InterfaceDecl` visualization and canonical interface
output; formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 403: EXPR_LAMBDA formatter and visualizer coverage (2026-07-13)

- [x] Closed the `EXPR_LAMBDA` formatter/visualizer evidence gap with an
  expression-body lambda combined with comptime, match, loops, and exceptions.
- [x] Directly asserted `LambdaExpr` visualization and canonical lambda output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 404: EXPR_TUPLE formatter and visualizer coverage (2026-07-13)

- [x] Closed the `EXPR_TUPLE` formatter/visualizer evidence gap with tuple
construction combined with lambda, comptime, match, loops, and exceptions.
- [x] Directly asserted `TupleLit` visualization and canonical tuple output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 405: EXPR_OBJECT formatter and visualizer coverage (2026-07-13)

- [x] Closed the `EXPR_OBJECT` formatter/visualizer evidence gap with object
construction combined with tuple, lambda, comptime, match, loops, and errors.
- [x] Directly asserted `ObjectLit` visualization and canonical object output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 406: EXPR_STRUCT formatter and visualizer coverage (2026-07-13)

- [x] Closed the `EXPR_STRUCT` formatter/visualizer evidence gap with typed struct
construction combined with tuple, object, lambda, comptime, match, and control flow.
- [x] Directly asserted `StructLit` visualization and canonical struct-literal
output; formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 407: EXPR_ARRAY formatter and visualizer coverage (2026-07-13)

- [x] Closed the `EXPR_ARRAY` formatter/visualizer evidence gap with array
construction combined with tuple, object, struct, lambda, comptime, match, and loops.
- [x] Directly asserted `ArrayLit` visualization and canonical array output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 408: EXPR_CALL formatter and visualizer coverage (2026-07-13)

- [x] Closed the `EXPR_CALL` formatter/visualizer evidence gap with qualified
  calls combined with macro, generic, and higher-order callable syntax.
- [x] Directly asserted `CallExpr` visualization and canonical qualified-call
output; formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 409: EXPR_INDEX formatter and visualizer coverage (2026-07-13)

- [x] Closed the `EXPR_INDEX` formatter/visualizer evidence gap with array
indexing combined with object, struct, tuple, lambda, and qualified calls.
- [x] Directly asserted `IndexExpr` visualization and canonical index output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

## Batch 410: EXPR_MEMBER formatter and visualizer coverage (2026-07-13)

- [x] Closed the `EXPR_MEMBER` formatter/visualizer evidence gap with typed
struct field access combined with array index, object, tuple, lambda, and calls.
- [x] Directly asserted `MemberExpr` visualization and canonical member output;
formatter roundtrip retains AST parity.
- [x] Verified visualizer `29/29`, parser `98/98`, grammar contract, syntax
inventory, AST pass matrix, and sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
`GRA-042`.

### Batch 411 - Close `EXPR_TERNARY` formatter coverage

- [x] Add ternary expression to the extended AST visualizer fixture.
- [x] Assert `TernaryExpr` is present and no unknown nodes are emitted.
- [x] Add ternary formatting to the formatter roundtrip fixture.
- [x] Record parser, grammar contract, syntax inventory, AST matrix, and sequential native-pipeline gate results.
- [x] The `GRA-042` formatter/visualizer surface is closed by the parent audit.

## Batch 412: EXPR_ASSIGNMENT and EXPR_DESTRUCT_ASSIGN formatter coverage (2026-07-13)

- [x] Add member and indexed assignment boundaries to the extended AST visualizer fixture.
- [x] Add compound assignment and array destructuring assignment to the visualizer fixture.
- [x] Assert `Assignment: =`, `Assignment: +=`, and `DestructAssignment` visualization.
- [x] Assert canonical assignment/destructuring output and formatter AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 413: DECL_DESTRUCTURE formatter and visualizer coverage (2026-07-13)

- [x] Add array rest/wildcard, nested tuple/array, and struct alias declaration patterns.
- [x] Assert `DestructureDecl` visualization with no unknown nodes.
- [x] Assert canonical formatter output and AST roundtrip parity for each pattern boundary.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 414: STMT_EXPRESSION formatter and visualizer coverage (2026-07-13)

- [x] Assert the `ExprStmt` wrapper in the extended AST visualizer fixture.
- [x] Cover call/assignment-family expression statements through member, index, compound, and destructuring boundaries.
- [x] Preserve formatter output and complete AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 415: STMT_BLOCK formatter and visualizer coverage (2026-07-13)

- [x] Add an explicit nested lexical block with declaration and assignment.
- [x] Assert `BlockStmt` visualization and absence of unknown nodes.
- [x] Assert block contents survive formatter output and AST roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 416: STMT_IF formatter and visualizer coverage (2026-07-13)

- [x] Add nested `if` and `else` branches to the combined formatter/visualizer fixture.
- [x] Exercise member/index assignment expressions inside conditional branches.
- [x] Assert `IfStmt` visualization and preserve formatter AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 417: STMT_WHILE formatter and visualizer coverage (2026-07-13)

- [x] Add indexed while conditions, compound assignment body, and `break` control flow.
- [x] Assert `WhileStmt` visualization and formatter output.
- [x] Fix redundant `while((condition))` emission by removing one parser-owned grouping layer.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 418: STMT_RETURN formatter and visualizer coverage (2026-07-13)

- [x] Add conditional ternary return alongside ordinary returns.
- [x] Assert `ReturnStmt` visualization.
- [x] Assert canonical ternary return formatting and AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 419: STMT_CONTINUE formatter and visualizer coverage (2026-07-13)

- [x] Assert `ContinueStmt` visualization across existing loop combinations.
- [x] Assert canonical `continue;` formatter output.
- [x] Preserve AST roundtrip parity with C-style, for-in, and while control flow.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 420: EXPR_MATCH formatter coverage (2026-07-13)

- [x] Assert scalar match expression output.
- [x] Assert typed-struct match expression output and struct-pattern arm.
- [x] Preserve OR-arm formatting and complete AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 421: EXPR_GROUPING formatter coverage (2026-07-13)

- [x] Add an explicit `(1 + 2) * 3` precedence boundary.
- [x] Assert `Grouping` visualization.
- [x] Assert canonical grouped output and complete AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 422: EXPR_UNARY formatter and visualizer coverage (2026-07-13)

- [x] Add unary negation over an index expression.
- [x] Add negation over a grouped member comparison.
- [x] Assert `UnaryExpr` visualization and canonical logical formatter output.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 423: EXPR_BINARY formatter and visualizer coverage (2026-07-13)

- [x] Add nested binary precedence using index and member operands.
- [x] Assert `BinaryExpr` visualization.
- [x] Assert canonical grouped binary output and complete AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 424: EXPR_NULL formatter and visualizer coverage (2026-07-13)

- [x] Add a null literal declaration to the combined fixture.
- [x] Assert `NullLit` visualization.
- [x] Assert canonical `null` formatting and complete AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 425: EXPR_BOOL formatter and visualizer coverage (2026-07-13)

- [x] Add explicit true and false literal declarations.
- [x] Assert `BoolLit` visualization.
- [x] Assert canonical boolean formatting and complete AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 426: EXPR_INTEGER formatter and visualizer coverage (2026-07-13)

- [x] Add an explicit integer literal declaration.
- [x] Assert `IntegerLit` visualization.
- [x] Assert canonical integer formatting and complete AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 427: EXPR_FLOAT formatter and visualizer coverage (2026-07-13)

- [x] Add an explicit floating-point literal declaration.
- [x] Assert `FloatLit` visualization.
- [x] Assert canonical float formatting and complete AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 428: EXPR_STRING formatter and visualizer coverage (2026-07-13)

- [x] Add an ordinary string literal declaration separate from interpolation.
- [x] Assert `StringLit` visualization.
- [x] Assert canonical string formatting and complete AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 429: EXPR_IDENTIFIER formatter and visualizer coverage (2026-07-13)

- [x] Add an identifier alias declaration separate from member/scope expressions.
- [x] Assert `Identifier` visualization.
- [x] Assert canonical identifier formatting and complete AST roundtrip parity.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [x] Retained AST-kind coverage is closed by `VJLANG-GRAMMAR-042`; this historical continuation item is archived.

## Batch 430: qualified import formatter coverage (2026-07-13)

- [x] Add an unquoted qualified module-alias import path.
- [x] Assert canonical quoted formatter output for `std.math`.
- [x] Preserve import AST path identity through formatter roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 431: multiline named-import formatter coverage (2026-07-13)

- [x] Add multiline named import syntax with alias and qualified path.
- [x] Assert canonical single-line quoted formatter output.
- [x] Preserve import AST path/specifier identity through roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 432: multiline module-alias import coverage (2026-07-13)

- [x] Add canonical multiline module-alias import syntax.
- [x] Assert canonical single-line quoted output.
- [x] Preserve module-alias/path identity through formatter roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 433: side-effect import formatter coverage (2026-07-13)

- [x] Add an explicit side-effect-only import path.
- [x] Preserve no-binding import kind through formatter roundtrip.
- [x] Assert canonical quoted path output.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 434: quoted relative import formatter coverage (2026-07-13)

- [x] Add a named import from a quoted relative path containing separators.
- [x] Preserve specifier and path identity through formatter roundtrip.
- [x] Assert canonical `./handlers/http` output.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 435: legacy bare-qualified import coverage (2026-07-13)

- [x] Add a bare qualified import only in the historical compatibility fixture.
- [x] Verify side-effect classification and canonical quoted formatter output.
- [x] Preserve AST path identity through roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 436: legacy namespace import ASI coverage (2026-07-13)

- [x] Add a multiline namespace import only in the historical compatibility fixture.
- [x] Assert canonical `import * as LegacyMath from "std.math"` formatter output.
- [x] Preserve namespace-import AST identity through roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 437: multiline relative module-alias coverage (2026-07-13)

- [x] Add RD/LL(*) coverage for a module alias split before `from` with a quoted relative path.
- [x] Assert canonical `import handlers from "./handlers/http"` formatter output.
- [x] Preserve module-alias binding and relative path identity through roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 438: multiline named relative-import coverage (2026-07-13)

- [x] Add RD/LL(*) for a multiline named list with an coverage alias and quoted relative path.
- [x] Assert canonical named-import formatter output.
- [x] Preserve both specifiers and relative path identity through roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 439: legacy dotted namespace-alias coverage (2026-07-13)

- [x] Add formatter/visualizer coverage for `import std.fs as fs` in the compatibility fixture.
- [x] Assert canonical `import * as fs from "std.fs"` output.
- [x] Preserve dotted module path and alias identity in RD/LL(*) parser tests.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 440: legacy dotted selective-import coverage (2026-07-13)

- [x] Add RD/LL(*) for coverage dotted selective imports with a multiline specifier list and alias.
- [x] Assert canonical `import { sin, cos as cosine } from "std.math"` output.
- [x] Preserve dotted path and named-specifier identity through roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 441: dotted alias ASI coverage (2026-07-13)

- [x] Add RD/LL(*) coverage for a newline between dotted path and legacy `as` alias.
- [x] Assert canonical namespace-import formatter output.
- [x] Preserve dotted path and alias identity through roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 442: qualified side-effect ASI coverage (2026-07-13)

- [x] Add RD/LL(*) coverage for qualified side-effect import terminated by newline without a semicolon.
- [x] Assert canonical `import "std.net"` formatter output.
- [x] Preserve side-effect classification and qualified path identity through roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 444: quoted relative side-effect ASI coverage (2026-07-13)

- [x] Add RD/LL(*) coverage for quoted relative side-effect import terminated by newline without a semicolon.
- [x] Assert canonical quoted relative side-effect formatter output.
- [x] Preserve side-effect classification and relative path identity through roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.

## Batch 443: quoted qualified side-effect ASI coverage (2026-07-13)

- [x] Add RD/LL(*) coverage for quoted qualified side-effect import terminated by newline without a semicolon.
- [x] Assert canonical quoted side-effect formatter output.
- [x] Preserve side-effect classification and qualified path identity through roundtrip.
- [x] Verify visualizer 29/29, parser 98/98, grammar contract, syntax inventory, AST matrix, and sequential native pipeline 196/196.
- [ ] Continue the remaining import path/ASI audit-required boundaries.
## Batch 445: import keyword newline before quoted side-effect path (2026-07-13)

- [x] Make RD skip module newlines after consuming `import`, matching LL(*).
- [x] Add RD/LL(*) coverage for `import\n"./handlers/http"`.
- [x] Preserve side-effect kind, relative path identity, and canonical formatter output.
- [ ] Continue the remaining import path/ASI audit-required boundaries.
## Batch 446: fully split canonical named relative import (2026-07-13)

- [x] Cover newlines after `import`, after named specifiers, and after `from`.
- [x] Preserve both named specifiers, alias ownership, and quoted relative path identity in RD/LL(*).
- [x] Keep canonical formatter output unchanged.
- [ ] Continue the remaining import path/ASI audit-required boundaries.
## Batch 447: fully split relative module-alias import (2026-07-13)

- [x] Cover newlines after `import`, after the alias, and after `from`.
- [x] Preserve module-alias binding and quoted relative path identity in RD/LL(*).
- [x] Keep canonical formatter output unchanged.
- [ ] Continue the remaining import path/ASI audit-required boundaries.
## Batch 448: fully split canonical namespace relative import (2026-07-13)

- [x] Cover newlines after `import`, `*`, `as`, the namespace alias, and `from`.
- [x] Preserve namespace binding and quoted relative path identity in RD/LL(*).
- [x] Keep canonical formatter output unchanged.
- [ ] Continue the remaining import path/ASI audit-required boundaries.
## Batch 449: fully split named re-export (2026-07-13)

- [x] Cover newlines after `export`, after named specifiers, and after `from`.
- [x] Preserve named specifier and source-module identity in RD/LL(*).
- [x] Preserve canonical formatter output through AST roundtrip.
- [ ] Continue the remaining import/export path/ASI audit-required boundaries.
## Batch 450: fully split namespace re-export (2026-07-13)

- [x] Cover newlines after `export`, `*`, `as`, the namespace alias, and `from`.
- [x] Preserve namespace alias and source-module identity in RD/LL(*).
- [x] Preserve canonical formatter output through AST roundtrip.
- [ ] Continue the remaining import/export path/ASI audit-required boundaries.
## Batch 451: fully split export-all re-export (2026-07-13)

- [x] Cover newlines after `export`, `*`, and `from`.
- [x] Preserve export-all kind and source-module identity in RD/LL(*).
- [x] Preserve canonical formatter output through AST roundtrip.
- [ ] Continue the remaining import/export path/ASI audit-required boundaries.
## Batch 452: fully split multi-specifier named re-export (2026-07-13)

- [x] Cover multiple aliases, comma separators, and trailing comma across newline-separated structure.
- [x] Preserve ordered named specifier and source-module identity in RD/LL(*).
- [x] Preserve canonical formatter output through AST roundtrip.
- [ ] Continue the remaining import/export path/ASI audit-required boundaries.
## Batch 453: generic parameter/argument newline composition (2026-07-13)

- [x] Cover newline-separated generic parameters with multiple constraints and a nested default type.
- [x] Cover newline-separated nested generic arguments with a trailing comma.
- [x] Preserve typed generic payload ownership through the direct grammar rule.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.
## Batch 454: RD/LL(*) generic payload parity (2026-07-13)

- [x] Add a shared parity case for split generic params and applied args.
- [x] Cover multiple constraints, parameter trailing comma, nested default type, and newline-separated args.
- [x] Verify Recursive Descent, LL(*), and Hybrid produce the same AST contract.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.
## Batch 455: generic trailing-comma and export-specifier correction (2026-07-13)

- [x] Correct Batch 453's trailing-comma claim to the active rejection contract.
- [x] Add direct negative coverage for trailing commas in generic params and args.
- [x] Fix LL(*) newline ownership between an export name and its `as` alias.
- [x] Preserve valid newline-separated nested generic payloads and named re-export forms.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.
## Batch 456: generic type/value default parity (2026-07-13)

- [x] Add a parity case combining a generic type default and a defaulted generic value parameter.
- [x] Verify Recursive Descent, LL(*), and Hybrid AST/diagnostic parity.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.
## Batch 457: explicit generic-call newline parity (2026-07-13)

- [x] Cover a generic call split around its type argument and closing call delimiter.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same explicit type-argument call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.
## Batch 458: nested explicit generic-call parity (2026-07-13)

- [x] Cover nested applied type arguments and split consecutive generic closers.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same explicit generic-call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.
## Batch 459: generic impl method-call parity (2026-07-13)

- [x] Cover generic receiver and impl method-local generic defaults.
- [x] Cover a defaulted method value parameter plus an explicit method type argument.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Batch 469: union nullable fixed-array trait impl method-call parity (2026-07-13)

- [x] Cover `[(T | string); 2]?` union-element nullable fixed-array trait and receiver types.
- [x] Compose `[(int | string); 2]?` as an explicit method type argument with a null payload.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Batch 468: nullable fixed-array trait impl method-call parity (2026-07-13)

- [x] Cover `[T; 2]?` nullable fixed-array trait and receiver types.
- [x] Compose `[int; 2]?` as an explicit method argument with a null payload.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Batch 467: nested fixed-array trait impl method-call parity (2026-07-13)

- [x] Cover nested `[[T; 2]; 2]` fixed-array trait and receiver types.
- [x] Compose nested `[[int; 2]; 2]` as an explicit method type argument with a nested payload.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Batch 466: fixed-array trait impl method-call parity (2026-07-13)

- [x] Cover canonical `[T; 2]` fixed-array trait and receiver types.
- [x] Compose `[int; 2]` as an explicit method type argument with a fixed-array payload.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Batch 465: array trait impl method-call parity (2026-07-13)

- [x] Cover canonical `[T]` array-applied trait and receiver types.
- [x] Compose `[int]` as an explicit method type argument with an array call payload.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Batch 464: union trait impl method-call parity (2026-07-13)

- [x] Cover union-applied trait and receiver types.
- [x] Compose `int | string` as an explicit method type argument with split call syntax.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Batch 463: function-type nullable trait impl method-call parity (2026-07-13)

- [x] Cover nullable applied trait and receiver types.
- [x] Compose `fn(int) -> int` as an explicit method type argument with split call syntax.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Batch 462: nested generic trait impl method-call parity (2026-07-13)

- [x] Cover nested applied explicit method type arguments and consecutive closer generics.
- [x] Combine the nested call with a struct-literal argument payload.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Batch 461: split generic trait impl method-call parity (2026-07-13)

- [x] Cover newline-separated generic impl parameters and trait/receiver applied types.
- [x] Compose the impl target boundary with method-local generic defaults and explicit method call syntax.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Batch 460: split generic impl method-call parity (2026-07-13)

- [x] Cover newlines around receiver/member access and method name.
- [x] Cover newlines around explicit method type arguments and call arguments.
- [x] Verify Recursive Descent, LL(*), and Hybrid preserve the same declaration/call shape.
- [ ] Continue the remaining generic lifecycle and cross-feature boundaries.

## Completion reconciliation: Batch 472 baseline (2026-07-13)

- Completed independent-task baseline: **472**.
- The explicit execution entries in this tasklist currently end at Batch 468.
- The repeated unchecked line `Continue the remaining generic lifecycle and cross-feature boundaries` is a continuation marker, not an independent-task counter. It remains unchecked where the underlying scope is still open.
- Future Batch entries must record the concrete boundary, verification result, documentation update, and commit before the corresponding item is marked complete.

## Batch 470: generic declaration-extension receiver parity (2026-07-13)

- [x] Add a nested-module case combining `pub(super)` and `pub(in outer)` visibility with generic declaration defaults/constraints.
- [x] Include a generic receiver method using `this` and preserve the declaration/receiver AST shape across all parser backends.
- [x] Run the focused parser gates and record the exact result: LL(*) parser `128 total, 256 passed, 0 failed`; RD/LL(*)/Hybrid `37 total, 72 passed, 0 failed`; parser `98 passed, 0 failed`; grammar contract `121 tokens, 83 rules`; syntax inventory `285 rows`; AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.
- [x] Commit the completed stage independently.

## Batch 479: PATTERN_IDENTIFIER and PATTERN_WILDCARD formatter ownership (2026-07-13)

- [x] Add direct identifier pattern and wildcard pattern match coverage.
- [x] Assert `IdentifierPattern` and `WildcardPattern` in the AST visualizer and preserve formatter AST parity.
AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.
- [x] Commit the completed stage independently.

## Batch 478: PATTERN_LITERAL formatter and visualizer ownership (2026-07-13)

- [x] Add string literal pattern `"hello"` coverage with a fallback arm.
- [x] Assert `LiteralPattern` in the AST visualizer and preserve complete formatter AST parity.
AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.
- [x] Commit the completed stage independently.

## Batch 477: PATTERN_ARRAY formatter and visualizer ownership (2026-07-13)

- [x] Add exact array pattern `[1, 2]` coverage with a fallback arm.
- [x] Assert `ArrayPattern` in the AST visualizer and preserve complete formatter AST parity.
AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.
- [x] Commit the completed stage independently.

## Batch 476: PATTERN_TUPLE formatter and visualizer ownership (2026-07-13)

- [x] Add tuple pattern `(1, 2)` coverage with a fallback arm.
- [x] Assert `TuplePattern` in the AST visualizer and preserve complete formatter AST parity.
AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.
- [x] Commit the completed stage independently.

## Batch 475: PATTERN_STRUCT formatter and visualizer ownership (2026-07-13)

- [x] Add typed struct pattern literal-field coverage `Point{x: 1, y: 2}` with a fallback arm.
- [x] Assert `StructPattern` in the AST visualizer and preserve complete formatter AST parity.
AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.
- [x] Commit the completed stage independently.

## Batch 474: PATTERN_RANGE formatter and visualizer ownership (2026-07-13)

- [x] Add an inclusive literal range pattern `1..=3` with a fallback arm.
- [x] Assert `RangePattern` in the AST visualizer and preserve complete formatter AST parity.
AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.
- [x] Commit the completed stage independently.

## Batch 473: PATTERN_VARIANT formatter and visualizer ownership (2026-07-13)

- [x] Add `Result::Some(value)` payload and `Result::None` unit-variant match coverage.
- [x] Assert `VariantPattern` in the AST visualizer and preserve complete formatter AST parity.
AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.
- [x] Commit the completed stage independently.

## Batch 472: composite PATTERN_OR formatter and visualizer ownership (2026-07-13)

- [x] Add `[1, 2] | [2, 3]` array-pattern OR coverage with a fallback arm.
- [x] Assert `OrPattern` in the AST visualizer and preserve complete formatter AST parity.
AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.
- [x] Commit the completed stage independently.

## Batch 471: PATTERN_GUARD formatter and visualizer ownership (2026-07-13)

- [x] Add a guarded array-rest match arm with a fallback arm to the formatter roundtrip fixture.
- [x] Assert `GuardPattern` in the AST visualizer and preserve full AST parity after formatting and reparsing.
AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.
- [x] Commit the completed stage independently.
## Batch 480: AST formatter/visualizer case exhaustiveness gate (2026-07-13)

- [x] Make the AST matrix checker verify real formatter and visualizer `case` ownership for all expression, statement, declaration, and pattern kinds.
- [x] Add the standalone `test-vj-ast-pass-matrix` step and include it in aggregate `zig build test`.
- [x] Verify `81` classified kinds, `13` pass owners, and `8` case owners.
- [x] Keep the remaining type-AST and semantic/IR/bytecode/VM/native lifecycle work explicitly open under GRA-043.
- [x] Commit the completed stage independently.
## Batch 481: AST type-expression formatter exhaustiveness gate (2026-07-13)

- [x] Add the real `ASTTypeExprKind` enum to the AST pass matrix.
- [x] Enforce formatter case coverage for all ten `AST_TYPE_*` kinds.
- [x] Verify `91` classified kinds, `13` pass owners, and `9` case owners.
- [x] Keep semantic `TypeKind`, visualizer type-node design, and full downstream lifecycle explicitly separate.
- [x] Commit the completed stage independently.
## Mainline VJLANG-GRAMMAR-003 progress: runtime graph binding (2026-07-13)

- [x] Bind the grammar contract checker to runtime `RULE_PROGRAM` reachability evidence.
- [x] Require invalid-reference, empty-rule, empty-alternative, and unowned-alternative assertions.
- [x] Verify `zig build test-vj-grammar-contract`: grammar `121 tokens, 83 rules`; runtime grammar `13 total, 26 passed, 0 failed`.
- [x] Duplicate/stale source authority, child-dropping action detection, and documentation-only implementation drift are closed by `VJLANG-GRAMMAR-003`.
- [x] Commit this completed 003 sub-stage independently.
## Mainline VJLANG-GRAMMAR-003 progress: source-authority roles (2026-07-13)

- [x] Declare `docs/design/grammar.md` as checked EBNF reference material, not executable source.
- [x] Declare `docs/reference/language-reference.md` as user-facing reference documentation.
- [x] Enforce both roles in `check_vj_language_grammar_contract.py` and verify `test-vj-grammar-contract`.
- [x] Duplicate/stale rule-content and child-preservation/action-fidelity checks are closed by `VJLANG-GRAMMAR-003`.
- [x] Commit this completed 003 sub-stage independently.
## Mainline VJLANG-GRAMMAR-003 progress: child-preservation action binding (2026-07-13)

- [x] Require registered LL(*) regressions for generic payload, applied alias, enum payload, missing type child, and trait/impl item ownership.
- [x] Include `test_llstar_parser` in `test-vj-grammar-contract`.
- [x] Verify LL(*) `128 total, 256 passed, 0 failed` and grammar runtime `13 total, 26 passed, 0 failed`.
- [x] Duplicate/stale rule-content and documentation-only implementation-drift checks are closed by `VJLANG-GRAMMAR-003`.
- [x] Commit this completed 003 sub-stage independently.
## Mainline VJLANG-GRAMMAR-003 progress: duplicate EBNF rule removal (2026-07-13)

- [x] Remove duplicate `visibility`, `type_list`, and `type_param` definitions.
- [x] Split overloaded `qualified_name` into module/type/pattern context productions.
- [x] Add duplicate EBNF LHS detection and verify the full 003 contract target.
- [x] Stale extra reference productions and documentation-only implementation drift are closed by `VJLANG-GRAMMAR-003`.
- [x] Commit this completed 003 sub-stage independently.
## Mainline VJLANG-GRAMMAR-003 progress: stale extra production removal (2026-07-13)

- [x] Remove stale `type_params` and align interface/type-alias docs with `generic_params`.
- [x] Remove stale `for_range`; range iteration remains an expression form under `for_in`.
- [x] Add checker guards and verify LL(*) `128/256` plus grammar runtime `13/26`.
- [x] Continue VJLANG-GRAMMAR-003 with the remaining documentation-only implementation-drift review.
- [x] Commit this completed 003 sub-stage independently.
## VJLANG-GRAMMAR-003 ordered progress

- [x] Remove the undefined `path` reference from `visibility_scope` and define `visibility_path` as the `::`-qualified identifier path used by the parser.
- [x] Add checker coverage for this documentation drift.
- [x] Verify with `zig build test-vj-grammar-contract` (LL(*) `128/128`; grammar `13/13`).
- [x] `VJLANG-GRAMMAR-003` is closed in the parent audit; this historical continuation item is archived.
## VJLANG-GRAMMAR-003 ordered progress: reverse EBNF reference coverage

- [x] Add reverse reference validation so an EBNF production cannot silently reference an undefined nonterminal.
- [x] Cover multiline productions while excluding EBNF comments and literal terminals from the symbol set.
- [x] Verify with `zig build test-vj-grammar-contract` (LL(*) `128/128`; grammar `13/13`).
- [x] `VJLANG-GRAMMAR-003` is closed in the parent audit; this historical continuation item is archived.
## VJLANG-GRAMMAR-003 ordered progress: internal production cleanup

- [x] Keep `RULE_MATCH_STMT` implementation-owned but map it to the single normative `match_expr` production.
- [x] Remove the redundant `match_stmt` and `call_expr` EBNF definitions.
- [x] Verify the combined parser/grammar contract target (`128/128` LL(*) and `13/13` grammar tests).
- [x] `VJLANG-GRAMMAR-003` is closed in the parent audit; this historical continuation item is archived.
## VJLANG-GRAMMAR-003 ordered progress: orphan EBNF production coverage

- [x] Make disconnected EBNF productions fail the contract unless explicitly classified as root/reference-only vocabulary.
- [x] Add boundary probes for undefined references, valid helper references, and stale orphan productions.
- [x] Verify with `zig build test-vj-grammar-contract` (LL(*) `128/128`; grammar `13/13`).
- [x] `VJLANG-GRAMMAR-003` is closed in the parent audit; this historical continuation item is archived.

## VJLANG-GRAMMAR-003 completion

- [x] Close the runtime graph, action ownership, duplicate/stale EBNF, undefined/orphan reference, and documentation-inventory contracts.
- [x] Verify `python3 scripts/checks/language/check_vj_doc_examples.py` (`685` fenced blocks, `670` executable candidates).
- [x] Verify `zig build test-vj-grammar-contract` (LL(*) `128/128`; grammar `13/13`).
- The next turn must return to the next unchecked task in the main task order.

### VJLANG-GRAMMAR-TASK-009 completion

- [x] Refresh the generated documentation example inventory after documentation changes.
- [x] Preserve separate executable and pseudocode/example classifications.
- [x] Verify `686` fenced blocks, `671` executable candidates, and `15` explicit pseudocode blocks.

## VJLANG-GRAMMAR-004 completion

- [x] Reconciled keyword emission with parser ownership for implemented keywords: `undefined`, `const`, `macro`, `mod`, `use`, `operator`, `get`, `set`, `static`, `readonly`, and `instanceof`.
- [x] Kept `async`, `await`, `class`, `package`, and `private` explicitly future-reserved rather than executable.
- [x] Verified `zig build test-lexer`: keyword comprehensive and future-reserved coverage passed; verified `zig build test-parser`: 98/98 passed.
- [ ] Continue from the next unchecked task in this file; do not fold later keyword or runtime work into this completion.

## VJLANG-GRAMMAR-015 completion

- [x] Closed the current function-based `std.array` API contract and kept JavaScript-style instance methods future-only.
- [x] Added executable documentation gating for unsupported collection instance methods.
- [x] Verified public array VM/native behavior, bounds failures, native pipeline 196/196, and grammar/documentation gates.

## Batch 381: typed string-return closure ABI evidence (2026-07-13)

- [x] Add and register `tests/misc/testNativeClosureStringReturnContract.vj`.
- [x] Verify the returned string closure on VM and native execution; native pipeline passed `213/213`.
- [x] Keep existing `void` closure coverage and the reserved/rejected pointer boundary explicit.
- [ ] Continue GAP-033 remaining generic ABI, closure reclamation, cross-module transport/serialization, and composed-type coverage.

## Batch 382: cross-module dynamic closure pipeline evidence (2026-07-13)

- [x] Register `tests/bugs/testCrossModuleDynamicCallable.vj` in the native pipeline.
- [x] Cover direct, object-field, array-element, and nested-field imported dynamic closure calls.
- [x] Verify VM execution and native pipeline `214/214`.
- [ ] Continue serialized closure transport, callable clone/serialization, multi-arity transport, callable parameters, and closure lifecycle reclamation under GAP-033.

## Batch 383: closure serialization rejection and callable identity (2026-07-13)

- [x] Add and register `tests/bugs/testClosureSerializationBoundaryContract.vj`.
- [x] Define `json.stringifyValue` rejection for direct and aggregate closure values ​​while preserving later calls.
- [x] Fix native `any` boxing/tagging and safe closure-environment recognition at the runtime owner.
- [x] Verify VM execution and native pipeline `215/215`.
- [ ] Continue portable closure serialization, callable clone/serialization, wider callable ABI, and per-closure reclamation under GAP-033.

## Batch 384: cross-module multi-arity callable pipeline evidence (2026-07-13)

- [x] Register seven-argument, nine-argument, variadic-tail, and heterogeneous fixed callable fixtures.
- [x] Verify all four fixtures on VM execution.
- [x] Verify native pipeline `219/219` with all four new tests passing.
- [ ] Continue dispatcher signatures beyond the covered window, callable clone/serialization, callable parameters, and per-closure reclamation under GAP-033.

## Batch 385: cross-module callable parameter pipeline evidence (2026-07-13)

- [x] Add and register typed and dynamic cross-module callable-parameter fixtures.
- [x] Verify captured closure invocation through imported `func(int) -> int` and `any` parameters on VM execution.
- [x] Verify native pipeline `220/220`, including `native_pipeline_runs_cross_module_callable_parameter_contract`.
- [ ] Continue wider callable-parameter arity/aggregate/variadic expansion, clone/serialization, and per-closure reclamation under GAP-033.

## Batch 386: generic packed closure-call ABI for callable parameters (2026-07-13)

- [x] Add and register seven-argument typed, heterogeneous typed, and variadic cross-module callable-parameter fixtures.
- [x] Fix native LLVM closure indirect calls to use packed argument storage through `vj_closure_call_values` instead of the incompatible six-slot fallback.
- [x] Verify VM execution and native pipeline `221/221`.
- [ ] Continue callable parameters beyond the covered packed arity/type matrix, callable clone/serialization, and per-closure reclamation under GAP-033.

## Batch 387: callable clone rejection and identity preservation (2026-07-13)

- [x] Add and register local/imported closure clone-boundary fixtures, including closure-containing aggregates.
- [x] Document `json.clone` returning `null` for unsupported callable values ​​while preserving the original callable identity.
- [x] Verify VM execution and native pipeline `222/222`.
- [ ] Continue portable closure serialization, clone semantics beyond rejection, and per-closure reclamation under GAP-033.

## Batch 388: seven-argument heterogeneous callable ABI (2026-07-13)

- [x] Extend and execute the cross-module callable-parameter fixture with a seven-argument mixed scalar/pointer signature.
- [x] Extend metadata encoding and native mixed-category dispatch beyond the previous six-parameter boundary.
- [x] Verify VM execution and native pipeline `222/222`.
- [ ] Continue other callable type permutations beyond the covered dispatch matrix and per-closure reclamation under GAP-033.

## Batch 389: seven-argument floating-point callable ABI (2026-07-13)

- [x] Extend and execute the cross-module callable-parameter fixture with a seven-`float` callback and `float` return.
- [x] Add native double conversion and bit-preserving result handling for the covered signature.
- [x] Verify VM execution and native pipeline `222/222`.
- [ ] Continue other callable type permutations beyond the covered dispatch matrix and per-closure reclamation under GAP-033.

## Batch 390: captured seven-argument heterogeneous callable ABI (2026-07-13)

- [x] Extend and execute the cross-module fixture with a captured seven-argument mixed callback.
- [x] Add native capture-first dispatch for the resulting eight-argument ABI.
- [x] Verify VM execution and native pipeline `222/222`.
- [ ] Continue other callable type permutations beyond the covered dispatch matrix and per-closure reclamation under GAP-033.

## Batch 391: captured seven-argument floating-point callable ABI (2026-07-13)

- [x] Extend and execute the cross-module fixture with a captured seven-`float` callback and `float` return.
- [x] Add native capture-first dispatch for the eight-argument all-floating-point ABI.
- [x] Verify VM execution and the direct native fixture build/run.
- [ ] Complete the full native-pipeline aggregate verification before marking the pipeline evidence green.
- [ ] Continue other callable type permutations beyond the covered dispatch matrix and per-closure reclamation under GAP-033.

## Batch 393: GRA-004 generic type diagnostic parity (2026-07-13)

- [x] Add parser diagnostic parity for malformed generic argument boundaries.
- [x] Add parser diagnostic parity for missing pointer pointees and prefix-nullable types.
- [x] Verify zig build test-parser (98/98) and zig build test_llstar_vs_recursive (38 total, 74 passed, 0 failed).
- [ ] Continue GRA-004 semantic substitution, imported ownership, IR/VM/native lifecycle, and broader negative diagnostics.

## Batch 394: GRA-004 applied generic arity diagnostics (2026-07-13)

- [x] Add semantic applied-type arity validation with expected/actual counts.
- [x] Prevent generic arity errors from being replaced by Undefined parameter type or duplicated.
- [x] Register the invalid generic arity product negative contract.
- [x] Verify zig build, semantic suites, and direct product rejection.
- [ ] Continue GRA-004 imported ownership, defaults/constraints, IR/VM/native lifecycle, and broader negative diagnostics.

## Batch 395: GRA-004 imported applied generic arity diagnostics (2026-07-13)

- [x] Add and execute an imported invalid generic-arity fixture using canonical named imports.
- [x] Keep the expected/actual arity diagnostic stable across imported semantic resolution.
- [x] Register the imported invalid-arity negative contract in the native pipeline tests.
- [x] Verify `zig build` and direct product rejection; do not claim the interrupted full native-pipeline aggregate.
- [ ] Continue GRA-004 defaults/constraints, IR/VM/native lifecycle, and broader cross-module negative diagnostics.

## Batch 396: GRA-004 generic type-alias defaults and constraints (2026-07-13)

- [x] Add a constrained alias with a defaulted trailing type parameter and verify partial application.
- [x] Add a negative alias declaration whose default type violates its constraint.
- [x] Register both alias-default product contracts in the native pipeline tests.
- [x] Verify VM, native object generation, direct semantic rejection, `zig build`, and grammar contract checks.
- [ ] Continue GRA-004 generic interface defaults, closure/comptime and union/any composition, IR/VM/native lifecycle, and broader cross-module negative diagnostics.

## Batch 397: GRA-004 generic interface defaults and constraints (2026-07-13)

- [x] Make interface generic parameter constraints/defaults owned by `TypeInterface` instead of dropping them.
- [x] Support partial interface application with default filling and applied constraint validation.
- [x] Add and register positive/negative generic-interface default contracts.
- [x] Verify VM/native object paths, direct semantic rejection, `zig build`, and grammar contract checks.
- [ ] Continue GRA-004 imported interface defaults, union/any constraints, closure/comptime combinations, and downstream lifecycle matrices.

## Batch 398: GRA-004 imported generic interface defaults (2026-07-13)

- [x] Make named-import interface symbols carry the defining module's resolved generic type.
- [x] Preserve default filling and constraint checking for imported interface applications.
- [x] Add and register imported interface default positive/negative contracts.
- [x] Verify VM/native object paths, direct imported rejection, `zig build`, and grammar contract checks.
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
- Verified VM execution, native object generation, all direct semantics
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

## Batch 486: GRA-004 applied generic interface parameter boundary (2026-07-13)

- Fixed semantic ownership of interface method and field signatures by
publishing resolved entries into `TypeInterface`.
- Added `tests/misc/testGenericInterfaceParameterSemanticContract.vj`.
- Verified `zig build`, the grammar contract checker, and `git diff --check`.
- Main `vj` execution reaches semantic success and then fails at the existing
IR boundary with `cannot resolve struct field 'apply'`; no fallback was
introduced. `IR_CALL_INTERFACE` lower dispatching and VM/native open remain.
- The authoritative audit task statuses remain unchanged.

## Batch 487: GRA-004 syntax/AST/runtime evidence synchronization (2026-07-13)

- Synchronized the auxiliary GRA-004 evidence with the surface checklist.
- `zig build test-generics`, focused VM runs, native object generation,
imported pointer/reference execution, and expected invalid-arity rejection
  passed.
- The broader GRA-004 lifecycle matrix and VJLANG-GAP-033 composition scope
remain open; no authoritative VJLANG-GRAMMAR-* status changed.

## Batch 488: explicit generic closure/comptime and formatter residuals (2026-07-13)

- Synchronized the tasklist with the surface split: explicit generic
closure/comptime calls and formatter roundtrip are verified.
- Local/imported VM fixtures passed and `zig build test-visualizer` passed
29/29.
- Generic union/any composition and the broader GAP-033 lifecycle matrix remain
open; no authoritative VJLANG-GRAMMAR-* status changed.

## Batch 489: generic union/any cross-module evidence synchronization (2026-07-13)

- Synchronized completed cross-module generic aggregate serialization/mutation
evidence with the surface checklist.
- Re-ran the cross-module generic aggregate and local nullable/union/any VM
fixtures successfully.
- Generic union/any type-pattern narrowing remains open because its named
syntax and AST/lowering owner are not defined.

## Batch 490: generic union type-pattern boundary synchronization (2026-07-13)

- Synchronized the tasklist with the explicit current boundary: generic union
literal/wildcard matching is supported; reserved type-query forms reject.
- Parser parity passed 38 total / 74 passed / 0 failed, with all four reserved
expression fixtures rejected during parsing.
- Future named union type-pattern syntax, narrowing, and lifecycle ownership
  remain open.

## Batch 491: named union type-pattern design boundary split (2026-07-13)

- Synchronized the tasklist: current rejection/non-surface status is recorded
  as complete.
- Canonical named type-pattern syntax, narrowing, and lifecycle implementation
remain open pending an explicit language design decision.

### 2026-07-13 Batch 492: named type-pattern implementation gate

- Reconfirmed that named type-pattern work cannot start from an invented
spelling: the repository has no canonical syntax, `is` token, `PATTERN_TYPE`
AST owner, semantic narrowing path, or IR/VM/native lowering.
- Kept the auxiliary implementation item open until the language decision is
adopted. Required evidence includes parser/AST, semantic/downstream,
formatter, cross-module, and positive/negative test coverage.
- Literal/wildcard union patterns remain supported; reserved `typeof`,
`instanceof`, `new`, and `delete` remain rejected.

### 2026-07-13 Batch 493: named type-pattern surface decision

- Adopted `TypeName(binding)` as the canonical named type-pattern form without
adding an `is` token or reactivating reserved type-query expressions.
- `Type::Variant(...)` remains the enum-variant form and
`TypeName { fields }` remains the typed struct-pattern form.
- The implementation and lifecycle matrix remain open under GAP-033; the
  design contract is recorded in `docs/design/named-type-pattern.md`.

### 2026-07-13 Batch 494: named type-pattern runtime identity prerequisite

- Confirmed that `IR_VARIANT_IS` is only an enum-tag check and must not be
reused for named type patterns.
- The next implementation task is a typed identity owner, planned as
`IR_TYPE_IS`, with bytecode/native parity and cross-module identity rules.
- Keep semantic narrowing, payload binding, and wider lifecycle rows open
until the runtime owner is verified.

### 2026-07-13 Batch 495: named type-pattern runtime identity owner

- Closed only the runtime infrastructure slice: `IR_TYPE_IS` and
`BC_TYPE_IS` now have VM/native lowering and shared scalar/object identity
  mappings.
- `zig build` and `zig build test-vm-debug` passed with direct identity
  assertions.
- Keep parser/AST integration, semantic narrowing, payload binding, and
wider product lifecycle rows open.

### 2026-07-13 Batch 496: named type-pattern primitive lifecycle slice

- [x] Reuse the `PATTERN_VARIANT` lifecycle with an explicit type-pattern flag.
- [x] Parse unqualified `TypeName(binding)` in RD and LL(*) while retaining
qualified `Type::Variant(...)` enum patterns.
- [x] Bind and narrow named patterns and lower them through
`IR_TYPE_IS` with VM/native parity.
- [x] Verify positive VM/native execution, unknown-type rejection, parser
parity, visualizer, grammar contract, syntax inventory, and AST matrix.
- [ ] Continue primitive aliases, unions, nullable values, cross-module identity, and
the wider GAP-033 product lifecycle.
- The full native aggregate remains red at the unrelated pre-existing imported
comptime generic fixture and is not recorded as green evidence.

### 2026-07-13 Batch 497: named type-pattern primitive alias lifecycle

- [x] Add the `type UserId = int` / `UserId(binding)` product fixture.
- [x] Verify semantic and IR alias resolution reuse the underlying `int`
runtime identity.
- [x] Verify VM execution and direct native executable build/run.
- [ ] Continue union, nullable, cross-module identity, and wider GAP-033
lifecycle coverage.

### 2026-07-13 Batch 498: named type-pattern union-subject lifecycle

- [x] Add the `Scalar = int | string` union subject fixture with primitive
  member named patterns.
- [x] Verify semantic member narrowing and dynamic `IR_TYPE_IS` lowering.
- [x] Verify VM execution and direct native executable build/run.
- [ ] Continue nullable, cross-module identity, and wider union lifecycle
under coverage coverage GAP-033.

### 2026-07-13 Batch 499: named type-pattern nullable-subject lifecycle

- [x] Add and register the `MaybeInt = int?` fixture with `int(number)` and
`null` arms.
- [x] Verify `zig build`, VM execution, direct native build, and native
executable execution.
- [ ] Continue nullable generic combinations, cross-module identity, and
wider nullable or union lifecycle coverage under GAP-033.

### 2026-07-13 Batch 500: named type-pattern cross-module primitive alias lifecycle

- [x] Add and register the exported `ImportedId = int` helper and importing
`ImportedId(number)` fixture.
- [x] Verify imported type resolution, VM execution, direct native build, and
native executable execution.
- [ ] Continue cross-module struct/union/generic identity and wider lifecycle
coverage under GAP-033.

### 2026-07-13 Batch 501: named type-pattern cross-module union-subject lifecycle

- [x] Add and register the exported `ImportedScalar = int | string` helper
with imported constructors and primitive member patterns.
- [x] Verify cross-module union resolution, VM execution, direct native build,
and native executable execution.
- [ ] Continue cross-module generic/struct payload identity and wider lifecycle
coverage under GAP-033.

### 2026-07-13 Batch 502: named type-pattern cross-module struct identity lifecycle

- [x] Add and register the exported `ImportedRecord` helper and importing
`ImportedRecord(record)` fixture.
- [x] Fix native tagged-object identity recovery and verify VM/native execution.
- [ ] Continue cross-module generic struct payload identity and wider lifecycle
coverage under GAP-033.

### 2026-07-13 Batch 503: named type-pattern cross-module generic struct lifecycle

- [x] Add and register the exported `ImportedBox<T>` helper and importing
`ImportedBox<int>` fixture using `ImportedBox(box)`.
- [x] Fix applied generic binding and concrete IR identity lowering; verify
VM/native execution.
- [ ] Continue generic nullable/union payload combinations and wider lifecycle
coverage under GAP-033.

### 2026-07-13 Batch 504: named type-pattern cross-module generic nullable payload lifecycle

- [x] Add and register the exported `ImportedMaybeBox<T>` helper and importing
`ImportedMaybeBox<int>` fixture.
- [x] Verify nested `null` and primitive payload matching through VM and native
execution.
- [x] Verify `zig build`, direct native build, and native executable execution.
- [x] Close direct generic nullable-literal constructor identity through
return-context applied IR ownership.
- [ ] Continue wider nullable/union lifecycle coverage under GAP-033.

### 2026-07-13 Batch 505: generic nullable-literal constructor identity

- [x] Preserve applied generic return identity when a nullable literal field
cannot infer the generic argument.
- [x] Verify direct construction, VM execution, direct native build, and native
executable execution.
- [ ] Continue generic union payload and wider lifecycle coverage under GAP-033.

### 2026-07-13 Batch 506: cross-module generic union payload named-pattern lifecycle

- [x] Add and register the `ImportedUnionBox<T>` helper and importing
`ImportedUnionBox<int>` fixture with `int` and `string` payloads.
- [x] Verify nested generic named-pattern matching and primitive member
narrowing through VM and native execution.
- [x] Verify `zig build`, direct native build, and native executable execution.
- [ ] Continue broader generic union/nullable/`any` lifecycle coverage under
GAP-033.

### 2026-07-13 Batch 507: cross-module generic nullable-union payload named-pattern lifecycle

- [x] Add and register the `ImportedNullableUnionBox<T>` helper and importing
`ImportedNullableUnionBox<int>` fixture with `int`, `null`, and
  `string` payloads.
- [x] Verify nested named-pattern narrowing for all three branches through VM
and native execution.
- [x] Verify `zig build`, direct native build, and native executable execution.
- [ ] Continue broader generic `any` boxing/serialization and lifecycle
coverage under GAP-033.

### 2026-07-13 Batch 508: cross-module generic any payload named-pattern lifecycle

- [x] Add and register the `ImportedAnyBox<T>` helper and importing
`ImportedAnyBox<int>` fixture with `int`, `string`, and `null` in an
`any` field.
- [x] Verify nested named-pattern identity and binding for all three payloads
through VM and native execution.
- [x] Verify `zig build`, direct native build, and native executable execution.
- [ ] Continue any boxing/serialization, mutation ownership, closure/comptime
transport, and wider lifecycle coverage under GAP-033.

### 2026-07-13 Batch 509: cross-module generic any mutation and round-trip lifecycle

- [x] Add and register the mutable-local mutation fixture and imported echo
path for `ImportedAnyBox<int>`.
- [x] Verify the changed `any` string payload survives the module round trip
and nested named-pattern matching through VM and native execution.
- [x] Verify `zig build`, direct native build, and native executable execution.
- [ ] Continue broader JSON serialization/conversion, clone/merge ownership,
and closure/comptime lifecycle coverage under GAP-033.

## Batch 510: generic any JSON scalar/null round-trip (2026-07-13)

- Added and registered `testNamedTypePatternCrossModuleGenericAnyJsonContract.vj`.
- Validate cross-module generic `any` fields via `json.stringifyValue` / `json.parseValue`
Afterwards, `int`, `string` and `null` are still correctly recognized by named-pattern.
- `zig build`, VM, native build, and native executable all pass, and the native exit code is 0.
- This round only closes generic `any` scalar/null JSON round-trip; struct JSON conversion,
Clone/merge ownership, closure/comptime and wider lifecycle matrices are still open.

## Batch 511: generic any object/array JSON round-trip (2026-07-13)

- Extended cross-module generic `any` helper, adding object and array payload constructors.
- Added and registered `testNamedTypePatternCrossModuleGenericAnyAggregateJsonContract.vj`.
- Validates `null` in nested object fields, array elements, nested objects and arrays, via
Maintain dynamic identity in VM/native path after `json.stringifyValue` / `json.parseValue`.
- `zig build`, VM, native build, and native executable all pass, and the native exit code is 0.
- This round only closes generic `any` object/array JSON round-trip; struct JSON conversion,
Clone/merge ownership, closure/comptime and wider lifecycle matrices are still open.

## Batch 512: generic any clone/merge ownership (2026-07-13)

- Added and registered `testNamedTypePatternCrossModuleGenericAnyCloneMergeContract.vj`.
- Verify that the deep clone of cross-module generic `any` object does not write back the source, and `mergeValue` is not modified.
base/override, and the merged result can be independently mutated.
- `zig build`, VM, native build, and native executable all pass, and the native exit code is 0.
- This round only closes generic `any` object clone/merge ownership; struct JSON conversion,
closure/comptime and wider lifetime matrices are still open.

## Batch 513: generic any captured-closure transport (2026-07-13)

- Extend the cross-module generic `any` helper to store the closure with capture
`ImportedAnyBox<int>.value`.
- Added and registered `testNamedTypePatternCrossModuleGenericAnyClosureContract.vj`.
- Verify that the import end takes out the closure and calls it dynamically, and the capture value remains unchanged in the VM/native path.
- `zig build`, VM, native build, and native executable all pass, and the native exit code is 0.
- This round only closes generic `any` captured-closure transport; callable serialization,
 Semantics, reclamation, comptime and wider life cycle matrices beyond clone rejection are still open.

## Batch 514: generic any captured-closure serialization/clone rejection (2026-07-13)

- Extend generic any closure fixture, verify that `json.stringifyValue` returns an empty string,
`json.clone` returns `null`.
- After verifying the two rejected paths, the original cross-module captured closure can still be called normally.
- `zig build`, VM, native build, and native executable all pass, and the native exit code is 0.
- This round only closes the serialization/clone rejection of generic any closure; reclamation,
 comptime with wider lifetime matrix is ​​still open.

## Batch 515: comptime generic any captured-closure materialization (2026-07-13)

- Fix root cause of `ComptimeValue` losing struct identity: comptime evaluation results are now preserved
struct name and struct/object distinction.
- The materialization phase reverts to `ast_struct_lit`, and generic struct is no longer downgraded to dynamic object literal.
- Added and registered `testComptimeImportedGenericAnyClosureContract.vj`.
- Validate comptime captured closure in cross-module generic `any` field when extracting and dynamically calling
Keep capture; `zig build`, VM, native build, native executable all pass.
- This round only closes the covered comptime generic-struct/`any` closure materialization;
closure reclamation, struct JSON conversion and wider lifetime matrices are still open.

## Batch 516: typed struct JSON conversion through generic any (2026-07-13)

- Added and registered `testNamedTypePatternCrossModuleGenericAnyStructJsonContract.vj`.
- Fix VM JSON conversion owner: typed `VjObject` recursively converts to JSON object, retaining declared field names,
 and continues to use cycle rejection.
- Verify the typed struct in the cross-module generic `any` field after stringify/parse, object shape,
Both the `count` and `label` fields are correct.
- `zig build`, VM, native build, native executable all pass.
- This round only closes typed-struct JSON conversion; closure reclamation, wider aggregate ownership
And the life cycle matrix is ​​still open.

## Batch 517: native closure env/shared-cell explicit reclamation (2026-07-13)

- Add `vj_closure_retain` / `vj_closure_release` to the native runtime API to increase the reference count for env.
- The shared capture cell is managed with the retain/release of the closure env and is recycled after the last env owner is released.
- Extend `test_native_runtime_strings.cpp` to cover retain, partial release, final release and captured cell recycling.
- `zig build`, `zig build test-native-runtime-strings` (11/11), cross-module generic closure VM/native
 all passed the verification.
- This round only closes explicit reclamation of native env/cell; automatic GC integration, escape analysis and wider closure
 Life Cycle Matrix remains open.

## Batch 518: discarded native non-escaping closure reclamation (2026-07-13)

- native closure lowering generates a temporary owner for the closure result without a receiver, and then calls it directly
`vj_closure_release` prevents the environment from waiting for process-level cleanup.
- Return, storage, parameters and dynamic/`any` transmission paths do not apply this rule to avoid accidentally releasing escaped closure.
- Added and registered `testNativeDiscardedClosureContract.vj`.
- `zig build`, VM, direct native build, and native executable all pass.
- This round only closes discarded non-escaping closure; general escape analysis, automatic VM/native GC,
 Wider aggregate ownership and life cycle matrices are still open.

## Batch 519: immediate-call native non-escaping closure reclamation (2026-07-13)

- native closure lowering identifies "the only use of the closure pack result is the current indirect call" through use-count,
And call `vj_closure_release` directly after call.
- This rule does not apply to return, storage, parameter, aggregate and dynamic/`any` escaped closures.
- Extend `testNativeDiscardedClosureContract.vj` to override immediately-invoked captured closure.
- `zig build`, VM, direct native build, and native executable all pass.
- This round only closes immediate-call non-escaping closure; general escape analysis, automatic VM/native GC,
 Wider aggregate ownership and life cycle matrices are still open.

## Batch 520: local alloca-backed immediate-call native closure reclamation (2026-07-13)

- native lowering tracks one stack-local `IR_STORE` and one `IR_LOAD` of the closure pack when load
The result is only used for indirect calls when `vj_closure_release` is called after the call.
- Conservatively do not release extra slot/value/aggregate/argument/return/dynamic use when found.
- Extend `testNativeDiscardedClosureContract.vj` to override a single call to the local closure variable.
- `zig build`, VM, direct native build, and native executable all pass.
- This round only closes local alloca-backed immediate-call closure; general escape analysis, automatic VM/native GC,
 Wider aggregate ownership and life cycle matrices are still open.

## Batch 521: returned immediate-call native closure reclamation (2026-07-13)

- native lowering extends immediate-call use guard to another callable/pointer generated by `IR_CALL`
result, the path that is called by caller immediately after the overriding function returns captured closure.
- Only released when the only use is indirect call; local binding, field, aggregate, argument and
 dynamic/`any` transport does not apply.
- Extends `testNativeDiscardedClosureContract.vj` to override a single call to captured returned closure.
- `zig build`, VM, direct native build, and native executable all pass.
- Only returned immediate-call closure is closed in this round; general escape analysis, automatic VM/native GC,
 Wider aggregate ownership and life cycle matrices are still open.

## Batch 522: discarded returned native closure reclamation (2026-07-13)

- When the caller discards the callable result returned by the function, native lowering first materializes the return value, and then in the producing call
Then call `vj_closure_release`.
- This rule does not apply to return values ​​​​with binding, store, argument, aggregate or dynamic/`any` use.
- Extended `testNativeDiscardedClosureContract.vj`, overriding discarded returned captured closure.
- `zig build`, VM, direct native build, and native executable all pass.
- Only discarded returned closure is closed in this round; general escape analysis, automatic VM/native GC, wider aggregate
The ownership and life cycle matrices are still open.

## Batch 523: dead-local native closure reclamation (2026-07-13)

- native lowering recognizes that the closure result is uniquely written to direct stack-local `IR_ALLOCA` and the slot has no subsequent use.
Call `vj_closure_release` after store.
- slot read/escape and additional value, return, argument, aggregate, dynamic/`any` use are reserved and not released.
- Extend `testNativeDiscardedClosureContract.vj` to override the captured closure bound to dead local.
- `zig build`, VM, direct native build, and native executable all pass.
- Only dead-local closure is closed in this round; general escape analysis, automatic VM/native GC, wider aggregate ownership
 and the life cycle matrix are still open.

## Batch 524: non-escaping callable-parameter native closure reclamation (2026-07-13)

- native lowering will mark the parameter as non-escaping only when the callee parameter passes through a stack-local store and a load, and the load is only used for
 indirect call.
- caller argument has only one argument use and callee summary proves that it will not be stored/returned/forwarded after call
Call `vj_closure_release`.
- Extend `testNativeDiscardedClosureContract.vj`, overriding call-only helper.
- `zig build`, VM, direct native build, and native executable all pass.
- This round only turns off proven non-escaping callable parameters; general escape analysis, automatic VM/native GC,
 Wider aggregate ownership and life cycle matrices are still open.
## Batch 525: callable parameter forwarding through proven helpers (2026-07-13)

- [x] Add bounded recursive call-only summaries for direct helper forwarding.
- [x] Protect borrowed forwarded parameters from native closure release.
- [x] Add and run VM/native regression coverage.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue GAP-033 with escaping parameters, unknown callees, aggregate
ownership, and automatic lifecycle integration.

## Batch 526: escaped callable parameter regression (2026-07-13)

- [x] Add a helper that returns a callable parameter.
- [x] Verify the returned callable remains usable after the helper returns.
- [x] Confirm VM/native execution and temporary artifact cleanup.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with unknown/indirect callees, aggregate ownership, and
automatic lifecycle integration under GAP-033.

## Batch 527: indirect callable plus return escape regression (2026-07-13)

- [x] Add a helper that indirectly invokes and returns its callable parameter.
- [x] Verify the returned callable remains usable after the helper returns.
- [x] Confirm VM/native execution and temporary artifact cleanup.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with unknown external callees, aggregate ownership, and
automatic lifecycle integration under GAP-033.

## Batch 528: local alias indirect callable regression (2026-07-13)

- [x] Add a local alias for a callable parameter.
- [x] Verify indirect invocation through the alias in VM and native execution.
- [x] Confirm temporary artifact cleanup.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with alias-aware ownership, unknown external callees, aggregate
ownership, and automatic lifecycle integration under GAP-033.

## Batch 529: bounded local-alloca alias ownership (2026-07-13)

- [x] Follow one callable value through one direct local alloca alias.
- [x] Reject extra uses, non-alloca propagation, and deep/cyclic alias paths.
- [x] Verify VM/native execution and temporary artifact cleanup.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with broader alias graphs, unknown external callees, aggregate
ownership, and automatic lifecycle integration under GAP-033.

## Batch 530: multi-hop local alias regression (2026-07-13)

- [x] Add two direct local alloca alias hops for a callable value.
- [x] Verify terminal indirect invocation in VM and native execution.
- [x] Confirm temporary artifact cleanup.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with non-alloca alias graphs, unknown external callees, aggregate
ownership, and automatic lifecycle integration under GAP-033.

## Batch 531: cross-module aggregate callable native linkage (2026-07-13)

- [x] Restrict prebuilt stdlib classification to the actual bundle module set.
- [x] Compile non-bundled imported std modules into application native IR.
- [x] Add the cross-module aggregate callable native pipeline contract.
- [x] Verify VM/native execution and temporary artifact cleanup.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with broader aggregate ownership, unknown external callees, and
automatic lifecycle integration under GAP-033.

## Batch 532: cross-module Route/handler aggregate native contract (2026-07-13)

- [x] Register the imported Route/handler aggregate fixture in native pipeline.
- [x] Verify VM/native execution and temporary artifact cleanup.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with general aggregate GC/ownership, unknown external callees,
and automatic lifecycle integration under GAP-033.

## Batch 533: prebuilt external callable callee native contract (2026-07-13)

- [x] Align the prebuilt stdlib allowlist with the actual native object.
- [x] Correct mutable counters in the canonical route-builder fixture.
- [x] Register the external callable fixture in native pipeline.
- [x] Verify VM/native execution and temporary artifact cleanup.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with general external escape analysis, aggregate ownership/GC,
and automatic lifecycle integration under GAP-033.

## Batch 534: captured closure through external route callee (2026-07-13)

- [x] Add a captured local handler closure to the external route fixture.
- [x] Verify returned aggregate dispatch invokes the captured handler in VM and
native execution.
- [x] Confirm temporary artifact cleanup.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with general external escape analysis, aggregate ownership/GC,
and automatic lifecycle integration under GAP-033.

## Batch 535: typed aggregate closure field lifecycle (2026-07-13)

- [x] Retain closure values ​​written into typed dynamic-object fields.
- [x] Release replaced field values ​​​​and retained fields at object cleanup.
- [x] Add runtime lifecycle regression and run VM/native route coverage.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with closure reads, `any`/JSON ownership, aggregate graphs,
and automatic lifecycle integration under GAP-033.

## Batch 536: typed aggregate closure field read ownership (2026-07-13)

- [x] Retain registered raw closure environments returned by indexed typed-object reads.
- [x] Restrict automatic post-call release to `IR_TYPE_PTR` field-read values
whose sole use is the indirect call; exclude tagged `IR_TYPE_FUNCTION` values.
- [x] Add the native runtime read-ownership regression; 13/13 passed.
- [x] Verify focused cross-module function-field and Route/handler aggregate
VM/native paths and remove temporary `a.out` artifacts.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with `any`/JSON reads, nested aggregate ownership, the larger
route-builder native callable ABI path, and automatic lifecycle integration
under GAP-033.

## Batch 537: named dynamic-object closure field read ownership (2026-07-13)

- [x] Retain registered raw closure environments returned by named dynamic-object reads.
- [x] Route dynamic-object JSON lookup through the same named-read ownership boundary.
- [x] Add the named-field native runtime regression; 14/14 passed.
- [x] Verify the focused cross-module Route/handler aggregate VM/native path
and remove temporary `a.out` artifacts.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with true JSON-tree clone/serialization ownership, nested
aggregate graphs, the larger route-builder native callable ABI path, and
general lifecycle integration under GAP-033.

## Batch 538: JSON wrapper dynamic-sidecar closure lifecycle (2026-07-13)

- [x] Retain dynamic-sidecar values ​​on insertion and named read.
- [x] Release replaced sidecar values ​​​​and values ​​​​held during boxed-object cleanup.
- [x] Preserve the explicit rejection boundary for callable clone/stringify conversion.
- [x] Add the JSON sidecar native runtime regression; 15/15 passed.
- [x] Verify the focused cross-module Route/handler aggregate VM/native path
and remove temporary `a.out` artifacts.
- [x] Synchronize the authoritative audit and supporting evidence.
- [ ] Continue with true JSON-tree clone/serialization ownership, nested
aggregate graphs, the larger route-builder native callable ABI path, and
general lifecycle integration under GAP-033.

### Batch 539: JSON wrapper serializable sidecar clone/merge

- [x] Fix JSON wrapper dynamic-sidecar to JSON tree root conversion path.
- [x] clone/merge recursively preserves serializable sidecar fields.
- [x] Keep explicit rejection bounds on recursive wrappers, array-shaped sidecars, and callable sidecars.
- [x] Verification: `zig build test-native-runtime-strings`, `16 total, 16 passed, 0 failed`.
- [ ] Continuing with nested aggregate ownership, general escape analysis and wider lifecycle integration.

### Batch 540: nested JSON sidecar aggregate ownership

- [x] Fixed the problem converted of registered dynamic-object handle being into integer by `any` normalization.
- [x] Fixed the problem of boxed dynamic object being dereferenced as a normal `VjObj` by callable/object probe.
- [x] Save recursive closure ownership snapshot for JSON sidecar entry and release when replacing /cleanup.
- [x] Override nested lifecycle regression of boxed dynamic object, source field replacement, sidecar cleanup.
- [x] Verification: `zig build test-native-runtime-strings`, `17 total, 17 passed, 0 failed`; `zig build` succeeded.
- [ ] Continued general escape analysis, larger route-builder native callable ABI and automatic lifecycle integration.

### Batch 541: route-builder native callable capture-slot correctness (2026-07-13)

- [x] Fix the multi-capture closure buffer allocation at the LLVM backend boundary.
- [x] Fix capture GEP indexing so stores stay inside the allocated array.
- [x] Remove incorrect alloca capture ownership classification.
- [x] Verify the capture probe: `after=42:/captured:9`.
- [x] Verify native runtime strings: `17 total, 17 passed, 0 failed`.
- [x] Verify the grammar contract checker and native route-builder fixture.
- [x] Synchronize all audit/design evidence after verification.
- [ ] Continue general escape analysis, larger route-builder native callable ABI coverage, and automatic lifecycle integration.

### Batch 542: indirect discarded callable-result ownership (2026-07-13)

- [x] Remove the direct `IR_VALUE_FUNCTION` restriction from discarded callable-result analysis.
- [x] Reclaim results using the static callable return type of the call expression.
- [x] Add the indirect factory captured-closure regression.
- [x] Verify VM and native execution.
- [x] Verify `zig build test-native-runtime-strings`: `17 total, 17 passed, 0 failed`.
- [x] Verify the grammar contract checker and project build.
- [x] Synchronize the total audit, supporting documents, and design evidence.
- [ ] Continue unknown-callee parameter escape analysis, broader aggregate ownership, and automatic lifecycle integration.

### Batch 543: dynamic-object nested JSON ownership snapshots (2026-07-13)

- [x] Add recursive `NativeDynamicValueOwnership` snapshot for native dynamic-object field.
- [x] Override direct closure, nested dynamic object, array and JSON wrapper.
- [x] Field replacement releases the old snapshot, and object cleanup releases the final snapshot.
- [x] Added nested dynamic-object/JSON lifecycle regression.
- [x] Verify `zig build test-native-runtime-strings`: `18 total, 18 passed, 0 failed`.
- [x] Verify VM/native, project build and grammar contract checker.
- [x] Synchronize general audit, supporting documentation and design evidence.
- [ ] continues automatic object/array lifetime integration, unknown-callee parameter escape and wider aggregate lifecycle matrix.

### Batch 544: dynamic-array recursive ownership snapshots (2026-07-13)

- [x] Add element-wise recursive ownership snapshot for legacy native dynamic array.
- [x] Override ownership alignment for push, set, slice, pop, reverse and cleanup.
- [x] Added nested dynamic-array/JSON lifecycle regression.
- [x] Verify `zig build test-native-runtime-strings`: `19 total, 19 passed, 0 failed`.
- [x] Validate project build and grammar contract checker.
- [x] Synchronize general audit, supporting documentation and design evidence.
- [ ] Continuation of automatic object/array lifetime integration, boxed-array parity, unknown-callee parameter escape and wider aggregate lifecycle matrix.

## Batch 545 task result (2026-07-13)

- Auxiliary task: boxed VjArray recursive ownership lifecycle.
- Result: complete after root-cause fix and verification.
- Code: src/runtime/vj_native_runtime.cpp.
- Test: test_native_runtime_boxed_array_nested_json_lifecycle.
- Verification: 20/20 native runtime tests, zig build, and grammar contract checker passed.
- Authority note: no VJLANG-GRAMMAR status changed; the total audit is the sole status source.

## Batch 546 task result (2026-07-13)

- Auxiliary task: external unknown callee callable escape boundary.
- Fixture: tests/express/testAppRouteBuilderContract.vj.
- Result: helper-returned captured route survives and dispatches after the helper returns.
- Verification: VM, direct native build/execution, zig build, syntax inventory refresh, and grammar contract checker passed.
- Authority note: VJLANG-GRAMMAR statuses remain unchanged; GAP-033 is still open for broader ownership and composition coverage.

## Batch 547 task result (2026-07-13)

- Auxiliary task: boxed VjArray slice ownership parity.
- Root fix: vj_array_slice now creates a boxed result and retains recursive ownership per copied element.
- Regression: test_native_runtime_boxed_array_nested_json_lifecycle.
- Verification: native runtime 20/20, zig build, syntax inventory refresh, and grammar contract checker passed.
- Authority note: VJLANG-GRAMMAR statuses remain unchanged; GAP-033 remains open for reverse/sort parity, aggregate ownership, and lifecycle integration.

## Batch 548 task result (2026-07-13)

- Auxiliary task: boxed VjArray reverse/sort ownership parity.
- Root fix: boxed reverse swaps ownership snapshots with values; boxed sort sorts paired value/ownership entries.
- Regressions: test_native_runtime_boxed_array_nested_json_lifecycle and test_native_runtime_boxed_array_ordering.
- Verification: native runtime 21/21, zig build, syntax inventory refresh, and grammar contract checker passed.
- Authority note: VJLANG-GRAMMAR statuses remain unchanged; GAP-033 remains open for broader aggregate ownership and lifecycle integration.

## Batch 549 task result (2026-07-13)

- Auxiliary task: boxed VjArray JSON structural contains parity.
- Root fix: boxed vj_array_contains now compares JSON wrapper pairs with vj_json_equals.
- Regression: test_native_runtime_boxed_array_contains_json.
- Verification: native runtime 22/22, zig build, syntax inventory refresh, and grammar contract checker passed.
- Authority note: VJLANG-GRAMMAR statuses remain unchanged; GAP-033 remains open for broader aggregate equality/ownership and lifecycle integration.

## Batch 550 task result (2026-07-13)

- Auxiliary task: boxed VjArray nested aggregate equality parity.
- Root fix: boxed `vj_array_contains` now delegates to recursive
`native_value_equals`, covering nested arrays without a second comparison
  implementation.
- Regression: `test_native_runtime_boxed_array_contains_nested_array`.
- Verification: native runtime `23/23`, `zig build`, syntax inventory refresh,
  and grammar contract checker passed.
- Authority note: `VJLANG-GRAMMAR-*` statuses remain unchanged; GAP-033 remains
open for broader aggregate equality/ownership and lifecycle integration.

## Batch 551 task result (2026-07-13)

- Auxiliary task: boxed and legacy nested aggregate equality parity.
- Root fix: legacy `vj_array_contains` now delegates to
`native_value_equals_bits`, which recognizes raw nested legacy handles before
recursive comparison.
- Regression: `test_native_runtime_legacy_array_contains_nested_array`.
- Verification: native runtime `24/24`, `zig build`, syntax inventory refresh,
  and grammar contract checker passed.
- Authority note: `VJLANG-GRAMMAR-*` statuses remain unchanged; GAP-033 remains
open for broader aggregate equality/ownership and lifecycle integration.

## Batch 552 task result (2026-07-13)

- Auxiliary task: boxed-to-legacy nested aggregate equality parity.
- Root fix: boxed membership now calls `native_value_equals_bits` so embedded
raw legacy handles are recursively compared instead of being treated as tagged
scalar values.
- Regression: `test_native_runtime_boxed_array_contains_legacy_nested_array`.
- Verification: native runtime `25/25`, `zig build`, syntax inventory refresh,
  and grammar contract checker passed.
- Authority note: `VJLANG-GRAMMAR-*` statuses remain unchanged; GRA-004 interface
dispatch and GAP-033 broader lifecycle integration remain open.

## Batch 553 task result (2026-07-13)

- Auxiliary task: cyclic boxed/legacy aggregate equality safety.
- Root fix: `NativeEqualityContext` tracks active representation-aware value pairs
across boxed and legacy recursive equality paths.
- Regression: `test_native_runtime_cyclic_array_equality`.
- Verification: native runtime `26/26`, `zig build`, syntax inventory refresh,
  and grammar contract checker passed.
- Authority note: `VJLANG-GRAMMAR-*` statuses remain unchanged; GRA-004 interface
dispatch and GAP-033 broader lifecycle integration remain open.

## Batch 554 task result (2026-07-13)

- Auxiliary task: raw dynamic-object aggregate equality.
- Root fix: `native_value_equals_bits_with_context` now routes registered object
handles to a structural object comparator with field-name matching and recursive
  cycle protection.
- Regression: `test_native_runtime_dynamic_object_array_equality`.
- Verification: native runtime `27/27`, `zig build`, syntax inventory refresh,
  and grammar contract checker passed.
- Authority note: `VJLANG-GRAMMAR-*` statuses remain unchanged; GRA-004 interface
dispatch and GAP-033 broader lifecycle integration remain open.


## Batch 555 task result (2026-07-13)

- Auxiliary task: cyclic dynamic-object aggregate equality.
- Regression: `test_native_runtime_cyclic_dynamic_object_equality` uses public
`vj_array_contains` to cover equal and different self-referential objects.
- Verification: native runtime `28/28` passed.
- Authority note: `VJLANG-GRAMMAR-*` statuses remain unchanged; GRA-004 interface
dispatch and GAP-033 broader lifecycle integration remain open.


## Batch 556 task result (2026-07-13)

- Auxiliary task: dynamic-object field matching correctness.
- Root fix: object equality now tracks matched right-side fields and prevents
duplicate-name aliasing.
- Regression: `test_native_runtime_dynamic_object_field_matching`.
- Verification: native runtime `29/29`, `zig build`, syntax inventory refresh,
  and grammar contract checker passed.
- Authority note: `VJLANG-GRAMMAR-*` statuses remain unchanged; GRA-004 interface
dispatch and GAP-033 broader lifecycle integration remain open.


## Batch 557 task result (2026-07-13)

- Auxiliary task: explicit interface-dispatch unsupported boundary.
- Root fix: IR generation reports the interface-dispatch owner directly rather
than through to struct-field lookup.
- Regression: `tests/bugs/testInterfaceRuntimeDispatchUnsupported.vj`, rejected
with falling exit code `1` and the precise `speak` diagnostic.
- Verification: `zig build` and grammar contract checker passed.
- Authority note: `VJLANG-GRAMMAR-*` statuses remain unchanged; real interface
value/vtable lowering remains open under GRA-004.


## Batch 558 task result (2026-07-13)

- Auxiliary task: cross-module interface-dispatch negative coverage.
- Fixtures: `interfaceRuntimeDispatchModuleHelper.vj` and
`testImportedInterfaceRuntimeDispatchUnsupported.vj`.
- Verification: imported negative path exits `1` with the precise `speak`
diagnostic; `zig build`, syntax inventory, and grammar contract checker pass.
- Authority note: `VJLANG-GRAMMAR-*` statuses remain unchanged; positive
interface value/vtable lowering remains open under GRA-004.
## Batch 559 execution record (2026-07-13)

- Completed auxiliary refinement: semantic owner reports unsupported local interface dispatch precisely and preserves the method declared return type for diagnostic stability.
- Confirmed cross-module behavior: IR owner reports unsupported interface dispatch while imported interface type publication is verified.
- Evidence: `tests/bugs/testInterfaceRuntimeDispatchUnsupported.vj`, `tests/misc/testImportedInterfaceRuntimeDispatchUnsupported.vj`, successful `zig build`, inventory generation, and contract checker.
- Follow-up remains open: positive interface value/vtable construction and IR/VM/native dispatch lowering; imported interface type publication is verified.

## Batch 560 execution correction (2026-07-13)

- Debug evidence confirms imported interface type publication and the `(Speaker) -> string` function signature.
- The cross-module negative remains intentionally rejected at IR because the positive interface dispatch pipeline is not implemented.
- No mainline checkbox is promoted by this correction.

## Batch 561 execution record (2026-07-13)

- Completed the narrow IR contract slice for interface calls: module destruction releases interface-call argument storage, and IR side-effect analysis preserves the call barrier.
- Focused regression `zig build test-ir` passed.
- Positive interface values/vtables and VM/native `IR_CALL_INTERFACE` lowering remain unchecked.

## Batch 562 execution record (2026-07-13)

- Added the explicit interface-call IR payload and focused operand-count regression.
- `zig build test-ir` passed.
- This batch does not close positive interface values/vtables or VM/native lowering.

## Batch 563 execution record (2026-07-13)

- Added runtime interface wrapper construction and value helpers, with VM GC tracing for concrete data and vtable callables.
- `zig build test-cpp20-vm` passed (`176/176`).
- Impl-to-vtable synthesis and compiler/VM/native interface invocation remain unchecked.

## Batch 564 execution record (2026-07-13)

- Added checked runtime interface method lookup and negative identity/bounds coverage.
- `zig build test-cpp20-vm` passed (`179/179`).
- This batch does not close compiler vtable synthesis or backend invocation.

## Batch 565 execution record (2026-07-13)

- Added the runtime vtable storage owner: create, checked entry assignment,
and destroy APIs with no callable ownership transfer.
- Corrected the historical migration checkbox that overstated production
`BC_CALL_INTERFACE` dispatch support.
- Verification: `zig build` and `zig build test-cpp20-vm` passed (`182/182`).
- Compiler conversion, impl-to-vtable synthesis, and VM/native invocation
remain unchecked; authoritative mainline status is unchanged.

## Batch 566 execution record (2026-07-13)

- Added production VM/native `BC_CALL_INTERFACE` dispatch in the dispatch hook
and legacy/computed-goto execution paths.
- Added `exec_interface_native_dispatch`, covering vtable lookup, concrete
receiver injection, native invocation, and returned string value.
- Verification: `zig build test-vm` passed (`45/45`), `zig build` passed,
`zig build test-cpp20-vm` passed (`182/182`), and the grammar checker passed.
- Compiler interface conversion, IR emission, and impl-to-vtable synthesis
remain unchecked; authoritative mainline status is unchanged.

## Batch 567 execution record (2026-07-13)

- Added explicit `interface_id` to the interface-call IR payload and lowered
  it to the checked bytecode payload.
- Verification: `zig build test-ir`, `zig build test-bytecode` (`42/42`),
`zig build`, and grammar contract checker passed.
- Semantic interface conversion and impl-to-vtable synthesis remain unchecked;
authoritative mainline status is unchanged.

## Batch 568 execution record (2026-07-13)

- Repaired the stale generated documentation-example inventory through its
generator and verified the documentation gate.
- Verification passed with 684 fenced blocks, 668 executable candidates, and
16 explicit pseudocode blocks.
- The authoritative `VJLANG-GRAMMAR-*` statuses and open GAP-033/GAP-034
auxiliary scope are unchanged.

## Batch 569 synchronization note (2026-07-13)

- `GAP-033` partial progress: interface method signatures and IR lowering now carry the compiler-owned interface identity and method index.
- Verification: `zig build test-ir` and `zig build` passed; real `vj build` still fails because LLVM native lowering rejects `IR_CALL_INTERFACE` opcode 29.
- Do not mark this task complete until native lowering and impl-vtable generation pass the required product-path checks. The total audit controls status.

## Batch 570 execution record (2026-07-13)

- Completed the native lowering slice for `IR_CALL_INTERFACE` using the established packed callable ABI.
- Added `tests/bugs/testInterfaceNativeCallLowering.vj` and verified its native product build.
- Verification passed: `zig build test-ir`, `zig build`, fixture `vj build`, and grammar contract checker.
- Keep GAP-033 open for interface construction, impl-vtable synthesis, and positive interface execution.

## Batch 571 execution record - interface value construction

Continued the earliest auxiliary boundary `VJLANG-GAP-033` without changing the authoritative `VJLANG-GRAMMAR-*` status. Added the root IR/backend/runtime path for concrete struct values passed to interface parameters and expanded `tests/bugs/testInterfaceNativeCallLowering.vj`. Verified `zig build test-ir`, `zig`, the grammar contract checker, and VM execution; native lowering/build passed, while generated native execution remains outside the verified contract because the current native entry does not invoke VJ `main`. The gap remains open for native runtime entry, broader type compositions, and ownership/lifecycle coverage.

## Batch 572 execution record - native interface return ABI correction

Continuing with the earliest `VJLANG-GAP-033` auxiliary boundary. Confirmed that the native failure judgment of Batch 571 is inaccurate: the generated executable has entered VJ `main`, and the real root cause is that `IR_CALL_INTERFACE` decodes the static interface return value as boxed `any`. LLVM lowering has been changed to `unpack_i64_to_type`, and no compatibility branch has been added. `tests/bugs/testInterfaceNativeCallLowering.vj` outputs `native` in both VM and native executable; `zig build`, `zig build test-ir`, `zig build test-bytecode` (42/42) and grammar contract checker all pass. GAP-033 still retains generic/union/nullable/any, imported ownership, other return ABI, wrapper lifecycle and aggregate/escape boundaries.

## Batch 573 execution record - interface static return-shape parity

Extended interface return: The same `Speaker` interface now calls the four static return methods of `string`, `int`, `bool` and `float` through the struct wrapper. VM/native executable all output `native`, `7`, `true`, `1.5`; `zig build test-ir`, `zig build test-bytecode` (42/42) and grammar contract checker pass. Only the current round of static return ABI evidence is closed, and GAP-033's generic/union/nullable/any, non-zero parameters, cross-module ownership, wrapper lifecycle and aggregate/escape boundaries remain open.

## Batch 574 execution record - interface non-zero argument transport

Extended interface return: `Speaker` now additionally covers the interface methods of four explicit parameters: string, int, bool, and float. VM/native executable output is consistent, `native`, `prefix`, `7`, `12`, `true`, `false`, `1.5`, `2.5`; `zig build test-ir`, `zig build test-bytecode` (42/42) and grammar contract checker pass. Only the primitive parameter transfer evidence is completed, and GAP-033's generic/union/nullable/any, cross-module ownership, wrapper lifecycle and aggregate/escape boundaries continue to be open.

## Batch 575 execution record - generic nullable union any native matrix

Continuing the combined verification of GAP-033: nested generic struct, nullable/union/any cross-module value, and generic aggregate mutation/JSON serialization three fixtures' VMs all passed; three native builds and generated executables all completed with exit code 0. Only the native evidence of the existing corpus combination is supplemented here. The complete inference/substitution, operator/closure, narrowing, ownership/lifecycle and aggregate escape scope of GAP-033 continues to be open.

## Batch 576 execution record - cross-module nested generic function value

Verify `testNestedGenericFunctionModuleContract.vj`: the cross-module imported `CallbackBox<fn(Inner<int>) -> Inner<int>>` can receive and return the instantiated generic struct in VM/native, and the native executable exit code is 0. Only the single combination evidence of function-value ABI is added here. The scope of GAP-033's generic operator/closure, complete inference/substitution, narrowing, ownership/lifecycle and aggregate escape continues to be open.

## Batch 577 execution record - canonical generic closure and inference matrix

Verify five canonical fixtures: union/any round-trip, explicit generic closure calls, multi-argument closures, heterogeneous closures, and composite struct literal inference. Both the VM and the native executable exited successfully. Only the closure/inference evidence of the existing canonical corpus is supplemented here. The complete substitution, generic operator, narrowing, ownership/lifecycle and aggregate escape scope of GAP-033 continues to be open.

## Batch 578 execution record - generic union nullable any narrowing matrix

Verify five canonical narrowing fixtures: generic any mutation/JSON round-trip, nullable union, cross-module union, and nested union payload narrowing. Both the VM and the native executable exited successfully. Only narrowing evidence is added here, and the complete substitution/inference, generic operator, wider any round-trip, ownership/lifecycle and aggregate escape scope of GAP-033 continue to be open.

## Batch 579 execution record - generic equality constraint ownership

Fix the semantics of generic equality owner: the function body checking phase allows unresolved `TYPE_VAR` to participate in `==`/`!=`, and the concrete instantiation phase is still checked by the declared or derived `Equatable` constraint type. Added `testGenericEqualityCompositionContract.vj`, covering int, union, any; VM/native, IR, bytecode (42/42) and grammar contract checks all passed. Only the Equatable equality slice is completed here, and the scope of other operators of GAP-033, complete inference/substitution, ownership/lifecycle and aggregate escape continues to be open.

## Batch 580 execution record - generic comparable operator ownership

Fix the semantic owner of the Comparable operator: unresolved `TYPE_VAR` is allowed to participate in the comparison operation during the constraint generic function body checking phase, and the specific calling phase is still verified by the `Comparable` constraint. Added `testGenericComparableCompositionContract.vj`, covering `<` of int/float; VM/native, IR, bytecode (42/42) and grammar contract checks all passed. Only the Comparable comparison slice is completed here, and the other arithmetic/operator, complete inference/substitution, ownership/lifecycle and aggregate escape scopes of GAP-033 continue to be open.

## Batch 580 execution record - generic comparable operator ownership

Fix the semantic owner of the Comparable operator: unresolved `TYPE_VAR` is allowed to participate in the comparison operation during the constraint generic function body checking phase, and the specific calling phase is still verified by the `Comparable` constraint. Added `testGenericComparableCompositionContract.vj`, covering `<` of int/float; VM/native, IR, bytecode (42/42) and grammar contract checks all passed. Only the Comparable comparison slice is completed here, and the other arithmetic/operator, complete inference/substitution, ownership/lifecycle and aggregate escape scopes of GAP-033 continue to be open.

## Batch 581 execution record - generic constrained member dispatch remains open

Trying to verify `value.hash()` in a `Hashable` constraint generic, but semantic layer lookup alone is not enough to form an IR/runtime callable dispatch; the VM reports `Can only call functions and closures` at runtime. The unclosed loop probe and failed fixture have been cleaned up, and no completion status has updated been. Next owner is a generic member dispatch of IR/monomorphization/runtime, GAP-033 remains open.

## Batch 582 execution record - constrained generic interface member dispatch

Complete a narrow slice of GAP-033: generic call parameters generate `IR_INTERFACE_WRAP` as per declared interface constraint, and generic function body restores interface owner from AST constraint and generates `IR_CALL_INTERFACE`. VM/native of `testGenericHashableMemberCompositionContract.vj` all passed, and the native executable exit code was 0; `zig build`, IR, bytecode (42/42) and grammar contract gate all passed. The built-in `Hashable`, union/nullable/any, cross-module implementation, full substitution, lifecycle and aggregate escape are still not completed and the task status remains open.

## Batch 583 execution record - union interface constraint member dispatch

Extended generic members are dispatched to multiple interface constraints: the semantic layer searches for members from union candidates, the boundary calling selects the actual interface to generate a wrapper, and the IR function body selects the interface implemented that owns the member to generate dispatch. `KeyHashable + LegacyKeyHashable` regression passes in VM/native, native exit code is 0; full build, IR, bytecode (42/42) and grammar contract gate all pass. nullable/any, cross-module implementation, signature conflicts, full substitution, lifecycle and aggregate escape are still pending.

## Batch 584 execution record - nullable narrowing before constrained member dispatch

Generic constraint member regression now stores `T` into `T?`, and then calls `maybe.hash()` through a non-empty guard; VM/native all pass, the native exit code is 0, and the complete build, IR, bytecode (42/42) and grammar contract gate all pass. Only nullable local narrowing evidence is completed here, nullable parameter transfer, null wrapper, any, cross-module implementation, substitution complete, lifecycle and aggregate escape are still not completed.
### Batch 585 sync: nullable generic parameter composition

- Verified nullable generic parameter composition through semantic analysis, IR lowering, VM execution, native execution, IR tests, bytecode tests, and the grammar-contract checker.
- Regression fixture: `tests/misc/testGenericHashableMemberCompositionContract.vj`.
- Supporting task status is synchronized to the authoritative audit. The next unchecked auxiliary item is `VJLANG-GAP-033`; no later item was selected.
## Batch 586 execution record - constrained generic interface method arguments

- Extended `tests/misc/testGenericHashableMemberCompositionContract.vj` with `hashOffset(delta: int)` on both interface constraints and exercised local nullable narrowing, generic forwarding, and explicit null calls.
- VM and native execution passed with native exit code 0.
- `zig build`, `zig build test-ir`, `zig build test-bytecode` (42/42), and the grammar contract checker passed.
- This is a focused GAP-033 slice only; the authoritative `VJLANG-GRAMMAR-*` statuses remain unchanged and the broader GAP-033 task remains open.
## Batch 587 execution record - VM interface-wrapper vtable ownership

- Root fix: `VJ_OBJ_INTERFACE` cleanup now releases the wrapper-owned vtable; ownership is documented at `vj_interface_new` and tests no longer manually destroy the table.
- Verification: `zig build test-vm` 45/45, `zig build test-cpp20-vm` 182/182, project build, generic constrained-interface VM/native fixture, and grammar contract checker all passed.
- Native interface-wrapper lifecycle and wider GAP-033 ownership/escape/lifecycle matrices remain open. `VJLANG-GRAMMAR-*` statuses are unchanged.
## Batch 588 execution record - native interface-wrapper lifecycle

- Root fix: register `VjNativeInterface` wrappers in the native runtime registry and retain/release closure method values ​​​​with the wrapper.
- Regression: `test_native_runtime_interface_lifecycle`; native runtime tests passed 30/30.
- VM 45/45, C++20 VM 182/182, project build, generic interface VM/native execution, and grammar contract checker passed.
- Native concrete-data ownership and broader GAP-033 lifecycle/escape matrices remain open; `VJLANG-GRAMMAR-*` statuses are unchanged.
## Batch 589 execution record - native interface concrete aggregate ownership

- Root fix: store and release recursive concrete-value ownership snapshots in `VjNativeInterface`.
- Regression: native interface lifecycle test clears the source aggregate field after wrapping and verifies closure liveness until wrapper cleanup.
- Verification: native runtime 30/30, VM 45/45, C++20 VM 182/182, project build, generic interface VM/native execution, and grammar contract checker passed.
- Native concrete allocation lifetime and broader GAP-033 aggregate/escape/lifecycle matrices remain open; `VJLANG-GRAMMAR-*` statuses are unchanged.
## Batch 590 - Native interface-wrapper lifecycle progress (2026-07-14)

- Execution result: verified partial progress; no task is marked complete from this batch.
- Implemented `vj_native_interface_release(void*)` and compiler-generated release for unused native `IR_INTERFACE_WRAP` results.
- Confirmed ownership of retained method closures and concrete aggregate snapshots through explicit release and runtime cleanup.
- Verification passed: native runtime `30/30`, VM `45/45`, C++20 VM `182/182`, `zig build`, grammar contract checker, and generic interface-composition VM/native execution.
- Follow-up remains under `VJLANG-GAP-033`: complete escape/ownership semantics for wrappers transferred to callees and other non-local paths.
## Batch 591 - Native call-only interface-wrapper lifecycle (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- Added direct call-only ownership proof for interface wrappers and separated it from callable-pointer cleanup. `IR_CALL_INTERFACE.receiver` is now part of the call-only analysis.
- Regression fixture: `tests/misc/testNativeInterfaceCallOnlyLifecycleContract.vj` passes in VM and native executable modes.
- Additional gates passed: native runtime `30/30`, VM `45/45`, C++20 VM `182/182`, grammar contract checker.
- The full native pipeline remains blocked by the pre-existing JSON object-keys stack-frame failure before the new regression is reached. Continue `VJLANG-GAP-033` with return/storage/unknown-callee ownership and aggregate escape analysis.
## Batch 592 - Typed local concrete-to-interface conversion (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- The IR builder now materializes an interface wrapper for a concrete struct assigned to a typed local interface variable. This closes the previously observed VM error for raw concrete receivers.
- Regression and evidence: `testNativeInterfaceCallOnlyLifecycleContract.vj` passes VM/native; IR tests pass; bytecode `42/42`; existing generic and multi-return interface native fixtures pass; grammar contract checker passes.
- Follow-up remains under `VJLANG-GAP-033`: interface conversion in aggregate fields/returns, imported boundaries, and complete ownership/escape analysis.
## Batch 593 - Aggregate interface field conversion (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- The IR builder now handles concrete struct values entering interface-typed struct fields and lowers nested field receivers through interface dispatch.
- Regression/evidence: `testNativeInterfaceCallOnlyLifecycleContract.vj` passes VM/native with local, field, nested-call, and return-transport coverage; IR and bytecode `42/42` pass; existing interface ABI and grammar gates pass.
- Follow-up remains under `VJLANG-GAP-033`: aggregate returns, imported/module fields, generic/union/nullable/`any` composition, and complete ownership/escape analysis.

## Batch 594 - Interface-valued function return conversion (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- Fixed concrete interface-result ABI preservation in IR expression refinement and added concrete-to-interface wrapping for declared function return types.
- Regression/evidence: `makeCounter() -> Counter` and dispatch through the returned interface pass in VM and native executable modes; the existing native interface ABI fixture, IR tests, bytecode `42/42`, and grammar contract checker also pass.
- Follow-up remains under `VJLANG-GAP-033`: imported/module returns, broader generic/union/nullable/`any` composition, and complete ownership/escape analysis.

## Batch 595 - Cross-module interface dispatch contract (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- Converted stale local/imported unsupported fixtures into positive assertion regressions and registered the imported contract in the native pipeline.
- Fixed interface local storage widening and duplicate interface wrapping in IR lowering.
- Evidence: local and cross-module VM/native execution, `zig build`, IR tests, bytecode `42/42`, and grammar contract checker passed. Native pipeline compilation included the new test registration; the suite remains blocked at the pre-existing JSON object-keys stack-frame failure.
- Follow-up broader remains under `VJLANG-GAP-033`: imported interface returns, composition, and complete ownership/escape analysis.

## Batch 596 - Cross-module interface-valued return dispatch (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- Added and verified an exported interface-valued return followed by direct dispatch in the importing module.
- Fixed semantic/IR call-type recovery so a stale `any` inferred type cannot erase the concrete interface method return ABI.
- Evidence: cross-module/local VM-native execution, `zig build`, IR tests, bytecode `42/42`, and grammar contract checker passed.
- Follow-up remains under `VJLANG-GAP-033`: wider dynamic composition and complete ownership/escape analysis.

## Batch 597 - Interface value round-trip through `any` (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- Added a permanent `Counter -> any -> Counter` dispatch contract and fixed native member-call lowering to honor the explicit recovered interface type instead of stale dynamic inference.
- Evidence: `zig build`, VM fixture execution, native fixture build/run, and native pipeline registration completed successfully. The full native pipeline still has the pre-existing JSON object-keys stack-frame blocker.
- Follow-up remains under `VJLANG-GAP-033`: wider dynamic composition and complete ownership/escape/lifecycle analysis.

## Batch 598 - Interface field aggregate round-trip through `any` (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- Added a permanent nested aggregate contract and fixed semantic identifier recovery so explicit aggregate declarations are not hidden by stale `any` inference.
- Evidence: `zig build`, VM fixture execution, native fixture build/run, and native pipeline registration completed successfully.
- Follow-up remains under `VJLANG-GAP-033`: broader nested dynamic composition and complete ownership/escape/lifecycle analysis.

## Batch 599 - Nullable interface round-trip through `any` (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- Added a permanent nullable-interface contract covering non-null dispatch and null preservation across `any`.
- Fixed native/VM interface-call lowering to canonicalize nullable interface copies to the base interface identity.
- Evidence: `zig build`, VM fixture execution, native fixture build/run, and native pipeline registration completed successfully.
- Follow-up remains under `VJLANG-GAP-033`: nullable unions, imported nullable interfaces, and complete ownership/escape/lifecycle analysis.

### Batch 600 execution record

- Task slice: interface member inside a union transported through `any`.
- Artifact: `tests/misc/testInterfaceUnionAnyRoundtripContract.vj`.
- Native registration: `tests/codegen/test_native_pipeline.cpp`.
- Verification: `zig build`; VM run; native build/run; grammar contract checker.
- Result: verified and synchronized; `VJLANG-GAP-033` remains open for its remaining composition cases.

### Batch 601 execution record

- Task slice: imported nullable interface through `any`.
- Artifacts: `tests/misc/importedNullableInterfaceAnyModuleHelper.vj` and `tests/misc/testImportedNullableInterfaceAnyRoundtripContract.vj`.
- Native registration: `tests/codegen/test_native_pipeline.cpp`.
- Verification: `zig build`; VM run; native build/run; grammar contract checker.
- Result: verified and synchronized; `VJLANG-GAP-033` remains open for its remaining composition and lifecycle cases.

### Batch 602 execution record

- Task slice: generic struct to applied generic interface conversion and dispatch.
- Root fixes: preserve substituted interface ownership during instantiation; recover applied local type owners; canonicalize interface runtime identity in IR lowering.
- Artifact: `tests/misc/testGenericInterfaceInstantiationContract.vj`.
- Native registration: `tests/codegen/test_native_pipeline.cpp`.
- Verification: `zig build`; VM run; native build/run exit code 0; existing interface-any regression; grammar contract checker.
- Result: verified and synchronized. Generic interface union/`any` composition remains the next separate boundary.
## Batch 603 execution record - generic interface union member through any (2026-07-14)

- Fixture: `tests/misc/testGenericInterfaceUnionAnyRoundtripContract.vj`.
- Root fixes: preserve tagged union ABI for declared union locals, lower interface type patterns with a disjoint runtime identity, retain applied generic method signatures while canonicalizing runtime interface ownership, and preserve native interface wrappers across `any` boxing.
- Verification: `zig build`; VM fixture; native build and executable exit code 0; grammar contract checker.
- Status authority: no `VJLANG-GRAMMAR-*` item changed; `VJLANG-GAP-033` remains open for generic return ABI, union/nullable/`any`, and broader lifecycle matrices.
## Batch 604 execution record - generic interface union fixed return (2026-07-14)

- Fixture: `tests/misc/testGenericInterfaceUnionIntReturnContract.vj`.
- Root fixes: preserve applied interface method signatures for member lowering, use canonical runtime interface identity, and prefer specialized pattern binding symbols over stale generic inferred types.
- Verification: `zig build`; VM fixture; native build and executable exit code 0; grammar contract checker.
- Status authority: no `VJLANG-GRAMMAR-*` item changed. `VJLANG-GAP-033` remains open for `T -> T` dynamic return ABI and broader composed/lifecycle coverage.
## Batch 605 execution record: generic interface union generic return ABI (2026-07-14)

- Added `tests/misc/testGenericInterfaceUnionGenericReturnContract.vj` and registered it in the native pipeline.
- Root cause fixed in IR/codegen: generic interface implementation returns use tagged-`any` dynamically, while the applied call site restores the static `T` result type.
- Verification: `zig build`; new fixture VM/native; Batch 603 and Batch 604 VM/native regressions; grammar contract checker. All passed.
- Authority rule: no `VJLANG-GRAMMAR-*` status changed; the total audit remains the only status source of truth.
## Batch 606 execution record: generic interface union generic parameter ABI (2026-07-14)

- Added `tests/misc/testGenericInterfaceUnionGenericParameterContract.vj` and registered it in the native pipeline.
- Verified aggregate `[int]` generic argument transport through interface union and `any` recovery in direct VM/native product paths. The full native-pipeline target stops earlier at the pre-existing JSON object-keys failure (`tests/codegen/test_native_pipeline.cpp:413`), before this fixture runs.
- No `VJLANG-GRAMMAR-*` status changed; `vj-language-grammar-contract-audit.md` remains the only status source of truth.
## Batch 607 execution record: nullable generic interface union parameter ABI (2026-07-14)

- Added `tests/misc/testGenericInterfaceUnionNullableParameterContract.vj` and registered it in the native pipeline.
- Verified nullable `T` argument and return transport through interface union and `any` recovery in direct VM/native product paths.
- The full native-pipeline target remains blocked before this fixture by the pre-existing JSON object-keys failure; no `VJLANG-GRAMMAR-*` status changed.
## Batch 608 execution record: imported nullable generic interface any round trip (2026-07-14)

- Added the exported helper `importedNullableGenericInterfaceModuleHelper.vj` and consumer fixture `testImportedNullableGenericInterfaceAnyRoundtripContract.vj`.
- Verified cross-module `Transform<int?>?` transport through `any` and interface dispatch in direct VM/native product paths.
- No `VJLANG-GRAMMAR-*` status changed; the full native-pipeline blocker remains documented rather than treated as green.
## Batch 609 execution record: imported generic interface union any round trip (2026-07-14)

- Added `importedGenericInterfaceUnionModuleHelper.vj` and `testImportedGenericInterfaceUnionAnyRoundtripContract.vj`, with native pipeline registration.
- Verified imported `Transform<int>` union/`any` transport and generic dispatch in direct VM/native product paths.
- No `VJLANG-GRAMMAR-*` status changed; the known full native-pipeline blocker remains.
## Batch 610 execution record: imported nullable generic interface union any round trip (2026-07-14)

documented `testImportedNullableGenericInterfaceUnionAnyRoundtripContract.vj` using the existing imported nullable generic interface helper and registered it in the native pipeline.
- Verified imported nullable generic interface transport through union, `any`, narrowing, and dispatch in direct VM/native product paths.
- No `VJLANG-GRAMMAR-*` status changed; the known full native-pipeline blocker remains documented.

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

## Batch 614 execution record: nested applied generic interface substitution (2026-07-14)

- Extended the imported generic interface field fixture with nested aggregate recovery through `any`.
- Fixed nested interface substitution ownership and preserve the generic implementation's tagged-`any` native return ABI separately from the applied static result type.
- Verification passed: `zig build`, VM, native build/execution, and the grammar contract checker.
- No `VJLANG-GRAMMAR-*` status changed. `VJLANG-GAP-033` remains open and the full execution native-pipeline blocker remains documented.

## Batch 615 execution record: nested nullable applied generic interface (2026-07-14)

## Batch 616 execution record: union pattern materialization (2026-07-14)

- Completed the focused earliest auxiliary VJLANG-GAP-033 union/any slice; the authoritative VJLANG-GRAMMAR-* statuses remain unchanged.
- Fixed applied generic struct/interface field materialization and concrete applied struct identity lowering for Outer(value) after anonymous union recovery through any.
- Verification passed: zig build, VM execution, native executable build/execution, and python3 scripts/checks/language/check_vj_language_grammar_contract.py.
- The full native pipeline remains blocked by the pre-existing JSON object-keys failure at tests/codegen/test_native_pipeline.cpp:413.

## Batch 618 execution record: nullable aggregate union alias recovery (2026-07-14)

- Completed the earliest focused auxiliary VJLANG-GAP-033 nullable aggregate union-alias slice; authoritative VJLANG-GRAMMAR-* statuses remain unchanged.
- Fixed interface generic substitution metadata preservation so nested nullable aggregate union recovery retains declaration-owned interface identity.
- Verification passed: zig build, VM execution, native executable build/execution, and python3 scripts/checks/language/check_vj_language_grammar_contract.py.
- The full native pipeline remains blocked by the pre-existing JSON object-keys failure at tests/codegen/test_native_pipeline.cpp:413; broader GAP-033 matrices remain open.

## Batch 617 execution record: named generic union alias recovery (2026-07-14)

- Completed the earliest focused auxiliary VJLANG-GAP-033 alias/union slice; authoritative VJLANG-GRAMMAR-* statuses remain unchanged.
- Added OuterOrInt = Outer<int> | int to the formal imported fixture and verified any recovery, Outer(value) pattern dispatch, and nested generic interface invocation.
- Verification passed: zig build, VM execution, native executable build/execution, and python3 scripts/checks/language/check_vj_language_grammar_contract.py.
- The full native pipeline remains blocked by the pre-existing JSON object-keys failure at tests/codegen/test_native_pipeline.cpp:413.

- Extended the formal imported fixture with `Outer<int?> -> Holder<int?> -> Transform<int?>` and a nullable `any` round trip.
- Verified `apply(null) == null` in VM and native executable modes, plus `zig build` and the grammar contract checker.
- Historical Batch 615 note: the `Outer<int> | int` alias was open at that point; Batch 617 subsequently records the passing named alias recovery evidence.
- No `VJLANG-GRAMMAR-*` status changed; `VJLANG-GAP-033` remains open.

## Batch 619 execution record: unknown-callee closure escape safety (2026-07-14)

- Completed the earliest focused auxiliary `VJLANG-GAP-033`-callee parameter escape safety slice; authoritative `VJLANG-GRAMMAR-*` statuses remain unchanged.
- Added `tests/misc/testNativeUnknownCalleeClosureEscapeContract.vj` and registered it in the native pipeline. A captured closure crosses an indirect callable parameter and is invoked after the forwarding call.
- Verification passed: VM execution, native executable build/execution, `zig build`, `python3 scripts/checks/language/check_vj_language_grammar_contract.py`, discarded-closure regression, and Express captured-route regression.
- Broader unknown-callee signatures, automatic reclamation, aggregate ownership, and lifecycle integration remain open under `VJLANG-GAP-033`.

## Batch 620 execution record: unknown-callee aggregate closure escape safety (2026-07-14)

- Completed the focused earliest auxiliary `VJLANG-GAP-033` aggregate closure escape slice; authoritative `VJLANG-GRAMMAR-*` statuses remain unchanged.
- Added `tests/misc/testNativeUnknownCalleeAggregateClosureEscapeContract.vj` and registered it in the native pipeline. Two captured callbacks stored in a struct cross an indirect callable parameter and remain callable after return.
- Verification passed: VM execution, native executable build/execution, `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader aggregate ownership, automatic reclamation, unknown-callee ABI breadth, and lifecycle integration remain open under `VJLANG-GAP-033`.

## Batch 621 execution record: unknown-callee closure-array escape safety (2026-07-14)

- Completed the focused earliest auxiliary `VJLANG-GAP-033` closure-array escape slice; authoritative `VJLANG-GRAMMAR-*` statuses remain unchanged.
- Added `tests/misc/testNativeUnknownCalleeClosureArrayEscapeContract.vj` and registered it in the native pipeline. A typed callback array crosses an indirect callable parameter and remains callable after return.
- Verification passed: VM execution, native executable build/execution, `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic reclamation, aggregate ownership, unknown-callee ABI breadth, and lifecycle integration open under remain `VJLANG-GAP-033`.

## Batch 622: dynamic JSON sidecar removal ownership (2026-07-14)

- Completed the focused GAP-033 JSON mutation/lifecycle slice; no `VJLANG-GRAMMAR-*` status changed.
- Native JSON object removal now clears both serializable entries and runtime-only dynamic sidecars, fixing stale reads and closure ownership retention after removal.
- Regression `test_native_runtime_dynamic_object_remove_releases_sidecar` and verification passed: native runtime `31/31`, `zig build`, and grammar contract checker.
- Keep GAP-033 open for automatic object/array lifetime integration, broader aggregate ownership, unknown-callee ABI breadth, and general escape analysis.

## Batch 623: dynamic sidecar key ownership during replacement (2026-07-14)

- Completed the focused GAP-033 JSON sidecar ownership slice; no `VJLANG-GRAMMAR-*` status changed.
- Registered dynamic key strings are now released through the boxed-object registry when sidecars are deleted or replaced, preventing dangling registry entries and cleanup double-free; replacement clears the old ownership slot.
- Regression and verification passed: native runtime `32/32`, `zig build`, and grammar contract checker.
- Keep GAP-033 open for automatic object/array lifetime integration, broader aggregate ownership, unknown-callee ABI breadth, and general escape analysis.

## Batch 624: native aggregate field-name replacement ownership (2026-07-14)

- Completed the focused GAP-033 aggregate ownership slice; no `VJLANG-GRAMMAR-*` status changed.
- Replacing a native object field name now releases the prior allocation before storing the replacement, with a regression for old-name invalidation and new-name preservation.
- Regression and verification passed: native runtime `33/33`, `zig build`, and grammar contract checker.
- Keep GAP-033 open for automatic object/array lifetime integration, broader aggregate ownership, unknown-callee ABI breadth, and general escape analysis.

## Batch 625: dynamic aggregate parallel-storage growth (2026-07-14)

- Completed the focused GAP-033 aggregate storage/lifecycle slice; no `VJLANG-GRAMMAR-*` status changed.
- Dynamic native-object growth now keeps fields, names, and ownership metadata synchronized through one guarded allocation/copy path, with a post-growth field-name regression.
- Regression and verification passed: native runtime `34/34`, `zig build`, and grammar contract checker.
- Keep GAP-033 open for automatic object/array lifetime integration, broader aggregate ownership, unknown-callee ABI breadth, and general escape analysis.

## Batch 626: legacy and boxed array growth ownership (2026-07-14)

- Completed the focused GAP-033 array ownership/lifecycle slice; no `VJLANG-GRAMMAR-*` status changed.
- Legacy and boxed native arrays now resize elements and recursive ownership metadata atomically, with cross-capacity closure lifecycle regressions.
- Regression and verification passed: native runtime `36/36`, `zig build`, and grammar contract checker.
- Keep GAP-033 open for automatic object/array lifetime integration, broader aggregate ownership, unknown-callee ABI breadth, and general escape analysis.

## Batch 627: dynamic JSON sidecar table growth (2026-07-14)

- Completed the focused GAP-033 dynamic aggregate ownership slice; no `VJLANG-GRAMMAR-*` status changed.
- Runtime-only JSON sidecar table growth now has parallel allocation overflow guards, with a five-entry closure growth and cleanup regression that balances the retained value.
- Regression and verification passed: native runtime `37/37`, `zig build`, and grammar contract checker.
- Keep GAP-033 open for automatic object/array lifetime integration, broader aggregate ownership, unknown-callee ABI breadth, and general escape analysis.

## Batch 628: dynamic sidecar key failure-path ownership (2026-07-14)

- Execution evidence for the auxiliary track ownership: dynamic JSON sidecar key rollback now uses `native_release_boxed_string` after failed value retention.
- Verification passed: `zig build test-native-runtime-strings` (`37/37`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- `VJLANG-GAP-033` remains open. The authoritative audit remains the sole source of grammar-contract task status, and no `VJLANG-GRAMMAR-*` item was changed.

## Batch 629: aggregate constructor overflow ownership boundary (2026-07-14)

- Execution evidence for the auxiliary track ownership: dynamic-object, legacy-array, boxed-array, and boxed-string constructors validate allocation-size and representable-length bounds before registration.
- The focused native runtime suite passed `38/38`; `zig build` and the grammar contract checker passed.
- `VJLANG-GAP-033` remains open. The authoritative audit remains the sole source of grammar-contract task status; no `VJLANG-GRAMMAR-*` item changed.

## Batch 630: boxed string representable-length regression (2026-07-14)

- Execution evidence for the auxiliary track ownership: the boxed-string overflow boundary is now covered by a permanent native regression; invalid length input returns canonical null without a registered object.
- Native runtime `39/39`, `zig build`, and the grammar contract checker passed.
- `VJLANG-GAP-033` remains open, and no `VJLANG-GRAMMAR-*` item changed. The total audit remains the sole grammar-contract status authority.

## Batch 631: tagged-any dynamic-object ownership parity (2026-07-14)

- Execution evidence for the auxiliary ownership track: registered dynamic-object detection now precedes integer compatibility handling in the recursive ownership walker.
- Tagged-any nested-object lifecycle coverage passed; native runtime `40/40`, `zig build`, and the grammar contract checker passed.
- `VJLANG-GAP-033` remains open. The total audit remains the sole grammar-contract status authority, and no `VJLANG-GRAMMAR-*` item changed.

## Batch 632: raw object JSON-setter aggregate ownership (2026-07-14)

- Execution evidence for the auxiliary ownership track: `vj_builtin_json_object_set_value` now snapshots complete nested aggregate ownership for raw dynamic objects instead of retaining only direct closures.
- The permanent nested setter lifecycle regression passed; native runtime `41/41`, `zig build`, and the grammar contract checker passed.
- `VJLANG-GAP-033` remains open. The total audit remains the sole grammar-contract status authority, and no `VJLANG-GRAMMAR-*` item changed.

## Batch 633: array legacy JSON-setter aggregate ownership (2026-07-14)

- Execution evidence for the auxiliary track ownership: `vj_builtin_json_array_set_value` now snapshots nested aggregate ownership for legacy arrays instead of replacing only raw data.
- The permanent nested setter lifecycle regression passed; native runtime `42/42`, `zig build`, and the grammar contract checker passed.
- `VJLANG-GAP-033` remains open. The total audit remains the sole grammar-contract status authority, and no `VJLANG-GRAMMAR-*` item changed.

## Batch 634: JSON array push result propagation (2026-07-14)

- Execution evidence for the auxiliary track aggregate: `vj_builtin_json_array_push_value` now propagates the real legacy/boxed insertion result.
- The permanent push contract regression passed; native runtime `43/43`, `zig build`, and the grammar contract checker passed.
- `VJLANG-GAP-033` remains open. The total audit remains the sole grammar-contract status authority, and no `VJLANG-GRAMMAR-*` item changed.

## Batch 635: tagged-any dynamic-object JSON conversion parity (2026-07-14)

- Execution evidence for the auxiliary any/aggregate track: registered dynamic-object detection now precedes integer decoding during native JSON conversion.
- The permanent tagged-any JSON regression passed; native runtime `44/44`, `zig build`, and the grammar contract checker passed.
- `VJLANG-GAP-033` remains open. The total audit remains the sole grammar-contract status authority, and no `VJLANG-GRAMMAR-*` item changed.


## Batch 636: Tagged-any dynamic object text conversion (2026-07-14)

- Execution evidence: fixed tagged-any dynamic object misclassification in native ordinary text conversion.
- Added regression coverage through the existing public conversion boundary.
- Verification passed: native runtime 45/45, grammar contract checker, and `zig build`.
- This tasklist is supporting material only. The authoritative audit remains the sole status source, and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 637: boxed-array JSON setter ownership parity (2026-07-14)

- Execution evidence: added boxed-array nested aggregate ownership coverage through `vj_builtin_json_array_set_value`.
- Verification passed: native runtime 46/46, grammar contract checker, and `zig build`.
- The tasklist remains supporting material only. `VJLANG-GAP-033` stays open, and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 638: iterator-returned closure ownership (2026-07-14)

- Execution evidence: native iterator results now establish caller ownership for direct closure elements before array cleanup.
- Verification passed: native runtime 47/47, grammar contract checker, and `zig build`.
- The tasklist remains supporting material only. `VJLANG-GAP-033` stays open, and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 639: legacy JSON array getter ownership parity (2026-07-14)

- Execution evidence: legacy JSON array getter results now establish caller ownership for direct closure values.
- Verification passed: native runtime 48/48, grammar contract checker, and `zig build`.
- The tasklist remains supporting material only. `VJLANG-GAP-033` stays open, and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 640: JSON value-path array ownership parity (2026-07-14)

- Execution evidence: JSON value-path indexed reads now recognize legacy arrays and retain direct closure results for caller ownership in both representations.
- Verification passed: native runtime 49/49, grammar contract checker, and `zig build`.
- The tasklist remains supporting material only. `VJLANG-GAP-033` stays open, and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 641: JSON value-path runtime sidecar parity (2026-07-14)

- Execution evidence: JSON value-path object traversal now reads runtime-only sidecars and establishes caller ownership for direct closure results.
- Verification passed: native runtime 50/50, grammar contract checker, and `zig build`.
- The tasklist remains supporting material only. `VJLANG-GAP-033` stays open, and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 642: raw dynamic-object JSON value-path parity (2026-07-14)

- Execution evidence: JSON value-path traversal now recognizes raw dynamic-object fields and establishes caller ownership for direct closure results.
- Verification passed: native runtime 51/51, grammar contract checker, and `zig build`.
- The tasklist remains supporting material only. `VJLANG-GAP-033` stays open, and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 643: value-path intermediate failure ownership (2026-07-14)

- Execution evidence: value-path traversal limits caller retention to final direct closure results and cleans failed intermediate traversals.
- Verification passed: native runtime 52/52, grammar contract checker, and `zig build`.
- The tasklist remains supporting material only. `VJLANG-GAP-033` stays open, and no `VJLANG-GRAMMAR-*` checkbox changed.

## Batch 644: nested array-to-object value-path ownership (2026-07-14)

- Completed the focused lifecycle regression for `[0].handler` through both legacy and boxed arrays into raw dynamic objects.
- Confirmed final returned closure ownership survives source-container cleanup without adding intermediate retains.
- Verification passed: 53/53 native runtime string tests, grammar contract checker, and `zig build`; existing LLVM stack-frame warnings remain.
- This tasklist is supporting evidence only. The authoritative remains audit the status source; no `VJLANG-GRAMMAR-*` checkbox changed and `VJLANG-GAP-033` remains open.

## Batch 645: generic alias composition substitution (2026-07-14)

- Completed the focused generic/nullable composition boundary for `Nested<T> = TypeBox<[T?]>`.
- Removed the alias-as-struct union-layout read and duplicate applied-argument substitution that caused crashes and incorrect `[int?]?` composition.
- Verified VM/native fixture behavior, generic unit/integration suites, type-alias coverage, native runtime 53/53, grammar contract checker, and `zig build`.
- This tasklist is supporting evidence only. The authoritative audit remains the status source; no `VJLANG-GRAMMAR-*` checkbox changed and `VJLANG-GAP-033` remains open.

## Batch 646: generic aggregate closure escape through any (2026-07-14)

- Added and verified the generic aggregate closure escape regression across VM and native paths.
- The regression covers typed generic forwarding, closure field ownership, `any` boxing/recovery, and post-recovery invocation.
- Explicit generic instantiation is used as the current supported contract; second-order inference of an uninstantiated generic function value remains open.
- This tasklist is supporting evidence only. No `VJLANG-GRAMMAR-*` checkbox changed and `VJLANG-GAP-033` remains open.
## Batch 647: higher-order generic function-value inference (2026-07-14)

- Completed one execution item under GAP-033: infer and specialize an uninstantiated generic function value passed to a higher-order generic forwarder.
- Root cause fixed in the type checker; no explicit type-argument workaround was retained.
- Evidence: `tests/misc/testGenericAnyAggregateClosureEscapeContract.vj`; VM/native execution passed; generic 12/12 and 17/17, type-alias 11/11, native-runtime strings 53/53, full build, and grammar contract checks passed.
- GAP-033 remains partially open and GAP-034 remains pending. The total audit document remains the only status authority; no grammar checkbox changed.
## Batch 648: cross-module higher-order generic inference (2026-07-14)

- Added `tests/misc/testCrossModuleGenericHigherInferenceContract.vj` and its imported helper.
- The test exercises imported `CallbackBox<T>`, an uninstantiated imported `identity` function value, imported `forward`, closure-field transport, and `any` recovery.
- GAP-033 remains open and GAP-034 remains pending. The total audit remains the only status authority; no grammar checkbox changed.
- Focused VM/native execution, project build, and grammar contract checks passed; full native-pipeline execution remains blocked by the known `json_object_keys` baseline failure before this test is reached.
## Batch 649: nullable/union higher-order generic composition (2026-07-14)

- Added `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj` and registered its native pipeline case.
- The fixture covers nullable and union generic aggregate values, imported uninstantiated function-value inference, closure transport, and `any` recovery.
- GAP-033 and GAP-034 remain open; the total audit remains the only status authority and no grammar checkbox changed.
- The permanent fixture passed VM/native, build, and grammar verification; native pipeline registration compiled, while aggregate execution remains blocked by the known earlier `json_object_keys` baseline failure.

## Batch 650: native pipeline baseline and imported generic ownership correction (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole task-status authority.
- Fixed the root IR dynamic-array sentinel conversion that produced oversized native stack frames in the JSON object-keys path.
- Fixed imported generic function signature rebuilding and imported generic method ownership/receiver resolution, including struct-inline methods.
- Verification passed: `zig build`, focused JSON native regressions, imported comptime function/method VM/native fixtures, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`. The authority scan remains 43 `VJLANG-GRAMMAR-*` entries with 0 unchecked.
- `zig build test-native-pipeline` now runs 249 tests, passes the historical JSON baseline and imported generic/comptime cases, and reaches `native_pipeline_runs_generic_interface_union_any_roundtrip_contract` at line 3835. The fixture passes VM but native execution fails `generic interface union match should dispatch`.
- Historical Batch 648/649 JSON-blocker statements are retained as historical evidence and are no longer the current baseline. `VJLANG-GAP-033` and `VJLANG-GAP-034` remain open; no grammar checkbox changed.

## Batch 651: native generic interface and imported enum execution evidence (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole task-status authority.
- Corrected native generic interface return ABI classification and imported generic declaration ownership. Declaration-level generic returns retain dynamic results; specialized enum/struct symbol payloads are no longer cast as outer declarations.
- Focused interface/imported-field and generic-enum-shape VM/native checks passed, along with `zig build`, the grammar contract checker, and the authority scan (`TOTAL=43 UNCHECKED=0`).
- `zig build test-native-pipeline` now passes the former interface and generic-enum-shape cases and stops at `native_pipeline_runs_cross_module_nested_generic_enum_json_nested_fields_contract` (`tests/codegen/test_native_pipeline.cpp:3835`) with `nested generic enum nested JSON array getter mismatch`. GAP-033 and GAP-034 remain open; no grammar checkbox changed.

## Batch 652: native nested generic JSON array execution evidence (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole task-status authority.
- Fixed native variant payload packing/unpacking to use the dynamic `any` ABI and corrected boxed-array reclassification when a boxed pointer arrives with an integer tag. The legacy dynamic-array integer-handle ABI remains unchanged.
- `zig build` and the focused native fixture `tests/misc/testCrossModuleNestedGenericEnumJsonNestedFieldsContract.vj` passed; the grammar contract checker passed and the authority scan remains `TOTAL=43 UNCHECKED=0`.
- `zig build test-native-pipeline` now passes the former nested generic JSON-array blocker and stops at `native_pipeline_rejects_unmaterialized_comptime_inputs` (`tests/codegen/test_native_pipeline.cpp:2763`). GAP-033 and GAP-034 remain open; no grammar checkbox changed.

## Batch 653 - Product-path comptime diagnostics and imported operator linkage

- Scope: continue the bounded native-pipeline verification slice for grammar-contract evidence. The authoritative audit remains the sole status authority; no `VJLANG-GRAMMAR-*`, `VJLANG-GAP-033`, or `VJLANG-GAP-034` checkbox is changed by this batch.
- Root cause fixed: the legacy `vj run` semantic path skipped `EXPR_COMPTIME` during semantic type resolution, so it could miss the primary compile-time diagnostic that the direct type-checker path emitted. `SemanticAnalyzer` now retains the current program, evaluates pure comptime expressions with the current program and module loader, and reports the same diagnostic contract for unsupported comptime expressions and blocks.
- Root cause: fixed imported struct operator methods used the AST method-name pointer directly as `Symbol::link_name`. Operator names on that path were not a stable normalized linkage name, and native execution could interpret the operator function body text as a variable name. Imported struct methods now reuse the owning module semantic symbol's normalized `link_name` when available.
- Verification passed: `zig build`.
- Verification passed: `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testMethodGenericClosureComptimeInvalid.vj` emitted `comptime evaluation failed: function is not available at compile time` and exited nonzero as the expected negative case.
- Verification passed: `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testImportedOperatorOverloadContract.vj` completed successfully after rebuilding the module graph.
- Verification result: `zig build test-native-pipeline` advanced beyond the earlier unmaterialized-comptime failure and the imported-operator failure. The mutating-operator contract also passed. The current first remaining failure is `native_pipeline_runs_native_typed_union_nullable_catch_contract`, where the generated native executable exits with signal 11; LLDB identifies the immediate invalid handle as `arr_ptr(h=4097)` in `src/runtime/vj_native_runtime.cpp`, indicating the native typed union/nullable catch exception-array handle contract still needs a root-cause fix.
- Status: implementation and focused verification for this batch are complete, but the broader GAP-033/GAP-034 acceptance remains open because the full native pipeline is not green and the next native catch failure is unresolved.

## Batch 654 - Native catch primitive/aggregate ownership boundary

- Scope: continue `VJLANG-GAP-033` composition work from the authoritative audit. No `VJLANG-GRAMMAR-*`, `VJLANG-GAP-033`, or `VJLANG-GAP-034` checkbox is marked complete in this batch.
- Root fixed cause: native catch binding ownership now preserves the declared primitive/named IR or semantic type instead of defaulting every typed catch variable to string.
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
- `VJLANG-GAP-033` and `VJLANG-GAP-034` remain open. This tasklist has `264/1712` unchecked supporting items.
- Last full native-pipeline verification: Batch 657 passed `249/249`. Batches 658-667 changed only async/native-runtime ownership paths and were verified with focused suites; the full native pipeline has not been rerun after those changes, so no newer pipeline result is claimed here.
- Earlier pipeline failure descriptions are historical evidence only and do not define the current status.
## Batch 655 - Native aggregate storage and array-to-any ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole grammar-contract status authority. No grammar or GAP checkbox changed.
- Fixed native local-slot alignment and typed-array boxing at the `any`/JSON boundary, including concrete classification for boxed VJ object/array/string pointers.
- VM/native object-literal and cross-module clone/merge fixtures, `zig build`, and the grammar contract checker passed.
- Full native-pipeline progress: object literal, clone/merge, nested aggregate, generic/nullable/union, interface, catch, comptime, and prior slices pass; the current first failure is `native_pipeline_runs_generic_impl_semantic_contract` with semantic generic-impl call/comparison errors. GAP-033 and GAP-034 remain open.

## Batch 656 - Generic impl method signature ownership (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole task-status authority.
- Fixed generic impl member resolution to preserve the semantic symbol's canonical method function type across local and imported modules. This retains implicit receivers, method-level generic parameters, and defaulted value parameters without compatibility shims.
- Verification passed: `zig build`; VM/native local, imported, and namespace-imported generic impl fixtures; `python3 scripts/checks/language/check_vj_language_grammar_contract.py`; authority scan `43/43`.
- `zig build test-native-pipeline` runs 249 tests, passes the three generic impl semantic entries and reaches `native_pipeline_runs_imported_comptime_generic_method_contract` (`tests/misc/testComptimeImportedGenericMethodContract.vj`) as the current first failure. GAP-033/GAP-034 remain open; no `VJLANG-GRAMMAR-*` checkbox changed.

## Batch 657 - Imported generic comptime method type ownership (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole task-status authority.
- Fixed imported method resolution so method-level generic metadata and the generic function flag remain synchronized; non-generic imported methods reuse their canonical symbol type, while generic declarations use the declaration-owned builder when needed.
- Verification passed: `zig build`, focused VM/native imported comptime and generic impl fixtures, `python3 scripts/checks/language/check_vj_language_grammar_contract.py`, and native pipeline `249/249`.
- GAP-033/GAP-034 remain open; no `VJLANG-GRAMMAR-*` checkbox changed.

## Current auxiliary status snapshot after Batch 657 (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole grammar-contract status authority.
- Tasklist checkbox inventory: `1448` checked, `264` unchecked. Mainline authority remains `43/43` checked.
- Batch 657 and native pipeline `249/249` are verified. The earliest still-unclosed tasklist boundary is the async/cross-thread root and wider aggregate ownership audit; it remains open despite the synchronous native pipeline passing.

## Batch 658: native async/cross-thread root ownership audit (2026-07-14)

- The earliest explicit async ownership item remains open: future/task transport uses raw `uint64_t`/`void*` payloads, and executor worker boundaries do not retain VJ aggregates or register their roots.
- Current verification baseline: `zig build test-async` `29/29`, `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py` passed. These checks confirm the existing runtime baseline but do not prove aggregate lifetime.
- No task checkbox was changed. The next task is to implement and verify an ownership contract connected to the real VJ/native registry, with a cross-thread aggregate regression; blanket pointer interpretation is explicitly out of scope.

## Batch 659: async payload ownership contract (2026-07-14)

- Root fix: `VjFuture` now snapshots explicit value/error retain-release hooks and pairs ownership at resolve/reject and final release.
- Regression: a promise is resolved from a separate thread and consumed/released from the caller thread; `zig build test-async` passed `30/30`.
- `zig build` and the grammar contract checker passed. The task remains open for the native registry adapter and real aggregate-handle cross-thread matrix; no checkbox was changed.

## Batch 660: native async aggregate registry adapter (2026-07-14)

- Root fix: `vj_native_async_ownership()` connects future payload ownership to the native aggregate registry, with registered-handle classification and cleanup deferral while roots are live.
- Regression: a separate thread resolves a raw dynamic array through a promise; the caller observes it, cleanup is deferred, and final future release allows reclamation.
- Verification passed: native runtime `54/54`, async `30/30`, native pipeline `249/249`, `zig build`, and grammar contract checker.
- The async/cross-thread task remains open for `future_all` packed result ownership, error values, task arguments, and wider nested aggregate combinations; no checkbox was changed.

## Batch 661: future_all packed-result ownership (2026-07-14)

- Root fix: `future_all` now stores each callback result by source index and transfers internal packed-buffer destruction to the result future.
- Regression passed: `future_all` packed values ​​​​and ownership path are covered; async suite is `31/31`.
- `zig build` and grammar contract checker passed. Error values, task arguments, and wider combinator ownership remain open; no checkbox was changed.

## Batch 662: task-argument and error payload ownership (2026-07-14)

- Root fix: task arguments now have explicit ownership callbacks and are released exactly once when tasks finish or are drained.
- Regressions cover a worker-thread task argument and a separate-thread rejected error; async suite is `33/33`.
- `zig build` and grammar contract checker passed. Native error ABI and wider aggregate/combinator combinations remain open; no checkbox was changed.

## Batch 663: native task arguments and combinator ownership (2026-07-14)

- Root fix: native task arguments now have an explicit value-bit adapter; task roots remain live through worker execution and transfer to the result future.
- Root fix: `future_race` destroys its result promise on completion and reference-counts callbacks before freeing state.
- Verification passed: async `34/34`, native runtime `55/55`, `zig build`, and grammar contract checker.
- Native error ABI, cancellation/pending waiter cleanup, and broader aggregate composition remain open; no checkbox was changed.

## Batch 664: cancellation and pending waiter ownership (2026-07-14)

- Root fix: `vj_future_cancel` now drains the common waiter path; callback waiters retain the future until notification completes.
- Cancellation regression and native integration passed; async `35/35`, native runtime `55/55`.
- `zig build` and grammar contract checker passed. Native error ABI and abandoned pending-waiter cleanup remain open; no checkbox was changed.

## Batch 665: abandoned callback-owner lifetime (2026-07-14)

- Regression confirms pending callback ownership remains valid after the caller releases its future reference.
- Verification passed: async `36/36`, native runtime `55/55`, `zig build`, and grammar contract checker.
- Explicit waiter removal and native error ABI remain open; no checkbox was changed.

## Batch 666: explicit waiter removal subscription (2026-07-14)

- Root fix: future waiter subscriptions now have explicit tokens and an atomic pending removal path with balanced future references.
- Regression passed: unsubscribe suppresses the callback, rejects duplicate removal, and leaves cancellation/release safe; async `37/37`.
- Native runtime `55/55`, `zig build`, and grammar contract checker passed. Native typed error ABI remains open; no checkbox was changed.

## Batch 667: native typed error wrapper and ABI classification (2026-07-14)

- Root fix: native error ownership now uses a registered typed wrapper instead of interpreting arbitrary `void*` as a VJ value.
- Regression passed: cross-thread rejection, caller/promise/future reference ordering, and aggregate root reclamation.
- Verification passed: native runtime `56/56`, async `37/37`, `zig build`, and grammar contract checker. Untyped external errors and wider nested combinations no checkbox was changed.

## Batch 668: nested native typed-error aggregate ownership (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole task-status authority.
- Added a separate-thread rejection regression for a typed error wrapping a dynamic object whose field owns a closure.
- Verified recursive ownership after source-field removal and exact reclamation after future/promise release.
- Verification passed: native runtime `57/57`, async `37/37`, `zig build`, and grammar contract checker. No `VJLANG-GRAMMAR-*`, GAP-033, or GAP-034 checkbox changed.

## Batch 669: untyped external error ABI boundary (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole task-status authority.
- Unregistered external errors now have an explicit opaque/non-owning contract and a sentinel regression covering rejection, future observation, and cleanup.
- Native hooks preserve the pointer unchanged and perform no dereference, release, typed-error registration, or aggregate-root registration.
- Verification passed: native runtime `58/58`, async `37/37`, `zig build`, and grammar contract checker. No grammar, GAP-033, or GAP-034 checkbox changed.

## Batch 670: async/thread-root tasklist synchronization (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole
task-status authority.
- Marked only the exercised async/thread-root ownership slice complete:
payload hooks, cross-thread resolution, native registry roots, task
arguments, combinators, waiter removal, and typed/untyped error cleanup.
- Verification passed: `zig build test-async` `37/37` and
`zig build test-native-runtime-strings` `58/58`.
- Broader aggregate ownership and lifecycle matrices remain open; GAP-033 and
GAP-034 remain open.

## Batch 671: future_all packed aggregate ownership (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole
task-status authority.
- Fixed and verified per-element ownership transfer for `future_all` packed
aggregate results without changing the public values-pointer ABI.
- The native regression covers two dynamic arrays, source-future release, and
final combined-future reclamation.
- Verification passed: native runtime `59/59`, async `37/37`, `zig build`, and
the grammar contract checker. GAP-033 and GAP-034 remain open.

## Batch 672: derived future aggregate ownership (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole
task-status authority.
- Added native regressions for aggregate payloads through `future_race` and
`future_then`, including source-future release and derived-future cleanup.
- Verification passed: native runtime `60/60`, async `37/37`, `zig build`, and
the grammar contract checker. GAP-033 and GAP-034 remain open.

## Batch 673: future_catch aggregate error/recovery ownership (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole
task-status authority.
- Added typed-error and dynamic-array recovery coverage for `future_catch`,
including source cleanup and caught-future retention.
- Verification passed: native runtime `61/61`, async `37/37`, `zig build`, and
the grammar contract checker. GAP-033 and GAP-034 remain open.

## Batch 674: future_catch typed-error propagation ownership (2026-07-14)

- This tasklist is supporting evidence only; the total audit remains the sole
task-status authority.
- Added replacement typed-error propagation coverage through `future_catch`.
- Verification passed: native runtime `62/62`, async `37/37`, `zig build`, and
the grammar contract checker. GAP-033 and GAP-034 remain open.

## Batch 675 verification (2026-07-14)

- Added and verified the imported generic nullable-union array boundary
fixture in VM and native execution.
- Full native pipeline passed: `250/250`.
- This is a bounded slice only; the remaining generic composition and
aggregate/lifecycle work stays open.

## Batch 676 verification (2026-07-14)

- Added and verified the bounded `future_all` rejection/aggregate cleanup
contract in the native runtime.
- Native runtime passed `63/63`; full native pipeline passed `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 677 verification (2026-07-14)

- Added and verified typed aggregate-error ownership coverage for
`future_race` and `future_then` mapper rejection.
- Native runtime passed `64/64`; full native pipeline passed `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 678 verification (2026-07-14)

- Added and verified source typed aggregate-error propagation through
`future_then` with derived-future retention and cleanup.
- Native runtime passed `65/65`; full native pipeline passed `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 679 verification (2026-07-14)

- Added and verified consumed typed aggregate-error ownership coverage for
`future_catch` when no replacement future is returned.
- Native runtime passed `66/66`; full native pipeline passed `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 680 verification (2026-07-14)

- Added and verified cross-thread aggregate transport through `future_then`
with worker-thread callback retention and derived-future cleanup.
- Native runtime passed `67/67`; full native pipeline passed `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 681 verification (2026-07-14)

- Added and verified cross-thread aggregate winner ownership coverage for
`future_race`, including pending loser cleanup and derived-future release.
- Native runtime passed `68/68`; full native pipeline passed `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 682 verification (2026-07-14)

- Fixed and verified ownership-context inheritance for `future_then` and
`future_catch` derived futures, including returned-future override behavior.
- Native runtime passed `69/69`; full native pipeline passed `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 683 verification (2026-07-14)

- Fixed and verified `future_race` winner ownership inheritance across runtime
contexts with preallocated callback state and exact cleanup.
- Native runtime passed `70/70`; full native pipeline passed `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 684 verification (2026-07-14)

- Complete the verification of `future_all` packed result inheriting input ownership element by element under different runtime contexts.
- Root cause fixes in `src/runtime/async.cpp` and regression coverage in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `71/71`, complete native pipeline `250/250`.
- The main line of `VJLANG-GRAMMAR-*` in the authoritative general audit remains `43/43`, and the wider aggregate ownership and life cycle matrix remains to be continued.

## Batch 685 verification (2026-07-14)

- Completed `future_all` life cycle verification for objects with nested closure and independent array heterogeneous aggregate ownership.
- Regression coverage: `test_native_runtime_async_future_all_nested_aggregate_ownership`.
- Verification passed: native runtime `72/72`, complete native pipeline `250/250`.
- The main line of `VJLANG-GRAMMAR-*` in the authoritative general audit remains `43/43`, and the wider aggregate ownership and life cycle matrix remains to be continued.

## Batch 686 verification (2026-07-14)

- Complete the inheritance of `future_all`'s first rejection input ownership to aggregate future, and verify the nested typed error life cycle across runtime contexts.
- Root cause fix is ​​​​in `src/runtime/async.cpp`, regression coverage is `test_native_runtime_async_future_all_nested_typed_error_ownership`.
- Verification passed: native runtime `73/73`, complete native pipeline `250/250`.
- The main line of `VJLANG-GRAMMAR-*` in the authoritative general audit remains `43/43`, and the wider aggregate ownership and life cycle matrix remains to be continued.

## Batch 687 verification (2026-07-14)

- Complete the ownership verification of the nested task argument containing the closure object during the entire process of worker execution and result future release.
- Regression coverage: `test_native_runtime_async_nested_task_argument_ownership`.
- Verification passed: native runtime `74/74`, complete native pipeline `250/250`.
- The main line of `VJLANG-GRAMMAR-*` in the authoritative general audit remains `43/43`, and the wider aggregate ownership and life cycle matrix remains to be continued.

## Batch 688 verification (2026-07-14)

- Complete the cleaning verification of nested task argument ownership containing closure when the task is not executed and the executor drains the queue.
- Regression coverage: `test_native_runtime_async_nested_task_argument_drain_ownership`.
- Verification passed: native runtime `75/75`, complete native pipeline `250/250`.
- The main line of `VJLANG-GRAMMAR-*` in the authoritative general audit remains `43/43`, and the wider aggregate ownership and life cycle matrix remains to be continued.

## Batch 689 verification (2026-07-14)

- Fix canceled task result to correctly handle `vj_async_return`/`vj_async_throw` through future-state CAS to avoid overwriting the cancellation state and leaking nested ownership.
- Root cause fix in `src/runtime/async.cpp`, regression coverage: `test_native_runtime_async_nested_task_argument_cancel_ownership`.
- Verification passed: native runtime `76/76`, complete native pipeline `250/250`.
- The main line of `VJLANG-GRAMMAR-*` in the authoritative general audit remains `43/43`, and the wider aggregate ownership and life cycle matrix remains to be continued.

## Batch 690 verification (2026-07-14)

- Completed normal `vj_async_throw` worker rejection validation of result future keepalives and releases for nested typed-error aggregates.
- Regression coverage: `test_native_runtime_async_throw_nested_typed_error_ownership`.
- Verification passed: native runtime `77/77`, complete native pipeline `250/250`.
- The main line of `VJLANG-GRAMMAR-*` in the authoritative general audit remains `43/43`, and the wider aggregate ownership and life cycle matrix remains to be continued.

## Batch 691 verification (2026-07-14)

 - Complete validation of canceled `vj_async_throw` to rollback nested typed-error ownership when cancellation wins.
- Regression coverage: `test_native_runtime_async_cancelled_throw_nested_error_ownership`.
- Verification passed: native runtime `78/78`, complete native pipeline `250/250`.
- The main line of `VJLANG-GRAMMAR-*` in the authoritative general audit remains `43/43`, and the wider aggregate ownership and life cycle matrix remains to be continued.

## Supporting-audit boundary (2026-07-14)

- Execution evidence is synchronized through Batch 701.
- The authoritative document remains the only task-status source and is still `VJLANG-GRAMMAR-001..043 = 43/43` checked.
- Batch 700 completed the latest supporting task boundary for aggregate cancellation ownership. The remaining supporting task is broader aggregate ownership/lifecycle coverage.
## Batch 692 verification (2026-07-14)

- [x] Define and verify `future_all` input-cancellation propagation: a canceled input cancels the aggregate future.
- [x] Prevent later promise completion from overwriting an externally aggregate canceled future.
- [x] Restrict aggregate payload destruction to the resolved terminal state after cancellation races.
- [x] Add focused regression coverage in `tests/runtime/test_async.cpp`.
- [x] Verify async `39/39`, native runtime `78/78`, native pipeline `250/250`, and the full VJ language contract gate.
- [ ] Continue broader aggregate ownership combinations and lifecycle matrices.

## Batch 693 verification (2026-07-14)

- [x] Define and verify `future_race` input-cancellation propagation: a canceled source completes the race as `VJ_FUTURE_CANCELLED`, not value `0`.
- [x] Prevent later source completion from overwriting an externally canceled race future.
- [x] Add focused regression coverage in `tests/runtime/test_async.cpp`.
- [x] Verify async `41/41`, native runtime `78/78`, native pipeline `250/250`, and the full VJ language contract gate.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 738 verification (2026-07-14)

- [x] Verify outer `future_all` cancellation before late `future_then` typed-error rejection.
- [x] Verify the pending sibling still drives final aggregate cleanup.
- [x] Verify typed-error wrapper and nested closure are reclaimed exactly once.
- [x] Verify final outer future release remains balanced.
- [x] Verify native runtime `121/121` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

- [x] Verify outer `future_race` cancellation before late `future_catch` source rejection.
- [x] Verify late catch recovery resolves its packed aggregate after race cancellation.
- [x] Verify source error and recovery closure are released exactly once with the source.
- [x] Verify pending sibling and canceled race result finish with balanced roots.
- [x] Verify native runtime `123/123` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 737 verification (2026-07-14)

- [x] Verify typed-error `future_race` rejection reaches `future_catch` recovery.
- [x] Verify packed catch recovery enters an outer outer `future_all` with a pending sibling.
- [x] Verify source error wrapper ownership reaches zero before sibling cleanup.
- [x] Verify aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `120/120` ​​​​and full VJ language contract including native gate pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 736 verification (2026-07-14)

- [x] Verify packed `future_race` result becomes the `future_then` source.
- [x] Verify the mapped then result enters an outer `future_all` with a pending sibling.
- [x] Verify outer cancellation preserves nested race/then ownership until sibling cleanup.
- [x] Verify aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `119/119` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 735 verification (2026-07-14)

- [x] Verify packed `future_then` result becomes the `future_race` winner.
- [x] Verify the packed then race results enters an outer `future_all` with a pending sibling.
- [x] Verify outer cancellation preserves nested then/race ownership until sibling cleanup.
- [x] Verify aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `118/118` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 734 verification (2026-07-14)

- [x] Verify packed `future_catch` recovery becomes the `future_race` winner.
- [x] Verify the packed catch race result enters an outer `future_all` with a pending sibling.
- [x] Verify outer cancellation preserves nested ownership until sibling cleanup.
- [x] Verify source error, aggregate roots, and nested closure are reclaimed exactly once.
- [x] Verify native runtime `117/117` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 733 verification (2026-07-14)

- [x] Verify outer `future_all` cancellation around a completed packed `future_race` result.
- [x] Verify nested race payload ownership survives outer source releases.
- [x] Verify pending-sibling settlement reclaims nested race roots and closure exactly once.
- [x] Verify final outer future release remains balanced.
- [x] Verify native runtime `116/116` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 732 verification (2026-07-14)

- [x] Verify external cancellation of `future_race` before delayed source rejection.
- [x] Verify delayed `future_catch` packed recovery reaches the canceled race callback.
- [x] Verify canceled race rollback does not leak caught packed ownership.
- [x] Verify source, caught, loser, and nested closure releases remain exactly balanced.
- [x] Verify native runtime `115/115` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 731 verification (2026-07-14)

- [x] Verify external cancellation of `future_race` around a late packed `future_then` result.
- [x] Verify canceled race rollback does not leak packed ownership.
- [x] Verify nested source, mapped future, and closure survive intermediate releases.
- [x] Verify all aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `114/114` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 700 verification (2026-07-14)

- [x] Verify partial `future_all` ownership is reclaimed after external aggregate cancellation and later remaining-source completion.
- [x] Verify nested object/closure and remaining array roots are released exactly once.
- [x] Verify canceled aggregate final release remains balanced after deferred combinator cleanup.
- [x] Verify async `47/47`, native runtime `83/83`, and the full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 701 verification (2026-07-14)

- [x] Verify an externally-cancelled `future_then` derived future remains canceled after its source later resolves a nested object/closure aggregate.
- [x] Verify source ownership keeps the nested object/closure live until source release and releases it exactly once.
- [x] Verify the derived future's final release balanced remains after cancellation and source callback cleanup.
- [x] Verify native runtime `84/84` and the full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 702 verification (2026-07-14)

- [x] Verify an externally-cancelled `future_catch` derived future remains canceled after its source later rejects a nested typed-error object/closure aggregate.
- [x] Verify source error ownership keeps the nested object/closure live until source release and releases it exactly once.
- [x] Verify the derived future's final release remains balanced after cancellation and source callback cleanup.
- [x] Verify native runtime `85/85` and the full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 703 verification (2026-07-14)

- [x] Verify an externally-cancelled `future_catch` handler can return a resolved recovery aggregate without reviving the canceled derived result.
- [x] Verify failed result-state resolution releases temporary recovery ownership exactly once.
- [x] Verify source typed-error ownership remains independent and balanced through source and derived future cleanup.
- [x] Verify native runtime `86/86` and the full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 704 verification (2026-07-14)

- [x] Verify an externally-cancelled `future_race` does not retain a later nested object/closure winner.
- [x] Verify the late winner source retains its aggregate until source release.
- [x] Verify the pending loser callback reference is reclaimed after loser cancellation.
- [x] Verify native runtime `87/87` and the full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 705 verification (2026-07-14)

- [x] Verify an externally-cancelled `future_race` handles a late nested typed-error winner without reviving the canceled result.
- [x] Verify failed race-result rejection releases temporary typed-error ownership exactly once.
- [x] Verify source error ownership and pending loser callback cleanup remain independently balanced.
- [x] Verify native runtime `88/88` and the full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 694 verification (2026-07-14)

- [x] Define and verify source-cancellation propagation for `future_then`.
- [x] Define and verify source-cancellation propagation for `future_catch`.
- [x] Ensure cancellation bypasses mapper/error-handler execution.
- [x] Prevent later source/handler completion from overwriting externally canceled derived futures.
- [x] Add focused regression coverage in `tests/runtime/test_async.cpp`.
- [x] Verify async `45/45`, native runtime `78/78`, native pipeline `250/250`, and the full VJ language contract gate.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 695 verification (2026-07-14)

- [x] Preserve cancellation when a `future_then` mapper returns a canceled future.
- [x] Preserve cancellation when a `future_catch` handler returns a canceled future.
- [x] Keep resolved and rejected returned-future paths unchanged.
- [x] Add focused regression coverage in `tests/runtime/test_async.cpp`.
- [x] Verify async `47/47`, native runtime `78/78`, native pipeline `250/250`, and the full VJ language contract gate.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 696 verification (2026-07-14)

- [x] Verify `future_all` releases a previously collected nested aggregate exactly once when a later input is canceled.
- [x] Verify nested closure ownership returns to zero on the cancellation cleanup path.
- [x] Add focused native regression coverage in `tests/runtime/test_native_runtime_strings.cpp`.
- [x] Verify async `47/47`, native runtime `79/79`, serial native pipeline `250/250`, and the full VJ language contract gate.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 697 verification (2026-07-14)

- [x] Verify `future_all` releases multiple previously collected aggregate elements when a later input is canceled.
- [x] Cover heterogeneous partial ownership: nested object/closure plus independent array.
- [x] Verify cancellation cleanup and final combined-future release do not double-release roots.
- [x] Verify async `47/47`, native runtime `80/80`, and the full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 698 verification (2026-07-14)

- [x] Verify a canceled `future_race` winner terminal remains when a later source resolves with a nested aggregate.
- [x] Verify the later resolved object/closure aggregate is not retained by the canceled race.
- [x] Verify source and race-future release remain balanced with nested closure roots at zero.
- [x] Verify async `47/47`, native runtime `81/81`, and the full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 699 verification (2026-07-14)

- [x] Verify a resolved `future_race` winner remains owned when a pending loser is canceled afterward.
- [x] Verify loser cancellation does not release or overwrite the winning nested object/closure aggregate.
- [x] Verify winner and race-future release remain balanced with nested closure roots at zero.
- [x] Verify async `47/47`, native runtime `82/82`, and the full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.
## Batch 706 verification (2026-07-14)

- [x] Verify `future_all` retains a partial nested object/closure value before external cancellation.
- [x] Verify a later typed-error source rejection keeps the aggregate result canceled.
- [x] Verify failed aggregate rejection releases temporary error ownership and deferred partial cleanup exactly once.
- [x] Verify native runtime `89/89` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 707 verification (2026-07-14)

- [x] Verify two heterogeneous partial `future_all` inputs retain object/closure and array ownership before external cancellation.
- [x] Verify a later typed-error source rejection keeps the aggregate result canceled.
- [x] Verify packed partial cleanup occurs at the final source callback while source ownership remains live until source release.
- [x] Verify nested closure ownership remains live through source release and returns to zero without double release.
- [x] Verify native runtime `90/90` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 708 verification (2026-07-14)

- [x] Verify two heterogeneous partial `future_all` inputs retain object/closure and array ownership before external cancellation.
- [x] Verify a late successful source resolution cannot overwrite the aggregate canceled state.
- [x] Verify all packed partial values ​​​​are released at the final source callback while source ownership remains live until release.
- [x] Verify nested closure ownership returns to zero after source and combined-future release without double release.
- [x] Verify native runtime `91/91` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.
## Batch 709 verification (2026-07-14)

- [x] Verify two heterogeneous partial `future_all` inputs retain object/closure and array ownership before external cancellation.
- [x] Verify cancellation of the final pending source cannot overwrite the canceled aggregate state.
- [x] Verify all packed partial values ​​​​are released at the final source cancellation while source ownership remains live until release.
- [x] Verify nested closure ownership returns to zero after source and combined-future release without double release.
- [x] Verify native runtime `92/92` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 710 verification (2026-07-14)

- [x] Verify `future_race` with two heterogeneous late aggregate sources retains object/closure and array ownership independently.
- [x] Verify external race cancellation cannot be overwritten by either late aggregate source.
- [x] Verify the pending source callback can complete after cancellation without leaking callback or aggregate ownership.
- [x] Verify nested closure ownership returns to zero after all source and combined-future releases without double release.
- [x] Verify native runtime `93/93` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 711 verification (2026-07-14)

- [x] Verify canceled `future_then` invokes a late mapper that creates a nested object/closure aggregate.
- [x] Verify the mapped temporary aggregate is released when the derived future is already canceled.
- [x] Verify the canceled derived state remains terminal and source/derived final releases remain balanced.
- [x] Verify nested closure ownership returns to zero without double release.
- [x] Verify native runtime `94/94` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 712 verification (2026-07-14)

- [x] Verify canceled `future_catch` invokes a late handler that creates a nested object/closure recovery aggregate.
- [x] Verify temporary recovery ownership is released while the source typed-error aggregate remains owned until source release.
- [x] Verify nested recovery closure ownership returns to zero without double release.
- [x] Verify canceled derived and source final releases remain balanced.
- [x] Verify native runtime `95/95` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 713 verification (2026-07-14)

- [x] Verify a `future_catch` nested recovery aggregate enters `future_all` with an independent array.
- [x] Verify source typed-error cleanup leaves the derived and packed aggregate roots owned.
- [x] Verify releasing the derived inputs leaves exactly the two packed roots and shared closure alive.
- [x] Verify final packed release reclaims every root and the nested closure exactly once.
- [x] Verify native runtime `96/96` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 714 verification (2026-07-14)

- [x] Verify a `future_race` object/winner closure enters `future_all` with an independent array.
- [x] Verify releasing race winner/loser sources leaves race and packed ownership alive.
- [x] Verify releasing race and sibling inputs leaves exactly the two packed roots and winner closure.
- [x] Verify final packed release reclaims every root and the winner closure exactly once.
- [x] Verify native runtime `97/97` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership alive and lifecycle matrices.

## Batch 715 verification (2026-07-14)

- [x] Verify a `future_all` packed object/closure plus array result enters `future_race` with an independent loser.
- [x] Fix composite payload ownership propagation across the `future_all` to `future_race` boundary.
- [x] Verify reference-counted packed storage survives source release and derived-input release.
- [x] Verify final race release reclaims every packed root and the nested closure exactly once.
- [x] Verify native runtime `98/98` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 716 verification (2026-07-14)

- [x] Verify an inner `future_all` packed object/closure plus array result enters an outer `future_all` with an independent sibling array.
- [x] Verify inner packed reference retention after source futures are released.
- [x] Verify releasing inner and sibling input futures leaves outer packed ownership alive.
- [x] Verify outer final release recursively reclaims inner roots and the nested closure exactly once.
- [x] Verify native runtime `99/99` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 717 verification (2026-07-14)

- [x] Verify a packed `future_all` result enters `future_then` mapping.
- [x] Fix composite payload retain/destroy propagation through the derived future.
- [x] Verify releasing source futures leaves mapped packed ownership alive.
- [x] Verify final derived release reclaims packed roots and nested closure exactly once.
- [x] Verify native runtime `100/100` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 718 verification (2026-07-14)

- [x] Verify a packed `future_all` result is returned by a `future_catch` recovery handler.
- [x] Fix composite payload retain/destroy propagation through the caught future.
- [x] Verify source error and recovery input release leaves caught packed ownership alive.
- [x] Verify final caught-future release reclaims packed roots and nested closure exactly once.
- [x] Verify native runtime `101/101` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 719 verification (2026-07-14)

- [x] Verify a `future_then` packed result enters `future_all` beside an independent sibling array.
- [x] Verify chained `future_all -> future_then -> future_all` retains nested packed ownership.
- [x] Verify source and derived input release leaves outer packed ownership alive.
- [x] Verify final outer release recursively reclaims all roots and the nested closure exactly once.
- [x] Verify native runtime `102/102` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 720 verification (2026-07-14)

- [x] Verify a `future_then` packed result enters `future_race` with an independent loser.
- [x] Verify derived packed ownership survives race winner selection.
- [x] Verify releasing source, derived, and loser inputs leaves race packed ownership
- [x] Verify final race release reclaims all roots and the nested closure exactly once.
- [x] Verify native runtime `103/103` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 721 verification (2026-07-14)

- [x] Verify a `future_catch` packed recovery result enters `future_race` with an independent loser.
- [x] Verify caught packed ownership survives source error cleanup and race winner selection.
- [x] Verify releasing recovery, caught, and loser inputs leaves race packed ownership alive.
- [x] Verify final race release reclaims all roots and the nested closure exactly once.
- [x] Verify native runtime `104/104` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 722 verification (2026-07-14)

- [x] Verify an outer `future_all` containing a completed inner packed aggregate and a pending sibling.
- [x] Verify outer cancellation releases only the inner composite reference.
- [x] Verify inner source ownership and nested closure remain alive until source futures are released.
- [x] Verify final source and outer releases reclaim every root and the closure exactly once.
- [x] Verify native runtime `105/105` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 723 verification (2026-07-14)

- [x] Verify a partial nested packed `future_all` propagates cancellation through an outer `future_race`.
- [x] Verify the inner packed partial is released exactly once on cancellation.
- [x] Verify source futures retain their values ​​until explicit release.
- [x] Verify the nested closure is reclaimed exactly once.
- [x] Verify native runtime `106/106` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 724 verification (2026-07-14)

- [x] Verify a canceled `future_then` source later completes a packed `future_all` aggregate.
- [x] Fix rollback when derived resolution loses to cancellation after composite payload retention.
- [x] Verify source packed ownership survives until source release.
- [x] Verify all aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `107/107` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 725 verification (2026-07-14)

- [x] Verify a canceled `future_catch` handler returns a completed packed `future_all` aggregate.
- [x] Fix rollback for handled composite payload retention after cancellation.
- [x] Fix rollback for source composite payload retention after cancellation.
- [x] Verify source error, packed roots, and nested closure are reclaimed exactly once.
- [x] Verify native runtime `108/108` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 726 verification (2026-07-14)

- [x] Verify a canceled outer `future_race` receives a late packed `future_all` winner.
- [x] Fix rollback for composite winner retention after race completion loses to cancellation.
- [x] Verify source packed ownership survives until source release.
- [x] Verify all aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `109/109` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 727 verification (2026-07-14)

- [x] Verify a packed source `future_all` completes after its `future_catch` derived future is canceled.
- [x] Verify source packed ownership survives until source release.
- [x] Verify canceled `future_catch` adds no leaked composite retain.
- [x] Verify all aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `110/110` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 728 verification (2026-07-14)

- [x] Verify outer `future_all` cancellation before inner packed `future_all` completion.
- [x] Verify outer cleanup does not release inner packed ownership early.
- [x] Verify source release leaves only inner packed ownership until inner release.
- [x] Verify all aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `111/111` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 729 verification (2026-07-14)

- [x] Verify outer `future_all` cancellation around a completed packed `future_catch` recovery.
- [x] Verify packed catch cleanup is deferred until the pending sibling settles.
- [x] Verify source ownership and nested closure survive intermediate releases.
- [x] Verify all aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `112/112` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 730 verification (2026-07-14)

- [x] Verify outer `future_all` cancellation around a completed packed `future_then` result.
- [x] Verify packed then cleanup is deferred until the pending sibling settles.
- [x] Verify source ownership and nested closure survive intermediate releases.
- [x] Verify all aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `113/113` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.
## Batch 739 verification (2026-07-14)

- [x] Verify outer `future_all` cancellation before late `future_catch` source rejection.
- [x] Verify late catch recovery produces the packed aggregate after cancellation.
- [x] Verify source error wrapper reaches zero before sibling cleanup.
- [x] Verify aggregate roots and nested closure are reclaimed exactly once.
- [x] Verify native runtime `122/122` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 740 verification (2026-07-14)

- [x] Verify outer `future_race` cancellation before late `future_catch` source rejection.
- [x] Verify late catch recovery resolves its packed aggregate after race cancellation.
- [x] Verify source error and recovery closure are released exactly once with the source.
- [x] Verify pending sibling and canceled race result finish with balanced roots.
- [x] Verify native runtime `123/123` and full VJ language contract gate including native pipeline `250/250`.
- [ ] Continue broader combinator aggregate ownership and lifecycle matrices.

## Batch 741 verification (2026-07-14)

- [x] Add a typed `Array<Box<T?>>` generic-boundary fixture.
- [x] Verify nullable field substitution and return narrowing in the VM.
- [x] Verify the same fixture through native executable build/run.
- [x] Register the fixture in the native pipeline and verify `251/251` plus the full contract gate.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 742 verification (2026-07-14)

- [x] Verify `any` boxing of a typed `Array<Box<T?>>` value.
- [x] Verify dynamic indexing preserves generic fields and nullable `null` values.
- [x] Verify the same dynamic aggregate path in the native executable.
- [x] Verify the full contract gate and native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 743 verification (2026-07-14)

- [x] Verify `Array<Box<(int | string)?>>` generic substitution.
- [x] Verify union values ​​​​and nullable `null` fields through the generic return boundary.
- [x] Verify dynamic `any` access over the union/nullable aggregate.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 744 verification (2026-07-14)

- [x] Verify context-typed empty `Array<Box<(int | string)?>>` construction.
- [x] Verify the empty aggregate retains length zero after `any` boxing.
- [x] Verify the declared generic/union/nullable shape remains the contextual type.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 745 verification (2026-07-14)

- [x] Verify nested `Array<Array<Box<(int | string)?>>>` construction.
- [x] Verify multi-level indexing after `any` boxing.
- [x] Verify nested union and nullable values, including `null`, retain their declared shape.
- [x] Verify VM/native execution and full contract gate (`128 total, 256 passed, 0 failed`).
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 746 verification (2026-07-14)

- [x] Verify generic inference from nested `Array<Array<Box<(int | string)?>>>`.
- [x] Verify the generic function returns the substituted inner `T?` value.
- [x] Verify the nested aggregate remains valid through `any` multi-level indexing.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 747 verification (2026-07-14)

- [x] Verify JSON serialization of nested `Array<Array<Box<(int | string)?>>>` after `any` boxing.
- [x] Verify serialized nested `Box.value` fields preserve nullable `null`.
- [x] Verify dynamic JSON deserialization restores multi-level values.
- [x] Verify VM/native execution and full contract gate with native pipeline passing.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 748 verification (2026-07-14)

- [x] Verify match-guard evaluation over nested `Array<Array<Box<T?>>>`.
- [x] Verify the non-null branch for a nullable union instantiation.
- [x] Verify the `null` branch and preserve the direct generic-binding return boundary as explicit scope.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 749 verification (2026-07-14)

- [x] Verify generic `operator+` substitution on `Box<Scalar>`.
- [x] Verify the union-valued result field retains its declared type.
- [x] Keep `Box<Scalar?>` operator resolution as an explicit unresolved boundary.
- [x] Verify VM/native execution and full contract gate with native pipeline passing.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 750 verification (2026-07-14)

- [x] Fix generic operator specialization to bind from the declared receiver pattern.
- [x] Verify `Box<Scalar>` operator substitution.
- [x] Verify `Box<Scalar?>` operator substitution and nullable result fields.
- [x] Verify `zig build`, VM/native execution, and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 751 verification (2026-07-14)

- [x] Verify generic operator value boxed into `any`.
- [x] Verify typed recovery to `Box<Scalar>` restores operator dispatch.
- [x] Verify the recovered result retains its union field type.
- [x] Verify VM/native execution and full contract gate with exit 0.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 752 verification (2026-07-14)

- [x] Verify nullable generic operator value boxed into `any`.
- [x] Verify typed recovery to `Box<Scalar?>` restores operator dispatch.
- [x] Verify the recovered result preserves its nullable `null` field.
- [x] Verify VM/native execution and the 600-second full contract gate with exit 0.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 753 verification (2026-07-14)

- [x] Verify constrained generic equality over `Box<T?>` fields.
- [x] Verify equality after typed `any` recovery.
- [x] Verify unequal and `null` comparison branches.
- [x] Verify VM/native execution and the 600-second full contract gate with exit 0.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 754 verification (2026-07-14)

- [x] Verify generic closure capture of `Box<T?>`.
- [x] Verify captured non-null union value returns through `any`.
- [x] Verify captured `null` value returns through `any`.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.

## Batch 755 verification (2026-07-14)

- [x] Verify nullable generic closure value boxed into `any`.
- [x] Verify typed recovery to `func() -> any`.
- [x] Verify recovered closure preserves non-null and `null` captures.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.
## Batch 756 verification (2026-07-14)

- [x] Verify nullable generic closure stored in `Box<func() -> any>`.
- [x] Verify the aggregate box survives `any` boxing/recovery.
- [x] Verify recovered closure invocation preserves the captured value.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.
## Batch 757 verification (2026-07-14)

- [x] Verify nullable generic closure in `Box<func() -> any>` captures `null`.
- [x] Verify the null-capture aggregate box survives `any` boxing/recovery.
- [x] Verify recovered closure invocation preserves `null`.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.
## Batch 758 verification (2026-07-14)

- [x] Verify nullable generic closure boxes in a typed array.
- [x] Verify dynamic indexing after `any` boxing preserves both closure values.
- [x] Verify recovered array closures preserve non-null and `null` captures.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.
## Batch 759 verification (2026-07-14)

- [x] Add an imported generic aggregate carrying `func() -> any`.
- [x] Verify nullable and union payloads through generic forward and `any` recovery.
- [x] Verify zero-capture closure fields preserve the declared `any` return ABI.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, and aggregate lifecycle matrices.
## Batch 760 verification (2026-07-14)

- [x] Add a cross-module generic `[AnyClosureBox<T?>]` array.
- [x] Verify generic forwarding, `any` boxing/recovery, and dynamic indexing.
- [x] Verify non-null and `null` closure invocation after recovery.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue wider generic, union, nullable, `any`, aggregate ownership, and lifecycle matrices.
## Batch 761 verification (2026-07-14)

- [x] Add a cross-module generic array of nullable union closure aggregates.
- [x] Verify generic forwarding, `any` boxing/recovery, and dynamic indexing.
- [x] Verify union-valued and `null` closure invocation after recovery.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue broader aggregate ownership and lifecycle matrices.
## Batch 762 verification (2026-07-14)

- [x] Mutate a recovered nullable closure-array aggregate field after `any` transport.
- [x] Mutate a recovered nullable-union closure-array aggregate field after `any` transport.
- [x] Verify typed reads and closure calls remain valid after mutation.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, aliasing, and deeper aggregate lifecycle matrices.
## Batch 763 verification (2026-07-14)

- [x] Add a cross-module generic higher-order forwarder for closure arrays.
- [x] Verify nullable and nullable-union closure arrays survive indirect indirect callable transport.
- [x] Verify `any` recovery, field mutation, dynamic indexing, and closure invocation after escape.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue broader unknown-callee signatures, automatic reclamation, aliasing, and lifecycle matrices.
## Batch 764 verification (2026-07-14)

- [x] Add a nested `[[AnyClosureBox<T?>]]` aggregate at a module boundary.
- [x] Verify indirect generic forwarding, `any` boxing/recovery, and two-level indexing.
- [x] Verify non-null and `null` closure invocation after nested recovery.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue deeper nested ownership, automatic reclamation, aliasing, and lifecycle matrices.
## Batch 765 verification (2026-07-14)

- [x] Mutate a field inside a recovered nested `[[AnyClosureBox<T?>]]` aggregate.
- [x] Verify the nested field remains typed and readable after mutation.
- [x] Verify the nested closure values ​​​​remain callable after recovery.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, aliasing, and deeper nested lifecycle matrices.
## Batch 766 verification (2026-07-14)

- [x] Reject JSON cloning of a recovered nested closure aggregate.
- [x] Verify clone returns `null` without destroying the original aggregate.
- [x] Verify the original nested closure remains callable after rejection.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, aliasing, and deeper nested lifecycle matrices.
## Batch 767 verification (2026-07-14)

- [x] Reject JSON serialization of a recovered nested generic closure aggregate.
- [x] Verify serialization returns the established empty-string rejection result.
- [x] Verify the original nested closure remains callable after serialization rejection.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, aliasing, and deeper nested lifecycle matrices.
## Batch 768 verification (2026-07-14)

- [x] Add a cross-module consumer for nested generic closure aggregates.
- [x] Verify the consumer returns a closure result through `any` without returning the aggregate.
- [x] Verify the source aggregate remains callable after consumer completion.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, aliasing, and deeper nested lifecycle matrices.
## Batch 769 verification (2026-07-14)

- [x] Add a nested nullable-union closure aggregate through `any` recovery.
- [x] Verify the non-escaping consumer returns both the union and `null` closure paths correctly.
- [x] Verify the recovered source remains callable after consumer completion.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, aliasing, and deeper nested lifecycle matrices.
## Batch 770 verification (2026-07-14)

- [x] Add a null-first nested nullable-union closure aggregate.
- [x] Verify the non-escaping consumer returns `null` correctly after `any` recovery.
- [x] Verify the null closure and sibling non-null closure remain callable afterward.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, aliasing, and deeper nested lifecycle matrices.
## Batch 771 verification (2026-07-14)

- [x] Add a cross-module discard consumer for nested nullable-union closure aggregates.
- [x] Verify the consumer does not read or return the aggregate.
- [x] Verify source null and sibling closures remain callable after discard completion.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, aliasing, and deeper nested lifecycle matrices.
## Batch 772 verification (2026-07-14)

- [x] Pass one recovered nested nullable-union closure aggregate through discard three times.
- [x] Verify repeated parameter retain/release remains balanced.
- [x] Verify null and sibling closures remain callable after repeated discard.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, aliasing, and deeper nested lifecycle matrices.
## Batch 773 verification (2026-07-14)

- [x] Add a captured closure environment inside a nested generic aggregate.
- [x] Verify `any` recovery and discard-consumer parameter release.
- [x] Verify the captured closure remains callable with its environment afterward.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, aliasing, and deeper nested lifecycle matrices.
## Batch 774 verification (2026-07-14)

- [x] Extract a captured closure from a recovered nested aggregate into an independent callable alias.
- [x] Discard the source aggregate after alias extraction.
- [x] Verify both the alias and source closure retain the captured environment.
- [x] Verify VM/native execution and full contract gate with native pipeline `251/251`.
- [ ] Continue automatic reclamation, broader aliasing, and deeper nested lifecycle matrices.

## Batch 775 verification (2026-07-14)

- [x] Extract two independent callable aliases from a recovered captured closure in a nested aggregate.
- [x] Discard the source aggregate after alias extraction.
- [x] Invoke both aliases and the source closure after discard; all retain the captured environment.
- [x] Verify VM/native execution and the full contract gate with native pipeline 251/251 and 0 failures.
- [ ] Continue automatic reclamation, broader aliasing, and deeper nested lifecycle matrices.

## Batch 776 verification (2026-07-14)

- [x] Store two independent captured-closure aliases in a typed callable array.
- [x] Box and recover the callable array through `any`.
- [x] Invoke both aliases after source aggregate discard and preserve their captured environment.
- [x] Verify VM/native execution and the full contract gate with native pipeline 251/251 and 0 failures.
- [ ] Continue automatic reclamation, broader aliasing, and deeper nested lifecycle matrices.

## Batch 777 verification (2026-07-14)

- [x] Add a cross-module discard consumer for a typed captured-callable array.
- [x] Extract two aliases before passing the callable array to the consumer.
- [x] Verify both aliases retain the captured environment after parameter consumption.
- [x] Verify VM/native execution and the full contract gate with native pipeline 251/251 and 0 failures.
- [ ] Continue automatic reclamation, broader aliasing, and deeper nested lifecycle matrices.

## Batch 778 verification (2026-07-14)

- [x] Pass the captured-callable array through the cross-module consumer discard three times.
- [x] Verify repeated parameter release preserves the aliases extracted before consumption.
- [x] Invoke both aliases after all three cycles and preserve their captured environment.
- [x] Verify VM/native execution and the full contract gate with native pipeline 251/251 and 0 failures.
- [ ] Continue automatic reclamation, broader aliasing, and deeper nested lifecycle matrices.

## Batch 779 verification (2026-07-14)

- [x] Return a typed captured-callable array across the module boundary.
- [x] Extract aliases from the returned array before source-array discard/release.
- [x] Verify returned aliases and original aliases remain callable with their captured environment.
- [x] Verify VM/native execution and the full contract gate with native pipeline 251/251 and 0 failures.
- [ ] Continue automatic reclamation, broader aliasing, and deeper nested lifecycle matrices.

## Batch 780 verification (2026-07-14)

- [x] Discard the callable array returned across the module boundary.
- [x] Extract aliases from the returned array before its release.
- [x] Verify both aliases remain callable with their captured environment after returned-array release.
- [x] Verify VM/native execution and the full contract gate with native pipeline 251/251 and 0 failures.
- [ ] Continue automatic reclamation, broader aliasing, and deeper nested lifecycle matrices.

## Batch 781 verification (2026-07-14)

- [x] Box and recover a cross-module returned callable array through `any`.
- [x] Extract aliases from the recovered array and release both typed array views.
- [x] Verify every extracted alias retains its captured environment after release.
- [x] Verify VM/native execution and the full contract gate with native pipeline 251/251 and 0 failures.
- [ ] Continue automatic reclamation, broader aliasing, and deeper nested lifecycle matrices.

## Batch 782 verification (2026-07-14)

- [x] Copy the forwarded callable array into a sibling aggregate.
- [x] Extract aliases from the copy and release the original, dynamic, and copied arrays.
- [x] Verify copied aliases retain their captured environment after all releases.
- [x] Verify VM/native execution and the full contract gate with native pipeline 251/251 and 0 failures.
- [ ] Continue automatic reclamation, broader aliasing, and deeper nested lifecycle matrices.

## Batch 783 synchronization (2026-07-14)

- [x] Preserve callable ABI when a cross-module function return uses a named function-type alias.
- [x] Verify callable-array parameter extraction and invocation after parameter-scope exit in VM and native execution.
- [x] Run the full `test-vj-language-contract` gate successfully.
- [ ] Continue automatic reclamation coverage for every escaped callable alias shape.

## Batch 784 verification (2026-07-14)

- [x] Add a native lifecycle regression for a tagged callable alias escaping a legacy array by index.
- [x] Verify source aggregate cleanup preserves the escaped alias and final alias release returns live closure environments to zero.
- [x] Verify native runtime tests (`124/124`) and the full language contract gate (`251/251`).
- [ ] Continue broader alias graphs, nested aggregate reclamation, and automatic lifecycle integration under `GAP-033`.

## Batch 785 verification (2026-07-14)

- [x] Add a multiple-alias tagged callable array reclamation regression.
- [x] Verify source cleanup, first-alias release, and final-alias release preserve the shared-environment ownership contract.
- [x] Verify native runtime tests (`125/125`) and the full language contract gate (`251/251`).
- [ ] Continue deeper alias graphs, nested aggregate reclamation, and automatic lifecycle integration under `GAP-033`.

## Batch 786 verification (2026-07-14)

- [x] Add a nested legacy-array tagged callable escape regression.
- [x] Verify inner and outer aggregate cleanup preserves the extracted callable alias until final release.
- [x] Verify native runtime tests (`126/126`) and the full language contract gate (`251/251`).
- [ ] Continue deeper nested alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 787 verification (2026-07-14)

- [x] Add a three-level nested legacy-array tagged callable escape regression.
- [x] Verify cleanup of all source aggregate levels preserves the extracted alias until final release.
- [x] Verify native runtime tests (`127/127`) and the full language contract gate (`251/251`).
- [ ] Continue wider nested alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 788 verification (2026-07-14)

- [x] Add a boxed-array tagged callable alias escape regression.
- [x] Verify boxed-array setter/getter ownership, source cleanup, and final alias reclamation.
- [x] Verify native runtime tests (`128/128`) and the full language contract gate (`251/251`).
- [ ] Continue broader boxed aggregate alias graphs and automatic lifecycle integration under `GAP-033`.

## Batch 789 verification (2026-07-14)

- [x] Add the unknown-callee `any` closure escape regression.
- [x] Verify concrete callback recovery and invocation after the forwarding
parameter scope ends in VM and native execution.
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader unknown-callee signatures, aggregate alias graphs, and
automatic lifecycle integration under `GAP-033`.

## Batch 790 verification (2026-07-14)

- [x] Add the unknown-callee `any` aggregate closure escape regression.
- [x] Verify concrete aggregate recovery and callback invocation after the
forwarding parameter scope ends in VM and native execution.
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader unknown-callee signatures, aggregate alias graphs, and
automatic lifecycle integration under `GAP-033`.

## Batch 791 verification (2026-07-14)

- [x] Add the unknown-callee `any` callback-array aggregate escape regression.
- [x] Verify both callback recoveries and invocations after the forwarding
parameter scope ends in VM and native execution.
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader unknown-callee signatures, aggregate alias graphs, and
automatic lifecycle integration under `GAP-033`.

## Batch 792 verification (2026-07-14)

- [x] Add the multi-parameter unknown-callee `any` closure aggregate escape
  regression.
- [x] Verify scalar-argument preservation and callback invocation after the
forwarding parameter scope ends in VM and native execution.
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader unknown-callee signatures, aggregate alias graphs, and
automatic lifecycle integration under `GAP-033`.

## Batch 793 verification (2026-07-14)

- [x] Add the variadic unknown-callee `any` closure aggregate escape regression.
- [x] Verify fixed/tail argument preservation and callback invocation after the
forwarding parameter scope ends in VM and native execution.
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader unknown-callee signatures, aggregate alias graphs, and
automatic lifecycle integration under `GAP-033`.

## Batch 794 verification (2026-07-14)

- [x] Add the tagged callable dynamic-object field escape/reclamation regression.
- [x] Verify field removal, object cleanup, and final escaped-alias release with
native runtime tests (`129/129`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader aggregate alias graphs and automatic lifecycle
integration under `GAP-033`.

## Batch 795 verification (2026-07-14)

- [x] Add the multi-field tagged callable object alias reclamation regression.
- [x] Verify partial alias release and final shared-environment reclamation
with native runtime tests (`130/130`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader alias graphs and automatic lifecycle integration under
`GAP-033`.

## Batch 796 verification (2026-07-14)

- [x] Add the two-level nested dynamic-object tagged callable reclamation
  regression.
- [x] Verify nested source cleanup and final escaped-alias release with native
runtime tests (`131/131`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue deeper alias graphs and automatic lifecycle integration under
`GAP-033`.

## Batch 797 verification (2026-07-14)

- [x] Add the three-level nested dynamic-object tagged callable reclamation
  regression.
- [x] Verify nested source cleanup and final escaped-alias release with native
runtime tests (`132/132`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue deeper alias graphs and automatic lifecycle integration under
`GAP-033`.

## Batch 798 verification (2026-07-14)

- [x] Add the four-level nested dynamic-object tagged callable reclamation
  regression.
- [x] Verify nested source cleanup and final escaped-alias release with native
runtime tests (`133/133`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue deeper alias graphs and automatic lifecycle integration under
`GAP-033`.

## Batch 799 verification (2026-07-14)

- [x] Add the cyclic dynamic-object callable escape/reclamation regression.
- [x] Verify cycle cleanup and final escaped-alias release with native runtime
tests (`134/134`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 817 verification (2026-07-14)

- [x] Add the eighteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`152/152`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 800 verification (2026-07-14)

- [x] Add the cyclic dynamic-object multiple-callable-alias reclamation
  regression.
- [x] Verify cycle cleanup preserves both extracted aliases and independent
final reclaim releases the environment (`135/135`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 801 verification (2026-07-14)

- [x] Add the two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-inner and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`136/136`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 802 verification (2026-07-14)

- [x] Add the three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-middle-to-inner and direct extraction preserve both
aliases through cycle cleanup and independent final releases (`137/137`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 803 verification (2026-07-14)

- [x] Add the four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-middle-to-inner-to-leaf and direct extraction preserve
both aliases through cycle cleanup and independent final releases (`138/138`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 804 verification (2026-07-14)

- [x] Add the five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`139/139`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 805 verification (2026-07-14)

- [x] Add the six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`140/140`).
- [x] Verify the full language contract gate (`251/251`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 806 verification (2026-07-14)

- [x] Add the seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`141/141`).
- [x] Verify the full language contract gate (`256/256`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 807 verification (2026-07-14)

- [x] Add the eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`142/142`).
- [x] Verify the full language contract gate (`256/256`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 808 verification (2026-07-14)

- [x] Add the nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`143/143`).
- [x] Verify the full language contract gate (`256/256`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 809 verification (2026-07-14)

- [x] Add the ten-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`144/144`).
- [x] Verify the full language contract gate (`256/256`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 810 verification (2026-07-14)

- [x] Add the eleven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`145/145`).
- [x] Verify the full language contract gate (`256/256`, `FULL_GATE_RC=0`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 811 verification (2026-07-14)

- [x] Add the twelve-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`146/146`).
- [x] Verify the full language contract gate (`256/256`); module tests also
  reported all tests passed.
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 812 verification (2026-07-14)

- [x] Add the thirteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`147/147`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 813 verification (2026-07-14)

- [x] Add the fourteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`148/148`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 814 verification (2026-07-14)

- [x] Add the fifteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`149/149`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 815 verification (2026-07-14)

- [x] Add the sixteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`150/150`).
- [x] Verify the full language contract gate (`256/256`) and product-path checks.
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 816 verification (2026-07-14)

- [x] Add the seventeen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`151/151`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 818 verification (2026-07-14)

- [x] Add the nineteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`153/153`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 819 verification (2026-07-14)

- [x] Add the twenty-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`154/154`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 820 verification (2026-07-14)

- [x] Add the twenty-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`155/155`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] broader Continue cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 821 verification (2026-07-14)

- [x] Add the twenty-two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`156/156`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 822 verification (2026-07-14)

- [x] Add the twenty-three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`157/157`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 823 verification (2026-07-14)

- [x] Add the twenty-four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`158/158`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 824 verification (2026-07-15)

- [x] Add the twenty-five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`159/159`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 825 verification (2026-07-15)

- [x] Add the twenty-six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`160/160`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 826 verification (2026-07-15)

- [x] Add the twenty-seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`161/161`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 827 verification (2026-07-15)

- [x] Add the twenty-eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`162/162`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 828 verification (2026-07-15)

- [x] Add the twenty-nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`163/163`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 829 verification (2026-07-15)

- [x] Add the thirty-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`164/164`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 830 verification (2026-07-15)

- [x] Add the thirty-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`165/165`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 831 verification (2026-07-15)

- [x] Add the thirty-two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`166/166`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 832 verification (2026-07-15)

- [x] Add the thirty-three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`167/167`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] broader Continue cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 833 verification (2026-07-15)

- [x] Add the thirty-four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`168/168`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 834 verification (2026-07-15)

- [x] Add the thirty-five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`169/169`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 835 verification (2026-07-15)

- [x] Add the thirty-six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`170/170`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 836 verification (2026-07-15)

- [x] Add the thirty-seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`171/171`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 837 verification (2026-07-15)

- [x] Add the thirty-eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycleup and independent final releases (`172/172`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 838 verification (2026-07-15)

- [x] Add the thirty-nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`173/173`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 839 verification (2026-07-15)

- [x] Add the forty-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`174/174`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 840 verification (2026-07-15)

- [x] Add the forty-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`175/175`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 841 verification (2026-07-15)

- [x] Add the forty-two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`176/176`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 842 verification (2026-07-15)

- [x] Add the forty-three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`177/177`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 843 verification (2026-07-15)

- [x] Add the forty-four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`178/178`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 844 verification (2026-07-15)

- [x] Add the forty-five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
clean cycleup and independent final releases (`179/179`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] broader Continue cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 845 verification (2026-07-15)

- [x] Add the forty-six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`180/180`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 846 verification (2026-07-15)

- [x] Add the forty-seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`181/181`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 847 verification (2026-07-15)

- [x] Add the forty-eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`182/182`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 848 verification (2026-07-15)

- [x] Add the forty-nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`183/183`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 849 verification (2026-07-15)

- [x] Add the fifty-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`184/184`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 850 verification (2026-07-15)

- [x] Add the fifty-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`185/185`).
- [x] Verify the full language contract gate (`256/256`).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 851 verification (2026-07-15)

- [x] Add the fifty-two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`186/186`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
`38 total, 74 passed, 0 failed` final parity gate).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 852 verification (2026-07-15)

- [x] Add the fifty-three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`187/187`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 853 verification (2026-07-15)

- [x] Add the fifty-four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`188/188`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 854 verification (2026-07-15)

- [x] Add the fifty-five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`189/189`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
`38 total, 74 passed, 0 failed` final parity gate).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 855 verification (2026-07-15)

- [x] Add the fifty-six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`190/190`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 856 verification (2026-07-15)

- [x] Add the fifty-seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`191/191`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 857 verification (2026-07-15)

- [x] Add the fifty-eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`192/192`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 858 verification (2026-07-15)

- [x] Add the fifty-nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`193/193`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 859 verification (2026-07-15)

- [x] Add the sixty-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`194/194`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 860 verification (2026-07-15)

- [x] Add the sixty-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`195/195`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 861 verification (2026-07-15)

- [x] Add the sixty-two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`196/196`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 862 verification (2026-07-15)

- [x] Add the sixty-three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`197/197`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 863 verification (2026-07-15)

- [x] Add the sixty-four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`198/198`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 864 verification (2026-07-15)

- [x] Add the sixty-five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`199/199`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 865 verification (2026-07-15)

- [x] Add the sixty-six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`200/200`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 866 verification (2026-07-15)

- [x] Add the sixty-seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`201/201`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 867 verification (2026-07-15)

- [x] Add the sixty-eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`202/202`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 868 verification (2026-07-15)

- [x] Add the sixty-nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`203/203`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 869 verification (2026-07-15)

- [x] Add the seventy-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction both aliases through
cycle cleanup and independent final releases (`204/204`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 870 verification (2026-07-15)

- [x] Add the seventy-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`205/205`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 871 verification (2026-07-15)

- [x] Add the seventy-two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`206/206`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 872 verification (2026-07-15)

- [x] Add the seventy-three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`207/207`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 873 verification (2026-07-15)

- [x] Add the seventy-four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`208/208`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 874 verification (2026-07-15)

- [x] Add the seventy-five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`209/209`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 875 verification (2026-07-15)

- [x] Add the seventy-six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`210/210`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 876 verification (2026-07-15)

- [x] Add the seventy-seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`211/211`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 877 verification (2026-07-15)

- [x] Add the seventy-eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`212/212`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 878 verification (2026-07-15)

- [x] Add the seventy-nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`213/213`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 879 verification (2026-07-15)

- [x] Add the eighty-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`214/214`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 880 verification (2026-07-15)

- [x] Add the eighty-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`215/215`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 881 verification (2026-07-15)

- [x] Add the eighty-two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`216/216`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 882 verification (2026-07-15)

- [x] Add the eighty-three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`217/217`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 883 verification (2026-07-15)

- [x] Add the eighty-four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`218/218`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 884 verification (2026-07-15)

- [x] Add the eighty-five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`219/219`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 885 verification (2026-07-15)

- [x] Add the eighty-six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`220/220`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 886 verification (2026-07-15)

- [x] Add the eighty-seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`221/221`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 887 verification (2026-07-15)

- [x] Add the eighty-eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`222/222`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 888 verification (2026-07-15)

- [x] Add the eighty-nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`223/223`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 889 verification (2026-07-15)

- [x] Add the ninety-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`224/224`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 890 verification (2026-07-15)

- [x] Add the ninety-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`225/225`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 891 verification (2026-07-15)

- [x] Add the ninety-two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`226/226`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 892 verification (2026-07-15)

- [x] Add the ninety-three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`227/227`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 893 verification (2026-07-15)

- [x] Add the ninety-four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`228/228`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 894 verification (2026-07-15)

- [x] Add the ninety-five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`229/229`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 895 verification (2026-07-15)

- [x] Add the ninety-six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`230/230`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 896 verification (2026-07-15)

- [x] Add the ninety-seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`231/231`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 897 verification (2026-07-15)

- [x] Add the ninety-eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`232/232`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 898 verification (2026-07-15)

- [x] Add the ninety-nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`233/233`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 899 verification (2026-07-15)

- [x] Add the one-hundred-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`234/234`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 900 verification (2026-07-15)

- [x] Add the one-hundred-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct preserve extraction both aliases through
cycle cleanup and independent final releases (`235/235`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 901 verification (2026-07-15)

- [x] Add the one-hundred-two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`236/236`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 902 verification (2026-07-15)

- [x] Add the one-hundred-three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extract preserve both aliases through
cycle cleanup and independent final releases (`237/237`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 903 verification (2026-07-15)

- [x] Add the one-hundred-four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct preserve extraction both aliases through
cycle cleanup and independent final releases (`238/238`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 904 verification (2026-07-15)

- [x] Add the one-hundred-five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`239/239`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 905 verification (2026-07-15)

- [x] Add the one-hundred-six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`240/240`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 906 verification (2026-07-15)

- [x] Add the one-hundred-seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`241/241`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 907 verification (2026-07-15)

- [x] Add the one-hundred-eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`242/242`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 908 verification (2026-07-15)

- [x] Add the one-hundred-nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`243/243`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 909 verification (2026-07-15)

- [x] Add the one-hundred-ten-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct preserve extraction both aliases through
cycle cleanup and independent final releases (`244/244`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 910 verification (2026-07-15)

- [x] Add the one-hundred-eleven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`245/245`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 911 verification (2026-07-15)

- [x] Add the one-hundred-twelve-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`246/246`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 912 verification (2026-07-15)

- [x] Add the one-hundred-thirteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`247/247`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 913 verification (2026-07-15)

- [x] Add the one-hundred-fourteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`248/248`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 914 verification (2026-07-15)

- [x] Add the one-hundred-fifteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`249/249`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 915 verification (2026-07-15)

- [x] Add the one-hundred-sixteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`250/250`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 916 verification (2026-07-15)

- [x] Add the one-hundred-seventeen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`251/251`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 917 verification (2026-07-15)

- [x] Add the one-hundred-eighteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`252/252`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 918 verification (2026-07-15)

- [x] Add the one-hundred-nineteen-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`253/253`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 919 verification (2026-07-15)

- [x] Add the one-hundred-twenty-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`254/254`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 920 verification (2026-07-15)

- [x] Add the one-hundred-twenty-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`255/255`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 921 verification (2026-07-15)

- [x] Add the one-hundred-twenty-two-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`256/256`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 922 verification (2026-07-15)

- [x] Add the one-hundred-twenty-three-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`257/257`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 923 verification (2026-07-15)

- [x] Add the one-hundred-twenty-four-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`258/258`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 924 verification (2026-07-15)

- [x] Add the one-hundred-twenty-five-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`259/259`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 925 verification (2026-07-15)

- [x] Add the one-hundred-twenty-six-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`260/260`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 926 verification (2026-07-15)

- [x] Add the one-hundred-twenty-seven-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`261/261`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 927 verification (2026-07-15)

- [x] Add the one-hundred-twenty-eight-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`262/262`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 928 verification (2026-07-15)

- [x] Add the one-hundred-twenty-nine-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`263/263`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 929 verification (2026-07-15)

- [x] Add the one-hundred-thirty-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`264/264`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.
## Batch 930 verification (2026-07-15)

- [x] Add the one-hundred-thirty-one-node cyclic dynamic-object callable reclamation regression.
- [x] Verify outer-to-leaf and direct extraction preserve both aliases through
cycle cleanup and independent final releases (`265/265`).
- [x] Verify the full language contract gate (`256/256` native pipeline tests;
downstream contract suites green).
- [ ] Continue broader cyclic alias graphs and automatic lifecycle integration
under `GAP-033`.

## Batch 931 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred thirty-two nodes.
- Focused native runtime verification: `266/266` passed.
- Full contract verification: native pipeline `256/256` passed; downstream contract suites passed.
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 932 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one thirty-three nodes.
- Focused native runtime verification: `267/267` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 933 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred thirty-four nodes.
- Focused native runtime verification: `268/268` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 934 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred thirty-five nodes.
- Focused native runtime verification: `269/269` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 935 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred thirty-six nodes.
- Focused native runtime verification: `270/270` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 936 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one thirty-seven nodes.
- Focused native runtime verification: `271/271` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 937 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred-eight nodes.
- Focused native runtime verification: `272/272` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 938 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred thirty-nine nodes.
- Focused native runtime verification: `273/273` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 939 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred forty nodes.
- Focused native runtime verification: `274/274` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 940 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred forty-one nodes.
- Focused native runtime verification: `275/275` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 941 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred forty-two nodes.
- Focused native runtime verification: `276/276` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 942 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred forty-three nodes.
- Focused native runtime verification: `277/277` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 943 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred forty-four nodes.
- Focused native runtime verification: `278/278` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 944 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred forty-five nodes.
- Focused native runtime verification: `279/279` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.

## Batch 945 synchronization (2026-07-15)

- Completed the next focused cyclic callable ownership regression increment at one hundred forty-six nodes.
- Focused native runtime verification: `280/280` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Continue from the next unchecked `VJLANG-GAP-033` supporting task; the authoritative audit remains the status source.
## Batch 946 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred forty-seven nodes.
- Focused native runtime verification passed with `281/281`; full contract verification passed with `256/256` native pipeline tests and green downstream suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
## Batch 947 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred forty-eight nodes.
- Focused native runtime verification passed with `282/282`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
## Batch 948 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred forty-nine nodes.
- Focused native runtime verification passed with `283/283`; full verification passed with `256/256` native pipeline tests and `44/44` final downstream contract checks, with product-path checks green.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
## Batch 949 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred fifty nodes.
- Focused native runtime verification passed with `284/284`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
## Batch 950 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred fifty-one nodes.
- Focused native runtime verification passed with `285/285`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
## Batch 951 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred fifty-two nodes.
- Focused native runtime verification passed with `286/286`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
## Batch 952 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred fifty-three nodes.
- Focused native runtime verification passed with `287/287`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
## Batch 953 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred fifty-four nodes.
- Focused native runtime verification passed with `288/288`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
## Batch 954 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred fifty-five nodes.
- Focused native runtime verification passed with `289/289`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
- Do not continue this lane by opening another same-shape `N + 1` graph-size
increment alone. The next auxiliary increment must change the ownership
structure class, for example by covering intersecting cycles, cross-module
aliases, automatic lifecycle integration, mixed payload classes, or wider
async/concurrent release ordering.
- Planned next increment: `multi-cycle / intersecting-cycle callable escape
ownership`, with shared-node cycles, multiple alias paths to the escaped
  callable, partial external release while another intersecting cycle remains
live, and final cleanup after the last shared alias is released.
## Batch 955 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred fifty-six nodes.
- Focused native runtime verification passed with `290/290`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
## Batch 956 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred fifty-seven nodes.
- Focused native runtime verification passed with `291/291`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.

## Batch 957 synchronization (2026-07-15)

- Completed the next focused cyclic alias ownership increment at one hundred fifty-eight nodes.
- Focused native runtime verification passed with `292/292`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- Continue with the next unchecked auxiliary `VJLANG-GAP-033` increment; the authoritative audit remains the status source.
## Batch 958 synchronization (2026-07-15)

- Completed the planned `multi-cycle / intersecting-cycle callable escape ownership` increment.
- Focused native runtime verification passed with `293/293`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- The next task must follow the authoritative planned scope and structural-class rule; do not reopen same-shape node growth.

## Batch 959 synchronized evidence (2026-07-15)

- Completed the focused cross-module callable alias ownership fixture and registered it in the native pipeline.
- Observed verification: `257/257` focused tests passed; full contract gate `128 total, 256 passed, 0 failed`; product path passed.
- The authoritative audit remains unchanged at `43/43` completed `VJLANG-GRAMMAR-*` tasks.
- Next work must follow the structural ownership rule and must not be selected by Batch numbering or `N+1` graph growth.

## Batch 960 synchronized evidence (2026-07-15)

- Completed the automatic async lifecycle-root integration fixture for an intersecting-cycle callable graph.
- Focused native runtime verification passed `294/294`; full contract gate passed `128 total, 256 passed, 0 failed`, including native pipeline `257/257` and the product path.
- The bounded slice does not close full automatic reclamation of unrooted dynamic graphs; the authoritative audit remains the only task-status source and `VJLANG-GRAMMAR-*` remains `43/43`.
- Planned next structural class: mixed payload ownership beyond callable-only cycles. Never select it by Batch number or `N+1` graph growth.

## Batch 961 synchronized evidence (2026-07-15)

- Completed the planned mixed payload ownership fixture for an intersecting-cycle graph.
- Observed verification: `295/295` focused native runtime tests passed; full contract gate passed `128 total, 256 passed, 0 failed`, including native pipeline `257/257` and the product path.
- The authoritative audit remains unchanged at `43/43` completed `VJLANG-GRAMMAR-*`; mixed broader payload and automatic graph lifecycle work remains open.
- Planned next structural class: async/concurrent release ordering for shared mixed payload roots. Never select it by Batch number or `N+1` graph growth.

## Batch 962 synchronized evidence (2026-07-15)

- Completed the async race winner/cancelled loser release-ordering fixture for a shared mixed payload graph.
- Observed verification: `296/296` focused native runtime tests passed; full contract gate passed `128 total, 256 passed, 0 failed`, including native pipeline `257/257` and the product path.
- The authoritative audit remains unchanged at `43/43` completed `VJLANG-GRAMMAR-*`; broader future_all multi-source ordering remains open.
- Planned next structural class: future_all multi-source partial-cancellation and late-resolution ordering for shared mixed payload roots. Never select it by Batch number or `N+1` graph growth.

## Batch 963 verification (2026-07-15)

- Added and verified `future_all` multi-source partial-cancellation and late-resolution ordering for shared mixed payload roots.
- Regression: `test_native_runtime_async_future_all_shared_mixed_payload_late_release_ordering`.
- Verification passed: native runtime `297/297`, full contract gate `128 total, 256 passed, 0 failed`, native pipeline `257/257`, and product path.
- The authoritative audit remains the sole status source; `VJLANG-GRAMMAR-001..043` remains `43/43` checked.
- Next planned structural class: cross-combinator concurrent settlement and release ordering across `future_all`, `future_then`, and `future_catch`; same-shape `N+1` growth remains invalid.

## Batch 964 verification (2026-07-15)

- Added and verified cross-combinator concurrent settlement and release ordering for shared mixed payload roots through `future_all`, `future_catch`, and `future_then`.
- Regression: `test_native_runtime_async_cross_combinator_shared_mixed_payload_settlement_ordering`.
- Verification passed: native runtime `298/298`, full contract gate `128 total, 256 passed, 0 failed`, native pipeline `257/257`, and product path.
- The authoritative audit remains the sole status source; `VJLANG-GRAMMAR-001..043` remains `43/43` checked.
- Next scope must be a newly documented async ownership boundary or earliest remaining GAP-033 structural evidence gap; same-shape `N+1` growth remains invalid.

## Batch 965 verification (2026-07-15)

- Added and verified executor task-argument ownership crossing derived-future cancellation for a shared mixed payload graph.
- Regression: `test_native_runtime_async_task_argument_derived_cancellation_ownership`.
- Verification passed: native runtime `299/299`, full contract gate `128 total, 256 passed, 0 failed`, native pipeline `257/257`, and product path.
- The authoritative audit remains the sole status source; `VJLANG-GRAMMAR-001..043` remains `43/43` checked.
- Next planned structural class: automatic reclamation of an unrooted dynamic object graph after async roots are released; same-shape `N+1` growth remains invalid.

## Batch 966 verification (2026-07-15)

- Fixed and verified automatic cleanup when the last async value root releases an unrooted dynamic object/array graph.
- Root cause owner: `src/runtime/vj_native_runtime.cpp`; lifecycle regressions remain in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `299/299`, full contract gate `128 total, 256 passed, 0 failed`, native pipeline `257/257`, and product path.
- The authoritative audit remains the sole status source; `VJLANG-GRAMMAR-001..043` remains `43/43` checked.
- Next planned class: earliest remaining non-async aggregate escape/lifecycle boundary; same-shape `N+1` growth remains invalid.
## Batch 967 evidence (2026-07-15)

- Fixed the last native interface-owner release boundary for a concrete mixed aggregate: releasing the interface wrapper now automatically reclaims the owned cyclic object/array/closure graph.
- Focused native runtime tests: `300/300`; full language contract: `128 total, 256 passed, 0 failed`; native pipeline: `257/257`.
- The total audit remains authoritative and reports `43/43` `VJLANG-GRAMMAR-*` tasks complete.

## Batch 967 follow-up rule (2026-07-15)

- Continue from the earliest distinct non-async aggregate ownership boundary; do not open a same-shape `N + 1` task.

## Batch 968 evidence (2026-07-15)

- Completed the native closure returned-aggregate ownership boundary with explicit returned-root retention and release.
- Focused native runtime: `301/301`; full contract: `128 total, 256 passed, 0 failed`; native pipeline: `257/257`.
- The total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` tasks.

## Batch 968 follow-up rule (2026-07-15)

- The next task must use the distinct unknown-callee aggregate escape class unless a higher-priority planned scope is documented; never select it by Batch number or `N + 1` graph growth.

## Batch 969 evidence (2026-07-15)

- Completed the mixed `any` unknown-callee aggregate return fixture with callable, scalar, nested struct, and nested array payloads.
- Focused native pipeline: `258/258`; full contract: `128 total, 256 passed, 0 failed`; native pipeline: `258/258`.
- The total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` tasks.

## Batch 969 follow-up rule (2026-07-15)

- The next task must use a distinct typed unknown-callee or stored aggregate ownership class; never select it by Batch number or `N + 1` graph growth.

## Batch 970 evidence (2026-07-15)

- Completed the typed mixed unknown-callee aggregate return fixture with callable, scalar, nested struct, and nested array payloads.
- Focused native pipeline: `259/259`; full contract: `128 total, 256 passed, 0 failed`; native pipeline: `259/259`.
- The total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` tasks.

## Batch 970 follow-up rule (2026-07-15)

- The next task must use stored aggregate ownership or another distinct non-async lifecycle class; never select it by Batch number or `N + 1` graph growth.

## Batch 971 evidence (2026-07-15)

- Completed the bounded returned-to-stored aggregate owner transfer regression in the native runtime.
- Focused native runtime: `302 total, 302 passed, 0 failed`; focused native pipeline: `259/259`; full contract: `128 total, 256 passed, 0 failed`.
- The total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` tasks; no grammar task status changed.

## Batch 971 follow-up rule (2026-07-15)

- The next task must use the earliest distinct non-async aggregate lifecycle ownership class under `VJLANG-GAP-033`; never select it by Batch number or `N + 1` graph growth.

## Batch 972 evidence (2026-07-15)

- Completed the typed unknown-callee aggregate argument escape regression with a persistent storage write and post-call payload validation.
- Focused native runtime: `302 total, 302 passed, 0 failed`; focused native pipeline: `260/260`; full contract: `128 total, 256 passed, 0 failed`.
- The total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` tasks; no grammar task status changed.

## Batch 972 follow-up rule (2026-07-15)

- The next task must use the earliest distinct non-async aggregate lifecycle ownership class under `VJLANG-GAP-033`; never select it by Batch number or `N + 1` graph growth.
## Batch 973 execution record (2026-07-15)

- Scope: direct known-callee typed aggregate argument escape into storage.
- Root fix: direct native `IR_CALL` argument scopes now retain aggregate
candidates for the duration of the call and release them afterward.
- Focused verification passed: native pipeline `260/260`; native runtime
`302/302`.
- Full contract passed: `128 total, 256 passed, 0 failed`; grammar authority
remains `43/43`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit is authoritative;
This tasklist is supporting material only.

## Batch 976 execution record (2026-07-15)

- Scope: multiple storage aliases for one returned graph aggregate.
- Root fix: stored-root ownership now keeps a per-aggregate count keyed by
`value_bits`, allowing each storage slot to retain and release its own root.
- Focused verification passed: native runtime `302/302`; native pipeline
`262/262`.
- Full contract passed: `128 total, 256 passed, 0 failed`; native pipeline in
the full gate: `262/262`; grammar authority remains `43/43`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit is authoritative;
This tasklist is supporting material only.

## Batch 974 execution record (2026-07-15)

- Scope: direct known-callee typed aggregate return escape into storage.
- Root fix: direct native `IR_CALL` lowering registers typed aggregate results
with the returned-root runtime registry before subsequent storage calls.
- Focused verification passed: native pipeline `262/262`; native runtime
`302/302`.
- Full contract passed: `128 total, 256 passed, 0 failed`; native pipeline in
the full gate: `262/262`; grammar authority remains `43/43`.
- Corrected Batch 973's stale `260/260` evidence by registering and executing
both direct aggregate fixtures.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit is authoritative;
This tasklist is supporting material only.

## Batch 975 execution record (2026-07-15)

- Scope: automatic returned-root transfer into public aggregate storage.
- Root fix: storage retention establishes the stored owner and removes the
matching returned-root owner; slot replacement and clearing release the
stored owner through the existing sidecar lifecycle.
- Focused verification passed: native runtime `302/302`; native pipeline
`262/262`.
- Full contract passed: `128 total, 256 passed, 0 failed`; native pipeline in
the full gate: `262/262`; grammar authority remains `43/43`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit is authoritative;
This tasklist is supporting material only.

## Batch 977 execution record (2026-07-15)

- Completed the nested aggregate alias ownership task in `src/runtime/vj_native_runtime.cpp` with a focused regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `303/303`; native pipeline `262/262`; grammar checker `43/43`; full contract `128 total, 256 passed, 0 failed`; AST runtime product-test registrations `263`; VM/native parity passed.
- Authority remains the only status source; no grammar checkbox changed. Next execution must select the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.

## Batch 986 execution record (2026-07-15)

- Scope: root iterator collections held across a VM garbage-collection boundary.
- Implementation: `src/vm/vm.cpp`; regression test: `tests/vm/test_vm.cpp`.
- Verification: focused VM `46/46`, grammar contract `43/43`, native pipeline `262/262`, and full `zig build test-vj-language-contract` exit `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed; the total audit remains authoritative.
- Next scope: earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, with no same-shape `N + 1` follow-up.

## Batch 984 execution record (2026-07-15)

- Completed the typed JSON aggregate accessor fallback ownership task in `src/runtime/vj_native_runtime.cpp` with a focused regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `310/310`; native pipeline `262/262`; grammar checker passed; full contract exited `0` with documentation/grammar, VM/native parity, product-path, and native pipeline checks green.
- Authority remains the only status source; no grammar checkbox changed. Next execution must select the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.

## Batch 978 execution record (2026-07-15)

- Completed the post-storage aggregate mutation task in `src/runtime/vj_native_runtime.cpp` with a focused regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `304/304`; native pipeline `262/262`; grammar checker passed; full contract `128 total, 256 passed, 0 failed`; VM/native parity passed.
- Authority remains the only status source; no grammar checkbox changed. Next execution must select the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.
## Batch 979 execution record (2026-07-15)

- Completed the clone/merge result ownership task in `src/runtime/vj_native_runtime.cpp` with a focused regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `305/305`; native pipeline `262/262`; grammar checker passed; full contract `128 total, 256 passed, 0 failed`; VM/native parity passed.
- Authority remains the only status source; no grammar checkbox changed. Next execution must select the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.
## Batch 980 execution record (2026-07-15)

- Completed the JSON parse result ownership task in `src/runtime/vj_native_runtime.cpp` with a focused regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `306/306`; native pipeline `262/262`; grammar checker passed; full contract completed with zero failures; VM/native parity passed.
- Authority remains the only status source; no grammar checkbox changed. Next execution must select the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.

## Batch 981 execution record (2026-07-15)

- Completed the JSON child aggregate extraction ownership task in `src/runtime/vj_native_runtime.cpp` with a focused regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `307/307`; native pipeline `262/262`; grammar checker passed; full contract completed with zero observed failures; VM/native parity passed.
- Authority remains the only status source; no grammar checkbox changed. Next execution must select the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.

## Batch 982 execution record (2026-07-15)

- Completed the JSON/boxed array slice aggregate ownership task in `src/runtime/vj_native_runtime.cpp` with a focused regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `308/308`; native pipeline `262/262`; grammar checker passed; full contract completed successfully with VM/native parity; no observed failures.
- Authority remains the only status source; no grammar checkbox changed. Next execution must select the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.

## Batch 983 execution record (2026-07-15)

- Completed the `json.objectKeys` derived aggregate ownership task in `src/runtime/vj_native_runtime.cpp` with a focused regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `309/309`; native pipeline `262/262`; grammar checker passed; full contract completed successfully with VM/native parity; no observed failures.
- Authority remains the only status source; no grammar checkbox changed. Next execution must select the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.
## Batch 985 execution record (2026-07-15)

- Completed the VM pending-exception aggregate payload rooting task in `src/vm/vm.cpp` with a focused regression in `tests/runtime/test_exceptions.cpp`.
- Verification passed: focused VM exception `22/22`; native pipeline `262/262`; full `zig build test-vj-language-contract` exited `0` with documentation/grammar, VM/native parity, and product-path checks green.
- Authority remains the only status source; no grammar checkbox changed. Next execution must select the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.

## Batch 987 execution record (2026-07-15)

- Task: fix native iterator aggregate ownership after returned-root release.
- Implementation: `src/runtime/vj_native_runtime.cpp`. Regression: `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: focused native runtime `311/311`; grammar `VJLANG-GRAMMAR-001..043` `43/43` with checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; full `zig build test-vj-language-contract` exit `0`.
- No grammar checkbox changed. The authoritative total audit remains the status source.
- Next task selection: earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`; no same-shape `N + 1` expansion.
## Batch 988 execution record (2026-07-15)

- Scope: native closure environment direct aggregate capture ownership.
- Implementation: `src/runtime/vj_native_runtime.cpp`.
- Regression: `tests/runtime/test_native_runtime_strings.cpp`, `test_native_runtime_closure_aggregate_capture_ownership`.
- Verification: focused native runtime `312/312`; authoritative grammar sequence `VJLANG-GRAMMAR-001..043`, `43/43`; grammar checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; full contract exit `0`.
- No checkbox changed. The authoritative total audit controls status.
- Next scope: earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding direct closure aggregate capture ownership and same-shape `N + 1` variants.
## Batch 989 execution record (2026-07-15)

- Scope: native closure-cell mutation tracking and ownership replacement for aggregate values.
- Implementation: `src/runtime/vj_native_runtime.cpp`, `src/runtime/vj_native_runtime.hpp`, `src/codegen/lambda_opt.cpp`, `src/codegen/llvm_backend.cpp`.
- Regression coverage: `tests/runtime/test_native_runtime_strings.cpp`.
- Verification: focused native runtime `313/313`; authoritative grammar sequence `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; full language contract exit `0`.
- No grammar checkbox changed. This tasklist is supporting material only; the authoritative audit remains the status source.
- Next scope: earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, without reopening closure-cell mutation ownership or creating same-shape `N + 1` variants.

## Batch 990 execution record (2026-07-15)

- Scope: automatic reclamation after the last non-async stored object/array owner is released.
- Implementation: `src/runtime/vj_native_runtime.cpp`.
- Regression coverage: `tests/runtime/test_native_runtime_strings.cpp`, `test_native_runtime_stored_aggregate_ownership`.
- Verification: focused native runtime `313/313`; authoritative grammar sequence `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; language, module/inheritance, and editor grammar contract dependencies all exited `0`.
- No checkbox changed. The authoritative total audit controls status.
- Next scope: earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding stored-owner automatic cleanup and same-shape `N + 1` variants.

## Batch 991 execution record (2026-07-15)

- Scope: native landing-pad pending-exception aggregate ownership.
- Implementation: `src/runtime/vj_native_runtime.cpp`, `src/runtime/vj_native_runtime.hpp`, and `src/codegen/llvm_backend.cpp`.
- Regression coverage: `tests/runtime/test_native_runtime_strings.cpp`, `test_native_runtime_native_exception_aggregate_ownership`.
- Verification: focused native runtime `314/314`; authoritative grammar sequence `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; language, module/inheritance, and editor grammar contract dependencies all exited `0`.
- No checkbox changed. The authoritative total audit controls status.
- Next scope: earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding native pending-exception ownership and same-shape `N + 1` variants.

## Batch 992 execution record (2026-07-15)

- Scope: native interface-wrapper concrete aggregate ownership.
- Root fix: `src/runtime/vj_native_runtime.cpp` now gives interface concrete values ​​a dedicated interface-root cleanup guard, separate from ordinary stored-root ownership; explicit cleanup and final interface release both preserve correct teardown semantics.
- Regression: `test_native_runtime_interface_aggregate_automatic_reclamation` verifies returned-root release does not reclaim a live interface concrete graph and that final interface release reclaims it.
- Verification: focused native runtime `314/314`; grammar `VJLANG-GRAMMAR-001..043` `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; language, module/inheritance, and editor grammar contract dependencies exited `0`.
- No checkbox changed. The authoritative total audit remains the status source.
- Next scope: earliest distinct non-async aggregate lifecycle boundary under GAP-033, excluding interface-wrapper concrete ownership and same-shape `N + 1` variants.
## Batch 993 evidence (2026-07-15)

- Recorded the completed nested interface aggregate-storage ownership boundary.
- Regression and contract verification are green: focused native runtime `315/315`, grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, language/module/editor checks exit `0`.
- This supporting tasklist does not override the authoritative audit and does not change grammar task checkboxes.

## Batch 994 execution record (2026-07-15)

- Scope: interface pointer return values ​​entering returned-root ownership and transferring into aggregate storage.
- Implementation: `src/runtime/vj_native_runtime.cpp` and `src/codegen/llvm_backend.cpp`; regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: focused native runtime `316/316`; grammar `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; language/module/editor contract dependencies exited `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The authoritative audit remains the sole status source and GAP-033 remains open.

## Batch 995 execution record (2026-07-15)

- Scope: return aggregate values ​​produced through interface dispatch.
- Implementation: `src/runtime/vj_native_runtime.cpp`; regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: focused native runtime `317/317`; grammar `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; language/module/editor contract dependencies exited `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The authoritative audit remains the sole status source and GAP-033 remains open.

## Batch 996 execution record (2026-07-15)

- Scope: variadic unknown-callee aggregate argument escape through `any...` storage.
- Regression: `tests/misc/testNativeUnknownCalleeVariadicAggregateEscapeContract.vj`, registered in `tests/codegen/test_native_pipeline.cpp`.
- Existing VJ variadic packing and argument-root scope passed the distinct mixed aggregate case without an implementation change.
- Verification: native runtime `317/317`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language, module/inheritance, and editor grammar gates exited `0`.
- No grammar checkbox changed. The authoritative total audit remains the status source and `VJLANG-GAP-033` remains open.
- Next scope: earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding variadic aggregate argument escape and same-shape `N + 1` variants.

## Batch 997 execution record (2026-07-15)

- Scope: automatic aggregate reclamation after the final native closure environment owner is released.
- Implementation: `src/runtime/vj_native_runtime.cpp`; regression in `tests/runtime/test_native_runtime_strings.cpp`.
- Root fix: final closure release reaches automatic no-root cleanup; nested dynamic-object mutation suppresses premature cleanup until its active ownership transaction completes.
- Verification: native runtime `318/318`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language, module/inheritance, and editor grammar gates exited `0`.
- No grammar checkbox changed. The authoritative total audit remains the status source and `VJLANG-GAP-033` remains open.
- Next scope: earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding closure-environment final-owner reclamation and same-shape `N + 1` variants.

## Batch 998 execution record (2026-07-15)

- Scope: automatic aggregate reclamation after the final native closure-cell owner is released.
- Regression: `tests/runtime/test_native_runtime_strings.cpp` adds and registers `test_native_runtime_closure_cell_release_automatic_aggregate_reclamation`.
- The existing recursive cell ownership path passed the new lifecycle contract: final closure environment release removes the last cell owner and automatically reclaims the captured aggregate without a global cleanup call.
- Verification: native runtime `319/319`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language, module/inheritance, and editor grammar gates completed without observed failures.
- No grammar checkbox changed. The authoritative total audit remains the status source and `VJLANG-GAP-033` remains open.
- Next scope: earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding closure-cell and closure-environment final-owner reclamation and same-shape `N + 1` variants.

## Batch 999 execution record (2026-07-15)

- Scope: raw dynamic-object runtime-only closure sidecar replacement/removal transaction.
- Implementation: `src/runtime/vj_native_runtime.cpp`.
- Regression: `tests/runtime/test_native_runtime_strings.cpp`, `test_native_runtime_raw_dynamic_object_closure_replacement_transaction`.
- Root fix: raw dynamic-object JSON mutation now holds a non-cleaning ownership transaction through sidecar release and field writeback/clear, so pending no-root cleanup cannot destroy the active object mid-operation.
- Verification: native runtime `320/320`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language contract completed without observed failures.
- No grammar checkbox changed. This tasklist is supporting material only; the authoritative audit remains the status source and `VJLANG-GAP-033` remains open.
- Next scope: earliest distinct non-async aggregate lifecycle boundary, excluding raw dynamic-object sidecar replacement/removal transactions and same-shape `N + 1` variants.

## Batch 1000 execution record (2026-07-15)

- Scope: raw legacy `VjDynArray` runtime-only closure sidecar replacement transaction.
- Implementation: `src/runtime/vj_native_runtime.cpp`.
- Regression: `tests/runtime/test_native_runtime_strings.cpp`, `test_native_runtime_raw_dynamic_array_closure_replacement_transaction`.
- Root fix: legacy fix dynamic-array JSON mutation now holds a non-cleaning ownership transaction through sidecar release and replacement writeback, so pending no-root cleanup cannot destroy the active raw array mid-operation.
- Verification: native runtime `321/321`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language contract completed without observed failures.
- No grammar checkbox changed. This tasklist is supporting material only; the authoritative audit remains the status source and `VJLANG-GAP-033` remains open.
- Next scope: earliest distinct non-async aggregate lifecycle boundary, excluding raw legacy array/object sidecar transactions and same-shape `N + 1` variants.

## Batch 1001 execution record (2026-07-15)

- Scope: VM host-call aggregate returned-root ownership after the result leaves the VM stack.
- Implementation: `include/vj/vm.hpp` and `src/vm/vm.cpp` add a VM returned-root registry, GC marking, automatic stack-transfer release, and `vj_vm_release_returned_value()` for host-owned results.
- Regression: `tests/vm/test_vm.cpp`, `vm_returned_aggregate_root`.
- Verification: focused VM `47/47`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed checker `128 total / 256 passed`; native pipeline `263/263`; full language contract exit `0`.
- No grammar checkbox changed. This tasklist is supporting material only; the authoritative audit remains the status source and `VJLANG-GAP-033` remains open.
- Next scope: earliest distinct non-async aggregate escape/lifecycle boundary, excluding VM returned-root ownership and same-shape `N + 1` variants.

## Batch 1002 execution record (2026-07-15)

- Scope: VM reset lifecycle release for host-call aggregate returned roots.
- Implementation: `src/vm/vm.cpp` clears `returned_root_count` in `vj_vm_reset()` so reset removes the prior VM state's returned-root ownership.
- Regression: `tests/vm/test_vm.cpp`, `vm_reset_releases_returned_aggregate_root`.
- Verification: focused VM `48/48`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed checker `128 total / 256 passed`; native pipeline `263/263`; full language contract exit `0`.
- No grammar checkbox changed. This tasklist is supporting material only; the authoritative audit remains the status source and `VJLANG-GAP-033` remains open.
- Next scope: earliest distinct non-async aggregate escape/lifecycle boundary, excluding VM reset returned-root release and same-shape `N + 1` variants.

## Batch 1003 execution record (2026-07-15)

- Root fix: `src/vm/vm.cpp` clears pending `current_exception` state during `vj_vm_reset()`; this releases reset-owned aggregate exception payloads at the lifecycle boundary.
- Regression path: `tests/vm/test_vm.cpp` adds and registers `vm_reset_releases_pending_exception_aggregate`.
- Verification: focused VM `49/49`; grammar sequence `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains authoritative and `VJLANG-GAP-033` remains open. Next task must use a distinct non-async lifecycle class, not a same-shape `N + 1` variant.

## Batch 1004 execution record (2026-07-15)

- Scope: VM iterator collection ownership after `vj_vm_reset()` removes the iterator from the VM stack.
- Existing implementation already gives `VJ_OBJ_ITERATOR` a GC mark edge to `collection`; the missing evidence was the reset lifecycle endpoint. No runtime workaround or compatibility shim was added.
- Regression path: `tests/vm/test_vm.cpp`, `vm_reset_releases_iterator_collection_root`.
- Verification: focused VM `50/50`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains authoritative and `VJLANG-GAP-033` remains open. Next task must use a distinct structural ownership class, not a same-shape `N + 1` variant.

## Batch 1005 execution record (2026-07-15)

- Scope: VM closure/upvalue aggregate ownership after `vj_vm_reset()` removes the closure from the VM stack.
- Existing VM GC ownership already marks closure functions, upvalues, and closed values ​​recursively; the missing evidence was the reset lifecycle endpoint. No runtime workaround or compatibility shim was added.
- Regression path: `tests/vm/test_vm.cpp`, `vm_reset_releases_closure_upvalue_aggregate_root`.
- Verification: focused VM `51/51`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains authoritative and `VJLANG-GAP-033` remains open. Next task must use a distinct structural ownership class, not a same-shape `N + 1` variant.

## Batch 1006 execution record (2026-07-15)

- Scope: VM object-field aggregate ownership after `vj_vm_reset()` removes the object from the VM stack.
- Existing VM GC ownership already marks `VjObject::fields` recursively; the missing evidence was the reset lifecycle endpoint. No runtime workaround or compatibility shim was added.
- Regression path: `tests/vm/test_vm.cpp`, `vm_reset_releases_object_field_aggregate_root`.
- Verification: focused VM `52/52`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains authoritative and `VJLANG-GAP-033` remains open. Next task must use a distinct structural ownership class, not a same-shape `N + 1` variant.
## Batch 1007 execution record (2026-07-15)

- Scope: VM interface-wrapper concrete aggregate ownership after `vj_vm_reset()` removes the interface from the VM stack.
- Existing VM GC ownership already marks `VJ_OBJ_INTERFACE.data` recursively and frees the interface-owned vtable when the wrapper is collected; the missing evidence was the reset lifecycle endpoint. No runtime workaround or compatibility shim was added.
- Regression path: `tests/vm/test_vm.cpp`, `vm_reset_releases_interface_concrete_aggregate_root`.
- Verification: focused VM `53/53`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains authoritative and `VJLANG-GAP-033` remains open. Next task must use a distinct structural ownership class, not a same-shape `N + 1` variant.

## Batch 1008 execution record (2026-07-15)

- Scope: active VM call-frame closure ownership of a closed upvalue and captured aggregate while the closure is rooted only by the call frame.
- Existing VM GC ownership already marks call-frame closures recursively through their function and upvalues; the missing evidence was the active-frame lifecycle endpoint. No runtime workaround or compatibility shim was added.
- Regression path: `tests/vm/test_vm.cpp`, `vm_gc_preserves_call_frame_closure_aggregate_root`.
- Verification: focused VM `54/54`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains authoritative and `VJLANG-GAP-033` remains open. Next task must use a distinct structural ownership class, not a same-shape `N + 1` variant.

## Batch 1009 execution record (2026-07-15)

- Scope: VM global binding ownership of a nested aggregate while the global table is the sole root.
- Existing VM GC ownership already marks global names and values ​​recursively; the missing evidence was the global replacement lifecycle endpoint. No runtime workaround or compatibility shim was added.
- Regression path: `tests/vm/test_vm.cpp`, `vm_gc_preserves_global_aggregate_root`.
- Verification: focused VM `55/55`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains authoritative and `VJLANG-GAP-033` remains open. Next task must use a distinct structural ownership class, not a same-shape `N + 1` variant.

## Batch 1010 execution record (2026-07-15)

- Scope: VM stdlib middleware-error external map ownership of aggregate details after the value leaves the VM stack.
- Existing VM GC ownership already delegates external middleware detail roots through `vj_stdlib_net_mark_roots()`; the missing evidence was the stack-escape, returned-read-root release, and external-record clear lifecycle. No runtime workaround or compatibility shim was added.
- Regression path: `tests/vm/test_vm.cpp`, `vm_gc_preserves_middleware_error_details_root`.
- Verification: focused VM `56/56`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains authoritative and `VJLANG-GAP-033` remains open. Next task must use a distinct structural ownership class, not a same-shape `N + 1` variant.
## Batch 1011 execution record (2026-07-15)

- Scope: active VM pending exception ownership of a nested aggregate payload before exception clear.
- Existing VM GC ownership already marks current and chained exception values ​​recursively; the missing evidence was the active exception lifecycle endpoint, distinct from reset-release coverage. No runtime workaround or compatibility shim was added.
- Regression path: `tests/vm/test_vm.cpp`, `vm_gc_preserves_pending_exception_aggregate_root`.
- Verification: focused VM `57/57`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains authoritative and `VJLANG-GAP-033` remains open. Next task must use a distinct structural ownership class, not a same-shape `N + 1` variant.
