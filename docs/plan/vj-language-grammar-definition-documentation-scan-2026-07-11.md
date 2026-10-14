# VJ Language Grammar Definition & Documentation Scan (2026-07-11)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Synchronization checkpoint (2026-07-13)

The total audit is the only task-status authority. `VJLANG-GRAMMAR-001..043`
are complete; this scan is supporting evidence only. Batch 568 and Batch 669
are historical evidence; Batch 799 is the latest synchronized boundary and
records callable aliases inside cyclic dynamic objects surviving cleanup and
final reclamation. Wider composed
matrices remain open under `VJLANG-GAP-033`.
The historical Batch 568
synchronized auxiliary boundary: raw dynamic-object handles now participate in
the shared recursive equality owner; boxed and legacy aggregate equality now uses a
visited-pair guard for cyclic values; boxed arrays now compare embedded legacy
handles through representation-aware recursive equality; boxed and legacy array membership now use the
shared recursive equality owners, including nested arrays, while array
ownership, slice, reverse, sort, JSON equality, and external-callee callable
escape remain covered by the preceding batches.
explicitly non-serializable. General escape analysis and automatic lifecycle
integration remain open under `VJLANG-GAP-033`.
Namespace/re-exported defaults and the remaining GRA-004
lifecycle matrix also stay open.

Batch 538 through Batch 548 are historical `GAP-033` boundaries for JSON wrapper
closure ownership, serializable clone/merge conversion, aggregate ownership, and
callable escape. Batch 549 now covers boxed-array JSON structural equality;
callable serialization, general escape analysis, and wider lifecycle evidence
remain open.

> **Synchronized 2026-07-13:** The authoritative audit
> [`vj-language-grammar-contract-audit.md`](vj-language-grammar-contract-audit.md)
> is complete through `VJLANG-GRAMMAR-043`. The archived continuation
> checkboxes below are historical scan evidence only; they do not reopen the mainline
> tasks. Formatter/visualizer continuation rows are archived as covered by
> `VJLANG-GRAMMAR-042` and the AST lifecycle gate in `043`.

## Current auxiliary status (2026-07-14)

The parent audit remains the only status authority. `VJLANG-GAP-027` is now
closed after fixing ordinary array literal inference to use dynamic `[T]`
instead of silently inferring `[T; literal_count]`. Focused inference,
formatter, VM/native composition, and the stable unsupported-spread boundary
were verified. GAP-028 is now closed with the explicit no-standalone-object-type
decision and JSON API boundary. GAP-031 is closed with product evidence for
circular import rejection, duplicate named-import rejection, re-export,
private-export rejection, imported operators, import initialization order,
cache identity, reverse invalidation, and persistent-watch refresh. The
RD/LL(*)/Hybrid import-form matrix and complete import-syntax diagnostic parity
cases pass `zig build test_llstar_vs_recursive` with `0 failed`; formatter/
visualizer coverage is enforced by the language contract gate, and the
Stage12.2 closure audit passes. GAP-032 is also closed: all active namespace
imports use canonical module aliases, and the active-source grammar gate rejects
new `import * as` forms. Historical/external parser compatibility is explicitly
bounded to non-normative fixtures. Remaining auxiliary GAP items are `033` and
`034`; historical scan entries below are retained as historical evidence.
The historical Batch 523 boundary recorded dead-local native closure
reclamation. The historical `GAP-033` boundary was Batch 549: boxed-array JSON
contains uses structural equality, while callable serialization, general escape
analysis, and wider lifecycle evidence remain open.

## Scope

- Grammar definition: `include/vj/vj_grammar.hpp`
- Syntax description: `docs/design/grammar.md`
- Language reference: `docs/reference/language-reference.md`
- API documentation: `docs/reference/api-reference.md`
- Specification generation and audit script:
- `scripts/checks/language/check_vj_language_grammar_contract.py`
  - `scripts/checks/language/check_vj_syntax_inventory.py`
  - `scripts/checks/language/check_vj_ast_pass_matrix.py`

## Quick Scan Evidence

- `check_vj_language_grammar_contract.py`: 121 tokens, 83 rules.
- `check_vj_syntax_inventory.py`: 285 rows.
- `check_vj_ast_pass_matrix.py`: 91 AST/type type rows, lifecycle gate passed.
- `docs/plan/vj-language-syntax-inventory-generated.md` is the generated capability matrix; its
Status cannot override general audit. The current AST/type matrix consists of 91 enumeration items, and new enumeration items are added
Must first pass AST pass-matrix gate.

## Batch 69 Closure Evidence

- The specification text and implementation of GRA-008 have been aligned: `()`, `(expr)`, `(expr,)`, multi-element tuple
Consistent with illegal `(,)` in RD/LL(*), AST, grammar inventory, VM/native evidence.
- This round of verification: parser 98/98, RD/LL(*) comparison 0 failed, LL(*) 87 items 0 failed, grammar
The contract checker passed, and the tuple VM and native object compilation passed.
- `vjfmt` fails for the current function body fixture which is still in the old parser path. The formatter should be repaired separately in the future.
Toolchain; this issue does not change the language contract status of GRA-008.

## Batch 70 Closure Evidence

- GRA-004 function-type composition bounds fixed: full type expression is parsed first,
Only when the subsequent `:` appears explicitly, it will be reinterpreted as a named parameter to avoid generic/qualified type being
identifier lookahead truncation.
- `test-func-type-syntax` 18/18, RD/LL(*) parity, VM/native fixture, existing type
Composition regressions, negative example build and grammar checker all passed.

## Batch 71 Closure Evidence

- Function-type AST clone now initializes optional parameter-name slots explicitly, preserving
the distinction between named and unnamed parameters across arenas.
- Dedicated function-type clone/compare coverage, AST clone 39/39, AST compare 42/42, parser
parity, grammar checker, VM, and native executable verification all pass.

## Batch 72 Closure Evidence

- Generic type substitution is verified through a function-valued struct field and a nullable
generic array field, not only through parser ASTs.
- `testGenericFunctionFieldSpecializationContract.vj` passes in VM and native execution, and
the existing generic function-type argument fixture plus grammar contract checker remain
  green.

These `audit-required` items indicate that it is not currently a trinity closed loop of "executable syntax + downstream semantics + runtime implementation".

## Confirmed high-risk differences (by priority)

### P0 (blocking)

1. **The object/array/tuple literal value model does not complete the "language-level document consistency" closed loop**
- Current status: `
VJLANG-GAP-027` (array literal), `VJLANG-GAP-028` (boundary between object literal and JSON/structure) are not closed loops.
- Triggering problem: User feedback "Creating a new article cannot be initialized normally/New object semantics are confused".
 - Assignment:
- Clarify whether `{...}` is a normal object, JSON expression or structure literal at runtime; write unified EBNF and capability status for `RULE_OBJECT_LITERAL`, `RULE_STRUCT_LITERAL`, `RULE_TUPLE_LITERAL`.
- Provide regression cases (forward + reverse) in the four layers of parser/semantic/IR/VM/native.
- Clean up misleading behavior in editor examples and `api-reference`.
- Acceptance: `typecheck + vj run + native` `array/object/object` literals can be deterministically distinguished through isomorphic examples.

2. **`typeof` / `instanceof` / `new` / `delete` reserved status has been unified**
- `docs/reference/language-reference.md`, `docs/reference/api-reference.md` and
 `docs/design/grammar.md` both state that they are not executable built-in functions or expression operators.
- API reference documents stable diagnostic text for parser; migration guide no longer maps `typeof` to function calls.
- `sizeof` still only appears as a historical/future syntax literal and is not part of VJ's current executable builtin surface.
- Acceptance evidence: LL(*)/RD invalid-expression parity and native reserved-operator contract both cover four keywords.

3. **`ast-kind` coverage is still `audit-required`, but it is not in the "implemented" state**
- Current status: 91 AST/type kind in `docs/plan/vj-language-syntax-inventory-generated.md` have been included in lifecycle gates.
- Task:
- Complete the AST life cycle coverage (clone/compare/visit/pretty/dump) and three-layer execution closed loop (parser, IR, VM/native) correlation matrix.
 - Do not accept false positives of "only parser exists, semantics are not closed".
- Acceptance: The same AST-kind and its corresponding capability matrix become executable gate control, and the gate no longer allows unclosed loop items to pass.

### P1 (Important)

4. **`private` underlined built-in names are directly visible. Problems still need to be strictly closed (`_array_*` / `_string_*` / `_json_*`, etc.)**
- Current status: `VJLANG-GAP-030` is planned in the task list, but documentation and user feedback indicate that there is still a risk of leakage in practical scenarios.
- Mission:
- Scan standard library user interface examples and `vjblog`/`examples` for occurrences of direct private built-in names.
- Check whether the three layers of parsing/semantics/IR reject these private calls uniformly.
- Acceptance: Added regression: Unauthorized source file call `_xxx_*` naming must be stable and a semantic error will be reported.

5. **The import grammar copy is not consistent with the "formal style"**
- Current status: `docs/design/grammar.md` already has `import * as`, `import name from`, `import { ... } from`, `import "..."`, and users reported that the `import*` style is often misused.
- Task:
 - Fixed and published the "standard import format comparison table": bare import, named import, namespace import, alias import.
 - All document examples are unified into the same standard writing method; historical writing methods are only retained in the "Compatible/Obsolete" chapter.
- Mandatory test: Two writings of the same path should only produce the same semantics (including the normalization behavior of `std/fs` and `std.fs`).

6. **`type Names = List<string>` This type of old example needs to be replaced**
- Current status: `docs/reference/language-reference.md` still has `type Names = List<string>`.
 - Task:
- Full text scan and replace with current type syntax (`[string]` scheme).
 - Add documentation checklist to disable legacy generic container syntax.
- Acceptance: There are no legacy examples of `List<...>`, `[]T`, `T[]` in the document.

### P2 (recommended)

7. **The status labels of `docs/reference/language-reference.md` and `docs/design/grammar.md` need to be denoised**
- Current situation: Some paragraphs are still mixed in "Execution/Transition", and readers cannot judge whether they are available.
- Task:
- Based on `docs/plan/vj-language-grammar-contract-audit.md`, add capability tags to each grammar definition: `implemented / reserved / planned / removed / audit-required`.
 - Provide a unified "reusable snippet" template for document writing.

8. **`check_vj_doc_examples.py` failed stale check**
- Current status: Executing `check_vj_doc_examples.py` currently returns `documentation example inventory is stale; run with --write`.
- Task:
- Refresh `docs/plan/vj-documentation-example-inventory.md`.
- Explicitly partition executable examples with `pseudocode`.
 - Add a docs gate: Example changes must be written back to the manifest and passed the compile/build script.

## Task execution suggestions (in order)

1. First do `P0`: array/object literal + reserved built-in function status.
2. Do `P1` again: private built-in name boundaries + import document convergence + `List<string>` legacy cleanup.
3. Do `P2` later: document tag management + sample list access control.
4. You must run before each submission:
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`
- `python3 scripts/checks/language/check_vj_syntax_inventory.py`
- `python3 scripts/checks/language/check_vj_ast_pass_matrix.py`
- `python3 scripts/checks/language/check_vj_doc_examples.py --write`
- Key links: `zig build test-vj-grammar-contract`, `zig build test_vj_grammar`, `zig build test-semantic-analyzer`, `zig build test-vj-native-pipeline`

## Directly map to existing task ID

- Corresponds to `docs/plan/vj-language-grammar-definition-gap-tasks.md`:
- VJLANG-GAP-027, VJLANG-GAP-028, VJLANG-GAP-030 are in the pending loop.
- Corresponds to `docs/plan/vj-language-grammar-definition-surface-gap-todo-2026-07-11.md`:
- P0: `GRA-001`, `GRA-003`, `GRA-004`, `GRA-005`, `GRA-008`
- P2: `GRA-012`

### 2026-07-11 Incremental verification record

- Three Express federation boundaries are verified this round: mount route alias struct fields, struct array alias field access, and
 Cross-module middleware merge aggregate fields.
- These three fixtures have been migrated from `_array_len` to `len(...)` and all pass `vj run`; therefore they are no longer
 Treat private helpers as public language examples. Established documentation conclusion for
- The result only advances the private builtin surface closure, not changing `typeof / instanceof / new / delete` or import
 canonical syntax; remaining hits still need to be cleaned up batch by batch.

### 2026-07-11 The second batch of incremental verification records

- Completed the user plane migration of four combination boundaries: nested routing repeated parameters, regular routing parameter array, JSON object array reading,
 and typed middleware entry array. The closure of
- `_array_len` / `_array_get_at` replaced with `len(...)` / index expression; where routing fixtures are nested
Also explicitly marked true reassignment bindings as `let mut`, without relaxing immutable binding diagnostics.
- All four fixtures pass `vj run`, and the target file private helper scan is empty; this is still an increment of GAP-030
 does not mean that all public samples have been cleared.

### 2026-07-11 The third batch of incremental verification records

- Completed four-byte safe and public collection boundaries: embedded-null JSON reading of strings/collections, typed
JSON array getter default value, and response header field array access.
- `_json_get` is changed to `std.json.get`, `_array_len` / `_array_get_at` is changed to `len(...)` / index;
No modifications were made to the underlying JSON, collections, or header implementations.
- All four fixtures passed `vj run`, and the target file private helper scan was empty; currently it is still an increment of GAP-030
Evidence, does not replace remaining Express user surface cleanup.

### 2026-07-11 The fourth batch of incremental verification records

- Complete three joint routing/call boundaries of direct handler, named wildcard, callable name, private array reading
Has been unified into index expressions.
- The counter, capture value, event constructor and app chain rebinding of the direct handler and named wildcard
Both have been explicitly changed to `let mut`; immutable binding diagnostics remain unchanged.
- All three fixtures passed `vj run`, and the target file private helper scan was empty; currently there are still two Express
 files are to be migrated.

### 2026-07-11 The fifth batch of incremental verification records

- Complete the last two Express hit files: `testRouter.vj` and `testIntegration.vj`.
- route record array reading has been unified into `len(...)` / index expression; fluent of router and response
Rebinding has been done explicitly using `let mut`.
- Both fixtures passed `vj run`, and confirmed that the entire `tests/express` has no `_array_*`, `_json_*`,
`_string_split`, `_regex_*` private helper hits. This result only closes the Express surface cleaning slice, not the
Warehouse-level GAP-030 or other low-level syntax contract tasks.

### 2026-07-11 Underlying tuple/grouping incremental verification record

- `()` is formally defined as a zero-element tuple; the boundary between `(expr)`, `(expr,)`, `(a,b)` and the illegal `(,)` is
Overridden in RD/LL(*) parser parity.
- Fixed the issue where RD misjudged ordinary `()` as lambda, LL(*) and the lookahead was inconsistent between `()` and `() => ...`
 underlying problem. The accurate diagnostic payload comparison of
- `test-parser`, `test_llstar_vs_recursive`, VM fixture, native build/run all passed; GRA-008
 can still be used as a subsequent access control enhancement and will not be falsely closed in this round.

### 2026-07-11 Type rule incremental verification record

 - Make `generic_args`, `generic_type`, `pointer_type`, `optional_type` and their true owner
`type_primary` / `nullable_primary` writes canonical EBNF, aligned with the executable grammar graph.
- Added `Box<>` parser negative example; combined type positive examples continue to pass VM/native, covering fixed array, pointer,
reference, nullable function and callback return types.
- Both contract scanning and LL(*) parity passed; GRA-004 is still waiting for a more complete diagnostic payload / AST lifecycle
 evidence, without marking them in advance.
- Added `tests/bugs/testGenericTypeInvalid.vj` product negative example; `vj build --emit obj` in parse phase
Stability fails, `Box<>` does not enter semantic/IR lowering.

### 2026-07-11 Expression priority mapping verification record

- Six new explicit mapping access controls are added to the contract script, fixed executable `shift/additive/multiplicative/unary/
postfix/primary` with specification `shift_expr/additive_expr/multiplicative_expr/unary_expr/
postfix_expr/primary_expr` relationship.
- The script passed (121 tokens, 83 rules); the naming mapping and access control layer of GRA-005 have been completed and no longer rely on implicit suffixes
 derivation. The remaining priority runtime behavior is still covered by existing parser/operator tests. The detached child is missing in

### 2026-07-11 native nested object mutation verification record

- `nested.items[1].inner = value` passed in VM but native failed with exit code 11; root cause is not syntax
Accept the question, but native dynamically reads and converts the JSON array child into detached `VjArray`, array setter
Only JSON wrapper is processed, and IR does not write the modified child back to the outer lvalue step by step.
- Now add recursive nested lvalue writeback in IR, and enable native array push/set to support `VjArray` symmetrically
with JSON wrapper. After cleaning `zig build`, the VM, native build, and native execution of the target fixture
All passed, the native exit code is 0.
- This result advances VJLANG-GAP-028, but does not claim all JSON conversion, detached getters and deeper levels
The mutation combination has closed the loop.

### 2026-07-11 recursive member/index writeback verification record

- Extended object contract fixture, adding `deep.layer[0].payload.count`, continuous computed index, and nested array
Element object replacement and JSON stringify/parse round-trip.
- New failure evidence shows: the previous round only covers the intermediate lvalue in the index form, and the continuous member form will still be in native
; dynamic index assignment will not automatically write back the detached array.
Member/index hybrid links are handled by IR recursive lvalue writeback.
- After clean `zig build`, VM, native build, and native execution all pass and the native exit code is 0.
GAP-028 still retains the duplicate-key negative, conversion and module-boundary combinations to be completed.

### 2026-07-11 duplicate-key verification record

- Legal object key combinations have been added to RD/LL(*)/Hybrid parity: identifier key, quoted key and shorthand are available
Coexist in the same object and have a consistent AST.
- Two new product negative examples are added, covering `{ name: 1, "name": 2 }` and `{ "name": 1, name: 2 }` respectively.
Both are rejected in semantic phase with stable diagnostic `Duplicate object key 'name'`, not entering IR/native.
- `zig build test_llstar_vs_recursive` passes 32 tests/62 assertions; both `vj build --emit obj`
Both exit 1 as expected. GAP-028 remains open, but duplicate-key has end-to-end proof.

### 2026-07-11 Cross-module object boundary verification records

- Added two new fixtures, helper/entry: helper returns object literals with `any`, and entry reads its deep fields.
The helper then modifies the object through the computed key and nested array path, and the entry verifies the shared update and executes JSON
stringify/parse round-trip.
- The combination of named import, any ABI, dynamic object mutation, and JSON conversion has passed VM and native;
The native executable exit code is 0. This result advances the module-boundary evidence for GAP-028, but does not represent the entire
 conversion/order semantics have been unified and the loop has been closed.

### 2026-07-11 Object null/order contract verification record

- Object fixtures now have missing members, mixed values ​​​​of `null` and `undefined`, precise JSON serialization and
`objectKeys` order assertion; VM/native both pass and native exit code is 0.
- The current implementation contract is clearly: missing dynamic member -> `null`; `undefined` is an alias of `null`;
Object key maintains source insertion order; duplicate key is rejected in semantic phase.
- These behaviors have been written into `docs/design/grammar.md` and `docs/reference/language-reference.md`,
GAP-028 still leaves conversion ownership and object/struct boundaries pending.

### 2026-07-11 conversion ownership verification record

- Object contract fixture adds `objectGet` detached mutation, `json.clone` deep isolation and
`objectSet` replacement publication; after first run hitting immutable binding diagnostic, press existing VJ
The rule is changed to `let mut`, without relaxing the semantics.
- VM, native build, and native execution all pass and the native exit code is 0. The current ownership contract is:
Getter returns owned detached value, clone makes deep copy, and explicit setter is used to publish back the source object.
- This ownership semantics has been written into the design/reference document; GAP-028 still retains object/struct conversion
the complete matrix.

### 2026-07-11 object/struct conversion verification record

- Added `testObjectLiteralStructBoundary.vj`, covering object literals into struct `any` fields and `[any]`
Field-by-field reading, deep member/index mutation, and JSON serialization.
- The first native IR failure proves that recursive writeback only recognizes dynamic JSON parent; static is now added
`IR_STRUCT_SET` field index writeback of struct member. After clean `zig build`, VM/native all passed.
native exit code is 0.
- This result advances the object/struct ABI evidence for GAP-028, but the full matrix of array/struct conversions still leaves the loop open.

### 2026-07-11 array literal dynamic API verification record

- Array contract fixture adds array literal -> `any`, `arrayGetValue` native elements alias, `clone`
Deep isolation, `arraySetValue` replacement and object literal push.
- The first VM/native comparison exposed two underlying differences: VM dynamic array push/set does not support VJArray, native
get/push/set/length does not recognize legacy dynamic-array handle used by array literal; now fixed separately.
- After clean `zig build`, VM/native is all passed and the native exit code is 0. GAP-027 still retains spread,
formatter, equality and full ABI matrix.

### 2026-07-11 array spread rejection verification record

- RD and LL(*) array literal owners now reject `...` spread directly and use unified semantic messages; parity
 negative examples cover spread-only and mixed-element forms.
- The product negative example exits 1 in parse phase, and the CLI outer layer still aggregates and displays a general parse failure, but does not enter the semantic
or IR. active grammar/reference has clarified that spread is not implemented, and `std.array.push` is recommended.

### 2026-07-11 array equality verification record

- Array contract fixture adds nested equal, nested unequal and self-equality assertions; VM/native
clean build/run all passed, and the native exit code was 0.
- Root cause fix covers three layers: VM `vj_value_equal` recursive VJArray, LLVM will `IR_TYPE_ARRAY` equality
Routed to `vj_any_equals`, the native runtime recursively compares legacy dynamic arrays from raw ABI bits.
- Equality is written into the design/reference contract; GAP-027 still retains formatter and full ABI boundaries.

### 2026-07-11 array literal dynamic API verification record

- Array contract fixture adds array literal -> `any`, `arrayGetValue` native elements alias, `clone`
Deep isolation, `arraySetValue` replacement and object literal push.
- The first VM/native comparison exposed two underlying differences: VM dynamic array push/set does not support VJArray, native
get/push/set/length does not recognize legacy dynamic-array handle used by array literal; now fixed separately.
- After clean `zig build`, VM/native is all passed and the native exit code is 0. GAP-027 still retains spread,
formatter, equality and full ABI matrix.
### 2026-07-11 Batch 48: formatter contract confirmation

- The current array literal contract was exercised through `vjfmt` format/check round-trip using a copy of `tests/misc/testArrayLiteralCompositionContract.vj`.
- The formatted source retains the documented nested, heterogeneous, object-containing, dynamic-API, and recursive-equality behavior on both VM and native paths.
- Both paths preserved output `21` and `7`; native execution exited 0. GAP-027 remains an implementation/test coverage item rather than a documentation contradiction.
### 2026-07-11 Batch 49: generic type boundary evidence

- The parser parity corpus now includes combined generic pointer/nullable/function and generic union/nullable positives, plus malformed generic and pointer/nullable negatives.
- The grammar action documentation now reflects arena-owned generic parameter/argument payloads and their consumers, removing the misleading placeholder description.
- GRA-004 remains open for end-to-end semantic, IR, VM, and native lifecycle proof.
### 2026-07-11 Batch 50: generic closer state fix

- The unclosed generic boundary exposed uninitialized `pending_generic_closers` state in the LL(*) parser. Initializing it at parser creation removes the nondeterministic acceptance of missing `>`.
- RD/LL(*)/Hybrid parity now rejects the malformed generic consistently; the full parity target reports `32 total, 62 passed, 0 failed`.
- VM/native generic function verification and parse-negative product checks pass. Generic struct semantic and aggregate generic-test failures remain as pre-existing downstream gaps, so GRA-004 documented remains open.
### 2026-07-11 Batch 51: generic receiver specialization

- The generic struct fixture now uses the documented explicit receiver contract and exercises generic method invocation plus mutation instead of only parsing declarations.
- Semantic method calls now specialize `Container<T>` receivers against instantiated owner values ​​​​before checking method arguments and returns.
- VM/native generic struct and operator verification pass; wrong-owner and explicit-receiver negatives remain negatives rejected. GRA-004 remains broader open for composed lifecycle coverage.
### 2026-07-11 Batch 52: generic nullable/union/any contract

- The executable contract now has one combined fixture for generic owner substitution, nullable fields, union aliases, null mutation, and dynamic `any` transport.
- Semantic and native fixes preserve the concrete type through field resolution, alias expansion, compatibility, and tagged-any struct storage.
- VM/native combined verification and existing union/object-any regressions pass; broader cross-module and closure/comptime lifecycle evidence remains open.

### 2026-07-11 Batch 53: cross-module generic lifecycle evidence

- The documentation-to-implementation audit now has executable evidence for imported generic struct methods carrying nullable, union, and `any` values ​​​​through VM and native paths.
- The implementation contract is module-owned method emission before imported/exported bodies, with canonical qualified linkage and tagged-any nullable ABI; no VM alias or compatibility workaround was added.
- The broader GAP-033 composition scope remains open for closure, comptime, and additional ABI combinations.

### 2026-07-11 Batch 54: generic nullable closure evidence

- The implementation now has executable VM/native evidence for generic `T?` values ​​​​captured by closure and returned through `any`.
- Semantic closure capture analysis runs for generic function bodies; lambda return context and nullable-to-IR representation now agree with the native tagged-any ABI.
- The remaining scan scope is broader GAP-033 composition, including nested collections, closure-containing object values, comptime, and additional module/ABI combinations.

### 2026-07-11 Batch 55: object/array closure evidence

- The executable contract now covers closures stored in object fields, array fields, and nested object fields, with both VM and native evidence.
- The implementation no longer forces every object field through JSON conversion: JSON-compatible values ​​​​remain serializable, while closures and closure-containing collections use a dynamic sidecar that preserves VJ identity.
- Dynamic callable results use `_call_value`; native function values ​​​​are explicitly tagged and untagged at function boundaries, and the variadic LLVM declaration matches the C runtime ABI.
- The new fixture and the related generic closure, mutable capture, lambda, array, and struct-field callable regressions pass. Remaining scan scope is comptime and broader dynamic-value/ABI composition.

### 2026-07-11 Batch 56: comptime statement scan closure

- The parser/semantic/documentation contract is now aligned: expression-only comptime is executable, while `comptime { ... }` is reserved syntax with an explicit semantic rejection.
- Positive primitive/aggregate/generic comptime materialization passes VM/native. Runtime-dependent and block forms stop during semantic analysis with stable diagnostics and non-zero status.
- GRA-003 is closed; match narrowing and broader composed ABI behavior remain in the scan queue.

### 2026-07-11 Batch 57: match narrowing evidence

- The implementation now has executable evidence for nullable match guards and nested nullable array bindings on both VM and native paths.
- Semantic binding types propagate through match arrays and struct fields; a successful guard removes nullable-ness only for the guarded arm value, without changing runtime representation.
- Existing enum, struct, OR, array, guard, and tuple pattern contracts remain green. The scan still requires wider union narrowing and dynamic ABI combinations.

### 2026-07-11 Batch 58: enum payload narrowing evidence

- The semantic contract now derives enum payload binding types from declaration metadata rather than accepting `unknown` bindings.
- VM/native evidence covers string payloads with nested match and integer payloads with arithmetic, plus the existing pattern matrix.
- The remaining scan scope is named union type-pattern syntax, exhaustive flow analysis, and wider dynamic ABI combinations.

### 2026-07-11 Batch 59: match grammar scan closure

- Resolved the documentation drift between `RULE_MATCH_EXPR` and the legacy `match_stmt` wrapper: the reference grammar now exposes one expression form and states the wrapper ownership explicitly.
- `match_expr` is listed in `primary_expr`, while grammar statement no longer claims an independent match statement surface.
- Inventory/contract checks and the existing pattern VM/native evidence remain green; exhaustiveness severity and named union type-pattern coverage remain open.

### 2026-07-11 Batch 60: exhaustiveness subject evidence

- Exhaustiveness coverage now resolves enum types from direct identifiers and known enum-returning call expressions.
- VM/native evidence confirms complete coverage is silent, while the deliberate partial call-subject fixture emits the documented warning and still executes.
- Remaining scan scope is named union type-pattern syntax and broader flow/ABI combinations.
### 2026-07-11 Batch 61: named union type-pattern boundary

- The active surface does not contain named union type-pattern syntax: `is` is absent from the lexer, and `typeof`/`instanceof` are reserved and rejected.
- `include/vj/type_guard.hpp` was aligned with that implementation state and now documents the API as internal groundwork; its dormant legacy helper was made deterministic by initializing output locals.
- This round intentionally did not add a parser form or compatibility alias. The feature remains a documented future design gap.
### 2026-07-11 Batch 62: nested module contract

- `module_decl` is now documented as an active inline namespace form: declaration-only body, nested modules, and `::` qualified access; it does not load a file.
- Semantic nested-symbol registration and IR local-module link identity now agree for direct and nested scope calls.
- VM/native fixture execution, clean build, and grammar contract inventory pass; the former GRA-002 ambiguity is closed.

### 2026-07-11 Batch 63: generic function-type argument evidence

- The grammar contract now states that `generic_args` consume complete `type_expr` values, including `fn(int) -> int`; a missing function return arrow/type is rejected.
- Positive generic callable-field execution and the corresponding parser-negative fixture pass pass VM/native and parser-boundary verification respectively.
- This closes one GRA-004 slice while pointer/reference, cross-module, and complete AST lifecycle evidence remain open.

### 2026-07-11 Batch 64: generic pointer/reference evidence

- The semantic type-expression contract now handles `AST_TYPE_POINTER` alongside reference and nullable wrappers, including when nested inside generic arguments.
- VM/native positive coverage and pointer/reference missing-pointee parser negatives pass, with the existing composed-type VM/native regression still green.
- Cross-module and complete AST lifecycle coverage remain open under GRA-004.

### 2026-07-11 Batch 65: cross-module generic pointer/reference evidence

- Exported function signatures containing `TypeBox<*int>`, `TypeBox<&int>`, and `TypeBox<(*int)?> remain` resolvable through import and function-reference binding.
- VM/native verification passes for the new fixture and the existing nullable/union/any module regression; no further source fix was required beyond the pointer resolver correction already recorded in Batch 64.
- Broader cross-module AST ownership and composed lifecycle coverage remain open.

### 2026-07-11 Batch 66: imported generic type ownership

- The importing module can resolve and apply an exported generic struct to pointer, reference, and nullable-pointer arguments without aliases or fallback types.
- VM/native and grammar contract evidence pass; the remaining gap is the wider composed AST/downstream lifecycle matrix.

### 2026-07-11 Batch 67: generic alias AST ownership

- `export type BoxAlias<T> = TypeBox<T>;` is now preserved as a generic alias AST and resolves through an importing module for pointer/reference applications.
- VM/native alias coverage and the existing non-generic function-type alias regression pass; composed broader lifecycle coverage remains open.

### 2026-07-11 Batch 68: enum variant boundary

- Replaced the ambiguous `enum_member`/`enum_data` wording with the explicit `enum_variant`/`enum_variant_data` contract.
- Unit, tuple-payload, and struct-payload variants pass VM/native; empty tuple payload syntax is rejected consistently by the parser implementations.
- GRA-007 is closed; broader enum generic and downstream combinations remain tracked separately.

## Batch 73 Closure Evidence

- Function-call argument checking now propagates the expected specialized struct type into struct literals, so nested `Generic<fn(ConcreteGeneric<...>) -> ...>` calls retain their type owner through semantic analysis and IR generation.
- The nested generic VM/native fixture, parser suites, existing generic composition regressions, and grammar checker pass; diagnostics now expose canonical expected/actual types for this class of mismatch.

## Batch 74 Closure Evidence

- Imported `Inner<T>` and exported `CallbackBox<fn(Inner<int>) -> Inner<int>>` retain the same specialized type owner through semantic analysis, IR, VM, and native execution.
- The cross-module nested generic fixture and grammar checker pass; broader GRA-004 diagnostics and lifecycle combinations remain tracked.

## Batch 75 Closure Evidence

- The AST visitor contract is covered for nested generic function types and all composed child kinds, including the parser's current named-node representation of built-in type spellings.
- Visitor 37/37, parser 98/98, and grammar checker verification pass.

## Batch 76 Closure Evidence

- Generic call inference now materializes `Inner<int>` from `Inner { value: 13 }` before binding `identity<T>`, closing the no-expected-type struct literal path.
- The new VM/native fixture plus parser, visitor, parity, and grammar checks pass.

## Batch 77 Closure Evidence

- Generic call inference preserves compound `T` values ​​​​For arrays and functions and reports a stable conflict diagnostic when fields infer incompatible types.
- Positive VM/native, negative build rejection, parser, parity, and grammar checks pass.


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

### root cause repair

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
- Two-round rest binding count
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

This batch continues GRA-011/GAP-028, verifying the recursive binding of nested array patterns to rest inners, and fixing the semantic pattern checker's incorrect rejection of `any/unknown` dynamic values.

### Root cause repair

- `type_check_binding_pattern` adopts dynamic recursive binding for array, tuple, struct patterns of `TYPE_ANY` / `TYPE_UNKNOWN`: continue to register subbindings as `any`, but still maintain strict errors for known concrete non-array/non-struct types.
- Non-array pattern diagnostics now include actual deduced types, exposing real `[int] | int` type issues for mixed-shape nested literals, rather than swallowing errors.
- nested rest is still executed through existing `IR_ARRAY_GET`, `IR_ARRAY_LEN`, `IR_ARRAY_SLICE` owners, no compatibility layer is added.

### Product fixture

`tests/misc/testForLoopContract.vj` New:
- `for [[first, ...middle], last] in nestedTriples`
- Recursion of two-layer array pattern binding
- loop execution of inner rest slice

### verification result
- `zig build`: successful
- `zig build test-parser`: 98/98
- `zig build test_llstar_vs_recursive`: 36 total / 70 passed / 0 failed
- `zig build test-for-loop-enhancements`: 14/14
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py`: passed
- VM fixture: successful
- native fixture build with `./a.out`: successful

### state boundary

nested homogeneous array/rest binding completed VM/native verification. Mixed-shape nested literals are currently deduced to `[int] | int`, and dynamic nested indexing (e.g. `middle[0][0]`) is still open on the semantic/type/index ABI; these two issues cannot be mistakenly marked as complete by this batch. GRA-011/GAP-028 remains open.


## Batch 86: nested pattern binding type propagation and second-level index (2026-07-12)

This batch continues GRA-011/GAP-028, closing the underlying issue of nested for-in patterns being covered by flattening in the semantic analyzer stage.

### Root cause fix

- `semantic_define_pattern_bindings` originally enumerated all bindings and unified each variable in the nested pattern into an outer binding type.
- This will cause the inner rest variable and the array variable of the same layer to lose their true type. For example, `middle` should be the inner rest array, but is incorrectly marked as the outer element type of the array.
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

- Variable declaration initialization originally only passed the expected type to the top-level struct literal; the struct literal in the array element was was first deduced independently and then compared with the declared array type.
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

### Status boundary

Nested generic nullable contextual array typing in declaration initialization has been validated. GAP-027/GAP-033 remain open: Homogeneous expected-type propagation in function parameters/return values, cross-module generic arrays, nullable collection mutations, any boxing/serialization, and wider ABI combinations will continue to be closed on a case-by-case basis.


## Batch 89: Function parameter/return contextual array typing and conditional inner struct literal (2026-07-12)

This batch continues to advance VJLANG-GAP-027/GAP-033, closes the problem of missing recursive expected-type in function call parameters and return positions, and fixes the joint syntax gap where nested struct literals in conditional expressions are globally suppressed by the parser.

### Root cause repair

- Ordinary function call parameters originally only passed the expected type for the top-level `EXPR_STRUCT`, and the struct literal in the array parameter would lose the `[Box<T?>]` context.
- `return` originally only passed the expected type to the top-level struct literal. `return [Box { ... }]` cannot be checked according to the function return array type.
- Now call parameters, return, and variable declarations uniformly using recursion `type_check_expr_with_expected`:
 - array literal recursive propagation element expected type;
 - nested array Continue to propagate inner array type;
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

### Root cause repair

- `TypeGuardContext` originally only existed in standalone type-guard single test, and TypeChecker's identifier lookup did not read active narrowing.
- TypeChecker now holds and initializes/resets/destroy `TypeGuardContext`.
- `type_check_identifier` queries the narrowed type of the current branch before returning the symbol type.
- Ordinary if statement now:
- Check active null guard;
- Apply non-null or null type in then scope;
 - in else scope Apply opposite branch type;
 - Automatically remove narrowing after leaving branch.
- Fixed null guard extractor length ownership bug using a non-NUL terminated AST identifier pointer and calling `strlen`; now uses the AST's true identifier length.
- The narrowing is not permanently written back to symbol, nor does it pass any or constant replacement type checking.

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

### State boundary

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
- narrowing still only exists in the current branch scope, and is automatically cleaned after leaving then/else.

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

### Status boundary

Nullable identifier, member path, and integer-index path narrowing have been validated. Dynamic index paths, union variant narrowing, truthiness flow, cross-module dynamic ABI, and wider nullable mutation combinations will continue to be closed on a case-by-case basis; GAP-033 remains open.


## Batch 92: dynamic identifier index path narrowing (2026-07-12)

This batch continues to advance VJLANG-GAP-033, turning off nullable path narrowing support for dynamic identifier index.

### Root cause repair

- The path builder of Batch 91 only accepts integer index, such as `values[0].value`, and does not recognize `values[index].value`.
- path candidate now supports identifier/member as index expression.
- Canonical path unified generation:
- `values[index]`
- `values[index].value`
- guard extractor, member checker, and index checker continue to share the same path identity.
- Unsupported complex dynamic index expression will not be mistakenly regarded as a narrowing path, and ordinary type checking will still be performed.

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

 Newly added:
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

### State Boundary

Field/parameter/return/dynamic-index underlying matrix of cross-module generic nullable array has been validated. More complex computed indexes, union variant narrowing, truthiness flow, cross-module any serialization/mutation and closure/comptime combinations will continue to be closed on a case-by-case basis; GAP-033 remains open.


## Batch 94 implementation confirmation (2026-07-12)

The nullable truthiness contract is now aligned across semantic analysis, IR/native lowering, and product fixture coverage. `if values[index]` accepts nullable array elements, narrows the positive branch, and native LLVM emits a valid `i1` branch condition from scalar values. VM/native fixture execution and the grammar/type/parser regression suite passed. This does not close the separate documentation contract items for reserved `typeof`/`instanceof`/`new`/`delete` or import syntax canonicalization.

## Batch 95 implementation confirmation (2026-07-12)

The executable generic/impl rule ownership is now explicit: grammar registration and LL(*) direct parsing share one owner for generic parameters, generic arguments, and impl items. The normative rule shape includes constraint composition and default type syntax. This aligns implementation metadata with the parser path; it does not yet claim the normative EBNF reconciliation or documentation import/literal cleanup is complete.

## Batch 96 implementation confirmation (2026-07-12)

Generic struct default types now have an executable semantic contract: a declaration such as `T: Constraint = Default` is rejected when `Default` fails `Constraint`, including imported struct type construction. This closes an implementation/documentation mismatch around default constraint claims. It does not close the separate import canonicalization, normative EBNF, or generic-function documentation surfaces.

## Batch 97 implementation confirmation（2026-07-12）

The generic function form `T: Constraint = Default` now has executable declaration and call-site semantics. Local and imported calls use the same default binding/constraint validation path, while invalid defaults and inferred bindings fail before lowering. This confirms the implementation contract for the covered forms; explicit function type-argument syntax and other generic composition documented documentation separate remain open work.

## Batch 98 implementation confirmation (2026-07-12)

The reference form `identity<int>(42)` now has a real AST and semantic contract instead of the previous skip-token behavior. Formatter, clone, compare, visitor, AST dump, and visualizer ownership are aligned for the new call type-argument fields. Broader explicit-call composition and documentation roundtrip evidence separate remain follow-up work.

## Batch 98: explicit function type arguments (2026-07-12)

The documentation/implementation contracts for this batch have been synchronized: function explicit type arguments are in canonical executable form as `identity<int>(42)`; this form is now supported by AST, RD, LL(*), TypeChecker, cross-module signature reconstruction, and native/VM fixtures. Explicit passing of parameters to non-generic functions and explicit passing of beyond parameters the declared number are semantic rejections, not parser recovery. Public documentation and test boundaries for closure/comptime, formatter roundtrip and generic union/any combinations still need to be supplemented.

## Batch 99: explicit type arguments with closure/comptime (2026-07-12)

Documentation/implementation contracts are further converged: explicit function type arguments in lambda/closure bodies belong to executable syntax; `comptime` does not disguise function calls as constant capabilities, `comptime identity<int>(42)` is explicit semantic rejection, and the current comptime surface is still limited to expressions supported by constant evaluator. This boundary has been verified with positive and negative product fixtures and VM/native/RD.

## Batch 100: generic union/any composition (2026-07-12)

The documentation/implementation contract has completed the precedence of explicit generic binding: `identity<Scalar>(...)` written by the caller fixes `T = Scalar`; when the parameter is `any` or union variant, only compatibility check is done, and erroneous re-derivation is not triggered. Explicit `int` receiving `string` is still semantically rejected. This rule covers generic struct, nullable union array and VM/native ABI fixtures.

## Batch 101: generic union literal-pattern matching (2026-07-12)

Documentation/implementation boundaries clarified: generic union currently supports existing `match` literal pattern with wildcard, and does not support undefined named type-pattern. `PATTERN_VARIANT` continues to only represent enum variants and does not bear type judgment semantics such as `int(value)`/`Scalar(value)`; the latter must first complete the independent grammar/AST/runtime contract design.

## Batch 102: cross-module dynamic struct mutation/serialization (2026-07-12)

The documentation/implementation contract has been completed: the `any` and `[any]` fields in the cross-module struct are not static placeholder values; nested mutation on the entry side, array element replacement and serialization after imported echo all retain dynamic values. Clone/merge, callable dynamic value, deletion/sequence and complete conversion matrix still need to be verified separately and cannot be inferred from this batch.

## Batch 103: cross-module clone/merge ownership (2026-07-12)

The documentation/implementation contract has been completed: `clone` of cross-module dynamic objects is nested ownership isolated copy, `mergeValue` keeps the base/override input unchanged and returns independent results; this batch does not mischaracterize shallow merge as deep merge. dynamic callable, deletion/sequential and wider conversions still need to be independently explained and verified.

## Batch 104: cross-module dynamic callable ABI (2026-07-12)

The documentation/implementation contract has been completed: the `any` unary closure exported by the module can be returned across modules, and maintains callability and captured offset after the caller retrieves it in four forms: direct value, object field, array element, and nested field. The results of VM/native/RD-native and native pipeline `214/214` are consistent. This conclusion does not extrapolate to multi-arity callables, callable parameters, callable clone/serialization, deletion/ordering, or wider conversion matrices.

## Batch 105: ASI composite literal and call continuation (2026-07-12)

The documentation/implementation contract has been completed: the call parameter list is allowed to span lines, and the trailing comma is legal before `)`; RD and LL(*) maintain the same AST/execution semantics for newline parameter lists. Combined fixtures simultaneously validate multi-line arrays, objects, newline members/indexes, and binary operation continuations and pass in VM/native/RD-native. spread, formatter roundtrip, and other future separator extensions are still not part of this contract.

## Batch 106: explicit generic call formatter roundtrip (2026-07-12)

Documentation/implementation contract completed: `identity<int | string>(42)` and `identity<int?>(null)` preserve explicit union/nullable type args in formatter output, formatted results can be reparsed and passed through AST parity. This conclusion is drawn from a standalone formatter visualizer fixture; does not extrapolate to closure/comptime generic calls, complex aggregate/module formatter lifecycles, or other non-covered generic AST roundtrips.

## Batch 107: explicit generic calls with closure/comptime roundtrip (2026-07-12)

The documentation/implementation contract has been completed: explicit generic calls can appear in the closure body and parsable surfaces of `comptime` expressions, the formatter preserves the calling type args, and AST parity holds after reparsing. The closure call is executed consistently across the three product backends; `comptime identity<int>(42)` is still clearly a constant-evaluator semantic rejection, rather than an exposed compile-time generic call capability. This conclusion does not extrapolate to multi-arity closures, generic closure parameters, or wider formatter lifecycles.

## Batch 108: generic multi-arity closure parameter (2026-07-12)

The documentation/implementation contract has been completed: the generic two-parameter callback in the form of `func(left: T, right: T) -> T` can receive closure with explicit `identity<int>(...)` call, the formatter output can be reparsed and AST parity is established, and VM/native/RD-native execution is consistent. This conclusion only covers homogeneous `T` two-argument callbacks; does not extrapolate to heterogeneous/variadic callbacks, `any`, or cross-module callable ABIs.

## Batch 109: heterogeneous generic closure callback (2026-07-12)

Documentation/implementation contract completed: A heterogeneous generic two-argument callback of the form `func(left: T, right: U) -> string` can receive a closure with an explicit `identity<string>(...)` call, and call it with an explicit `selectPair<int, string>(...)`. The formatter output is reparseable and AST parity is established, and VM/native/RD-native performs consistently.

This batch also fixes the root cause of the real native ABI: `src/runtime/vj_native_runtime.cpp` no longer uses broad QNaN to determine boxed values, but normalizes dispatch parameters according to precise int/bool/string tags and parses internal lambda metadata names; `src/codegen/llvm_backend.cpp` retains the dispatch metadata of internal lambdas. The verification results are parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate passed. The full `zig build test` is 300/303, leaving only the existing documentation-example inventory and W15 midend ASTDeclType failing.

This conclusion does not extrapolate to variadic heterogeneous callbacks, `any`/cross-module callable transports, more than six parameters or wider callable ABI matrices.

## Batch 110: variadic callback with fixed and heterogeneous tail (2026-07-12)

The documentation/implementation contract has been completed: `func(label: string, rest: any...) -> void` callback can be passed in fixed string parameters and heterogeneous `int`/`string` tail by the caller; zero tail and non-empty tail also have execution evidence respectively. fixtures now call `main()` explicitly and are no longer just declarative examples.

RD/LL(*) parity, formatter AST roundtrip, VM/native/RD-native, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed and grammar gate all passed. This conclusion only covers tail within the current native dispatch parameter window; does not extrapolate beyond six transported arguments, `any`/cross-module callable transport, or wider callable ABIs.

## Batch 111: cross-module dynamic variadic callable beyond six arguments (2026-07-12)

Documentation/implementation contract completed: `any` variadic closure exported across modules can receive a fixed `string` plus seven heterogeneous tail values ​​​​on the caller; tail is materialized as the declared final array parameter in the native runtime, with consistent VM/native/RD-native results.

This batch fixes three root causes: LLVM `_call_value` lowering no longer discards dynamic parameters; the runtime distinguishes static packed closure calls from raw dynamic calls, and unifies variadic tail packing; LL(*) variable declaration action synchronizes the legacy `type_name` ownership of simple type annotations. formatter 25/25, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed. The complete `zig build test` is still 300/303, and the remaining two items are the existing W15 midend and documentation inventory failures.

This conclusion does not extrapolate to non-variadic dynamic calls beyond six fixed ABI parameters, the wider arity of raw native handler dispatch, or the full ABI matrix of captured callables.

## Batch 112: cross-module dynamic fixed callable with captured eight-slot ABI (2026-07-12)

The documentation/implementation contract has been completed: the seven-parameter fixed function exported across modules and the seven-parameter closure with a captured offset can be dynamically called by `any` on the caller; the native promoted ABI covers slots 7 and 8 respectively, and the VM/native/RD-native results are consistent.

This batch fixes 7/8 parameter promoted invocation and eight-slot non-variadic dynamic packing of `src/runtime/vj_native_runtime.cpp`, and completes the parser/formatter evidence. formatter 26/26, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed. The full `zig build test` is still 300/303, and the remaining two items remain the existing W15 midend and documentation inventory failures.

This conclusion does not extrapolate to more than eight promoted parameters, raw handler wider arity, or more capture/ABI category combinations.

## Batch 113: cross-module dynamic fixed callable with ten-slot ABI (2026-07-12)

The documentation/implementation contract has been completed: the nine-parameter fixed function exported across modules and the nine-parameter closure with a captured offset can be dynamically called by `any` on the caller; the native promoted ABI covers slots 9 and 10 respectively, and the VM/native/RD-native results are consistent.

This batch fixes 9/10 parameter promoted invocation and ten-slot non-variadic dynamic packing of `src/runtime/vj_native_runtime.cpp`, and completes the parser/formatter evidence. formatter 27/27, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed. The full `zig build test` is still 300/303, and the remaining two items remain the existing W15 midend and documentation inventory failures.

This conclusion does not extrapolate to more than ten combinations of promoted parameters, raw handler wider arity, or heterogeneous fixed ABI category.

## Batch 114: heterogeneous fixed ABI category dispatch (2026-07-12)

The documentation/implementation contract has been completed: the `[int, float, string, bool]` fixed function exported across modules, and the `[int, float, string, bool]` closure with a captured offset, can be dynamically called through `any` on the caller; native category-aware dispatch correctly sends float bits into the real `double` ABI, and the VM/native/RD-native results are consistent.

This batch fixes the category-aware distribution and captured parameter arrangement of `src/runtime/vj_native_runtime.cpp`, and completes the parser/formatter evidence. formatter 28/28, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed. The full `zig build test` is still 300/303, and the remaining two items remain the existing W15 midend and documentation inventory failures.

This conclusion only covers two explicit signatures: four-argument `[int, float, string, bool]` and five-slot `[capture int, int, float, string, bool]`; does not extrapolate to other category permutations, nullable/union/any fixed parameters, pointer/function category, wider promoted arity, or other return type combinations.

## Batch 115: heterogeneous fixed ABI permutation dispatch (2026-07-12)

The documentation/implementation contract has completed the second heterogeneous fixed ABI order: the `[int, string, float, bool]` function exported across modules, and the `[int, string, float, bool]` closure with a captured offset, can be dynamically called by `any` on the caller; native category-aware dispatch maintains the real parameter position after string/float transposition, and the VM/native/RD-native results are consistent.

This batch verified parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, formatter 28/28 and grammar gate. Other category permutations, nullable/union/any fixed parameters, pointer/function category, wider promoted arity and other return type combinations are still not closed.

The full `zig build test` is still 300/303, the failure set is unchanged, and only the existing W15 midend `ASTDeclType` panic and documentation-example inventory fails.

## Batch 116: array literal deep equality with any and nullable elements (2026-07-12)

The documentation/implementation contract has been completed: heterogeneous `any` arrays, nullable `[int?]` arrays, and nested heterogeneous `any` arrays are all now allowed deep equality; arrays still cannot use `<` relational comparison. `src/semantic/type_checker.cpp` completes the equatable classification of `TYPE_ARRAY` to align the main TypeChecker with the existing compatibility/runtime owner.

Positive fixtures exit 0 in VM/native/RD-native, and negative relational fixtures are rejected in semantic analysis; both fixture formatters `--check` pass. parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, grammar gate all passed. The full `zig build test` is still 300/303, only the existing W15 midend and documentation inventory fail.

This conclusion does not extrapolate to nested dynamic mutation, cross-module `any` serialization, comptime/closure ownership, or wider array ABI combinations.

## Batch 117: nested dynamic array getter mutation and clone isolation (2026-07-12)

The documentation/implementation contract has been completed: after the nested object in the `any` array is taken out layer by layer through `json.arrayGetValue`, member writing will write back the original array; after executing `json.clone` on the same structure, the clone's nested mutation will no longer pollute the source array. VJ still requires detached `any` binding to use `let mut` to write members.

The fixture exits 0 in VM/native/RD-native, formatter `--check`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all pass. The full `zig build test` is still 300/303, only the existing W15 midend and documentation inventory fail.

This conclusion does not extrapolate to cross-module nested mutations, serialization round trip, collection ownership, or comptime/closure combinations.

## Batch 118: cross-module nested dynamic mutation and clone isolation (2026-07-12)

The documentation/implementation contract has been completed: the nested `any` array/object returned by the imported module can be passed back to another imported mutator in the entry module, and the layer-by-layer getter/member mutation will write back the same dynamic object; after the entry side executes `json.clone` first, cross-module mutator modifications to the clone will not pollute the source value.

Both fixtures exit 0 in VM/native/RD-native, formatter `--check`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all passed. The full `zig build test` is still 300/303, only the existing W15 midend and documentation inventory fail.

This conclusion does not extrapolate to cross-module serialization round trip, wider collection ownership, or comptime/closure combinations.

## Batch 119: cross-module nested JSON serialization roundtrip (2026-07-12)

The documentation/implementation contract has been completed: the nested `any` array/object generated by the imported module can be restored by calling `json.stringifyValue` on the entry side, and then calling `json.parseValue` by the entry or imported module; fields, nested arrays, subsequent mutations and source isolation are all consistent.

This batch also fixes the underlying string roundtrip gap of formatter: `src/format/formatter.cpp` re-escapes control characters such as quote, backslash, and newline for ordinary strings and interpolated literal fragments. Both fixtures exit 0 in VM/native/RD-native, formatter `--check`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all passed. The full `zig build test` is still 300/303, only the existing W15 midend and documentation inventory fail.

This conclusion does not extrapolate to other serialization conversions, collection ownership, or comptime/closure serializations.

## Batch 120: cross-module mixed JSON conversion matrix (2026-07-12)

The document/implementation contract has completed the mixed JSON conversion of imported `any`: `bool`, `float`, `null`, heterogeneous arrays and nested objects. After stringify/parse, the dynamic reading result on the entry side is consistent with the original value; the formatter also maintains the parsable source code for the embedded JSON quote.

The fixture exits 0 in VM/native/RD-native, formatter `--check`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all pass. The full `zig build test` is still 300/303, only the existing W15 midend and documentation inventory fail.

This conclusion does not extrapolate to undefined, special numeric edge cases, cyclic/aliasing structures, or comptime/closure serialization.

## Batch 121: undefined-to-null JSON conversion across object and array values ​​​​(2026-07-12)

The documentation/implementation contract has filled in the JSON boundaries of `undefined`: in imported `any` object field and array element, the reading semantics are the same as `null`; stringify outputs JSON `null`, and parseValue returns to `null`, consistent with VM/native/RD-native.

The two fixture formatters `--check`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all passed. The full `zig build test` is still 300/303, only the existing W15 midend and documentation inventory fail.

This conclusion does not extrapolate to other runtime containers, special numeric values, cyclic/aliasing graphs, or comptime/closure serialization.

## Batch 122: cross-module finite numeric JSON edges and non-standard rejection (2026-07-12)

The documentation/implementation contract has padded numeric conversion boundaries: scientific notation, mini/max finite float, negative zero and negative finite values ​​​​in imported `any` remain available after stringify/parse; `NaN`, `Infinity` and `-Infinity` are explicitly rejected by `json.canParse`.

The fixture exits 0 in VM/native/RD-native, formatter `--check`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all pass. The full `zig build test` is still 300/303, only the existing W15 midend and documentation inventory fail.

This conclusion does not extrapolate to precision overflow/underflow policies, other numeric containers, cyclic/aliasing graphs, or comptime/closure serialization.
### Batch 123: cyclic JSON conversion contract documented

The runtime contract is now explicit for direct self-referential VJ values: object and array cycles are rejected by `json.stringifyValue` with an empty string, rather than being recursively traversed until a crash. VM and native conversion use path-local active identity tracking; ordinary aliasing without a cycle is not rejected merely because the same child is referenced more than once. Evidence: `tests/bugs/testJsonCycleRejection.vj` passes through VM, native, and recursive-descent execution.

The cross-module cycle boundary now has executable evidence in `tests/bugs/testCrossModuleJsonCycleBoundary.vj`. Imported VJ object and array cycles are safely rejected with the empty-string result. Public JSON-handle setters copy the supplied node, so the tested self-attachment candidates serialize as finite snapshots (`{"self":{}}` and `[[]]`) rather than creating a handle cycle. Clone/merge ownership remains represented by its dedicated cross-module fixture, while broader aggregate and GC lifetime behavior remains open.

The GC portion now has a focused VM unit contract: `tests/vm/test_vm.cpp` keeps a nested VJ array and an owned JSON handle rooted on the VM stack across manual `vj_vm_collect_garbage`. The VM also calls its threshold owner at interpreter safe points; a low-threshold regression confirms automatic collection and root retention. The scan records VM manual and automatic threshold behavior as closed, while broader aggregate ownership remains open.

The native lifetime scan now records an explicit owner for raw dynamic array/object handles and boxed VJ string/array/JSON objects. `vj_native_runtime_cleanup` is idempotent and process-shutdown registered; `test-native-runtime-strings` passes 11/11 with live-count cleanup evidence. Iterator and asynchronous/thread-root ownership are covered by focused runtime evidence; wider aggregate ownership remains open.

The scan now also records native array/string iterator ownership. Explicit close frees and unregisters the handle, stale `next` calls are rejected without dereference, and unclosed iterators are covered by the same process cleanup. The focused native runtime suite remains 11/11.
### Batch 124: array literal surface evidence

The executable array-literal contract now has a direct fixture for multiline and trailing-comma forms. Empty arrays, nested empty arrays, arrays passed as call arguments, and tuple elements are accepted consistently by LL(*) and recursive descent, and the same source survives formatter checking and VM/native execution.

The documented boundary remains explicit: this does not make spread syntax valid, does not collapse tuples into arrays, and does not settle the separate object-literal versus typed-struct/JSON value distinction.
### Batch 125: object/struct literal contract evidence

The surface distinction is now executable: `{...}` remains a dynamic object-shaped value with nested expression fields and shorthand support, while `Type { ... }` remains a typed struct literal whose fields participate in declared struct typing. Both forms are accepted in multiline, nested, array, and call-argument positions. Duplicate object keys are rejected during semantic analysis with the canonical `Duplicate object key` diagnostic.

This evidence does not claim that every object can be serialized as JSON or that generic/cross-module aggregate ownership is complete; those are separate runtime and ABI contracts.
### Batch 126: generic struct literal ownership contract

Nested generic struct literals now use the enclosing field's instantiated type during semantic checking, and IR lowering preserves that specialized type instead of rebuilding an unresolved generic layout from the symbol name. This aligns syntax, type substitution, field layout, and execution for union/nullable generic fields, typed arrays, direct calls, and primitive projections into object literals.

The scan records one remaining distinction rather than hiding it: JSON-shaped object dynamic traversal of a typed generic struct value is still not a supported closed contract. It requires a separate runtime ABI decision and evidence.
### Batch 127: typed struct no longer silently enters JSON-shaped object

JSON-shaped contracts for object literals now explicitly reject typed struct fields and give operational diagnostics in the semantic phase; this avoids implementation ambiguities where a value is written but becomes null when read dynamically. Typed struct can still be used as a source of declaration types, array elements, function parameters and field projections; when entering object literals, they must first be projected to JSON-compatible primitive/array/object values.

Evidence comes from positive nested generic/object fixtures and negative examples of `testObjectTypedStructFieldInvalid.vj`, consistent with VM, RD, native and parser/type/grammar gates.
### Batch 128: explicit any boxing evidence

Direct `let value: any = TypedStruct { ... }` is now verified to preserve typed field access. The evidence is deliberately narrower than general `any`: typed structs placed into `[any]` collections still need an array boxing/indexing contract before dynamic member traversal can be documented as supported.

### Batch 129: generic AST lifecycle evidence

Generic type-expression ownership is now backed by an explicit cross-arena
fixture.`Result<[T?], T | string>` preserves its applied base, nested type
arguments, nullable/union children, and generic parameter constraint/default
after cloning and source-arena destruction. This is an AST lifecycle evidence
update only; it does not close the remaining semantic/downstream GRA-004 matrix.

## Batch 130 evidence update (2026-07-12)

The array/object literal documentation contract now has a verified negative boundary for array spread: spread syntax is not a supported VJ array-literal form, including when the array literal is passed directly as a function argument. The implementation emits `Array literal spread is not supported; use std.array.push` rather than exposing a recovery-stage function-body error.

Typed array contextual checking is also aligned with implementation: an expected `[T]` context validates every element against `T`; an incompatible element is rejected with `Array element type mismatch`. This batch does not change the open `[any]` struct-array ABI boundary or the unimplemented native exception backend.

## Batch 131 evidence update (2026-07-12)

The array/`any` boundary now has a verified precise case: a `let dynamic: [any] = [point]` value accessed as `dynamic[0].x` or `dynamic[0].label` retains the typed struct field owner when the index is a compile-time constant. This is implemented through semantic recovery from the immutable initializer and struct-owned IR lowering, not through JSON conversion.

The broader dynamic case is still not claimed: mutable arrays and runtime indexes cannot use static field recovery and require an explicit runtime object-field-by-name contract.

## Batch 132 evidence update documented (2026-07-12)

The `[any]` dynamic member contract is now implementation-backed beyond constant indexes: mutable arrays and runtime indexes can resolve fields on heterogeneous typed structs in both VM and native output. Struct field names are runtime metadata, not inferred from JSON conversion, and native object fields use the same boxed-any representation required by dynamic access.

The contract explicitly covers values ​​written after array construction, string fields, and zero-valued integer fields. JSON wrappers continue to use the same getter entry point without losing their existing behavior.

## Batch 133 evidence update (2026-07-12)

The exception surface is now documented according to executable behavior: untyped `catch (err)` and `finally` are VM-supported and tested, while typed catches are not silently treated as struct-shaped values. A typed catch currently produces a deliberate diagnostic capability because the runtime exception type is held outside the user caught value; native LLVM lower exceptioning remains unsupported and separately tested.

## Batch 134 evidence update (2026-07-12)

The typed-catch documentation boundary is now narrower and executable: VM exception values ​​​​are represented as `[typeId, message]`, untyped catches bind slot 1, and `catch (err: string)` matches the string type ID in slot 0. The previous blanket typed-catch rejection is no longer valid and its fixture was removed.

The native boundary remains separate: the same typed-string source reaches native code generation but is rejected only because LLVM exception lowering is not implemented. Multiple typed catches and user-defined exception type IDs remain undocumented as supported until their handler and ownership contracts are closed.

## Batch 135 evidence update (2026-07-12)

Multiple typed catches are now executable in the VM contract: one `BC_CATCH` creates the shared `[typeId, message]` value, and inspect subsequent typed clauses that value through the IR chain. If all clauses miss, the original value is rethrown and can be caught by an outer handler.

This evidence does not extend to user-defined exception type IDs or native LLVM lowering. Those remain explicit open boundaries rather than implied by the VM fixtures.

## Batch 136 evidence update (2026-07-12)

The throw contract is now broader and implementation-backed: any type-checkable runtime value may cross a handler, and primitive/aggregate typed catches use shared IDs for `int`, `float`, `bool`, and `array` in addition to `string`. Internal exception payloads carry a marker so user arrays are not misclassified during rethrow.

User-defined exception type IDs and native LLVM lowering remain unsupported and are not implied by these primitive VM fixtures.

## Batch 137 evidence update (2026-07-12)

Named user-defined struct exceptions are now implementation-backed in the VM: the canonical named ID travels through IR and bytecode object descriptors, and the original struct payload is available to a matching typed catch. A different struct name with identical fields is rejected by the catch chain, proving identity is name-based rather than shape-based.

Generic/imported named exception identity and native LLVM lowering remain open and are not inferred from this local VM fixture.

## Batch 138 evidence update (2026-07-12)

Imported named struct identity is now implementation-backed: an exported helper module constructs and throws the struct, while the importing module catches the same named type and reads its original field payload. The module cache rebuild log confirms both dependency levels are compiled before execution.

Generic applied typed catches remain undocumented as supported because the current catch AST stores only an identifier-like type name, not a structured generic type expression.
## Batch 139 implementation alignment

- The implementation now treats typed catch annotations as full type expressions rather than identifier-only names.
- Documentation/task wording should describe `catch (name: TypeExpr)` as the supported parser/semantic surface; applied generic examples are now implementation-backed through semantic analysis.
- Do not document applied generic catches as runtime/native-complete yet: exception identity propagation and native lowering remain explicit open items.
## Batch 140 implementation alignment

- Typed catch documentation may use the general form `catch (name: TypeExpr)`, including nullable, array, union, and applied generic type expressions.
- Runtime examples must distinguish syntax/semantic acceptance from runtime identity matching: the composed boundary is now verified, but applied generic struct identity is still an open implementation task.
- Native execution examples involving `try/catch` remain blocked by the existing native exceptions lowering boundary and should not be documented as native-complete.
## Batch 141 implementation alignment

- Applied generic exception examples are now runtime-backed for local user-defined structs: `Box<int>` and `Box<string>` have distinct identities.
- Documentation should not describe generic struct names as sufficient runtime identity; the concrete applied arguments are part of the canonical identity.
- Cross-module applied generic exceptions remain undocumented until imported coverage is verified.
- Native `try/catch` remains explicitly non-native-complete because exception lowering is still rejected by the LLVM backend.
## Batch 142 implementation alignment

- Cross-module generic exception examples are now implementation-backed for exported generic structs.
- Canonical runtime identity includes concrete applied arguments and is preserved in the imported module's bytecode descriptor.
- Documentation should continue to separate VM-supported generic exceptions from native exception execution, which remains unsupported until lowering is implemented.
## Batch 143 implementation alignment

- Native exception documentation may now describe primitive/string `try/catch` execution and `finally` routing as supported.
- Do not generalize this to all thrown values ​​​​yet: native generic struct payload identity is still not aligned with the VM contract.
- The native backend now relies on an explicit setjmp/longjmp runtime ABI, not a silent no-op or compatibility fallback.
## Batch 144 implementation alignment

- Native generic struct exception examples are now implementation-backed, including cross-module payload access.
- Canonical applied generic identity is shared by VM descriptors and native typed object handles.
- Documentation should still distinguish verified local/imported generic catches from unverified nested/rethrow combinations.
## Batch 145 implementation alignment

- Native nested typed rethrow is now implementation-backed and preserves the original thrown type across handler boundaries.
- Documentation should not yet claim complete native finally semantics for no-catch try/finally paths that rethrow after cleanup.
- Catch-chain lowering now requires explicit block termination; fallthrough-only assumptions are no longer valid for native backend examples.

## Batch 146 implementation alignment

- Native documentation may now describe no-catch `try/finally` cleanup followed by rethrow as supported for the verified nested fixture.
- The native lowering contract includes an explicit pending-exception state: cleanup executes before the preserved exception is rethrown.
- Catch/finally examples must be understood as block-owned control flow; the matching finally handler is resolved from the actual catch-end IR block, not only the initial catch entry.
- Do not document return-from-catch-through-finally or arbitrary deeper finally nesting as complete; those paths remain separate audit items.

## Batch 147 implementation alignment

- `docs/design/types.md` was corrected to match the implementation: `typeof` and `instanceof` are reserved, rejected expression spellings rather than runtime type operators.
- Future type-guard and union examples that mention these spellings are now marked as design-only, non-executable sketches.
- This removes the last known type-system design-document conflict for the reserved type-query surface; the parser/native rejection contract remains unchanged and verified.

## Batch 148 implementation alignment

- The import grammar's non-empty named-list rule is now implementation-backed in both parser backends.
- Documentation may rely on `import_list = import_item , { "," , import_item } , [ "," ]`; `import {}` is no longer an accepted implementation exception.
- The negative parser fixtures and native import regression confirm this tightening does not invalidate supported named, namespace, module-alias, or bare import forms.

## Batch 149 implementation alignment

- The documented `module_path` union is now honored by both parser backends for named and namespace imports, not only module aliases.
- Multiline import examples with a newline before `from` or around namespace `as` are implementation-backed in RD and LL(*).
- The documentation should continue to distinguish these verified combinations from unverified path-token and larger ASI matrices.

## Batch 150 implementation alignment

- The comptime literal contract now includes interpolated strings whose embedded expressions are all compile-time constants.
- Numeric and boolean interpolation materialization follows the runtime string conversion spellings (`42`, `1.5`, `true`, and equivalent supported values).
- Documentation must not imply that adding `comptime` makes runtime-dependent interpolation, closures, or arbitrary struct values ​​​​evaluable.

## Batch 151 implementation alignment

- Comptime interpolation documentation may now include constant array/object expressions and their established aggregate display forms.
- Nested object braces inside interpolation are implementation-backed by both parser paths and VM/native materialization.
- This evidence does not extend the comptime contract to runtime-dependent values, closures, or non-constant structs.

## Batch 152 implementation alignment

- Interface documentation may rely on `readonly` as a field-only modifier; the RD parser no longer accepts it before `func`/`fn` method signatures.
- The rejection is now parity-backed across RD, LL(*), and Hybrid parser paths.
- This change does not claim that interface/impl semantics or native dispatch are fully closed.

## Batch 153 implementation alignment

- The RD `impl` grammar now shares the canonical generic-parameter surface with other declarations, including parameter constraints and default types.
- Documentation and grammar examples may treat constrained/defaulted impl parameters as parser-backed syntax, including `T: Comparable = int`.
- This alignment covers syntax ownership and parser parity only; it does not imply complete interface/impl semantic resolution, method dispatch, or downstream lifecycle support.

## Batch 154 implementation alignment

- Generic parameter documentation must preserve the ordering rule: once a parameter has a default type, later parameters must also have defaults.
- The rule is now implementation-backed for `impl` declarations in both RD and LL(*), including the invalid `impl<T = int, U> ...` boundary.
- This is a syntax/parity alignment only; generic impl substitution and interface/impl runtime lifecycle remain separate contracts.

## Batch 155 implementation alignment

- Documentation may describe `impl<T> Interface<T> for Type<T>` method signatures as semantic-backed when the generic names are owned by the impl declaration.
- The implementation now preserves the impl generic scope in both semantic resolution and TypeChecker method checking; `T` no longer falls through to an unknown/any recovery path for the verified local fixture.
- This evidence is local and product-path backed only; imported impl substitution, method-level generic composition, and full runtime lifecycle remain separate contracts.

## Batch 156 implementation alignment

- Documentation may treat methods supplied by an impl in a defining module as available on an imported generic struct when the struct type itself is imported.
- The verified contract includes semantic symbol ownership, owner-module IR scheduling, and owner-module function linkage; it is not merely an importer-side alias.
- Current evidence covers named imports and direct calls. Namespace imports, imported method-level generic methods, and wider interface/impl lifecycle combinations remain unverified.

## Batch 157 implementation alignment

- Namespace-imported generic struct examples may rely on impl methods after the importer normalizes the exported type name into the canonical qualified method key.
- The verified surface includes `genericModule.Box<int>` type access and direct `box.map(...)` execution through VM/native owner-module linkage.
- Imported method-level generic methods and wider cross-module interface/impl lifecycle combinations remain outside the verified contract.

## Batch 158 implementation alignment

- Documentation may describe a method-level generic declared inside a generic impl as implementation-backed for local, named-import, and namespace-import direct calls.
- The verified shape is receiver-bearing `Box<T>::convert<U>(value: U) -> U`, with explicit method type-argument binding and VM/native execution.
- This evidence covers semantic ownership and direct calls only; method-level constraints/defaults, closures, comptime, higher-order composition, and wider interface/implified lifecycle combinations remain unverified.

## Batch 159 implementation alignment

- Documentation may describe method-level generic constraints and default type parameters as implementation-backed for the verified receiver-bearing impl method paths.
- The supported evidence includes `U: Comparable = int`, explicit `convert<int>(7)`, and omitted type arguments on `defaultValue<U: Comparable = int>()`.
- Do not imply support for parameter default expressions whose parameter type is an uninstantiated type method variable; that boundary remains a separate TypeChecker task.

## Batch 160 implementation alignment

- Documentation may describe method-level generic parameter defaults as implementation-backed for receiver-bearing local and imported method calls.
- The verified form includes `convert<U: Comparable = int>(value: U = 7) -> U`, with both explicit and omitted arguments; IR materializes the default before the implicit receiver is passed.
- Do not generalize this to closure/higher-order/comptime composition or complete interface/impl lifecycle support.

## Batch 161 implementation alignment

- Documentation may describe typed closure capture and higher-order callback passing for receiver-bearing method-level generic calls as implementation-backed.
- The verified shape captures `box.convert<int>` in `(value: int) => ...` and passes it to a `func(value: int) -> int` parameter across local and imported owner modules.
- This evidence does not extend to comptime evaluation of such closures or complete interface/impl lifecycle combinations.

## Batch 162 implementation alignment

- Documentation must not imply that a method-level generic call or a closure capturing one is executable inside `comptime` merely because the syntax parses and the same call executes at runtime.
- The verified boundary is explicit: the evaluator accepts pure literal/aggregate/interpolation expressions and rejects call expressions, closures, receiver methods, and generic specialization with `comptime evaluation failed: expression cannot be evaluated at compile time`.
- The negative boundary is now product-path backed by both explicit generic-call and method-level generic-closure fixtures; any future comptime function evaluation requires a separate capability contract and evaluator design.

## Batch 163 implementation alignment

- Documentation may describe local non-generic named functions with scalar arguments as comptime-callable only when their body contains a single pure return expression and all nested calls satisfy the same contract.
- The evaluator now receives the owning AST program through both semantic validation and IR generation; this is required for real function lookup and is not a textual or runtime fallback.
- Do not generalize this support to generic functions, methods, closures, imported functions, local declarations, loops, mutations, aggregate returns, or const initializers until each has independent evidence.

## Batch 164 implementation alignment

- Documentation may describe a typed array return from a local non-generic comptime function as supported when every element expression is itself supported by the evaluator.
- The verified aggregate contract includes parameter-dependent scalar elements and downstream indexed reads after AST materialization.
- Do not generalize the evidence to object/tuple/nested aggregate returns, local declaration statements, control flow, mutation, or other function ownership boundaries.

## Batch 165 implementation alignment

- Documentation may describe object, tuple, and nested object/array aggregate returns as supported for local non-generic comptime functions when all contained values ​​use supported literal or parameter expressions.
- The verified evidence includes member access and indexed reads after materialization in both VM and native paths.
- Do not generalize this to local declarations, control flow, mutation, default parameters, generics, methods, closures, imported functions, or const initializers.

## Batch 166 implementation alignment

- Documentation may describe immutable initialized `let` declarations inside a pure comptime function as supported when each initializer is itself within the evaluator contract and the function ends with a supported return expression.
- The implementation uses scoped evaluator bindings owned by the current call frame; local values ​​are not runtime aliases or wrapper declarations.
- Do not imply support for `mut`, assignments, conditionals, loops, arbitrary statements, or other function ownership boundaries.

## Batch 167 implementation alignment

- Documentation may describe pure boolean `if/else` control flow inside a local non-generic comptime function as supported when both selected branch expressions use the established evaluator contract.
- Branch-local immutable `let` bindings are scoped to the selected branch and are not runtime compatibility aliases.
- Do not generalize this to mutations, assignments, loops, arbitrary statements, default parameters, generics, methods, closures, imported functions, or const initializers.

## Batch 168 implementation alignment

- Documentation may describe initialized `mut` locals and direct identifier assignment with `=` as supported inside pure comptime functions.
- Assignment updates the scoped compile-time binding directly; it is not lowered to a runtime compatibility wrapper.
- Do not imply support for compound assignment, indexed/member mutation, loops, arbitrary side effects, default parameters, generics, methods, closures, imported functions, or const initializers.

## Batch 169 implementation alignment

- Documentation may describe compound assignment on mutable comptime identifiers as supported for the verified arithmetic operator set `+=`, `-=`, `*=`, `/=`, and `%=`.
- Compound assignment is defined through the same binary evaluation rules as ordinary expressions, preserving one arithmetic semantic owner.
- Do not generalize this to indexed/member mutation, loops, arbitrary side effects, default parameters, generics, methods, closures, imported functions, or const initializers.

## Batch 170 implementation alignment

- Documentation may describe mutable array index and object/member writes as supported inside pure comptime functions for the verified direct and compound assignment shapes.
- Nested lvalue resolution preserves the underlying `ComptimeValue` storage, and subsequent comptime reads observe the mutation.
- Do not generalize this to loops, arbitrary side effects, default parameters, generics, methods, closures, imported functions, or const initializers.

## Batch 171 implementation alignment

- Documentation may describe finite `while loops with boolean conditions and pure comptime state updates as supported.
- The evaluator enforces a compile-time iteration limit and reports a deterministic error for non-terminating loops.
- Do not generalize this to `break`/`continue`, `for` loops, arbitrary side effects, default parameters, generics, methods, closures, imported functions, or const initializers.

## Batch 172 implementation alignment

- Documentation may describe `break` and `continue` as supported only inside the verified pure comptime `while` loop contract.
- Loop control is represented as explicit evaluator state and propagates through nested conditional/block scopes; it is not encoded as a sentinel runtime value.
- Do not generalize this to `for` loops, top-level control statements, arbitrary side effects, default parameters, generics, methods, closures, imported functions, or const initializers.

## Batch 173 implementation alignment

- Documentation may describe integer range `for-in` with an identifier pattern as supported inside pure comptime functions, including exclusive/inclusive bounds and loop control.
- The loop variable is scoped to each iteration and outer mutable bindings retain their compile-time storage identity.
- Do not generalize this to collection iteration, destructuring/non-identifier patterns, top-level control statements, default parameters, generics, methods, closures, imported functions, or const initializers.
### Batch 174 implementation alignment

The comptime `for-in` surface is now aligned for the supported first slice: integer ranges use an integer identifier pattern, while array/tuple collections use element binding with fixed array/tuple destructuring and wildcard support. Rest patterns and unsupported pattern families are documented by implementation diagnostics rather than treated as silently supported. The collection contract is covered by a VM/native fixture and the focused parser, semantic, grammar, inventory, and AST matrix remain checks green.
### Batch 175 implementation alignment

Collection `for-in` destructuring now has an explicit rest contract: a fixed prefix may match a longer array/tuple element, and the remaining values ​​bind as a fresh array. This is distinct from exact fixed destructuring and remains scoped to the current iteration.
### Batch 176 implementation alignment

The collection rest contract now covers both non-empty and empty suffixes, including nested array patterns. Empty suffixes produce a valid zero-element comptime array without invoking zero-size arena allocation; nested rest values ​​continue through the same recursive binding path.
### Batch 177 implementation alignment

Typed struct collection patterns now align across parser, semantic analysis, comptime evaluation, IR, and native codegen when written in parenthesized form. Struct literal values ​​are represented as named-field comptime objects, and statically typed iterator elements retain IR struct metadata. Direct anonymous struct patterns after `for` remain an identified parser gap.
### Batch 178 implementation alignment

The direct collection pattern surface now includes unparenthesized anonymous and typed struct patterns after `for`. LL(*) and RD both route the opening brace into pattern parsing, while the later brace after `in` remains the loop body delimiter.
### Batch 179 implementation alignment

The implementation and diagnostics remain aligned on the current rule that `for-in` bindings are irrefutable. Collection pattern matching with literals, OR alternatives, variants, ranges, or guards is still outside the supported surface and must not be inferred from match-expression support.
### Batch 180 implementation alignment

Documentation and implementation now agree that `for-in` is a binding construct, not a filtering construct: its pattern must be irrefutable. Refutable pattern families remain available only where the match contract explicitly owns matching behavior.
### Batch 181 implementation alignment

Literal match patterns are now covered beyond parser construction: IR comparison generation and fallback control flow are verified for scalar literals and nested array literal leaves in both VM/native pipeline execution.
### Batch 182 implementation alignment

Range pattern documentation now has execution evidence: the IR comparison sequence includes an inclusive lower bound, an exclusive or inclusive upper bound according to the operator, and fallback control flow for failed ranges.
### Batch 183 implementation alignment

OR patterns now have execution evidence beyond AST construction: each alternative gets its own comparison path, successful alternatives bind the arm variables, and a total mismatch proceeds to the next match arm.
### Batch 184 implementation alignment

Guard patterns now have execution evidence: the inner pattern is compared and its bindings are established before the guard expression is evaluated; a false guard branches to the next arm without selecting the current arm.
### Batch 185 implementation alignment

Enum variant patterns now have end-to-end evidence: unit variants compare discriminants, tuple variants extract typed payloads for bindings, and record variants bind named fields before the arm body executes.
### Batch 186 implementation alignment

Nested variant payloads are now verified across semantic narrowing, IR variant extraction, inner match dispatch, and native execution. The outer discriminant does not erase the payload's concrete type before the nested match.
### Batch 187 implementation alignment

Imported enum variants now have end-to-end evidence: the imported type, qualified variant patterns, constructors, discriminants, payload extraction, and nested match dispatch remain aligned after module folding.

## Batch 188 documentation alignment

The implementation and documentation now agree that applied generic enums use `GenericSignal<int>` as the concrete type surface while variant constructors remain qualified as `GenericSignal::Value(...)`. The compiler preserves the applied owner identity through constructor return typing and match payload binding.

Verification completed with native 92/92, parser 98/98, type checker 44/44, LL*/RD 70/0, grammar 26/0, and all inventory/matrix scripts green.

No claim is made yet for cross-module applied generic enum identity; that remains a separate audit boundary.

## Batch 189 documentation alignment

The cross-module generic enum contract is now verified rather than inferred. Imported declarations retain the applied type surface `ImportedSignal<int>`; imported constructors and match patterns use the same qualified owner syntax as local declarations.

Evidence:
- native pipeline: 93/93
- parser: 98/98
- type checker: 44/44
- LL*/RD: 70 passed, 0 failed
- grammar: 26 passed, 0 failed
- all generated inventory and AST matrix checks passed

Documentation remains intentionally scoped: multi-payload and struct-payload generic enum composition is still pending.

## Batch 190 documentation alignment

The implementation now documents and verifies that generic enum payload shape is preserved through imported applied types. Tuple payloads may contain different concrete applied arguments, and struct payload fields retain their individual substituted types in match arms.

Evidence:
- native pipeline: 94/94
- parser: 98/98
- type checker: 44/44
- LL*/RD: 70 passed, 0 failed
- grammar: 26 passed, 0 failed
- inventory and AST matrix checks passed

Nested combined pattern forms remain deliberately tracked as a separate contract boundary.

## Batch 191 documentation alignment

Nested generic enum payloads now have an implementation-backed contract. Generic parameters remain concrete through applied payload nesting and are preserved when literal, OR, guard, and range patterns are combined.

Evidence:
- native pipeline: 95/95
- parser: 98/98
- type checker: 44/44
- LL*/RD: 70 passed, 0 failed
- grammar: 26 passed, 0 failed
- generated inventory and AST matrix checks passed

Array/tuple destructuring and rest-binding combinations remain separate pending surfaces.

## Batch 192 documentation alignment

Generic enum payloads now have verified destructuring semantics for arrays, nested struct fields, and rest bindings. The canonical `...` pattern remains a distinct binding rest form, from array literal spread.

Evidence:
- native pipeline: 96/96
- parser: 98/98
- type checker: 44/44
- LL*/RD: 70 passed, 0 failed
- grammar: 26 passed, 0 failed
- generated inventory and AST matrix checks passed

Object/JSON literal composition remains a separate pending contract.

## Batch 193 documentation alignment

The applied generic enum payload contract now has direct native evidence for a nested generic struct containing an array. The canonical source form requires an explicit applied target type for the struct literal before passing it to `GenericEnvelope::Struct(...)`; this avoids documenting unsupported implicit generic literal inference.

Evidence:
- `tests/misc/testGenericEnumStructArrayPayloadContract.vj`
- direct native build and execution passed with exit code 0
- parser 98/98, type checker 44/44, LL*/RD 70/0, grammar 26/0
- grammar inventory 121 tokens and 83 rules, syntax inventory 285 rows, AST matrix 81 kinds and 13 owners

Dynamic object/JSON payload composition remains pending and is not represented as closed by this batch.

## Batch 194 documentation alignment

Generic enum object payloads now have native evidence for both direct object literals and JSON values ​​returned by `std.json.parseValue`. The contract verifies dynamic field comparisons after variant matching without claiming numeric operations on unconstrained `any` values.

Evidence:
- `tests/misc/testGenericEnumObjectJsonPayloadContract.vj`
- direct native build and execution passed with exit code 0
- parser 98/98, type checker 44/44, LL*/RD 70/0, grammar 26/0
- grammar inventory 121 tokens and 83 rules, syntax inventory 285 rows, AST matrix 81 kinds and 13 owners

Array-of-object generic element inference remains open and is intentionally excluded from this closure.

## Batch 195 documentation alignment

Generic enum array payloads now support object literal elements through implicit element inference. Generic struct literals without an explicit type annotation also infer their applied arguments when passed through a generic enum constructor.

The compatibility fix is deliberately scoped to generic/applied structs. Ordinary struct compatibility remains strict, preserving the reserved nullable operator negative contract.

Evidence:
- `tests/misc/testGenericEnumObjectArrayInferenceContract.vj`
- native pipeline: 101/101
- parser 98/98, type checker 44/44, LL*/RD 70/0, grammar 26/0
- grammar inventory 121 tokens and 83 rules, syntax inventory 285 rows, AST matrix 81 kinds and 13 owners

Direct inline matching of a locally inferred enum subject remains a separate pending ownership boundary.

## Batch 196 documentation alignment

Locally inferred generic enum subjects now have direct native evidence when passed immediately into `match`, without an enclosing typed function parameter. The contract covers scalar literal/guard narrowing and array-rest destructuring, so applied owner and payload element types remain available at lower time.

Evidence:
- `tests/misc/testGenericEnumInlineMatchInferenceContract.vj`
- direct native build and execution passed with exit code 0
- native pipeline: 102/102
- parser 98/98, type checker 44/44, type-infer 36/36, LL*/RD 70/0, grammar 26/0
- grammar inventory 121 tokens and 83 rules, syntax inventory 285 rows, AST matrix 81 kinds and 13 owners

Cross-module/local inferred generic enum matching with nested payload composition remains a separate pending boundary.

## Batch 197 documentation alignment

Imported generic structs now retain their type parameters when rebuilt by the type checker. This closes the cross-module path where a locally inferred imported enum constructor was matched directly and its nested generic struct payload was narrowed through a guard. The same contract covers imported array payload rest binding.

The rebuild rule is scoped: `any` is treated as a placeholder only for generic struct owners, so ordinary non-generic structs keep their existing dynamic-field semantics.

Evidence:
- `tests/misc/genericEnumInlineMatchHelper.vj`
- `tests/misc/testCrossModuleGenericEnumInlineMatchContract.vj`
- direct native build and execution passed with exit code 0
- native pipeline: 103/103
- parser 98/98, type checker 44/44, type-infer 36/36, LL*/RD 70/0, grammar 26/0
- grammar inventory 121 tokens and 83 rules, syntax inventory 285 rows, AST matrix 81 kinds and 13 owners

Cross-module generic enum object/JSON payloads combined with nested generic enum patterns remain a separate pending boundary.

## Batch 198 documentation alignment

Cross-module generic enum payload now has native evidence for object literals, JSON values, object arrays with rest binding, and nested generic enum guard/range matching. Dynamic object payloads use the canonical `json.objectGetInt` API; the contract does not claim direct `.count` access for an unconstrained locally inferred dynamic payload.

The current ASI contract requires a guard's `if` composition to remain attached to the preceding pattern line. A newline between the pattern and `if` is rejected and remains a separate layout boundary rather than being silently documented as valid syntax.

Evidence:
- `tests/misc/testCrossModuleGenericEnumObjectNestedContract.vj`
- direct native build and execution passed with exit code 0
- native pipeline: 104/104
- parser 98/98, type checker 44/44, type-infer 36/36, LL*/RD 70/0, grammar 26/0
- grammar inventory 121 tokens and 83 rules, syntax inventory 285 rows, AST matrix 81 kinds and 13 owners

Direct dynamic object field access and multiline guard layout remain separate pending surfaces.

## Batch 199 documentation alignment

Dynamic object payloads now support direct field access in both local and imported inferred generic enum subjects. The LL* parser also accepts a newline between a pattern and its guard keyword when the next significant token is `if`; other newlines retain their ASI behavior.

Evidence:
- `tests/misc/testGenericEnumDynamicObjectFieldContract.vj`
- `tests/misc/testMultilineMatchGuardContract.vj`
- `tests/misc/testCrossModuleGenericEnumObjectNestedContract.vj`
- direct native builds and executions passed with exit code 0
- native pipeline: 106/106
- parser 98/98, type checker 44/44, type-infer 36/36, LL*/RD 70/0, grammar 26/0
- grammar inventory 121 tokens and 83 rules, syntax inventory 285 rows, AST matrix 81 kinds and 13 owners

Combined multiline guards with OR/range/nested patterns remain a separate pending surface.

## Batch 200 documentation alignment

Imported generic enum pattern composition now has direct native evidence for nested range + multiline guard, OR + multiline guard, and dynamic object + multiline guard with canonical JSON access. These forms share one match expression contract and execute successfully through native lowering.

Evidence:
- `tests/misc/testCrossModuleGenericEnumPatternCompositionContract.vj`
- direct native build and execution passed with exit code 0
- native pipeline: 107/107
- parser 98/98, type checker 44/44, type-infer 36/36, LL*/RD 70/0, grammar 26/0
- grammar inventory 121 tokens and 83 rules, syntax inventory 285 rows, AST matrix 81 kinds and 13 owners

Mixed pattern composition with struct/array destructuring remains a separate pending boundary.
#Batch 201 implementation reconciliation

- Documentation and implementation scan follow-up: imported generic enum destructuring is now covered by a native contract fixture.
- The fixture uses canonical imported `ImportedPayload { ... }` syntax and validates struct-field guards plus array OR/rest patterns.
- The remaining documented implementation gap is nested struct-field array rest binding in IR, not grammar acceptance.

#Batch 202 implementation reconciliation

- The previously documented nested struct-field array-rest gap is fixed at the IR type materialization layer.
- The canonical contract uses imported `ImportedPayload { ... }` and validates the actual `ImportedEnvelope::Struct` pattern with guard and rest binding.

#Batch 203 implementation reconciliation

- Added documentation evidence for nested imported generic enum composition.
- The language surface accepts and the native pipeline executes nested enum, applied struct, array OR/rest, and guard syntax consistently.

#Batch 204 implementation reconciliation

- JSON payload documentation evidence now includes nested generic enum paths, not only direct enum object variants.
- The verified examples use the canonical `import json from "std.json"` form and execute native JSON getters inside match guards and arm values.

#Batch 205 implementation reconciliation

- Documentation examples now cover nested JSON fields reached through two generic enum variant layers.
- JSON getters work in native guards and arm expressions; dynamic JSON array destructuring remains an explicit lowerer gap.

#Batch 206 implementation reconciliation

- The previously documented dynamic JSON array destructuring gap is fixed in the owning IR/runtime layers rather than hidden with a static annotation.
- The implementation contract now covers tagged `any`, `ARRAY<ANY>`, legacy handles, and boxed arrays for length, element extraction, and rest slicing; heterogeneous tuple strings use the same runtime length contract.
- Import documentation evidence is now consistent with parser behavior for multiline `from` clauses, explicit dotted namespace aliases, and diagnostic-preserving empty named imports.
- Native, parser, semantic unit, grammar, syntax, and AST evidence is recorded in the Batch 206 contract note; only the pre-existing aggregate semantic linker target remains outside the green evidence set.

#Batch 207 verification note

The mixed imported generic enum surface is now represented by an executable fixture. The fixture combines nested variants, a struct field range (`4..=6`), an array OR pattern (`4 | 7`), an array rest binding, and a multiline guard in one match arm. VM and standalone native execution passed; the full native pipeline passed 111/111. Parser, LL*/RD, semantic, grammar, syntax inventory, and AST pass-matrix checks also passed. The remaining documentation audit should cover invalid placements and binding rules for this combined surface.

#Batch 208 verification note

The mixed pattern surface now has explicit invalid examples for OR binding inconsistency, non-final array rest, and non-literal range endpoints. The first is rejected by semantic analysis with the canonical binding-set diagnostic; the latter two are rejected by parsing. Documentation should continue to distinguish rejection correctness from diagnostic-location quality because nested parser recovery currently adds a generic function-body error after the specific invalid construct.

#Batch 209 verification note

The documentation contract now distinguishes structural pattern diagnostics from enclosing recovery errors. LL(*) preserves the specific rest/range diagnostic discovered during speculation and no longer exposes the misleading function-body or complete-program cascade for the nested malformed fixtures. The remaining audit item is lifecycle behavior when several malformed arms are encountered in one source and when a valid parse follows a failed parse using the same parser object.

#Batch 210 verification note

The parser reset contract now explicitly includes diagnostic state. A reset clears both the public parser error result and the internal pending speculative pattern diagnostic before reparsing. The remaining documentation audit item is error ordering/retention when one source contains several malformed nested patterns or mixes pattern and non-pattern errors.

## Batch 211 - Reset Error-State Reparse Evidence (2026-07-12)

- The parser lifecycle contract is now documented by a regression test covering both speculative pending diagnostics and ordinary `ErrorContext` state.
- After reset, stale errors do not leak into a valid parse, while a subsequent parse of the invalid source reports a new error.
- Verification: `zig build test_llstar_parser` passed with 90 tests and 180 assertions.

## Batch 212 - Concrete Error Supersedes Pending Pattern State (2026-07-12)

- Parser diagnostic ownership is now explicit for this boundary: a concrete non-speculative expected-token error invalidates earlier speculative pattern context.
- Enclosing recovery remains a suppressed cascade rather than a second diagnostic.
- Verification: LL(*) `91/91` tests, parser `98/98`, LL(*)/RD `70/70`.

## Batch 213 - Multiple Malformed Match Arm Retention (2026-07-12)

- The documentation contract now includes source-level malformed-arm composition: reversing nested rest/range failures does not create a diagnostic cascade or pending-state leak.
- Verification: LL(*) parser `92/92` tests and `184/184` assertions.

## Batch 214 - First Diagnostic Retrieval Contract (2026-07-12)

- LL(*) diagnostic behavior is now inspectable through a stable first-error API instead of count-only state.
- Reset semantics explicitly clear message, lexeme, and location snapshots.
- Verification: LL(*) `92/92`, parser `98/98`, LL(*)/RD `70/70`.

## Batch 215 - Exact First Diagnostic Identity (2026-07-12)

- Documentation now records exact diagnostic identity for both malformed-arm orderings, including message, lexeme, and line.
- Product CLI and LL(*) retrieval API agree for the covered sources.

## Batch 216 - First-Error Snapshot Policy (2026-07-12)

- The LL(*) API contract now distinguishes aggregate count from first-error identity retrieval.
- An ordered diagnostic list remains intentionally outside the public contract until recovery ordering is defined.

## Batch 217 - Top-Level Recovery Across Multiple Concrete Errors (2026-07-12)

- LL(*) top-level recovery behavior is now aligned with the partial-AST/error-reporting contract: malformed statements do not force a null program when synchronization can continue.
- Compound-declaration recovery consumes its owned terminators/braces to avoid synthetic cascades.

## Batch 218 - Preserve Valid Declarations After Top-Level Recovery (2026-07-12)

- Documentation now records that parser errors are scoped to the declaration being parsed; previous errors must not invalidate later valid declarations.
- Mixed malformed/valid input preserves both valid AST declarations and completes product parsing with only the expected malformed-input diagnostic.

## Batch 219 - Preserve Module Declarations After Recovery (2026-07-12)

- The recovery contract now treats import, export, and module keywords as top-level declaration boundaries.
- A malformed declaration without a terminator no longer causes the next canonical import/re-export/module forms to be consumed as error text.
- Product parsing completed after reporting the expected malformed first-line diagnostic.

## Batch 220 - Preserve Visibility and Type Alias ​​Declarations After Recovery (2026-07-12)

- Documentation now records that visibility-prefixed function and type alias declarations are valid recovery boundaries.
- Recovery preserves public visibility metadata instead of merely retaining a declaration-shaped node.
- Product parsing completed after reporting the expected malformed first-line diagnostic.

## Batch 221 - Preserve Generic Aliases with Qualified Visibility After Recovery (2026-07-12)

- Documentation now records qualified visibility paths as part of the preserved declaration contract, not only a visibility enum.
- Generic type aliases retain their type parameter and aliased type AST after top-level recovery.
- Product parsing completed after reporting the expected malformed first-line diagnostic.

## Batch 222 - Preserve Qualified Modules with Nested Generic Aliases After Recovery (2026-07-12)

- Documentation now records qualified module visibility and nested generic declaration ownership as one recovery contract.
- A malformed preceding declaration cannot consume the qualified module or its nested generic alias.
- Product parsing completed after reporting the expected malformed first-line diagnostic.

## Batch 223 - Preserve Module Import Export and Generic Function Composition After Recovery (2026-07-12)

- Documentation now records module-body import/export/generic-function composition as one recovery contract.
- A malformed preceding declaration cannot consume the qualified module body or collapse its nested declaration ownership.
- Product parsing completed after reporting the expected malformed first-line diagnostic.

## Batch 224 - Preserve Qualified Imports and Nested Generic Composition After Recovery (2026-07-12)

- Documentation now records module-qualified import paths and applied generic function return types as preserved nested-module contracts.
- Recovery retains the relationship between a generic alias and a function that returns its applied form.
- Product parsing completed after reporting the expected malformed first-line diagnostic.

## Batch 225 - Recover Inside Module Bodies After Malformed Nested Declarations (2026-07-12)

- Documentation now records module bodies as independent recovery scopes with RBRACE ownership.
- A malformed nested declaration reports diagnostics without invalidating later valid declarations in the enclosing module.
- Product parsing completed with the expected nested malformed diagnostics.

## Batch 226 - Recursive Recovery Through Malformed Generic Aliases and Nested Modules (2026-07-12)

- Documentation now module records recovery as recursive rather than a single top-level recovery scope.
- Malformed generic aliases do not consume a following nested module, and nested malformed declarations do not consume the outer module boundary.
- Product parsing completed with the expected diagnostics at both malformed declaration scopes.

## Batch 227 - Recover Nested Module Delimiters and Preserve Sibling Ordering (2026-07-12)

- Documentation now records EOF as a recoverable module-boundary condition that produces partial ASTs with diagnostics.
- Sibling declaration ordering is part of the recovery contract and is verified independently of declaration kind.
- Product parsing completed with the expected missing-delimiter diagnostics.

## Batch 228 - Preserve Sibling Modules and Trailing Top-Level Declarations (2026-07-12)

- Documentation now records that malformed nested delimiters must not swallow sibling modules or later top-level declarations.
- Module recovery preserves declaration ordering across the enclosing module boundary.
- Product parsing completed with the expected malformed delimiter diagnostic.

## Batch 229 - Preserve Multiple Sibling Modules and Trailing Import Export Collections (2026-07-12)

- Documentation now records that recovery must preserve both declaration order and dedicated import/export registries.
- Multiple valid sibling modules remain owned by the enclosing module after a malformed sibling delimiter.
- Product parsing completed with the expected malformed delimiter diagnostic.

### Batch 230 verification update

The recovery contract is now documented and tested for the sequence `malformed module -> valid function -> import -> export -> malformed module`. The valid function remains in declaration order, while import/export are also present in their dedicated registries. No documentation conflict was found in this boundary.

### Batch 231 verification update

The recovery contract now covers malformed type aliases surrounding valid top-level and registry declarations. The parser reports the malformed aliases without misclassifying or dropping the intervening function, import, or named re-export. No documentation conflict was found in this boundary.

### Batch 232 verification update

The recovery contract now covers malformed struct declarations surrounding valid top-level and registry declarations. The parser reports both malformed structs without consuming the intervening function, import, or named re-export. No documentation conflict was found in this boundary.

### Batch 233 verification update

The recovery contract now covers malformed interface declarations surrounding valid top-level and registry declarations. The parser reports both malformed interfaces without consuming the intervening function, import, or named re-export. No documentation conflict was found in this boundary.

### Batch 234 verification update

The recovery contract now covers malformed impl declarations surrounding valid top-level and registry declarations. The parser reports both malformed impls without consuming the intervening function, import, or named re-export. No documentation conflict was found in this boundary.

### Batch 235 verification update

The recovery contract now covers malformed macro declarations surrounding valid top-level and registry declarations. The parser reports both malformed macros without consuming the intervening function, import, or named re-export. No documentation conflict was found in this boundary.

### Batch 236 verification update

The recovery contract now covers visibility-prefixed malformed type declarations. The parser reports the invalid visibility/declaration boundary without consuming the intervening function, import, or named re-export. No documentation conflict was found in this boundary.

### Batch 237 verification update

The recovery contract now covers a mixed sequence of visibility-prefixed malformed declaration kinds. Repeated `PUB` synchronization preserves the intervening function, import, and named re-export. No documentation conflict was found in this boundary.

### Batch 238 verification update

The recovery contract now covers malformed generic aliases at nested module depths alongside a valid generic function and trailing registries. Module ownership and source order remain stable through recursive recovery. No documentation conflict was found in this boundary.

### Batch 239 verification update

The recovery contract now covers visibility-qualified generic sibling modules with malformed aliases and valid generic functions. Sibling ownership and source order remain stable, including trailing registries. No documentation conflict was found in this boundary.

### Batch 240 verification update

The recovery contract now covers malformed sibling bodies followed by an unclosed outer module at EOF. Brace-depth recovery preserves both siblings and their valid functions as a partial module. No documentation conflict was found in this boundary.

### Batch 241 verification update

The recovery contract now covers a partial inner-brace layout followed by later outer braces and trailing registries. Nested ownership remains stable and trailing import/export are not misclassified as module members. No documentation conflict was found in this boundary.

### Batch 242 verification update

The recovery contract now covers mixed function/module siblings followed by a trailing generic function and registries. Module ownership and top-level source order remain stable. No documentation conflict was found in this boundary.

### Batch 243 verification update

The recovery contract now covers trailing struct and enum declarations after malformed module input, alongside a generic function and registries. All trailing declarations remain ordered and independently classified. No documentation conflict was found in this boundary.

### Batch 244 verification update

The recovery contract now covers trailing interface, impl, macro, and visibility-qualified declarations after malformed module input. All high-level declarations remain independently classified and ordered. No documentation conflict was found in this boundary.

### Batch 245 verification update

The recovery contract now covers malformed visibility-prefixed interface/impl/macro bodies inside nested modules followed by valid high-level declarations and registries. Ownership and source order remain stable. No documentation conflict was found in this boundary.

### Batch 246 verification update

The recovery contract now covers qualified visibility on malformed generic input and trailing high-level declarations. Visibility metadata does not disturb classification or source order. No documentation conflict was found in this boundary.

### Batch 247 implementation reconciliation

The implementation now treats nested generic closer splitting and generic type-parameter identity as one ownership contract: `>>` may synthesize a pending closer, but that closer must be consumed by the nested generic layer before an outer comma or physical closer is considered. Documentation and task status should describe generic references as structured `AST_TYPE_GENERIC_PARAM` nodes after declaration binding, not as untyped named leaves. The focused parser and build gates passed; unrelated full-suite failures remain explicitly open.

### Batch 247 final verification update

The documented generic ownership contract is now covered by passing LL(*) parser tests, 36-case LL(*)/recursive parity, and a successful native build. Full-suite verification remains non-green only because of the separate exception-value and W15 midend failures recorded in the audit task list.

### Batch 248 verification update

Generic metadata is now part of the executable AST ownership contract rather than an unbound parser payload. Constraints/defaults and nested declaration scopes are covered by LL(*) tests, recursive parity, grammar inventory, AST matrix, documentation inventory, and the native product build.


### Batch 249 verification update

The generic alias documentation contract now has executable semantic ownership: constraints/defaults are visible in the semantic alias type and are preserved during type substitution. This closes the parser-to-semantic metadata gap without adding a compatibility path.


### Batch 250 verification update

Generic downstream ownership is now executable through the aggregate test target: parser, semantic, substitution, monomorphization, IR integration, constraints, and product native build all complete under the same current source contracts.


### Batch 251 verification update

Generic alias examples now map to an executable semantic contract: generic aliases remain parameterized until applied, then substitute into the underlying type. The contract is verified through Type, semantic signature, generic aggregate, and native build gates.


### Batch 252 verification update

The generic method substitution contract now remains executable after outer-owner specialization: rebuilding a function type no longer erases its local generic metadata. The combined outer-`T`/local-`U` type test and the native pipeline (111/111) verify the downstream path; the generic-pair integration skip remains documented as an uncovered parser/execution boundary.


### Batch 253 verification update

The generic-pair documentation contract is now backed by valid source fixtures and real execution: parser integration no longer skips malformed escaped-newline input, and native compilation executes `Pair<int, string>` field access. Generic integration is 17/17 with no skip, and native pipeline coverage is 112/112.


### Batch 254 verification update

The alias/struct/impl method contract is now executable in native code: a generic alias receiver resolves the underlying struct owner, local method type arguments specialize correctly, and default method arguments remain callable. Native pipeline coverage is 113/113 with the new combination included.


### Batch 255 verification update

Imported alias documentation now matches executable behavior in both canonical import forms. Semantic resolution preserves generic alias ownership through namespace-qualified lookup, while IR dispatch finds impl methods in the defining module. Native pipeline coverage is 115/115 with named and namespace imported alias receivers.

### Batch 256 verification update

Re-exported generic aliases now follow the defining module as the semantic and IR ownership context across named and namespace imports. The documentation contract is backed by native tests for alias receivers, impl methods, and forwarded functions; native pipeline coverage is 117/117 and the generic aggregate plus `zig build` are green.

### Batch 258 verification update

The object/struct documentation now states that generic inference preserves anonymous object values ​​and does not convert them into typed structs. The new VM/native contract and RD/LL(*) AST parity test provide executable evidence for generic object literals, `any` wrapping, nested access, and JSON round-trip.

### Batch 259 verification update

The cross-module object contract now includes generic producers and consumers. Executable evidence covers anonymous object identity, `any` wrapping, nested mutation, and JSON conversion across an imported module on VM/native paths.

### Batch 260 verification update

The grammar documentation now reflects verified rule-graph reachability and action ownership. Generic and trait/impl action rules are executable; exception try/throw capability remains separately audited. The reserved `use` contract remains documented as rejected in favor of canonical imports and re-exports.

### Batch 261 verification update

The module/receiver documentation is now backed by a combined executable surface: inline and nested `mod` declarations, `::` lookup, `pub`/`pub(super)` visibility, a struct-returning module function, explicit `self`, and `this` access. The implementation fixes the semantic and IR ownership boundary rather than adding a compatibility alias; `super` remains non-expression syntax.

### Batch 269 verification update

The applied generic exception documentation is now backed by combined VM/native
fixtures: local and imported `Box<int>?` catches match nullable applied values, and
local and imported `Box<int> | string` catches match union members. Native pipeline
coverage is `127/127`; deeper nested applied, dynamic `any`, and multi-hop alias
combinations remain open rather than being inferred complete.

### Batch 270 verification update

Dynamic `any` exception documentation now has executable evidence for local and
imported named structs, imported applied generic structs, and primitive int
transport. Typed catches preserve user type identity and field access through the
native boundary; deeper nested applied and multi-hop alias/re-export exception
combinations remain open, while callable/array dynamic ABI is closed by Batch
271.

### Batch 271 verification update

The documentation contract is now backed by a combined fixture covering local
and imported dynamic exception values, including callable and array values. The
implementation fixes native function/closure exception classification, bytecode
linker relocation for array/function/closure operands, linked-entry publication
after module-cache materialization, and VM module restoration during
cross-module exception unwind.

Cold VM execution and the second linked-entry cache-hit execution both pass.
Native pipeline coverage is `129/129`; LL(*)/recursive parity is `37/37` with
`72/72` checks; grammar contract is `13/13` with `26/26` checks; formatter,
syntax inventory, and AST pass matrix also pass. Deeper nested applied types and
multi-hop alias/re-export exception identity remain open.

### Batch 272 verification update

The nested applied type contract now has executable evidence for local and
imported outer/inner generic values, nested nullable matching, nested union
arguments, and `any` transport. Both cold VM execution and linked-entry cache-hit
execution pass; native pipeline coverage is `131/131`, LL(*)/recursive parity is
`37/37` with `72/72` checks, grammar contract is `13/13` with `26/26` checks,
and formatter, syntax inventory, and AST pass matrix pass. Multi-hop
alias/re-export exception identity remains open.

### Batch 273 verification update

The documentation contract now matches executable two-hop alias/re-export
behavior. Named and namespace-qualified applied aliases preserve their defining
module owner, forwarded generic functions retain their aggregate return type in
native lowering, and nested nullable/union arguments produce concrete catch
identity alternatives. The combined fixture passes cold VM, linked-entry
cache-hit VM, and standalone native execution. The native pipeline is `133/133`;
LL(*)/recursive parity is `37/37` with `72/72` checks; grammar contract is
`13/13` with `26/26` checks; formatter, syntax inventory, and AST pass matrix also
pass.

### Batch 274 verification update

The object/struct/JSON boundary scan now has executable evidence for homogeneous
`[any]` array boxing. Local and imported typed structs survive array indexing as
dynamic values ​​with field access preserved on VM and native paths. Native pipeline
coverage is `135/135`; the tested array-boxing slice is closed, while JSON
clone/merge ownership and wider aggregate ABI combinations remain open.

### Batch 275 verification update

The `[any]` typed-struct audit now includes mutable arrays and non-constant index
expressions. Local and imported struct payloads retain dynamic name-based field
access after identifier indexing on VM and native paths. Native pipeline coverage
remains `135/135`; JSON clone/merge ownership is still explicitly open.

### Batch 276 documentation verification update

The JSON clone/merge documentation surface now has executable cross-module ownership evidence. The fixture mutates nested values ​​in both a cloned result and a merged result and proves that source and input values ​​remain isolated. Native pipeline 136/136, VM execution, zig build, parser parity, grammar contract, inventory, AST matrix, and formatter checks passed. Aggregate transport remains a separate open boundary.

### Batch 277 documentation verification update

The documentation scan now has executable evidence for a nested cross-module aggregate containing any-shaped payloads and a [[any]] matrix. Imported construction, nested mutation, and echo return preserve the same aggregate ownership in VM and native execution. Native pipeline 137/137 and all build/parser/grammar audit gates passed; wider nullable, union, and generic aggregate combinations remain open.

### Batch 278 documentation verification update

The scan now has executable evidence for an applied generic aggregate that combines nullable and union type arguments with nested dynamic payloads across an import boundary. Construction, mutation, echo return, and JSON serialization passed in VM and native execution; native pipeline 138/138 and all build/parser/grammar audit gates passed. Deeper closure, comptime, nullable, and union ABI combinations remain open.

### Batch 279 documentation verification update

The documentation scan now reflects executable generic comptime evaluation rather than the obsolete blanket rejection. Inferred and explicit generic calls can materialize scalar and aggregate values; unsupported closure/method comptime calls remain rejected with their own diagnostic. Native pipeline 139/139 and all build/parser/grammar audit gates passed.

### Batch 280 documentation verification update

The scan now records that comptime calls consume the same parameter default expressions already owned by semantic and IR lowering. Generic type defaults, value defaults, explicit generic calls, and aggregate materialization pass in VM/native execution; missing required arguments remain rejected. Native pipeline 139/139 and all parser/grammar audit gates passed.

### Batch 281 documentation verification update

The scan now records loader-owned lookup for imported comptime functions. Semantic and IR comptime contexts share the module loader, so exported dependency declarations are resolved from the ready module graph and materialized in the owning entry. The nested aggregate/default-parameter fixture passes VM/native; native pipeline 140/140 and all parser/grammar audit gates passed.

### Batch 282 documentation verification update

The scan now includes imported generic comptime declarations with both defaulted and explicit type/value arguments. Loader-owned lookup preserves the generic declaration and aggregate result across the module boundary; VM/native and all parser/grammar audit gates passed, with native pipeline 141/141.

### Batch 283 documentation verification update

The scan now includes imported comptime method calls with explicit receiver ownership. Member-call evaluation resolves struct/impl declarations from the loader graph, binds self, and applies method defaults without changing ordinary field access semantics. VM/native and all parser/grammar audit gates passed; native pipeline 142/142.

### Batch 284 documentation verification update

The scan now includes imported generic methods with receiver ownership, method-level type defaults, value defaults, and explicit type arguments. Nested aggregate results preserve method and field ownership across the module boundary; native pipeline 143/143 and all parser/grammar audit gates passed.

### Batch 285 documentation verification update

The scan now records the complete const initializer lifecycle: semantic validation uses the same comptime evaluator, and native user-main entry receives const stores when it does not execute VM __vj_init. Local, imported function, and imported method values ​​pass VM/native; native pipeline 144/144 and all parser/grammar audit gates passed.

### Batch 286 documentation verification update

The scan now records direct comptime lambda invocation as an executable surface. Grouped lambda callees, explicit/default parameters, enclosing scalar capture, expression bodies, and returning block bodies pass VM/native execution; native pipeline 145/145, parser 98/98, LL(*)/RD/Hybrid parity 37/72, grammar contract 26/26, syntax inventory 285 rows, AST pass matrix 81 kinds, and formatter roundtrip 28/28 passed. A lambda stored and returned as a comptime function value, plus cross-module closure serialization, is intentionally not documented as closed.

### Batch 287 documentation verification update

The scan now records local comptime function values as executable. A lambda can be stored in a comptime local, invoked by identifier, and captured by a nested lambda; the evaluator owns the closure environment rather than lower literaling this through a compatibility wrapper. VM/native and all parser/grammar/AST/formatter gates passed with native pipeline 146/146. Function-returning-closure native ABI and callable extraction from object/array remains explicitly open.

### Batch 288 documentation verification update

The scan now records callable field type preservation for source object literals. Known function fields and function arrays retain their callable return types after local variable binding, while unknown fields remain JSON-compatible dynamic values. Typed struct and untyped object member/index calls pass VM/native; native pipeline 146/146 and all parser/grammar/AST/formatter gates passed. Nested dynamic object inference and cross-module closure transport remain open.

### Batch 289 documentation verification update

The scan now includes nested object callable paths. Recursive source-literal ownership preserves function return types through nested member and index access, including comptime closure calls; VM/native and all parser/grammar/AST/formatter gates passed with native pipeline 146/146. Function-returning-closure native ABI and cross-module closure transport remain explicitly open.

### Batch 290 documentation verification update

The scan now records the function-returning-closure boundary as verified rather than speculative. The permanent fixture covers a typed function return, local callable binding, invocation, and struct-field callable extraction; `zig build`, standalone VM/native execution, and the full native pipeline passed at 147/147. Cross-module closure transport remains intentionally open.

### Batch 291 documentation verification update

The scan now records imported comptime closure materialization as an implemented boundary. `COMPTIME_FUNCTION` values are cloned into lambda ASTs with recursive capture substitution, and transitive captures for nested lambdas are preserved in the comptime environment. Imported scalar/typed/block/object-array closures pass VM/native, while nested closure execution passes VM; native captured-closure lowering remains open. Native pipeline 149/149 and all grammar/parser/AST gates passed.

### Batch 292 documentation verification update

The scan now records native nested closure capture as executable. IR lowering carries transitive lexical captures through outer lambdas, validates value ownership, passes immutable captures by value, and allocates persistent slots for mutable captures that escape a lambda frame. Imported comptime nested closures and nested mutable closures pass VM/native; native pipeline 150/150, parser 98/98, all grammar/AST gates, and standalone compiler build passed. Broader capture-type and slot lifetime auditing remains open.

### Batch 293 documentation verification update

The scan now records typed nested capture ownership as implemented for the current VM/native contract. Enclosing-local alloca types are recovered for nested captures, JSON object literals remain dynamic `any` values through closure capture, and native mutable slots are embedded in the closure environment instead of allocated as unowned standalone cells. The combined float/string/array/object/struct capture fixture passes VM/native; native pipeline 151/151, parser 98/98, `zig build vjc`, grammar contract, syntax inventory, AST matrix, and diff checks passed. Generic float closure-call ABI and final environment reclamation remain explicitly open.

## Batch 294 implementation evidence: native closure ABI (2026-07-12)

The native closure ABI gap is now documented as a bounded implementation contract rather than an implicit all-integer call. Return categories occupy the high dispatch metadata bits, and the LLVM backend performs bit-preserving result unpacking. The runtime has explicit typed dispatch for up to three parameters and retains the existing larger-signature path until it is replaced safely.

Verification completed: `zig build`; `tests/misc/testNativeClosureAbiContract.vj` in VM; native pipeline 152/152; parser 98/98; grammar contract 121 tokens and 83 rules. Documentation must not describe this as unrestricted arbitrary-signature native closure support until the remaining >3 parameter and return-shape fixtures land.

## Batch 295 documentation reconciliation: import forms (2026-07-12)

The import documentation previously presented named imports, `import * as`, module aliases, and bare imports as equal canonical families. It now presents named imports and `import name from path` as the normative binding forms, keeps side-effect imports explicit, and labels the older spellings as legacy accepted syntax. The generated example inventory was regenerated and passes `test-vj-doc-examples` with 686 fenced blocks, 675 executable candidates, and 11 explicit pseudocode blocks.

Implementation status remains intentionally partial: parser/import tests already cover the accepted forms, while 1,849 active VJ namespace-import lines still require repository migration before legacy syntax can be removed.

## Batch 296 implementation evidence: namespace-import migration (2026-07-12)

The repository-wide is complete for active VJ source: all 1,849 namespace-import lines were converted to canonical module-alias imports. The first native pipeline run exposed a real semantic discrepancy rather than a textual migration issue: module-alias imports did not call `semantic_import_impl_methods_for_struct`, so imported generic struct methods disappeared during type checking. The shared semantic path is now fixed and the complete native pipeline migration passes 152/152.

The grammar contract checker now scans active VJ roots and rejects reintroduction of `import * as`. Legacy parser acceptance remains only for compatibility and historical parser fixtures.

## Batch 297 implementation evidence: heterogeneous aggregate literals (2026-07-12)

The literal contract now has a product-path fixture combining three runtime shapes across a module boundary: an imported typed struct, a dynamic object literal, and a nested array inside `[any]`. The native path exposed two concrete representation gaps: `IR_TYPE_STRUCT` was inserted into `any` as an untagged raw handle, and typed dynamic objects were not handled by JSON-style named writeback/conversion. Both owners are fixed; VM and native behavior now agree for mutation, clone isolation, and JSON round-trip.

## Batch 298 implementation evidence: generic nullable array through `any` (2026-07-12)

The nullable aggregate scan now has an executable cross-module boundary for `ArrayBox<int> -> any -> [int?]` dynamic indexing. Native lowering previously allowed a dynamic object/array handle to enter the generic i64 boxing path as correct an integer; the owner preserves the existing dynamic-array int-tag ABI, applies the object tag only to typed dynamic objects, and validates recovery against handles created by the runtime. This avoids arbitrary integer pointer dereferences and keeps JSON traversal on the correct representation path.

The permanent fixture passes VM and native execution, including direct and imported mutation plus mutation JSON round-trip. Native pipeline 154/154, parser 98/98, grammar contract 121/83, documentation inventory 686/675/11, `zig build`, and diff checks pass. Broader nullable/union/generic combinations remain open.

## Batch 299 implementation evidence: nested native finally control flow (2026-07-12)

The `try`/`throw`/`finally` scan now has an executable deep-control-flow boundary. Native lowering previously resumed a no-catch `finally` with the original jump frame still installed; a new throw from that cleanup body therefore returned to the same frame instead of propagating outward. The lowering now pops that frame before cleanup, records the frame-popped state for the eventual original rethrow, and clears stale pending state when cleanup raises a replacement exception.

The permanent fixture covers two independent outcomes: nested cleanup order with the original exception reaching the outer catch, and a finally-body exception replacing the original exception. VM/native execution passes, native pipeline is 155/155, parser is 98/98, grammar contract is 121/83, documentation inventory is 686/675/11, and `zig build` plus diff checks pass. Broader exception-control-flow combinations open remain.

## Batch 300 implementation evidence: defer with try/throw/finally (2026-07-12)

The grammar scan now has an executable `defer` composition boundary inside exception control flow. The previous grammar graph represented `defer` as an identifier-text token and had no LL(*) direct owner, so a keyword at the start of a try block was rejected before semantic analysis. The rule now uses `TOKEN_KW_DEFER` and parses both expression and block bodies through a direct AST owner.

The IR path also now owns exceptional defer unwinding: defers whose lexical scopes are exited by a throw are removed before the throw terminator is emitted. This preserves native basic-block validity and avoids executing the same defer recursively. 121/83, documentation inventory is 686/675/11, and `zig build` plus diff checks pass.
## Batch 301 implementation alignment (2026-07-12)

The defer contract is now aligned across the IR builder, VM/native behavior, regression fixture, and task documentation for return and loop control flow. The implementation evaluates return expressions before cleanup, assigns loop control transfers an explicit defer boundary, and restores the defer stack after generating branch-local cleanup. Validation passed with native pipeline 157/157, parser 98/98, grammar contract 26/26, and documentation examples 686 blocks.
## Batch 302 implementation alignment (2026-07-12)

Defer behavior is now covered when the deferred body is a closure call and when it is an imported function call. The fixture proves that both calls execute before the defining function exits and that return expressions retain their pre-cleanup snapshot. VM and native executions agree; native pipeline 158/158, parser 98/98, grammar contract 26/26, and documentation examples 686 blocks passed.

The closure boundary remains intentionally explicit: native closure escape after the defining frame returns still needs a shared heap-cell/aliasing contract and is not claimed by this batch.
## Batch 303 implementation alignment (2026-07-12)

The native closure ABI now has a stable shared heap-cell path for captured local slots. The lowering creates the cell before lambda promotion, rewrites the source function's slot references, and passes the same cell pointer to sibling and returned closures. VM and native behavior agree on the returned-closure/deferred-sibling fixture; native pipeline 158/158 and all grammar/documentation gates passed.

The implementation intentionally leaves deeper nested capture propagation and explicit cell reclamation as separate follow-up boundaries.
## Batch 304 implementation alignment (2026-07-12)

Nested closure capture is now aligned across semantic analysis, IR generation, VM bytecode, and native lowering. Captures already owned by an intermediate lambda are exposed to deeper lambdas, VM closures reuse existing upvalues, and native closures receive the shared promoted cell. The combined nested defer fixture passes in both execution paths; native pipeline 159/159 and all parser/grammar/documentation gates passed.

Cell reclamation and cross-module nested closure transport remain explicit follow-up boundaries.
## Batch 305 implementation alignment (2026-07-12)

Imported direct and nested closure factories now preserve mutable state through the module graph and native folded-entry compilation. The new fixture passes VM and native execution, and the full native pipeline reaches 160/160 with parser, grammar, and documentation gates green.

Native shared-cell reclamation and closure serialization beyond the folded entry unit remain separate lifecycle/transport boundaries.

## Batch 306 Documentation Update: Native Closure Lifecycle

The native closure runtime now documents and exposes its process-level lifecycle boundary: environment and shared-cell allocations are registered, live counts are observable, and an explicit cleanup routine is also registered through `atexit`. This is intentionally not described as per-closure GC or reference-counted destruction; that deeper ownership integration remains a follow-up task. The focused runtime test passed 10/10 and the full native pipeline passed 160/160.

## Batch 307 Documentation Update: Exception Rule Status

The generated syntax inventory no longer describes `try_stmt` and `throw_stmt` as unresolved audit items. Their status is now `executable`, with exception control-flow lowering and the native pipeline as the ownership/evidence pair. The classification is backed by direct LL(*) parsing and the existing typed-catch, rethrow, finally, and defer-combination regressions.

## Batch 308 Documentation Update: Exception AST Ownership

The inventory now distinguishes the two exception statement AST kinds that have complete product-path evidence: `STMT_THROW` and `STMT_TRY` are executable and owned by exception control-flow lowering. This does not change the status of unrelated expression, declaration, pattern, or type AST kinds, which remain explicitly tracked for later lifecycle audits.

## Batch 309 Documentation Update: Literal AST Ownership

The inventory now records array, tuple, typed-struct, and object literal AST kinds as executable because their semantic, IR, and native owners are exercised by the existing composition matrix. The evidence explicitly spans nested and cross-module aggregate boundaries instead of treating parser acceptance as sufficient.

## Batch 310 Documentation Update: Scalar Literal AST Ownership

The inventory now marks integer, float, string, boolean, and null literal AST kinds as executable. Interpolated strings remain explicitly pending a native product-path registration; the existing standalone parser suite passing is not being treated as sufficient runtime evidence.

## Batch 311 Documentation Update: Interpolated Literal Ownership

Interpolated strings now have a registered native product-path fixture and are classified as executable in the syntax inventory. The evidence covers expression, call, adjacency, and escaping boundaries; parser-only status is no longer the reason for leaving `EXPR_INTERPOLATED` open.

## Batch 312 Documentation Update: Call and Access Ownership

The inventory now records call, index, and member expression AST kinds as executable. Their evidence is the existing native product matrix across generic/imported dispatch, callable fields, dynamic and typed aggregates, runtime indexing, and operator indexing rather than parser-only acceptance.

## Batch 313 Documentation Update: Expression Structure Ownership

Unary, ternary, and grouping expression AST kinds now have executable inventory ownership backed by parser parity, IR/native lowering, and formatter/product tests. Binary expressions remain explicitly pending a separate operator-family audit.

## Batch 314 Documentation Update: Binary Operator Ownership

Binary expression AST ownership is now executable through the operator capability matrix. The matrix remains the source of truth for mixed and reserved forms, so unsupported pointer-value, range, nullable fallback, safe-navigation, and reserved keyword forms remain documented as non-executable rather than being hidden by the AST-level status.

## Batch 315 Documentation Update: Assignment Ownership

Ordinary and destructuring assignment AST kinds now have executable ownership backed by semantic lvalue/pattern validation, IR/native lowering, and the full product matrix. Declaration-level destructuring remains independently tracked.

## Batch 316 Documentation Update: Declaration Destructuring Ownership

Declaration destructuring is now classified as executable with explicit semantic and IR/native ownership. The documentation records the two underlying fixes required by the combined fixture: precise tuple child typing and dynamic `any` object field extraction.

## Batch 317 Documentation Update: Match Expression Ownership

Match expressions are now classified as executable with semantic pattern binding, IR comparison/lowering, and native product evidence. Pattern AST kinds remain separately tracked so the expression-level closure does not hide missing per-pattern ownership.

## Batch 318 Documentation Update: Basic Pattern Ownership

Wildcard, literal, and identifier patterns now have executable inventory ownership backed by semantic binding/narrowing, IR lowering, and native product evidence. Composite pattern kinds remain explicitly tracked rather than being inferred from the basic pattern closure.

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
- `python3 scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; all statuses and explicit owners.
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

Status: completed and verified.

The documentation/implementation scan now has a matching generated-contract classification for `STMT_FOR_IN`. The existing collection/range implementation and its combined parser, VM, bytecode, and native tests are the evidence; no new runtime compatibility path was added.

Evidence: 285-row syntax inventory, 81-kind AST matrix, grammar contract checker, 14/14 for-loop enhancement tests, VM fixture success, and native fixture build/run success.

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

The documentation-to-implementation scan now records `DECL_ENUM` as executable rather than `audit-required`. Its declared ownership includes parser/AST lifecycle, grammar actions, semantic variant registration and generic specialization, IR/native construction, and direct VM/native regression coverage. The dedicated contract exercises unit, tuple, multi-field tuple, and record payload variants under a generic enum declaration.

Evidence: syntax inventory 285 rows; AST pass matrix 81 classified kinds; grammar contract passed; parser 98/98; VM fixture passed; native pipeline 186/186. No enum implementation workaround was required.

Boundary: this is the declaration-kind closure for enums, not a claim that all enum pattern, cross-module, or aggregate composition rows have been collapsed into one test.

## Batch 347: `DECL_INTERFACE` executable ownership closure (2026-07-13)

Status: completed and verified.

The documentation-to-implementation scan now records `DECL_INTERFACE` as executable rather than `audit-required`. Its declared ownership includes parser/AST lifecycle, generic interface scope, base-interface and signature resolution, semantic implementation validation, and the IR no-body boundary. The dedicated contract exercises generic inheritance, a generic method signature, a readonly field, and a real VM/native implementation path.

Evidence: syntax inventory 285 rows; AST pass matrix 81 classified kinds; grammar contract passed; parser 98/98; VM fixture passed; native pipeline 187/187. Validation also documented the explicit receiver and readonly-field rules.

Boundary: this is the interface declaration-kind closure, not the completion of `DECL_IMPL` method-body ownership.

## Batch 348: `DECL_IMPL` executable ownership closure (2026-07-13)

The documentation-to-implementation scan now records `DECL_IMPL` as executable rather than `audit-required`. Its ownership includes impl declaration parsing, AST lifecycle, generic receiver/method semantic resolution, interface-target validation, qualified method lookup in native IR, and VM/native execution. The contract explicitly documents `self` as the declaration receiver spelling and `this` as the method-body binding.

The native documentation gap was a real implementation gap: member semantic lookup treated only struct fields as valid members and missed qualified impl symbols, causing unresolved generic method results to use the native `i64` fallback. The qualified `Owner::method` lookup is now part of the implementation contract.

Evidence: direct impl contract passed in VM and native modes; parser and all grammar/AST audit gates passed; sequential native pipeline completed 188/188.

Boundary: this closes the exercised impl declaration/method-body combinations, not the remaining macro/import-export/module/type-alias declaration surfaces.

## Batch 349: `DECL_MACRO` executable ownership closure (2026-07-13)

The documentation-to-implementation scan now records `DECL_MACRO` as executable rather than `audit-required`. Its ownership includes macro declaration parsing, AST lifecycle, definition collection, expression-only body validation, hygienic AST substitution, semantic expansion before type checking, and the hard failure for any macro call that reaches runtime IR. The direct contract covers nested macro calls and expansion through functions, struct defaults, impl methods, lambdas, `try/finally`, arrays, and indexing.

The scan also records the intentional boundary between language macros and preprocessor macros; neither surface is treated as a runtime declaration. The contract excludes the separately tracked native scalar `for-in` aggregate ABI issue.

Evidence: direct macro declaration contract passed in VM and native modes; parser and all grammar/AST audit gates passed; sequential native pipeline completed 189/189.

Boundary: preprocessor macro behavior, module-local macro loading, and remaining declaration surfaces are not closed by this batch.

## Batch 350: `DECL_IMPORT` executable ownership closure (2026-07-13)

The documentation-to-implementation scan now records `DECL_IMPORT` as executable rather than `audit-required`. Its ownership includes all parser import forms, AST lifecycle, module-loader resolution, semantic symbol binding, imported generic/type/enum registration, namespace and module-alias linkage, side-effect loading, and native module folding. The scan preserves the canonical distinction between named imports, module aliases, and namespace imports.

Evidence: import binding passed in VM and native modes, re-export VM behavior passed, parser and all grammar/AST audit gates passed, and the restored sequential native pipeline completed 189/189.

Boundary: export, module, type-alias, and deeper loader cache/watch behavior remain independent surfaces.

## Batch 351: `DECL_EXPORT` executable ownership closure (2026-07-13)

The documentation-to-implementation scan now records `DECL_EXPORT` as executable rather than `audit-required`. Its ownership includes all export parser forms, AST lifecycle, local declaration wrappers, export registry construction, named/all/namespace re-export resolution, source-module metadata, imported linkage, and native exported-entry handling. The scan explicitly distinguishes local exports from re-exports and records default exports as rejected syntax.

Evidence: export parser tests passed, re-export behavior passed in VM and native modes, parser and all grammar/AST audit gates passed, and the restored sequential native pipeline completed 189/189.

Boundary: module, type-alias, and deeper loader cache/watch surfaces remain independent.

## Batch 352: `DECL_MODULE` executable ownership closure (2026-07-13)

The documentation-to-implementation scan now records `DECL_MODULE` as executable rather than `audit-required`. Its ownership includes inline module parsing, AST lifecycle, nested declaration retention, semantic module-scope registration, chained `::` resolution, linter traversal, and native nested declaration lowering. The scan preserves the distinction between inline namespace containers and file imports.

Evidence: nested-module behavior passed in VM and native modes, scope-access behavior passed in VM, parser and all grammar/AST audit gates passed, and restored the sequential native pipeline completed 190/190.

Boundary: type aliases and deeper module-loader cache/watch behavior remain independent surfaces.

## Batch 353: `DECL_TYPE_ALIAS` executable ownership closure (2026-07-13)

The documentation-to-implementation scan now records `DECL_TYPE_ALIAS` as executable rather than `audit-required`. Its ownership includes alias parsing, AST lifecycle, generic parameter scope, opaque semantic alias construction, applied substitution, defining-module context recovery, imported/re-exported alias linkage, generic impl receiver specialization, typed-catch identity, and native type identity. The scan preserves the distinction between an alias declaration and its applied underlying type.

Evidence: type-alias parser/coverage suites passed, local and cross-module VM/native alias contracts passed, parser and all grammar/AST audit gates passed, and the restored sequential native pipeline completed 190/190.

Boundary: deeper alias diagnostic policy and unrelated module-loader cache/watch or iterator/aggregate ABI surfaces remain independent.

## Batch 354: primitive `TYPE_*` semantic and native ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_VOID`, `TYPE_NULL`, `TYPE_BOOL`, `TYPE_INT`, `TYPE_FLOAT`, and `TYPE_STRING` as executable rather than `audit-required`. Their ownership includes resolver spelling, semantic construction, compatibility/inference, type checking, IR conversion, and native lowering. The scan records `TYPE_NULL` as the semantic result of null literals, not a public annotation spelling.

Evidence: primitive type contract passed in VM and native modes, parser and all grammar/AST audit gates passed, and the restored sequential native pipeline completed 191/191.

Boundary: remaining aggregate, function, struct/interface, union, pointer/reference, dynamic, alias, and error-state type kinds remain independent.

## Batch 355: `TYPE_ARRAY` semantic and native aggregate ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_ARRAY` as executable rather than `audit-required`. Its ownership includes array type syntax, fixed-size metadata, element inference/compatibility, nested and nullable elements, generic substitution, index/iteration paths, and native aggregate lowering. The scan distinguishes fixed arrays from dynamic arrays and preserves element identity through generic boundaries.

Evidence: array contract passed in VM and native modes, parser and all grammar/AST audit gates passed, and the restored sequential native pipeline completed 192/192.

Boundary: remaining function, struct/interface, union, pointer/reference, dynamic, never/unknown/error/var, and alias type kinds remain independent.

## Batch 356: `TYPE_FUNCTION` semantic and callable ABI ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_FUNCTION` as executable rather than `audit-required`. Its ownership includes function type expressions and aliases, compatibility/inference, higher-order checking, lambda/closure transport, generic callbacks, aggregate callable fields, comptime closure materialization, imported closure transport, and native callable ABI lowering.

Evidence: function declaration and imported closure contracts passed in VM/native modes, parser and all grammar/AST audit gates passed, and the restored sequential native pipeline completed 192/192. At Batch 356, a separate `std/fnTestLib.vj` native missing-symbol linker failure was observed outside this type-kind closure; Batch 531 fixed it.

Boundary: stdlib function-test-module export/linkage, remaining type kinds, and unrelated ABI surfaces remain independent.

## Batch 357: `TYPE_STRUCT` semantic and aggregate identity ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_STRUCT` as executable rather than `audit-required`. Its ownership includes struct construction, field metadata, generic/applied type identity, semantic field operations, callable fields, dynamic `any` transport, cross-module/re-export linkage, native descriptors, and typed exception payload identity.

Evidence: struct and `[any]` contracts passed in VM/native modes, parser and all grammar/AST audit gates passed, and the restored sequential native pipeline completed 192/192.

Boundary: interface, union, pointer/reference, dynamic-state, never/unknown/error/var, alias, and separate stdlib linker surfaces remain independent.

## Batch 358: `TYPE_INTERFACE` semantic compatibility ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_INTERFACE` as executable rather than `audit-required`. Its ownership includes interface type construction, generic/base inheritance, method and readonly-field signature semantics, implementation compatibility, constraints, and native boundary handling. This scan entry is distinct from the earlier declaration-level `DECL_INTERFACE` closure.

Evidence: generic and ordinary interface contracts passed in VM/native modes, parser and all grammar/AST audit gates passed, and the restored sequential native pipeline completed 192/192.

Boundary: union, pointer/reference, dynamic-state, never/unknown/error/var, alias, and separate stdlib linker surfaces remain independent.

## Batch 359: `TYPE_UNION` semantic composition and native type matching ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_UNION` as executable rather than `audit-required`. Its ownership includes union alias/type-expression parsing, nullable composition, generic substitution, compatibility/inference, `any` transport, typed-catch matching, variant payload handling, and native lowering.

Evidence: canonical union, generic/nullable/`any`, typed-catch, and variant fixtures passed in VM/native modes; parser and all grammar/AST audit gates passed; the restored sequential native pipeline completed 192/192.

Boundary: named union type-pattern syntax, full exhaustiveness flow, pointer/reference, dynamic-state, never/unknown/error/var, alias diagnostics, and separate linker surfaces independent.

## Batch 360: `TYPE_POINTER` semantic composition and native signature transport ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_POINTER` as executable rather than `audit-required`. Its ownership includes pointee parsing, generic/nullable composition, alias resolution, compatibility and type checking, cross-module signature transport, and native boundary handling.

Evidence: pointer alias, generic/nullable pointer, imported signature, and invalid missing-pointee fixtures passed; parser and all grammar/AST audit gates passed; the restored sequential native pipeline completed 192/192.

Boundary: `TYPE_REFERENCE`, dynamic-state, never/unknown/error/var, alias diagnostics, and broader runtime dereference behavior remain independent.

## Batch 361: `TYPE_REFERENCE` semantic composition and native signature transport ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_REFERENCE` as executable rather than `audit-required`. Its ownership includes reference AST preservation, pointee parsing, generic/nullable composition, alias resolution, compatibility/type checking, cross-module signature transport, and native boundary handling.

Evidence: reference alias, generic/nullable reference, imported signature, AST-kind, and invalid operator fixtures passed; parser and all grammar/AST audit gates passed; the restored sequential native pipeline completed 192/192.

Boundary: value-level address-of/dereference remains reserved; dynamic-state, never/unknown/error/var, and alias diagnostics remain independent.

## Batch 362: `TYPE_ANY` dynamic boxing, aggregate transport, and native ABI ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_ANY` as executable rather than `audit-required`. Its ownership includes dynamic semantic typing, tagged boxing/unboxing, aggregate and generic transport, nullable/union composition, closure values, typed-catch classification, cross-module ownership, JSON boundaries, `IR_TYPE_ANY`, and native/runtime ABI handling.

Evidence: explicit any struct, array, generic/nullable/union, closure, nested mutation, cross-module aggregate, and dynamic catch fixtures passed in VM/native modes; parser and all grammar/AST audit gates passed; the restored sequential native pipeline completed 192/192.

Boundary: wider dynamic ABI combinations, dynamic-state policy, never/unknown/error/var, alias diagnostics, and unrelated linker surfaces remain independent.

## Batch 363: `TYPE_NEVER` public bottom type and non-returning control-flow closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_NEVER` as executable rather than `audit-required`. The implementation now agrees with the documented `never` surface: resolver, semantic analyzer, type checker, and type compatibility all recognize it; throw paths satisfy non-returning function validation; and `never` values ​​are accepted as bottom-compatible sources.

Evidence: `testNeverTypeContract.vj` passed in VM/native modes with explicit never returns, nullable/function combinations, and throw/catch execution; parser and all grammar/AST audit gates passed; the sequential native pipeline completed 192/192.

Boundary: complete path-sensitive exhaustiveness and richer compile-time non-returning analysis remain independent.

## Batch 364: `TYPE_UNKNOWN` inference placeholder and refinement ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_UNKNOWN` as executable internal infrastructure rather than `audit-required`. The scan explicitly records that `unknown` is not a public annotation; its supported contract is inference-time placeholder propagation and refinement through generic, aggregate, dynamic-pattern, and IR paths.

Evidence: type, checker, inference, and compatibility unit suites passed; generic/aggregate inference fixtures passed in VM/native modes; the invalid public-unknown fixture was rejected; parser and all grammar/AST audit gates passed; sequential native pipeline completed 192/192.

Boundary: public unknown syntax is intentionally absent; dynamic-state, error/var, broader inference diagnostics, and alias policy remain independent.

## Batch 365: `TYPE_ERROR` diagnostic sentinel and invalid-program rejection ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_ERROR` as executable internal infrastructure rather than `audit-required`. The scan explicitly records that it is a diagnostic sentinel, not a public annotation or runtime value; all tested error paths preserve failure status and diagnostics.

Evidence: parser, type, checker, inference, compatibility, semantic-error, and semantic-analyzer suites passed; representative invalid product fixtures exited non-zero; parser and all grammar/AST audit gates passed; the sequential native pipeline completed 192/192.

Boundary: public error annotation, extended diagnostic ordering, dynamic-state, var, and alias diagnostic policy remain independent.

## Batch 366: `TYPE_VAR` generic lifecycle, unification, substitution, and constraint ownership closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_VAR` as executable internal generic/inference infrastructure rather than `audit-required`. Its ownership includes type-variable lifecycle, unification, occurs-check, substitution, constraint solving, generic context/semantic lookup, aggregate specialization, and IR/native conversion.

Evidence: type, inference, compatibility, semantic, generic constraint, generic type-system, and integration suites passed; local/compound/nullable/union/aggregate generic fixtures passed in VM/native modes; invalid generic constraints were rejected; parser and all grammar/AST audit gates passed; sequential native pipeline completed 192/192.

Boundary: public var syntax, broader default-parameter type-variable inference, dynamic-state, alias diagnostics, and remaining generic combinations remain independent.

## Batch 367: `TYPE_ALIAS` identity, applied substitution, cross-module ownership, and native identity closure (2026-07-13)

The documentation-to-implementation scan now records `TYPE_ALIAS` as executable rather than `audit-required`. Its ownership includes alias identity/underlying resolution, generic application and substitution, nullable/union/function/struct forms, constraints/defaults, imported and re-exported owner recovery, generic impl receivers, typed-catch identity, and native aggregate identity.

Evidence: alias semantic, generic, parser, and extended alias suites passed; local/cross-module/namespace/re-export/multi-hop alias fixtures passed in VM/native modes; parser and all grammar/AST audit gates passed; sequential native pipeline completed 192/192.

Boundary: cyclic aliases, alias diagnostic policy, broader default-parameter type-variable inference, and unrelated loader/cache surfaces remain independent.
## Batch 368 verification note (2026-07-13)

The native exception-control-flow boundary was revalidated without changing source implementation. `testNativeFinallyRethrowContract.vj`, `testNativeNestedFinallyControlFlowContract.vj`, `testNativeReturnFromCatchFinallyContract.vj`, and `testTypedCatchRethrowContract.vj` passed in both VM and native modes. The sequential native pipeline passed all `192/192` registered tests. This closes only the covered no-catch-finally, nested-rethrow, finally-override, and typed-catch-rethrow paths; it does not claim the broader exception ABI audit complete.
## Batch 369 documentation-to-implementation reconciliation (2026-07-13)

The `generic_args`/`generic_type` composition contract is now backed by an executable positive and negative product pair. The positive path combines generic aliases, nullable array elements, pointer/reference applied arguments, optional pointers, and function-type arguments; the negative path rejects an applied generic with too many arguments. The semantic owner documented now treats a nullable generic type variable as equatable for null checks, matching the documented `T?` meaning after substitution. VM/native and the sequential native pipeline passed `193/193`; the broader GRA-004 lifecycle remains open.
## Batch 370 documentation-to-implementation reconciliation (2026-07-13)

`TOKEN_POWER` is now documented and generated as an executable operator with explicit parser, semantic, native-lowering, and product-test ownership. Its contract includes right associativity, integer/float/negative exponent behavior, and composition with array indexing and ternary selection. This does not change the status of reserved `??`, `?:`, and `?.` or the still-open range capability rows.
## Batch 371 documentation-to-implementation reconciliation (2026-07-13)

The executable ternary operator `TOKEN_QUESTION` now agrees across the operator capability matrix, syntax inventory, parser AST tests, semantic ownership, and native product matrix. The other question-prefixed spellings remain explicitly reserved until their complete nullable runtime contracts exist.

## Batch 372 documentation-to-implementation reconciliation (2026-07-13)

`TOKEN_DOT_DOT` and `TOKEN_DOT_DOT_EQ` are now documented as `mixed`, not
unclassified syntax. Their executable ownership is limited to `for-in` range
iteration and literal range patterns; a standalone expression such as
`let value = 1..3` remains a deterministic semantic error because VJ has no
runtime range value type yet.

## Batch 373 documentation-to-implementation reconciliation (2026-07-13)

The nullable operator spellings `?.`, `??`, and `?:` now have an explicit
`reserved` contract in the syntax inventory. They remain parser-recognized so
the language can report stable semantic diagnostics, but the current runtime
does not expose nullable safe-navigation or coalescing behavior. Existing
parser composition tests and native negative fixtures remain the evidence
owners; parse acceptance is not executable feature support.

## Batch 374 documentation-to-implementation reconciliation (2026-07-13)

The array literal spread boundary now matches both parser owners. `[1, ...tail]`
and `[...tail]` are rejected directly with `Array literal spread is not
supported; use std.array.push`; the earlier indirect function-body recovery
description is obsolete. Pattern rest and variadic forms remain independent
ellipsis contexts, while runtime array spread remains an open GAP-027 feature.

## Batch 375 documentation-to-implementation reconciliation (2026-07-13)

Array formatter ownership now has direct AST parity evidence for empty, nested,
heterogeneous, and trailing-comma literals. The formatter output reparses to an
equivalent AST; this closes only the exercised round-trip surface and does not
claim the broader array ABI or future spread semantics.

## Batch 376 documentation-to-implementation reconciliation (2026-07-13)

The private-builtin documentation is now synchronized with the live public
surface: `tests/express` has zero direct private helper calls. Internal
`_array_*`/`_json_*` implementation calls remain only in owning stdlib/runtime
modules and are not user-language API. The semantic owner gate remains verified
by the dedicated type-checker suite.

## Batch 377 documentation-to-implementation reconciliation (2026-07-13)

The canonical type design now agrees with the public collection surface: array
operations use indexing, `len`, and `std.array` functions; `.map()`-style
instance methods and `{K: V}`/`{T}` map/set annotations are not active VJ
contracts. Dynamic object literals remain a separate `{ key: value }` value
model. Remaining tutorial/performance examples route to the separate document
example cleanup task.

## Batch 378 documentation-to-implementation reconciliation (2026-07-13)

Non-canonical documentation now distinguishes the active collection contract
from planned higher-order APIs. Tutorial and migration examples use explicit
loops, indexing, `len`, `string.concat`, and `std.array`; security examples use
`std.array.contains`; performance chains using `.map`, `.filter`, `.reduce`,
`.lazy`, or `.parallel` are explicitly marked illustrative pseudocode. The
documentation inventory was regenerated and all grammar, syntax, AST, and
sequential native pipeline gates passed. Higher-order collection APIs remain
open rather than being promoted by documentation.

## Batch 379 documentation-to-implementation reconciliation (2026-07-13)

The nullable path contract now covers computed array indexes built from stable
literal/path operands and pure operators, including grouping and nested
expressions. The semantic owner serializes the complete expression for exact
guard reuse and rejects side-effecting operators. Positive and mismatched-index
fixtures, parser parity, type-guard/type-checker suites, grammar gates, and the
sequential native pipeline `195/195` passed. This does not claim union-pattern
narrowing or the broader dynamic ABI matrix.

## Batch 380 documentation-to-implementation reconciliation (2026-07-13)

The module documentation and implementation now share one explicit `use`
contract: the keyword is reserved and rejected, while `import` and
`export ... from` own all active binding/re-export behavior. The reserved
diagnostic is covered by RD, LL(*), module unit, and CLI/native tests; the full
sequential native pipeline passed `196/196`. No `use` compatibility path was
added.

## Batch 381 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct evidence for `DECL_IMPL`:
generic interface/target declarations emit canonical `impl<T> Interface<T> for
Type<T>` syntax and preserve AST parity after formatting. The AST visualizer
fixture also traverses impl methods without unknown-node output. Visualizer,
parser, grammar, syntax, AST, and sequential native pipeline gates passed;
remaining retained AST kinds are still open under GRA-042.

## Batch 382 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `DECL_MACRO` evidence: macro
declarations retain the canonical `macro` surface through formatting, and the
AST visualizer names the declaration as `MacroDecl` in the combined
macro/comptime fixture. Visualizer, parser, grammar, syntax, AST, and
sequential native pipeline gates passed; remaining retained AST kinds are
still open under GRA-042.

## Batch 394 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `STMT_FOR_IN` evidence: array
iteration with `continue` retains canonical `for item in ...` output and AST
parity after formatting, while the visualizer names `ForInStmt` distinctly from
`ForStmt`. Existing collection/range native paths remain covered. Visualizer,
parser, grammar, syntax, AST, and sequential native pipeline gates passed;
Remaining retained AST kinds are still open under GRA-042.

## Batch 393 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct combined evidence for
`STMT_TRY`, `STMT_THROW`, and `STMT_DEFER`: nested try/throw/catch/defer/finally
syntax retains canonical output and AST parity, while the visualizer names and
traverses each statement node. Existing native typed-catch, rethrow, finally,
and defer product paths remain covered. Visualizer, parser, grammar, syntax,
AST, and sequential native pipeline gates passed; remaining retained AST kinds
are still open under GRA-042.

## Batch 392 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `STMT_COMPTIME` evidence:
parsed `comptime { ... }` statement nodes retain canonical block output and AST
parity after formatting. This is formatter retention only; the language
contract still classifies statement-level comptime as reserved/rejected, while
expression-level comptime remains the executable form. Visualizer, parser,
grammar, syntax, AST, and sequential native pipeline gates passed; remaining
retained AST kinds are still open under GRA-042.

## Batch 391 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `DECL_IMPORT` evidence: the
canonical module-alias form `import collections from "std.collections"` retains
its output and AST parity after formatting. The old `import std.collections;`
surface is explicitly not used as an alias contract because it is parsed and
formatted as side-effect import syntax. Visualizer, parser, grammar, syntax,
AST, and sequential native pipeline gates passed; remaining retained AST kinds
are still open under GRA-042.

## Batch 390 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `DECL_EXPORT` evidence: a
local `export const Published: int = 1` declaration is named `ExportDecl` in
the combined visualizer fixture and survives AST parity, while existing
formatter assertions cover declaration, named, and namespace re-exports.
Visualizer, parser, grammar, syntax, AST, and sequential native pipeline gates
passed; remaining retained AST kinds are still open under GRA-042.

## Batch 389 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `DECL_TYPE_ALIAS` evidence:
`export type ExportedCount = int` retains canonical output and AST parity after
formatting, while the real visualizer fixture names a local alias as
`TypeAliasDecl`. Existing generic, imported, namespace, and re-exported alias
product paths remain covered. Visualizer, parser, grammar, syntax, AST, and
sequential native pipeline gates passed; remaining retained AST kinds are
still open under GRA-042.

## Batch 388 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `EXPR_MACRO_CALL` evidence:
language macro calls retain canonical `@identity(2)` output and AST parity after
formatting, while the existing visualizer names `MacroCall` and the product
path expands it across match, hygiene, comptime, and preprocessor boundaries.
Visualizer, parser, grammar, syntax, AST, and sequential native pipeline gates
passed; remaining retained AST kinds are still open under GRA-042.

## Batch 387 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `EXPR_SCOPE_ACCESS` evidence:
qualified `nested::value()` access retains canonical output and AST parity after
formatting, while the existing visualizer names `ScopeAccess` and traverses
the nested module object. Visualizer, parser, grammar, syntax, AST, and
sequential native pipeline gates passed; remaining retained AST kinds are
still open under GRA-042.

## Batch 386 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `EXPR_INTERPOLATED` evidence:
the combined `answer=${40 + 2}` expression retains canonical interpolation
output and AST parity after formatting, while the existing visualizer names
`InterpolatedString` and traverses its arithmetic child. Visualizer, parser,
grammar, syntax, AST, and sequential native pipeline gates passed; remaining
retained AST kinds are still open under GRA-042.

## Batch 385 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `EXPR_COMPTIME` evidence:
expression-level `comptime 1 + 2` retains canonical output and AST parity after
formatting, and the visualizer names `ComptimeExpr` in the combined fixture.
The documentation boundary remains explicit: statement-level `comptime { ... }`
is reserved rather than executable. Visualizer, parser, grammar, syntax, AST,
and sequential native pipeline gates passed; remaining retained AST kinds are
still open under GRA-042.

## Batch 384 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `DECL_ENUM` evidence:
generic enum declarations with unit, tuple, and record payloads retain
canonical `enum Result<T>` output and AST parity after formatting, while the
existing visualizer names `EnumDecl` and traverses payloads. Visualizer,
parser, grammar, syntax, AST, and sequential native pipeline gates passed;
remaining retained AST kinds are still open under GRA-042.

## Batch 383 documentation-to-implementation reconciliation (2026-07-13)

The formatter/visualizer contract now has direct `DECL_MODULE` evidence:
nested inline modules retain canonical `mod nested` output and preserve AST
parity after formatting, while the existing visualizer names `ModuleDecl` and
traverses nested declarations. Visualizer, parser, grammar, syntax, AST, and
sequential native pipeline gates passed; remaining retained AST kinds are
still open under GRA-042.

## Batch 395 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `STMT_FOR` C-style formatter contract: the existing formatter
  emits the initializer declaration, condition, and increment as a reparsable
loop form, and the visualizer names the node `ForStmt`.
- [x] The combined fixture covers `for` with `continue` and preserves AST parity
after formatting; no new documentation/implementation conflict was found.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 396 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `STMT_BREAK` formatter contract: the formatter preserves the
canonical `break;` statement and the visualizer exposes `BreakStmt`.
- [x] Combined `break` with C-style `for` and `continue`; formatted output
reparses with AST parity and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 397 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `STMT_EMPTY` formatter contract: standalone empty statements
retain canonical `;` output and the visualizer exposes `EmptyStmt`.
- [x] The combined `try`/`finally`/`defer` fixture reparses with AST parity and
introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 398 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `STMT_DECL` formatter contract: local declaration wrappers
retain canonical `let` output and the visualizer exposes `DeclStmt`.
- [x] Existing combined declaration/loop/destructuring/comptime/exception syntax
reparses with AST parity and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 399 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `DECL_VARIABLE` formatter contract: local variable
declarations retain canonical `let` output and the visualizer drift exposes `VarDecl`.
- [x] Existing combined variable declaration syntax reparses with AST parity and
introduces no documentation/implementation.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 400 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `DECL_FUNCTION` formatter contract: function declarations
retain canonical signatures and the visualizer exposes `FuncDecl`.
- [x] Existing generic, typed, module, impl, and higher-order function syntax
reparses with AST parity and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 401 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `DECL_STRUCT` formatter contract: struct declarations retain
canonical `struct` output and the visualizer exposes `StructDecl`.
- [x] Existing generic, nested, impl-associated, and struct-literal field-access
syntax reparses with AST parity and introduces no documentation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 402 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `DECL_INTERFACE` formatter contract: generic interface
declarations retain canonical output and the visualizer exposes `InterfaceDecl`.
- [x] Existing interface/impl-consumer syntax reparses with AST parity and
introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 403 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `EXPR_LAMBDA` formatter contract: expression-body lambdas
retain canonical arrow syntax and the visualizer exposes `LambdaExpr`.
- [x] Existing lambda/comptime/match/control-flow syntax reparses with AST parity
and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 404 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `EXPR_TUPLE` formatter contract: tuple literals retain
canonical parenthesized output and the visualizer exposes `TupleLit`.
- [x] Existing tuple/lambda/comptime/match/control-flow syntax reparses with AST
parity and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 405 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `EXPR_OBJECT` formatter contract: object literals retain
canonical brace/key output and the visualizer exposes `ObjectLit`.
- [x] Existing object/tuple/lambda/comptime/match/control-flow syntax reparses
with AST parity and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 406 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `EXPR_STRUCT` formatter contract: typed struct literals retain
canonical `Type { fields }` output and the visualizer exposes `StructLit`.
- [x] Existing struct/object/tuple/lambda/comptime/match syntax reparses with AST
parity and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 407 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `EXPR_ARRAY` formatter contract: array literals retain
canonical bracketed output and the visualizer exposes `ArrayLit`.
- [x] Existing array/object/struct/tuple/lambda/comptime/match syntax reparses
with AST parity and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 408 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `EXPR_CALL` formatter contract: qualified retain calls
canonical `scope::name()` output and the visualizer exposes `CallExpr`.
- [x] Existing call/scope/macro/generic/higher-order syntax reparses with AST
parity and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 409 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `EXPR_INDEX` formatter contract: indexed expressions retain
canonical `value[index]` output and the visualizer exposes `IndexExpr`.
- [x] Existing array/index/object/struct/tuple/call syntax reparses with AST
parity and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

## Batch 410 documentation and implementation alignment (2026-07-13)

- [x] Recorded the `EXPR_MEMBER` formatter contract: member expressions retain
canonical `value.field` output and the visualizer exposes `MemberExpr`.
- [x] Existing member/index/object/struct/tuple/call syntax reparses with AST
parity and introduces no documentation/implementation drift.
- [x] Remaining formatter/visualizer surface gaps remain tracked by `GRA-042`.

### Batch 411: ternary expression documentation alignment

The test contract now explicitly covers `EXPR_TERNARY`: the visualizer must expose `TernaryExpr`, and the formatter must preserve the canonical `condition ? whenTrue : whenFalse` surface through roundtrip formatting. No public syntax change was introduced; this closes an implementation/test observability gap only. `GRA-042` is covered by the parent audit.

### Batch 412: assignment surface alignment

The test contract now explicitly covers ordinary assignment, compound assignment, and destructuring assignment at the formatter/visualizer boundary. Member and index lvalues ​​remain distinct from array destructuring patterns, and formatter output is required to reparse to an AST-equivalent program. No syntax change was introduced; this closes the missing gap evidence only. `GRA-042` is covered by the parent audit.

### Batch 413: declaration destructuring alignment

The formatter/visualizer contract now explicitly covers declaration patterns rather than only destructuring expressions: array rest and wildcard elements, nested tuple/array patterns, and struct-field aliases. Canonical output is reparsed and compared for AST parity. No public syntax change was introduced; this closes the missing evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 414: expression-statement alignment

The formatter/visualizer contract now explicitly records the `STMT_EXPRESSION` wrapper around ordinary and assignment-family expressions. Member, index, compound, and destructuring forms remain expression statements and roundtrip without AST loss. No public syntax change was introduced; this closes the missing evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 415: block-statement alignment

The formatter/visualizer contract now explicitly covers a standalone nested lexical block, including its declaration and assignment contents. The block remains a `STMT_BLOCK` wrapper through formatting and reparsing. No public syntax change was introduced; this closes the missing evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 416: conditional-statement alignment

The formatter/visualizer contract now explicitly covers nested `if` and `else` branches with member/index assignment expressions in branch bodies. The conditional wrapper and branch structure survive formatting and reparsing with AST parity. No public syntax change was introduced; this closes the missing evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 417: while-statement alignment

The while formatter now treats the statement's outer condition parentheses as syntax-owned and avoids duplicating the parser-retained grouping node. Additional explicit grouping remains preserved. The combined formatter/visualizer contract covers indexed conditions, compound assignment, and `break`; no public syntax change was introduced beyond correcting canonical output. `GRA-042` is covered by the parent audit.

### Batch 418: return-statement alignment

The formatter/visualizer contract now explicitly covers return statements carrying a ternary expression inside a conditional branch, in addition to ordinary returns. Return control flow and expression structure survive formatting and reparsing with AST parity. No public syntax change was introduced; this closes the missing evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 419: continue-statement alignment

The formatter/visualizer contract now explicitly covers `continue` inside C-style, collection, and while loops. The canonical `continue;` form and loop control-flow AST survive formatting and reparsing with parity. No public syntax change was introduced; this closes the missing evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 420: match-expression alignment

The formatter contract now directly checks match expression heads for scalar and typed-struct scrutinees, together with struct-pattern and OR-pattern arms. The match AST survives formatting and reparsing with parity. No public syntax change was introduced; this closes the missing formatter evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 421: grouping-expression alignment

The formatter/visualizer contract now explicitly covers grouping required to preserve binary precedence. `(1 + 2) * 3` survives formatting and reparsing with its grouping AST node intact. No public syntax change was introduced; this closes the missing formatter evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 422: unary-expression alignment

The formatter/visualizer contract now explicitly covers unary negation over indexed values ​​and logical negation over grouped member comparisons. Unary precedence and grouping survive formatting and reparsing with AST parity. No public syntax change was introduced; this closes the missing evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 423: binary-expression alignment

The formatter/visualizer contract now explicitly covers nested binary precedence with indexed and member operands. Both grouping layers survive formatting and reparsing with AST parity. No public syntax change was introduced; this closes the missing direct evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 424: null-literal alignment

The formatter/visualizer contract now explicitly covers null literals and canonical `null` output. The null AST survives formatting and reparsing with parity. No public syntax change was introduced; this closes the missing direct evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 425: boolean-literal alignment

The formatter/visualizer contract now explicitly covers both boolean literal values ​​and canonical `true`/`false` output. Boolean AST values ​​survive formatting and reparsing with parity. No public syntax change was introduced; this closes the missing direct evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 426: integer-literal alignment

The formatter/visualizer contract now explicitly covers an integer literal declaration and canonical numeric output. The integer AST survives formatting and reparsing with parity. No public syntax change was introduced; this closes the missing direct evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 427: float-literal alignment

The formatter/visualizer contract now explicitly covers a floating-point literal declaration and canonical `3.14` output. The float AST survives formatting and reparsing with parity. No public syntax change was introduced; this closes the missing direct evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 428: string-literal alignment

The formatter/visualizer contract now explicitly covers an ordinary string literal apart from interpolation and exception payloads. The string AST and canonical quoted output survive formatting and reparsing with parity. No public syntax change was introduced; this closes the missing direct evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 429: identifier-expression alignment

The formatter/visualizer contract now explicitly covers a standalone identifier reference apart from member, scope, and pattern names. The identifier AST and canonical output survive formatting and reparsing with parity. No public syntax change was introduced; this closes the missing direct evidence gap only. `GRA-042` is covered by the parent audit.

### Batch 430: qualified import alignment

The formatter contract now covers an unquoted qualified module path and canonicalizes it to a quoted path without changing import AST identity. Remaining import path and ASI combinations stay explicitly tracked rather than being inferred complete from this one boundary. `GRA-042` is covered by the parent audit.

### Batch 431: multiline named-import alignment

The formatter contract now covers multiline named imports with aliases and unquoted qualified paths, canonicalizing them to a single quoted import line without changing AST identity. Remaining import path and ASI combinations stay explicitly tracked rather than being inferred complete from this boundary. `GRA-042` is covered by the parent audit.

### Batch 432: multiline module-alias alignment

The formatter contract now covers canonical module aliases split across `import` and `from` lines with a qualified path, normalizing them to one quoted line without changing AST identity. Remaining import path and ASI combinations stay explicitly tracked. `GRA-042` is covered by the parent audit.

### Batch 433: side-effect import alignment

The formatter contract now directly covers side-effect-only imports, preserving the quoted module path and no-binding import kind through reparsing. Remaining import path and ASI combinations stay explicitly tracked. `GRA-042` is covered by the parent audit.

### Batch 434: quoted relative import alignment

The formatter contract now directly covers named imports from quoted relative paths with separators, preserving path and specifier identity through formatting and reparsing. Remaining import path and ASI combinations stay explicitly tracked. `GRA-042` is covered by the parent audit.

### Batch 435: legacy bare-qualified import alignment

The compatibility fixture now records the legacy bare-qualified import contract: `import std.net;` parses as a side-effect import and formats canonically as `import "std.net"`. It is not promoted as canonical source style; remaining import path and ASI combinations stay explicitly tracked.

### Batch 436: legacy namespace import ASI alignment

The compatibility fixture now records a namespace import split across `*`, `as`, and `from` lines. Formatting normalizes it to `import * as LegacyMath from "std.math"` while preserving namespace-import AST identity. This is legacy compatibility evidence only; remaining import path and ASI combinations stay explicitly tracked.

### Batch 437: multiline relative module-alias alignment

The RD and LL(*) import matrices now cover a module alias split before `from` with the quoted relative path `"./handlers/http"`. The formatter preserves the relative path and emits `import handlers from "./handlers/http"`; this is path/ASI evidence within the existing canonical module-alias contract.

### Batch 438: multiline named relative-import alignment

The import matrices now cover a multiline named list with an alias and quoted relative path. Formatting emits `import { Handler, Middleware as MiddlewareAlias ​​} from "./handlers/http"` while preserving both specifiers and path identity; the existing canonical named-import contract is unchanged.

### Batch 439: legacy dotted namespace-alias alignment

The compatibility matrix now records `import std.fs as fs`, preserving the dotted path and alias in RD/LL(*) and normalizing formatter output to `import * as fs from "std.fs"`. The form remains legacy compatibility evidence rather than canonical source style.

### Batch 440: legacy dotted selective-import alignment

The compatibility matrix now covers `import std.math.{ sin, cos as cosine }` with a multiline specifier list. Formatter output is normalized to `import { sin, cos as cosine } from "std.math"`; the dotted selective form remains legacy compatibility syntax.

### Batch 441: dotted alias ASI alignment

The RD/LL(*) matrices now cover `import std.fs` followed by a newline and `as fs`. The parser preserves the dotted namespace alias and formatter emits `import * as fs from "std.fs"`; this is legacy ASI compatibility evidence.

### Batch 442: qualified side-effect ASI alignment

The matrices now cover `import std.net` without a semicolon, terminated by newline. RD/LL(*) preserve side-effect classification and path identity, while formatter emits `import "std.net"`; remaining import path and ASI combinations stay tracked.

### Batch 443: quoted qualified side-effect alignment

The matrices now cover quoted `"std.net"` side-effect import with a newline terminator and no semicolon. RD/LL(*) preserve the same side-effect/path contract and formatter output as the canonical quoted form.

### Batch 444: quoted relative side-effect alignment

The matrices now cover quoted relative side-effect import `"./handlers/http"` with a newline terminator and no semicolon. RD/LL(*) preserve side-effect/path identity and formatter retains the relative path.
### Batch 445: import keyword newline boundary

- The implementation now treats newlines immediately after `import` consistently in RD and LL(*).
- Quoted relative side-effect imports remain canonical and have no local binding.
### Batch 446: split named relative import boundary

- The canonical named-import contract remains unchanged when all structural separators are newline-separated.
- RD and LL(*) now have explicit coverage for the same AST shape.
### Batch 447: split module-alias boundary

- The canonical module-alias contract remains stable when each structural separator is newline-separated.
- RD and LL(*) now carry explicit coverage for the same module-alias AST shape.
### Batch 448: split namespace-import boundary

- The canonical namespace-import contract remains stable when every structural separator is newline-separated.
- RD and LL(*) now carry explicit coverage for the same namespace AST shape.
### Batch 449: split named re-export boundary

- Canonical `export { ... } from "..."` remains stable when its structural separators are newline-separated.
- RD and LL(*) now share the same source-module ownership behavior.
### Batch 450: split namespace re-export boundary

- Canonical `export * as ns from "..."` remains stable when all structural separators are newline-separated.
- RD and LL(*) now share the same namespace re-export ownership behavior.
### Batch 451: split export-all boundary

- Canonical `export * from "..."` remains stable when each structural separator is newline-separated.
- RD and LL(*) now share the same export-all source ownership behavior.
### Batch 452: multi-specifier re-export boundary

- Canonical named re-export remains stable for multiple aliases and a trailing comma across newline-separated structure.
- RD and LL(*) preserve the same ordered specifier list.
### Batch 453: generic direct-rule separator boundary

- `generic_params` and `generic_args` now have explicit evidence for newline-separated nested types and trailing commas.
- No public syntax contract was broadened; this closes parser/AST ownership coverage only.
### Batch 454: generic payload parity boundary

- Recursive Descent, LL(*), and Hybrid now share an explicit generic payload composition case.
- The public generic syntax remains unchanged; this adds cross-parser evidence only.
### Batch 455: generic trailing-comma and export-specifier correction

- Generic list documentation now follows the actual rejection contract for trailing commas.
- LL(*) export specifiers now align with the documented newline-tolerant canonical re-export form.
### Batch 456: generic default parity boundary

- The parser parity corpus now covers generic type-default inference together with a defaulted value parameter.
### Batch 457: generic-call separator boundary

- The parser parity corpus now covers newline-separated explicit generic calls without changing canonical syntax.
### Batch 458: nested generic-call separator boundary

- The parser parity corpus now covers nested explicit generic calls with newline-separated applied types.
### Batch 459: generic impl method boundary

- The parity corpus now covers generic impl method declarations and explicit calls with defaults.
### Batch 460: split generic impl method-call parity

- The parity matrix now covers a generic impl method call split across receiver/member access, method name, explicit type arguments, and call arguments.
- This records the current newline-tolerant method-call contract without adding a compatibility path.
- Direct parser parity passed for all three backends.

### Batch 469: union nullable fixed-array trait impl method-call parity

- The parity matrix now covers `[(T | string); 2]?` generic impl targets and explicit `[(int | string); 2]?` method arguments.
- This records the combined precedence contract for union element, fixed-array size, and nullable suffix.
- Direct parser parity passed for all three backends.

### Batch 468: nullable fixed-array trait impl method-call parity

- The parity matrix now covers nullable fixed-array generic impl targets and explicit nullable fixed-array method arguments.
- This records the binding between fixed-array shape and the nullable type-expression suffix.
- Direct parser parity passed for all three backends.

### Batch 465: array trait impl method-call parity

- The parity matrix now covers canonical `[T]` array-applied generic impl targets and explicit `[int]` method type arguments.
- This extends the current generic lifecycle contract without reintroducing legacy array syntax.
- Direct parser parity passed for all three backends after the LL(*) array-type newline fix.

### Batch 466: fixed-array trait impl method-call parity

- The parity matrix now covers canonical `[T; N]` fixed-array generic impl targets and explicit fixed-array method type arguments.
- This preserves the distinction between fixed and dynamic array type shapes.
- Direct parser parity passed for all three backends after the generic-call lookahead fix.

### Batch 467: nested fixed-array trait impl method-call parity

- The parity matrix now covers nested canonical `[T; N]` fixed-array generic impl targets and nested explicit fixed-array method arguments.
- This preserves fixed-size metadata through nested applied type parsing.
- Direct parser parity passed for all three backends.

### Batch 464: union trait impl method-call parity

- The parity matrix now covers union-applied generic impl targets and explicit union method type arguments.
- This extends the current generic lifecycle contract without adding a compatibility form.
- Direct parser parity passed for all three backends.

### Batch 463: function-type nullable trait impl method-call parity

- The parity matrix now covers nullable generic impl targets and function-type explicit method arguments.
- This extends the current generic lifecycle contract without adding a compatibility form.
- Direct parser parity passed for all three backends.

### Batch 462: nested generic trait impl method-call parity

- The parity matrix now covers nested applied explicit method type arguments and a struct-literal call payload on the generic trait impl receiver path.
- This extends the existing contract without adding a compatibility syntax.
- Direct parser parity passed for all three backends.

### Batch 461: split generic trait impl method-call parity

- The parity matrix now includes newline-separated generic trait impl target types together with the split explicit generic method call.
- This extends the existing generic method contract without introducing a second syntax form.
- Direct parser parity passed for all three backends.

## Documentation scan reconciliation: Batch 472 baseline (2026-07-13)

- Completed independent-task baseline: **472**.
- The latest explicit Batch entry currently recorded in this scan is Batch 468.
- Documentation drift findings action remainable until the canonical syntax, implementation state, examples, and focused verification agree.
- The unchecked rows in this scan are findings, not a count of independent tasks remaining.

### Batch 470: generic declaration-extension receiver parity

- Documented the combined declaration-extension contract for nested modules, qualified visibility, generic declarations, and `this` receiver syntax.
- This entry does not widen the canonical language surface or classify unrelated reserved keywords as executable.
- Verification: LL(*) parser `128 total, 256 passed, 0 failed`; RD/LL(*)/Hybrid `37 total, 72 passed, 0 failed`; parser `98 passed, 0 failed`; grammar contract `121 tokens, 83 rules`; syntax inventory `285 rows`; AST pass matrix `81 kinds, 13 owners`; native pipeline owners` owners` `196/196`.

### Batch 471: PATTERN_GUARD formatter and visualizer documentation alignment

- Documented the canonical guarded array-rest match form used by the formatter and visualizer contract.
- The syntax remains the existing match/guard surface; this batch does not introduce a new pattern spelling.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed.

### Batch 479: base pattern formatter and visualizer documentation alignment

- Documented the canonical identifier and wildcard pattern forms used by formatter and visualizer ownership tests.
- Both forms remain the existing match-pattern syntax; no new surface was introduced.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed.

### Batch 478: PATTERN_LITERAL formatter and visualizer documentation alignment

- Documented the canonical string literal pattern form used by formatter and visualizer ownership tests.
- Literal pattern syntax remains distinct from ordinary string expressions.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed.

### Batch 477: PATTERN_ARRAY formatter and visualizer documentation alignment

- Documented the canonical exact array pattern form used by formatter and visualizer ownership tests.
- Array pattern syntax remains distinct from array literals and declaration destructuring.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed.

### Batch 476: PATTERN_TUPLE formatter and visualizer documentation alignment

- Documented the canonical tuple pattern form used by formatter and visualizer ownership tests.
- Tuple pattern syntax remains distinct from tuple literals and declaration destructuring.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed.

### Batch 475: PATTERN_STRUCT formatter and visualizer documentation alignment

- Documented the canonical typed struct pattern with literal fields used by formatter and visualizer ownership tests.
- Existing struct-pattern spelling remains unchanged; this batch adds observability evidence only.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed.

### Batch 474: PATTERN_RANGE formatter and visualizer documentation alignment

- Documented the canonical inclusive literal range pattern form used by formatter and visualizer ownership tests.
- Variable-bound range patterns remain outside this pattern surface, matching the existing language contract.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed.

### Batch 473: PATTERN_VARIANT formatter and visualizer documentation alignment

- Documented the canonical enum variant pattern form used by formatter and visualizer ownership tests.
- Existing enum variant syntax remains unchanged; this batch adds observability evidence only.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed.

### Batch 472: composite PATTERN_OR formatter and visualizer documentation alignment

- Documented the canonical array-pattern OR form used by the formatter and visualizer contract.
- The existing match/OR surface is retained; no alternate pattern syntax is introduced.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed.
### Batch 480 documentation alignment: AST case gate (2026-07-13)

- The implementation now enforces formatter and visualizer switch coverage for every non-type AST matrix kind through the AST pass matrix checker.
- The gate is exposed as `zig build test-vj-ast-pass-matrix` and participates in `zig build test`.
- The documentation contract remains intentionally narrow: this is evidence for formatter/visualizer ownership, not proof of complete semantic, IR, VM, or native lifecycle coverage.
### Batch 481 documentation alignment: AST type-expression formatter coverage (2026-07-13)

- The AST matrix now tracks the real `ASTTypeExprKind` typedef and checks all ten type-expression formatter branches.
- The result is `91` classified AST/type kinds and `9` case owners.
- The contract deliberately does not claim a type visualizer path or complete semantic `TypeKind` lifecycle without corresponding implementation evidence.
### VJLANG-GRAMMAR-003 documentation alignment: runtime graph evidence (2026-07-13)

- The grammar contract checker now explicitly requires the `RULE_PROGRAM` reachability and alternative-ownership runtime test evidence.
- This is an evidence-binding step only; it does not claim that duplicate source descriptions, child-dropping actions, or stale implementation documentation are resolved.
### VJLANG-GRAMMAR-003 documentation alignment: source roles (2026-07-13)

- The design grammar is explicitly a checked EBNF reference, while the language reference is explicitly user-facing documentation.
- The executable source remains the grammar builder plus default LL(*) parser; the checker now enforces these role declarations.
### VJLANG-GRAMMAR-003 documentation alignment: action fidelity evidence (2026-07-13)

- The contract target now executes the LL(*) child-preservation and typed-action ownership regressions instead of relying only on static action markers.
- Generic, enum, missing-type, trait, and impl payload ownership are covered by registered parser tests.
### VJLANG-GRAMMAR-003 documentation alignment: duplicate EBNF definitions (2026-07-13)

- Removed repeated EBNF LHS definitions and made qualified-name contexts explicit.
- Added a deterministic duplicate-LHS checker so future reference edits cannot reintroduce competing definitions silently.
### VJLANG-GRAMMAR-003 documentation alignment: stale productions (2026-07-13)

- Removed the stale `type_params` and `for_range` productions from the design EBNF.
- The checker now protects these decisions against future documentation drift.
## VJLANG-GRAMMAR-003 follow-up: undefined visibility path

- Resolved the documentation drift where `visibility_scope` referenced an undefined `path` production.
- Added `visibility_path` with `::`-separated identifier segments, matching the implemented `pub(in crate::utils)` surface.
- Added a checker guard so the undefined reference cannot silently return.
- Verified with `zig build test-vj-grammar-contract`: LL(*) `128 total, 256 passed, 0 failed`; grammar `13 total, 26 passed, 0 failed`.
- This closes only the historical sub-item; `VJLANG-GRAMMAR-003` is complete in the parent audit.
## VJLANG-GRAMMAR-003 follow-up: reverse EBNF references

- Added a source-authority gate for undefined EBNF references, rather than handling only known stale symbols such as `path`.
- The checker now validates complete production references after removing EBNF comments and quoted/special terminals.
- Verification passed through `zig build test-vj-grammar-contract`: LL(*) `128 total, 256 passed, 0 failed`; grammar `13 total, 26 passed, 0 failed`.
- This closes the reverse-reference checker slice only; the parent `VJLANG-GRAMMAR-003` is complete in the parent audit.
## VJLANG-GRAMMAR-003 follow-up: duplicate internal productions

- Removed the internal-only `match_stmt` EBNF production and documented its implementation alias to the surface `match_expr` rule.
- Removed the redundant `call_expr` EBNF production because call syntax is already owned by `postfix_op`.
- Added checker guards against both stale productions.
- Verification passed through `zig build test-vj-grammar-contract`: LL(*) `128 total, 256 passed, 0 failed`; grammar `13 total, 26 passed, 0 failed`.
- The parent source-authority task remains open.
## VJLANG-GRAMMAR-003 follow-up: orphan production gate

- Added a gate for EBNF productions that are silently disconnected from the documented grammar graph.
- Root and reference-only lexical/operator vocabulary are explicitly classified; all other productions must be referenced by another production.
- Synthetic guard probes and `zig build test-vj-grammar-contract` passed: LL(*) `128 total, 256 passed, 0 failed`; grammar `13 total, 26 passed, 0 failed`.
- This closes only the orphan-production checker slice; the parent task remains open.

## VJLANG-GRAMMAR-003 completion

- The documentation-only implementation-drift review is complete for this task.
- The generated documentation example inventory was refreshed and passes with `685` fenced blocks and `670` executable candidates.
- The final grammar contract target passes with LL(*) `128/128` and grammar `13/13`.
- Follow-up language features remain separate tasks and are not implied by this closure.

## VJLANG-GRAMMAR-TASK-001 completion

- The earlier `typeof(value: any) -> string` API drift is closed; the four spellings are as reserved and rejected.
- Documented Current API and language-reference text matches the parser diagnostics and native negative regression evidence.
- `zig build test-vj-grammar-contract` remains green after the documentation inventory refresh.

## VJLANG-GRAMMAR-TASK-002 completion

- The object/struct/tuple literal documentation now matches the implementation-backed boundary.
- `{...}` remains an anonymous object value, `Type { ... }` remains typed construction, and tuples do not collapse into arrays or JSON objects.
- Existing object/struct boundary, generic literal, parser parity, and VM/native evidence covers the combined syntax positions.

## VJLANG-GRAMMAR-TASK-003 completion

- The targeted rule rows now state their real status and ownership instead of presenting parser-visible rules as unqualified gaps.
- Generic parameter/argument, trait/impl item, and try/throw entries have implementation and regression evidence in the inventory and grammar target.
- The syntax inventory check passes with `285` explicit rows.

## VJLANG-GRAMMAR-TASK-004 completion

- Import documentation now distinguishes canonical binding forms from parser-compatible legacy forms.
- New examples use named/module-alias/side-effect imports; `import * as` is retained only as an explicit legacy note.
- The canonical-import contract checker and parser import regressions are green.

## VJLANG-GRAMMAR-TASK-005 completion

- Active VJ documentation no longer uses postfix/prefix array type examples or the stale `type Names = List<string>` form.
- A source-driven lint now checks VJ code fences in active design/reference/guide/feature docs and excludes historical plans/stages and non-VJ snippets.
- The canonical array contract remains `[T]` and `[T; N]`.

## VJLANG-GRAMMAR-TASK-006 completion

- The minimum array/tuple literal contract is now explicit in both grammar and language reference documentation.
- Positive forms `()`, `(x)`, `(x,)`, `(x, y)`, and `[a, b]` are documented; `(,)` is documented as a parser rejection.
- Existing parser parity and VM/native literal-composition evidence remains the owner for behavior.

## VJLANG-GRAMMAR-TASK-007 completion

- Design and language-reference documents now use the same capability status vocabulary for `use`, `macro`, and `operator`.
- `use` remains reserved/rejected, while `macro` and `operator` remain implementation-backed surfaces.
- No new syntax was introduced by this documentation alignment.

## VJLANG-GRAMMAR-TASK-008 completion

- AST documentation now distinguishes explicit ownership evidence from mere enum enumeration.
- The source-driven matrix covers `91` AST/type kinds, `13` pass owners, and `9` formatter/visualizer case owners.
- Remaining feature-level semantic/runtime gaps remain separate follow-up tasks and are not hidden by this gate.

## VJLANG-GRAMMAR-TASK-009 completion

- The documentation scan and generated inventory are synchronized after the latest grammar/reference updates.
- The current inventory records `686` fenced blocks, `671` executable candidates, and `15` explicit pseudocode blocks.

## VJLANG-GRAMMAR-004 completion

Keyword documentation and implementation status are aligned. `undefined` and `const` are executable; implemented declaration/modifier/accessor keywords have parser consumers; `async`, `await`, `class`, `package`, and `private` are future-reserved only. Verification passed with `zig build test-lexer` and `zig build test-parser` (98/98).

## VJLANG-GRAMMAR-015 completion

The public collection contract is closed for the current surface: `std.array` exposes the tested generic function API, and unsupported instance methods are future-only. The documentation checker now rejects those methods in executable VJ fences. VM/native public-array and bounds regressions, native pipeline 196/196, and all grammar/documentation gates passed.

## Batch 381: typed string-return closure ABI evidence (2026-07-13)

- The documentation scan now records a permanent typed string-return closure fixture: `tests/misc/testNativeClosureStringReturnContract.vj`.
- `void` closure behavior remains covered by `tests/misc/testVoidTypeNativeContract.vj`; pointer return is not documented as executable because pointer operators remain reserved/rejected.
- VM execution passed and the native pipeline passed `213/213`, including the new fixture.
- This is partial GAP-033 evidence only; it does not close the remaining generic ABI, closure transport/serialization, reclamation, or composed-type boundaries.

## Batch 382: cross-module dynamic closure pipeline evidence (2026-07-13)

- The existing cross-module dynamic callable fixture is now registered in the native pipeline instead of being evidence only from direct VM/native invocation.
- `tests/bugs/testCrossModuleDynamicCallable.vj` covers direct, object-field, array-element, and nested-field retrieval of an imported `any` closure; VM execution passed and native pipeline passed `214/214`.
- The scan now separates dynamic callable transport from serialized closure transport. Serialization, clone, multi-arity, callable-parameter, and lifecycle contracts remain open under GAP-033.

## Batch 383: closure serialization rejection and callable identity (2026-07-13)

- The scan now has a permanent negative contract for closure serialization: local/imported closures and closure-containing aggregates return an empty string from `json.stringifyValue` without losing callability.
- Native `any` boxing now preserves raw function/closure tags; registered dynamic object/array handles are classified before callable probing, and raw environment probing is registry-owned.
- VM execution passed and the native pipeline passed `215/215`.
- This is a deliberate rejection boundary, not portable closure serialization. Clone, multi-arity, callable-parameter, and lifecycle contracts remain open.

## Batch 384: cross-module multi-arity callable pipeline evidence (2026-07-13)

- Existing seven-argument, nine-argument, variadic-tail, and heterogeneous fixed callable fixtures are now registered in the native pipeline.
- All four fixtures passed direct VM execution; the native pipeline passed `219/219`.
- The scan now treats this covered multi-arity slice as verified, while keeping wider dispatcher signatures, clone/serialization, callable-parameter expansion, and lifecycle ownership open.

## Batch 385: cross-module callable parameter pipeline evidence (2026-07-13)

- The scan now records typed and dynamic callable parameters crossing a module boundary while retaining a captured closure.
- `tests/bugs/testCrossModuleCallableParameter.vj` passed on the VM path, and the native pipeline passed `220/220`, including `native_pipeline_runs_cross_module_callable_parameter_contract`.
- This verifies only the covered callable-parameter slice. Wider arity/aggregate/variadic parameter expansion, clone/serialization, and lifecycle ownership remain open under GAP-033.

## Batch 386: generic packed closure-call ABI for callable parameters (2026-07-13)

- The scan now records seven-argument typed, heterogeneous typed, and variadic callable parameters crossing a module boundary.
- Native LLVM lowering now uses the packed `vj_closure_call_values` ABI instead of falling through to a six-slot incompatible direct call; the runtime consumes the same packed argument storage.
- VM execution passed and the native pipeline passed `221/221`, including `native_pipeline_runs_cross_module_callable_parameter_expansion_contract`.
- Remaining scope is callable parameters beyond the covered packed arity/type matrix, clone/serialization, and per-closure lifecycle ownership under GAP-033.

## Batch 387: callable clone rejection and identity preservation (2026-07-13)

- The documentation scan now records the `json.clone` boundary for local/imported closures and closure-containing aggregates.
- Unsupported callable values ​​return `null` from `json.clone`; the source closure remains callable, so clone rejection cannot silently turn a callable into a serialized or reconstructed value.
- VM execution passed and the native pipeline passed `222/222`, including `native_pipeline_runs_closure_clone_boundary_contract`.
- Portable closure serialization, clone semantics beyond rejection, and per-closure lifecycle ownership remain open under GAP-033.

## Batch 388: seven-argument heterogeneous callable ABI (2026-07-13)

- The scan now records a seven-argument cross-module typed callback combining integer, float, string, and boolean values.
- Native callable metadata covers the additional parameter positions, and the runtime dispatches the exercised mixed signature with explicit scalar/pointer conversion.
- VM execution passed and the native pipeline remained `222/222`.
- Other callable type permutations beyond the covered dispatch matrix and per-closure lifecycle ownership remain open under GAP-033.

## Batch 393: GRA-004 generic type diagnostic parity (2026-07-13)

- The scan now records an executable diagnostic-parity gate for malformed
generic arguments, missing pointer pointees, and prefix-nullable types.
- RD, LL(*), and Hybrid agree on the first diagnostic message for all five
  covered cases.
- Verification passed: zig build test-parser (98/98) and
zig build test_llstar_vs_recursive (38 total, 74 passed, 0 failed).
- This closes only the covered parser diagnostic boundary; GRA-004 semantic,
AST/downstream lifecycle, imported ownership, and wider negative matrices
  remain open.

## Batch 394: GRA-004 applied generic arity diagnostics (2026-07-13)

- The semantic owner now reports precise generic arity diagnostics before
instantiation; the former Undefined parameter type fallback is not emitted
for this root failure.
- The direct product negative fixture rejects during analysis with one
expected/actual arity diagnostic, and the native pipeline negative test is
registered for the same fixture.
- zig build and zig build test-semantic passed. Full native-pipeline aggregate
verification remains pending and is not claimed by this batch.
- Imported applied types, default/constraint substitution, downstream
lifecycle, and broader negative matrices remain open under GRA-004.

## Batch 395: GRA-004 imported applied generic arity diagnostics (2026-07-13)

- The documentation scan now records a cross-module invalid-arity fixture
importing `TypeBox<T>` with the canonical named-import syntax.
- Imported semantic resolution preserves the precise
`Generic type 'TypeBox' expects exactly 1 type argument, got 2` diagnostic
and does not emit `Undefined parameter type`.
- `zig build` and direct product rejection passed; the native-pipeline run was
started but did not emit a terminal aggregate in this environment, so it is
not claimed as fully verified.
- Defaults/constraints, downstream lifecycle, and broader cross-module
negative matrices remain open under GRA-004.

## Batch 396: GRA-004 generic type-alias defaults and constraints (2026-07-13)

- The documentation scan now records a constrained alias with a defaulted
  trailing type parameter and a partial application.
- Alias ​​declaration defaults are validated at the semantic owner; an invalid
`int` default for `NonPrimitive` is rejected with the canonical diagnostic.
- VM, native object generation, direct negative analysis, `zig build`, and the
grammar contract checker passed. The full native-pipeline aggregate is not
claimed without its terminal summary.
- Generic interface defaults, closure/comptime and union/any composition,
downstream lifecycle, and broader cross-module negative matrices remain open.

## Batch 397: GRA-004 generic interface defaults and constraints (2026-07-13)

- The scan now records that interface generic parameters retain their
constraints/defaults in the semantic type owner.
- Partial application of `GenericContract<int>` fills its trailing default;
an invalid `NonPrimitive = int` declaration is rejected before downstream
  instantiation.
- VM, native object generation, direct negative analysis, `zig build`, and the
grammar contract checker passed. Full native-pipeline completion is not
claimed without a terminal aggregate.
- Imported interface defaults, union/any constraint composition,
closure/comptime combinations, and downstream lifecycle remain open.

## Batch 398: GRA-004 imported generic interface defaults (2026-07-13)

- The scan now records named-import interface types as resolved owner-module
`TypeInterface` values ​​rather than untyped imported declarations.
- `ImportedContract<int>` fills its trailing default through the same path as a
local interface; an invalid imported default retains the precise declaration
diagnostic from the owner module.
- VM, native object generation, direct imported negative analysis, `zig build`,
and the grammar contract checker passed. Full native-pipeline completion is
not claimed without a terminal aggregate.
- Namespace/re-exported interface defaults, union/any constraints,
closure/comptime combinations, and downstream lifecycle remain open.

## Batch 389: seven-argument floating-point callable ABI (2026-07-13)

- The scan now records a seven-argument cross-module callback with only `float` parameters and a `float` result.
- Native dispatch converts all seven packed double arguments and preserves the returned double bit pattern.
- VM execution passed and the native pipeline remained `222/222`.
- Other callable type permutations beyond the covered dispatch matrix and per-closure lifecycle remain open under GAP-033.

## Batch 390: captured seven-argument heterogeneous callable ABI (2026-07-13)

- The scan now records a captured cross-module callback with one promoted capture slot and seven mixed typed parameters.
- Native dispatch preserves the capture-first ABI order while converting the float and string positions.
- VM execution passed and the native pipeline remained `222/222`.
- Other callable type permutations beyond the covered dispatch matrix and per-closure lifecycle ownership remain open under GAP-033.

## Batch 391: captured seven-argument floating-point callable ABI (2026-07-13)

- The scan now records a captured cross-module callback with one floating-point capture and seven floating-point parameters, returning a floating-point value.
- Native dispatch preserves the capture-first eight-argument all-floating-point ABI and the double bit pattern.
- VM execution and the direct native fixture build/run passed. The full native-pipeline command did not emit its terminal aggregate result in this environment, so the pipeline evidence remains pending.
- Other callable type permutations beyond the covered dispatch matrix and per-closure lifecycle ownership remain open under GAP-033.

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
GRA-004 remains broader open for closure combinations and downstream
lifecycle matrices.

## Batch 486 documentation alignment: generic interface method-table ownership (2026-07-13)

- The semantic documentation now records that interface AST signatures are
published into `TypeInterface.methods` and `TypeInterface.fields`; prior
resolution only validated named types and left the runtime type table empty.
- The applied generic-interface semantic fixture passes parse and semantic
phases. IR generation still reports `cannot resolve struct field 'apply'`.
- This scan does not classify interface dispatch as complete: `IR_CALL_INTERFACE`
remains without IR/native lowering, and the full native pipeline was not run.
- Supporting status is unchanged for all `VJLANG-GRAMMAR-*` tasks; GRA-004
remains open for representation, dispatch, and lifecycle evidence.

## Batch 487 documentation alignment: GRA-004 syntax/AST/runtime evidence (2026-07-13)

- Synchronized the surface checklist after re-running the existing contracts
for generic arguments, applied generic types, pointer/reference types, and
  optional pointer types.
- Positive VM/native-object and imported-module coverage passed; malformed
pointee/function types and invalid generic arity remained stable negative
  diagnostics.
- This closes the documented syntax/AST/runtime evidence slice only. Broader
composed generic/union/nullable/`any` lifecycle work remains under GAP-033.

## Batch 488 documentation alignment: explicit generic closure/comptime and formatter residuals (2026-07-13)

- The scan now records local and imported explicit generic closure/comptime
calls as verified VM/native product surfaces.
- Formatter/AST parity for explicit generic calls and closure/comptime
expressions is verified by `test-visualizer` 29/29.
- Generic union/any composition remains intentionally open for broader
cross-module serialization, pattern narrowing, and lifecycle coverage.

## Batch 489 documentation alignment: generic union/any cross-module evidence (2026-07-13)

- Cross-module generic aggregate serialization/mutation and local
nullable/union/any execution were re-run successfully in VM fixtures.
- The scan now distinguishes completed dynamic transport evidence from the
still-open generic union type-pattern narrowing design.
- Named union type-pattern syntax, AST ownership, and lowering remain open and
are not inferred from literal-pattern matching.

## Batch 490 documentation alignment: generic union type-pattern boundary (2026-07-13)

- The documentation now separates the supported literal/wildcard generic union
surface from future named type-pattern narrowing.
- RD/LL(*) parity passed 38 total / 74 passed / 0 failed, and reserved
`new`/`typeof`/`delete`/`instanceof` fixtures rejected in parse phase.
- No canonical token, AST kind, or lowering owner is claimed for future named
union type-pattern syntax.

## Batch 491 documentation alignment: named union type-pattern design boundary (2026-07-13)

- The scan records the current non-surface decision as complete and separate
from future implementation work.
- Canonical named type-pattern syntax, AST ownership, narrowing semantics, and
lifecycle lowering remain open until the language design is adopted.

## Batch 492 documentation alignment: named type-pattern implementation gate (2026-07-13)

- The implementation remains design-gated: the current language has no `is`
token, `PATTERN_TYPE` AST kind, semantic narrowing owner, or IR/VM/native
  lowering.
- `typeof`, `instanceof`, `new`, and `delete` remain reserved/rejected, and
literal/wildcard union patterns must not be as type queries.
- The future task remains open until one canonical syntax and its complete
parser/AST, semantic, downstream, formatter, cross-module, and test
lifecycle are adopted and verified.

## Batch 493 documented alignment: named type-pattern surface decision (2026-07-13)

- The canonical surface decision is now recorded: `TypeName(binding)` for
named type patterns, `Type::Variant(...)` for enum variants, and
`TypeName { fields }` for typed struct patterns.
- No `is`, executable `typeof`, or executable `instanceof` syntax was
  added.
- The design contract is documented in `docs/design/named-type-pattern.md`;
parser/AST/semantic/downstream implementation and lifecycle verification
remain open under GAP-033.

## Batch 503 documentation alignment: named type-pattern cross-module generic structs (2026-07-13)

- Added an exported `ImportedBox<T>` helper and an importing `ImportedBox<int>`
fixture using `ImportedBox(box)`.
- Fixed semantic binding to preserve applied field types and IR lowering to
hash the concrete applied struct identity.
- `zig build`, VM execution, direct native build, and native executable
execution passed; the fixture is registered in the native pipeline.
- Generic nullable/union payload combinations and wider lifecycle coverage
remain open under GAP-033.

## Batch 502 documentation alignment: named type-pattern cross-module structs (2026-07-13)

- Added an exported `ImportedRecord` struct helper and an importing fixture
using `ImportedRecord(record)`.
- Fixed the native dynamic object identity probe so tagged typed objects expose
their declared `type_id`; VM and native paths now agree.
- `zig build`, VM execution, direct native build, and native executable
execution passed; the fixture is registered in the native pipeline.
- Cross-module generic struct payload identity and wider lifecycle coverage
remain open under GAP-033.

## Batch 494 documentation alignment: named type-pattern runtime identity (2026-07-13)

- The scan now records that `IR_VARIANT_IS` is enum-tag-only and cannot be
reused for named type checks.
- The next implementation prerequisite is a real typed identity operation,
planned as `IR_TYPE_IS`, with bytecode/native parity and cross-module type
identity rules.
- Semantic narrowing, payload binding, and the complete product lifecycle
remain open under GAP-033.

## Batch 495 documentation alignment: named type-pattern runtime identity (2026-07-13)

- The runtime identity infrastructure slice is now implemented:
`IR_TYPE_IS` lowers through `BC_TYPE_IS` in VM and through the native
runtime helper, with shared scalar/object identity mappings.
- `zig build` and `zig build test-vm-debug` passed.
- This does not close named type-pattern support; parser/AST, semantic
narrowing, payload binding, formatter, and product lifecycle open remain.

## Batch 496 documentation alignment: named type-pattern primitive lifecycle (2026-07-13)

- The first named type-pattern product slice is now executable: unqualified
`TypeName(binding)` is distinguished from qualified enum variants through an
explicit AST lifecycle flag.
- `int(binding)` and `string(binding)` resolve and bind the original subject,
lower through `IR_TYPE_IS`, and pass VM plus direct native execution.
- Unknown types named reject during semantic analysis with one precise
diagnostic; reserved `typeof`, `instanceof`, `new`, and `delete` remain
unchanged.
- Parser parity, AST lifecycle, formatter/visualizer, grammar, syntax
inventory, and AST pass-matrix evidence passed. The full native aggregate is
not green because an unrelated pre-existing imported comptime generic test
fails before this fixture.
- Alias, union, nullable, cross-module, and wider GAP-033 lifecycle coverage
  remains open.

## Batch 497 documentation alignment: named type-pattern primitive aliases (2026-07-13)

- Primitive aliases now have product evidence through `UserId(binding)`.
- Semantic and IR resolution preserve the underlying `int` runtime identity;
VM and direct native executable verification passed.
- This closes only primitive alias reuse. Union, nullable, cross-module, and
wider named-pattern lifecycle coverage remains open under GAP-033.

## Batch 498 documentation alignment: named type-pattern union subjects (2026-07-13)

- Union subjects now have product evidence through primitive member patterns
  `int(binding)` and `string(binding)`.
- Semantic narrowing and dynamic `IR_TYPE_IS` lowering pass VM and direct native
execution for `Scalar = int | string`.
- Nullable, cross-module, and wider union lifecycle combinations remain open
under GAP-033.

## Batch 499 documentation alignment: named type-pattern nullable subjects (2026-07-13)

- Added `testNamedTypePatternNullableContract.vj` with `MaybeInt = int?`, a
non-null `int(number)` arm, and an explicit `null` arm.
- `zig build`, VM execution, direct native build, and native executable
execution passed; the fixture is registered in the native pipeline.
- This closes only primitive named-pattern matching against a nullable subject.
Nullable generic combinations, cross-module identity, and wider nullable or
union lifecycle coverage remain open under GAP-033.

## Batch 500 documentation alignment: named type-pattern cross-module primitive aliases (2026-07-13)

- Added an exported `ImportedId = int` helper and an importing fixture using
`ImportedId(number)`.
- Imported type resolution and shared primitive runtime identity passed in VM
and direct native product paths after `zig build`; the fixture is registered
  in the native pipeline.
- This closes only the cross-module primitive-alias slice. Cross-module
struct/union/generic identity and wider lifecycle coverage remain open under
GAP-033.

## Batch 504 documentation alignment: named type-pattern cross-module generic nullable payload (2026-07-13)

- Added and registered `ImportedMaybeBox<T>` with an importing
`ImportedMaybeBox<int>` fixture.
- Nested `null` and primitive payload matching passed in VM and direct native
product paths after `zig build`.
- Direct generic nullable-literal constructor identity is now covered by
Batch 505; broader generic union and lifecycle combinations remain open.

## Batch 505 documentation alignment: generic nullable-literal constructor identity (2026-07-13)

- Fixed return-context IR lowering to preserve the applied generic struct
identity when a nullable field value cannot infer `T`.
- Direct `ImportedMaybeBox<int> { value: null }` construction and imported
named-pattern matching passed in VM and native product paths after `zig build`.

## Batch 506 documentation alignment: cross-module generic union payload named-pattern (2026-07-13)

- Added and registered `ImportedUnionBox<T>` with an importing
`ImportedUnionBox<int>` fixture carrying `int` and `string` payloads.
- Nested generic named-pattern matching and primitive member narrowing passed
in VM and direct native product paths after `zig build`.
- Broader generic union/nullable/`any composition` remains open under
GAP-033.

## Batch 507 documentation alignment: cross-module generic nullable-union payload named-pattern (2026-07-13)

- Added and registered `ImportedNullableUnionBox<T>` with an importing
`ImportedNullableUnionBox<int>` fixture carrying `int`, `null`, and
  `string` payloads.
- Nested named-pattern narrowing for all three branches passed in VM and
direct native product paths after `zig build`.
- Broader generic `any` boxing/serialization and lifecycle combinations
remain open under GAP-033.

## Batch 508 documentation alignment: cross-module generic any payload named-pattern (2026-07-13)

- Added and registered `ImportedAnyBox<T>` with an importing
`ImportedAnyBox<int>` fixture carrying `int`, `string`, and `null`
through an `any` field.
- Nested named-pattern identity and binding for all three payloads passed in
VM and direct native product paths after `zig build`.
- Any boxing/serialization, mutation ownership, closure/comptime transport,
and wider lifecycle combinations remain open under GAP-033.

## Batch 509 documentation alignment: cross-module generic any mutation and round-trip (2026-07-13)

- Added and registered the mutable-local mutation fixture and imported echo
path for `ImportedAnyBox<int>`.
- The changed `any` string payload survived the module round trip and nested
named-pattern matching in VM and direct native product paths after
`zig build`.
- Broader JSON serialization/conversion, clone/merge ownership, and
closure/comptime lifecycle combinations remain open under GAP-033.

## Batch 510 evidence: generic any JSON scalar/null round-trip

The cross-module generic `any` JSON scalar/null round-trip is now covered by
`tests/misc/testNamedTypePatternCrossModuleGenericAnyJsonContract.vj` and the
native pipeline registration. VM execution, native build, and native execution
passed. This evidence does not close struct JSON conversion, clone/merge,
closure/comptime, or wider lifecycle combinations.

## Batch 511 evidence: generic any object/array JSON round-trip

The cross-module generic `any` aggregate round-trip is now covered by
`tests/misc/testNamedTypePatternCrossModuleGenericAnyAggregateJsonContract.vj`
and the native pipeline registration. Object and array payloads, nested fields,
and array `null` elements survived JSON conversion on VM and native paths.
This evidence does not close struct-level conversion, clone/merge,
closure/comptime, or wider lifecycle combinations.

## Batch 512 evidence: generic any clone/merge ownership

The cross-module generic `any` clone/merge ownership contract is covered by
`tests/misc/testNamedTypePatternCrossModuleGenericAnyCloneMergeContract.vj` and
the native pipeline registration. Deep clone isolation, immutable merge inputs,
and independent merged-result mutation passed on VM and native paths. Struct
conversion, closure/comptime, and wider lifecycle remain evidence open.

## Batch 513 evidence: generic any captured-closure transport

The cross-module generic `any` captured-closure transport contract is covered by
`tests/misc/testNamedTypePatternCrossModuleGenericAnyClosureContract.vj` and
the native pipeline registration. The importing side dynamically invoked the
closure with its captured value intact on VM and native paths. Callable
serialization, reclamation, comptime transport, and wider lifecycle evidence
remain open.

## Batch 514 evidence: generic any closure rejection contract

The generic `any` captured-closure boundary now explicitly rejects JSON
serialization with an empty string and cloning with `null`, while preserving
the original callable. VM and native product verification passed. Closure
reclamation, comptime transport, and wider lifecycle evidence remain open.

## Batch 515 evidence: comptime generic any closure materialization

The comptime evaluator now preserves struct identity in `ComptimeValue` and
materializes retained structs as struct literals. The new
`testComptimeImportedGenericAnyClosureContract.vj` fixture verifies that a
captured closure produced by an imported generic function remains callable
after comptime evaluation and generic `any` field extraction. VM and native
product verification passed. Closure reclamation, broader struct JSON
conversion, and wider lifecycle evidence remain open.

## Batch 516 evidence: typed struct JSON conversion through generic any

The VM JSON conversion owner now recursively serializes typed `VjObject`
values ​​using their declared field names. The new
`testNamedTypePatternCrossModuleGenericAnyStructJsonContract.vj` fixture
verifies stringify/parse of a typed struct stored in an imported generic `any`
field, including object shape and scalar field reads. VM and native product
verification passed. Closure reclamation, broader aggregate ownership, and
wider lifecycle evidence remains open.

## Batch 517 evidence: native closure env/shared-cell explicit reclamation

The native closure runtime now exposes retain/release ownership for closure
environments and tracks shared capture-cell ownership through the final
environment release. `test_native_runtime_strings.cpp` verifies the lifecycle
directly with `11/11` passing; the existing cross-module generic `any` closure
fixture still passes on VM and native product paths. Automatic GC integration,
escape analysis, and broader lifecycle evidence remain open.

## Batch 518 evidence: discarded native closure reclamation

Native closure lowering now emits `vj_closure_release` for a closure pack whose
result has no owner. The new
`testNativeDiscardedClosureContract.vj` fixture passes on VM and native product
paths after `zig build`; returned, stored, argument, and dynamic/`any` closure
flows remain outside this non-escaping rule. General escape analysis,
automatic VM/native GC integration, and broader lifecycle evidence open remain.

## Batch 519 evidence: immediate native closure call reclamation

Native closure lowering now emits `vj_closure_release` after an indirect call
when the packed closure register has exactly one use and that use is the call.
The extended `testNativeDiscardedClosureContract.vj` fixture passes on VM and
native product paths after `zig build`; escaped closure flows remain outside
this rule. General escape analysis, automatic VM/native GC integration, and
broader lifecycle evidence remain open.

## Batch 520 evidence: local alloca-backed closure reclamation

Native lowering follows a packed closure through one stack-local store and load
when that loaded value has exactly one indirect-call use, then emits
`vj_closure_release` after the call. The extended
`testNativeDiscardedClosureContract.vj` fixture passes on VM and native product
paths after `zig build`; additional escaped uses remain outside this rule.
General escape analysis, automatic VM/native GC integration, and broader
lifecycle evidence remains open.

## Batch 521 evidence: returned immediate-call closure reclamation

Native lowering now releases a callable/pointer result produced by another
`IR_CALL` when its only use is an indirect call. The extended
`testNativeDiscardedClosureContract.vj` fixture covers a captured closure
returned from a function and invoked once by its caller; bound, stored,
aggregate, argument, and dynamic/`any` returned closures remain outside this
rule.

## Batch 522 evidence: discarded returned closure reclamation

Native lowering materializes a callable result from a function call when the
caller discards it, then emits `vj_closure_release` after that call. The
extended `testNativeDiscardedClosureContract.vj` fixture covers a discarded
captured closure returned from a function; bound, stored, aggregate, argument,
and dynamic/`any` returned closures remain outside this rule.

## Batch 523 evidence: dead-local closure reclamation

Native lowering releases a callable result after its only use is a store into a
direct stack-local alloca with no later slot use. The extended
`testNativeDiscardedClosureContract.vj` fixture covers a captured closure bound
to a dead local; slot reads, escapes, and broader ownership flows remain
outside this rule.

## Batch 524 evidence: non-escaping callable-parameter reclamation

Native lowering releases a callable argument after a direct call only when the
callee parameter has one local store, one load, and one indirect-call use, and
the caller argument has no other use. The extended
`testNativeDiscardedClosureContract.vj` fixture covers a call-only helper;
forwarding and storing parameter paths remain outside this rule.
## Batch 525 synchronization: callable forwarding boundary (2026-07-13)

The native callable lifecycle scan now includes one bounded recursive forwarding
case. A parameter is eligible only when its sole use reaches a final indirect
call directly or through a known helper whose matching parameter satisfies the
same proof. Reclamation is restricted to callable-producing `IR_CALL` owners,
so forwarding does not consume borrowed parameters. The VM/native contract
fixture passed all focused checks. Remaining GAP-033 lifecycle and ownership
surfaces are still audit-required.

## Batch 526 synchronization: escaped callable parameter (2026-07-13)

The callable lifecycle scan now has a positive escape regression: a helper
returns its callable parameter and the caller invokes it afterward. The
call-only summary rejects the return path and leaves ownership with the
caller. VM/native verification passed. Broader escape analysis and dynamic or
aggregate ownership remains audit-required.

## Batch 527 synchronization: indirect call plus return escape (2026-07-13)

The callable lifecycle scan now covers a parameter used as an indirect call
target and returned from the same helper. The conservative summary rejects the
mixed use, preserving caller ownership. VM/native verification passed; unknown
external callee and aggregate/dynamic ownership remain audit-required.

## Batch 528 synchronization: local alias indirect callable (2026-07-13)

The callable lifecycle scan now covers a parameter copied to a local alias and
used as an indirect call target. The conservative path preserves ownership and
passes VM/native execution. Alias-aware release, unknown external callees, and
aggregate/dynamic ownership remains audit-required.

## Batch 529 synchronization: bounded local-alloca alias summary (2026-07-13)

The native lifecycle implementation now summarizes one direct local alloca
alias before a terminal indirect callable call. It rejects extra uses,
non-alloca propagation, escape, unknown callee forwarding, and excessive
recursion. VM/native verification passed; broader ownership remains
audit-required.

## Batch 530 synchronization: multi-hop local alias (2026-07-13)

The callable lifecycle scan now exercises two direct local alloca alias hops
before indirect invocation. The bounded recursive summary passes VM/native
execution. Non-alloca alias graphs, unknown external callees, and broader
ownership remains audit-required.

## Batch 531 synchronization: cross-module aggregate callable linkage (2026-07-13)

The native module boundary now distinguishes the actual prebuilt stdlib bundle
from other std modules. `std.fnTestLib` is compiled into the application
instead of emitted as an unresolved external. The cross-module aggregate
callable fixture passes VM/native verification; broader ownership remains
audit-required.

## Batch 532 synchronization: cross-module Route aggregate (2026-07-13)

The native contract now includes an imported Route aggregate containing a
callable handler and dispatches it across module boundaries. VM and native
execution passed. Broader aggregate ownership, external callee handling, and
automatic lifecycle remains audit-required.

## Batch 533 synchronization: prebuilt external callable callee (2026-07-13)

The prebuilt bundle classification now matches the object-backed std module
set, avoid duplicate symbols when external Express functions receive
callables. The canonical route-builder fixture uses `mut` for incremented
state and passes VM/native execution. Broader external escape and lifecycle
ownership remains audit-required.

## Batch 534 synchronization: captured closure through external callee (2026-07-13)

The external callable scan now includes a captured local handler passed to
prebuilt `routeGet`, stored in a returned route aggregate, and invoked through
dispatch. VM/native execution passed. Broader external escape and aggregate
lifecycle ownership remains audit-required.

## Batch 535 synchronization: typed aggregate closure lifecycle (2026-07-13)

The native typed-object field path now retains closure values ​​on write,
releases replaced fields, and releases retained fields during object cleanup.
The runtime lifecycle test passes 12/12, and the captured external Route
fixture passes VM/native execution. Dynamic/JSON and general GC ownership
remain audit-required.

## Batch 536 synchronization: typed aggregate closure field read ownership (2026-07-13)

Indexed typed-object reads now retain registered raw closure environments. The
native release pass only reclaims an `IR_TYPE_PTR` field-read value when its
sole use is the current indirect call, excluding tagged function values ​​from
environment reclamation. Runtime verification passed 13/13, and the focused
cross-module function-field and Route/handler aggregate fixtures passed in VM
and native modes. The larger route-builder native callable ABI path remains
open and is not counted as this batch's evidence; `any`/JSON and nested
aggregate ownership remains audit-required.

## Batch 537 synchronization: named dynamic-object closure field read ownership (2026-07-13)

Named dynamic-object field reads now retain registered raw closure environments;
the dynamic-object branch of JSON object lookup inherits this ownership through
the named-read helper. Native runtime verification passed 14/14, and the
focused cross-module Route/handler aggregate fixture passed in VM/native modes.
True JSON-tree clone/serialization ownership, nested aggregate graphs, and
general lifecycle remains audit-required.

## Batch 538 synchronization: JSON wrapper dynamic-sidecar closure lifecycle (2026-07-13)

JSON wrapper dynamic-sidecar values ​​now retain on insertion and named read,
release on replacement, and release during boxed-object cleanup. Callable
values ​​remain explicitly non-serializable, so clone/stringify conversion does
not reconstruct a closure. Native runtime verification passed 15/15, and the
focused cross-module Route/handler aggregate fixture passed in VM/native modes.
True JSON-tree clone/serialization ownership, nested aggregate graphs, and
general lifecycle remains audit-required.

### Batch 539 current GAP-033 boundary (2026-07-13)

JSON wrapper conversion now has an explicit serializability boundary: the true
JSON tree is cloned and serializable dynamic sidecar values ​​are recursively
folded into object members for clone/merge. Recursive wrapper graphs and
array-shaped sidecars are rejected. Callable sidecars rejected remain as
non-serializable. Verification passed with `zig build test-native-runtime-strings`
(`16 total, 16 passed, 0 failed`).

### Batch 540 current GAP-033 boundary (2026-07-13)

Nested aggregate ownership is now explicit for JSON sidecar entries. The
runtime preserves registered dynamic-object handles during `any` normalization,
records recursively reachable closure owners at sidecar insertion/replacement,
and releases that immutable ownership snapshot during replacement/cleanup.
Cyclic containers are guarded. Verification passed with
`zig build test-native-runtime-strings` (`17/17`) and `zig build`.

### Batch 541 synchronization note (2026-07-13)

The route-builder native callable capture-slot defect is now fixed at the LLVM lowering boundary. The previous lowering allocated one `i64` for a multi-capture closure and emitted GEP stores that overwrote neighboring locals. `src/codegen/llvm_backend.cpp` now materializes the actual array pointee and leading-zero GEP index, while `src/codegen/lambda_opt.cpp` no longer classifies an alloca-loaded initial capture as an owned cell. The focused route-builder fixture, native runtime string suite (`17/17`), and grammar contract checker all passed. This supporting document remains subordinate to `docs/plan/vj-language-grammar-contract-audit.md` for status.

### Batch 542 synchronization note (2026-07-13)

Discarded callable-result reclamation now uses the call expression's static function return type instead of requiring a direct `IR_VALUE_FUNCTION` callee. This closes the indirect factory-result ownership slice for unknown/external function-valued calls. The new `discardIndirectReturned` regression passed in VM and native execution; the native runtime suite passed `17/17`; the grammar contract checker passed; and `zig build` succeeded with existing LLVM stack-frame warnings. Status remains subordinate to the total audit.

### Batch 543 synchronization note (2026-07-13)

Native dynamic-object fields now retain recursive closure ownership snapshots rather than only retaining a direct closure pointer. This covers nested JSON wrappers and aggregate values, releases snapshots on field replacement, and releases final ownership during dynamic-object cleanup. The new nested dynamic-object/JSON lifecycle regression passed; native runtime verification is `18/18`; VM/native product execution and the grammar contract checker passed; and `zig build` succeeded with existing LLVM stack-frame warnings. Status remains subordinate to the total audit.

### Batch 544 synchronization note (2026-07-13)

Legacy native dynamic arrays now retain recursive closure ownership per element. Insertion, replacement, slicing, popping, reversing, and runtime cleanup keep the ownership snapshot aligned with the stored value. The nested dynamic-array/JSON lifecycle regression passed; native runtime verification is `19/19`; `zig build` and the grammar contract checker passed. This supporting document remains subordinate to the total audit.

## Batch 545 implementation reconciliation (2026-07-13)

- Runtime ownership behavior is now aligned for boxed VjArray nested dynamic values.
- The implementation retains recursive closure snapshots per boxed array element and releases them on replacement, pop, and cleanup.
- JSON wrapper sidecars are removed after successful migration to a JSON-convertible field value.
- Evidence: test_native_runtime_boxed_array_nested_json_lifecycle, native runtime 20/20, zig build, and grammar contract checker pass.
- No authoritative VJLANG-GRAMMAR checkbox was changed.

## Batch 546 documentation reconciliation (2026-07-13)

- The external-callee callable escape contract now has a post-helper-return VM/native regression.
- The route aggregate remains callable after its creating helper returns; this is evidence for the current conservative unknown-callee ownership boundary.
- The generated syntax inventory was refreshed and the grammar contract checker passed.
- No authoritative VJLANG-GRAMMAR status changed.

## Batch 547 implementation reconciliation (2026-07-13)

- The shared native array slice path now preserves boxed VjArray representation and recursive element ownership.
- The lifecycle regression confirms the slice remains the owning aggregate after source replacement.
- Native runtime, project build, inventory generation, and grammar contract verification passed.
- No authoritative VJLANG-GRAMMAR checkbox changed.

## Batch 548 implementation reconciliation (2026-07-13)

- Boxed VjArray reverse and sort now preserve element-to-ownership association.
- Numeric ordering and nested closure lifecycle regressions pass.
- Native runtime, project build, inventory generation, and grammar contract verification passed.
- No authoritative VJLANG-GRAMMAR checkbox changed.

## Batch 549 implementation reconciliation (2026-07-13)

- Boxed array contains now uses structural JSON equality for JSON wrapper values, matching the legacy path.
- Equal and different JSON object regressions pass.
- Native runtime, project build, inventory generation, and grammar contract verification passed.
- No authoritative VJLANG-GRAMMAR checkbox changed.

## Batch 550 implementation reconciliation (2026-07-13)

- Boxed array membership now delegates to the shared recursive value-equality
owner, closing nested-array equality parity with the legacy representation.
- Positive and negative nested-array membership regressions pass.
- Native runtime `23/23`, project build, inventory regeneration, and grammar
contract verification passed.
- No authoritative `VJLANG-GRAMMAR-*` status changed.

## Batch 551 implementation reconciliation (2026-07-13)

- Legacy dynamic-array membership now uses `native_value_equals_bits`, preserving
raw nested-array handle identity long enough for recursive comparison.
- Boxed and legacy nested-array positive/negative regressions pass.
- Native runtime `24/24`, project build, inventory regeneration, and grammar
contract verification passed.
- No authoritative `VJLANG-GRAMMAR-*` status changed.

## Batch 552 implementation reconciliation (2026-07-13)

- Boxed array membership now recognizes embedded raw legacy array handles before
recursive comparison.
- Positive and negative cross-representation nested-array regressions pass.
- Native runtime `25/25`, project build, inventory regeneration, and grammar
contract verification passed.
- No authoritative `VJLANG-GRAMMAR-*` status changed.

## Batch 553 implementation reconciliation (2026-07-13)

- Recursive equality aggregate now tracks active value pairs, preventing cyclic
boxed or legacy arrays from overflowing the call stack.
- Same-shape and different-shape cyclic regressions pass for both representations.
- Native runtime `26/26`, project build, inventory regeneration, and grammar
contract verification passed.
- No authoritative `VJLANG-GRAMMAR-*` status changed.

## Batch 554 implementation reconciliation (2026-07-13)

- Raw dynamic-object handles now have structural equality through type identity,
field-name matching, and recursive field comparison.
- Legacy and boxed array membership regressions cover equal and different dynamic
  objects.
- Native runtime `27/27`, project build, inventory regeneration, and grammar
contract verification passed.
- No authoritative `VJLANG-GRAMMAR-*` status changed.


## Batch 555 implementation reconciliation (2026-07-13)

- Cyclic dynamic-object equality is covered through public `vj_array_contains`,
including an isomorphic positive case and a different field-name negative case.
- Native runtime `28/28` passed.
- No authoritative `VJLANG-GRAMMAR-*` status changed; this remains GAP-033
supporting evidence.


## Batch 556 implementation reconciliation (2026-07-13)

- Dynamic-object structural equality now uses a one-to-one right-field match,
preventing duplicate-name aliasing while preserving named-field order independence.
- Native runtime `29/29`, project build, inventory regeneration, and grammar
contract verification passed.
- No authoritative `VJLANG-GRAMMAR-*` status changed.


## Batch 557 implementation reconciliation (2026-07-13)

- Interface-typed receiver calls now fail at the owning IR boundary with an
explicit unsupported-dispatch diagnostic instead of a struct-field lookup error.
- The permanent negative fixture rejects with exit code `1`; project build and
grammar contract verification passed.
- The actual interface value/vtable lowering remains open and no
`VJLANG-GRAMMAR-*` status changed.


## Batch 558 implementation reconciliation (2026-07-13)

- Cross-module interface receiver calls now preserve the same explicit
unsupported-dispatch diagnostic as local calls.
- The imported negative fixture rejects with exit code `1`; project build,
inventory regeneration, and grammar contract verification passed.
- Positive interface value/vtable lowering remains open; no authoritative
`VJLANG-GRAMMAR-*` status changed.
## Batch 559 evidence (2026-07-13)

- The unsupported interface-dispatch contract is now explicit at both available owners: semantic rejection for local interface receivers and IR rejection for the current cross-module path.
- The local negative fixture produces only `Interface method dispatch is not implemented: speak`; the cross-module fixture produces the same diagnostic from IR generation.
- Positive interface value/vtable construction and backend dispatch remain implementation gaps; imported interface type publication is verified and must not be reported as missing.
- Verification passed: `zig build`, both negative fixtures, syntax inventory generation, and grammar contract checks.

## Batch 560 evidence correction (2026-07-13)

- Imported `Speaker` resolves to a real interface type in the owner semantic table, and the imported `callSpeaker` function retains the `(Speaker) -> string` signature.
- The remaining documentation gap is positive interface dispatching lowering, not type publication.

## Batch 561 evidence (2026-07-13)

- The IR contract now treats `IR_CALL_INTERFACE` as a side-effecting call and cleans up its call arguments with other call instructions.
- Focused verification passed with `zig build test-ir`.
- No documentation claim is made that positive interface dispatch is implemented.

## Batch 562 evidence (2026-07-13)

- The interface-call IR payload is now explicit and inspectable: receiver, method index, and arguments are separate from ordinary function calls.
- Focused IR verification passed.
- Positive interface representation and backend lowering remain undocumented implementation gaps.

## Batch 563 evidence (2026-07-13)

- The runtime now exposes an explicit interface wrapper construction and value-identification contract, including GC tracing of referenced data and callable entries.
- Focused VM wrapper verification passed (`176/176`).
- Compiler-side conversion and dispatch lowering are still not documented as implemented.

## Batch 564 evidence (2026-07-13)

- The runtime contract now specifies checked interface method lookup by interface id and method index.
- Focused VM wrapper verification passed (`179/179`).
- This remains lookup infrastructure only; compiler and backend invocation are not marked implemented.

## Batch 565 evidence (2026-07-13)

- Runtime vtable allocation, checked entry initialization, and storage cleanup
now have one explicit owner; callable lifetime remains with the VM heap.
- The C++20 migration document was corrected so its historical migration
`BC_CALL_INTERFACE` checkbox no longer claims production dispatch.
- Verification passed: `zig build` and `zig build test-cpp20-vm` (`182/182`).
- Compiler conversion and backend invocation remain implementation gaps.

## Batch 566 evidence (2026-07-13)

- VM/native `BC_CALL_INTERFACE` dispatch is executable and tested: it validates
the interface/method pair, injects concrete `self`, and reuses callable
invocation for native/closure/function entries.
- `zig build test-vm` passed (`45/45`); full build, C++20 VM wrapper, and
grammar contract verification passed.
- Compiler emission and impl-vtable construction remain open.

## Batch 567 evidence (2026-07-13)

- Interface-call IR now preserves explicit interface identity, and bytecode
  lowering emits the complete checked dispatch payload.
- `zig build test-ir`, `zig build test-bytecode` (`42/42`), full build, and
grammar contract verification passed.
- Semantic conversion and impl-vtable construction remain unimplemented.

## Batch 568 evidence (2026-07-13)

- Rebuilt the documentation-example inventory with
`scripts/checks/language/check_vj_doc_examples.py --write` after the stale-inventory check
failed.
- The follow-up checker passed with 684 fenced blocks, 668 executable
candidates, and 16 explicit pseudocode blocks.
- This closes the current documentation-inventory gate only; GAP-033 and
GAP-034 remain open auxiliary scopes.

## Batch 569 synchronization note (2026-07-13)

- Documentation/implementation reconciliation follow-up reached the interface-call pipeline: semantic signatures and IR emission are now present.
- Native product-path verification remains blocked by the missing LLVM lowering for `IR_CALL_INTERFACE` (opcode 29); no grammar-contract task is marked complete from this partial result.
- The total audit remains the only status authority.

## Batch 570 synchronization note (2026-07-13)

- The native implementation surface now has an explicit owner for `IR_CALL_INTERFACE` lowering and the corresponding runtime dispatch entry.
- The product-path fixture compiles successfully; this does not claim interface construction or impl-vtable generation.
- Mainline grammar status remains unchanged and the total audit remains authoritative.

## Batch 571 synchronization - interface value construction

The scan records the concrete-struct-to-interface conversion slice as implemented through `IR_INTERFACE_WRAP`, with method references resolved from semantic symbol link names and backend support in bytecode/VM/LLVM native lowering. `tests/bugs/testInterfaceNativeCallLowering.vj` passes in the VM and native lowering/build completes. The generated native executable does not enter the VJ `main` function, consistent with the existing native entry behavior, so this scan does not claim native runtime execution or close the broader `VJLANG-GAP-033` boundary. This document remains subordinate to `docs/plan/vj-language-grammar-contract-audit.md`.

## Batch 572 synchronization - native interface return ABI correction

The previous native-entry interpretation from Batch 571 is corrected. The generated executable did enter VJ `main`; the actual defect was static interface-return ABI values being decoded as boxed `any` values. LLVM now uses static ABI decoding for `IR_CALL_INTERFACE`, and the permanent interface regression prints `native` in VM and native execution. `zig build`, `zig build test-ir`, `zig build test-bytecode` (`42/42`), and the grammar contract checker passed. This closes only the exercised struct-to-interface/string-return slice; the broader GAP-033 composition and lifecycle matrix remains open. This document remains subordinate to the total audit.

## Batch 573 synchronization - interface static return-shape parity

The positive interface regression now covers static string, integer, boolean, and floating-point returns through the same struct-to-interface wrapper. VM and native executable output both match `native`, `7`, `true`, `1.5`; IR, bytecode, and grammar gates pass. This remains a bounded GAP-033 ABI slice rather than a closure of generic/union/nullable/`any`, imported ownership, lifecycle, argument, or aggregate/escape composition.

## Batch 574 synchronization - interface non-zero argument transport

The interface regression now also passes explicit string, integer, boolean, and floating-point arguments through the VM and native dispatch owners. Both product paths match `native`, `prefix`, `7`, `12`, `true`, `false`, `1.5`, `2.5`; IR, bytecode (`42/42`), and grammar contract verification pass. This is bounded evidence for primitive argument transport only; the GAP-033 composition, imported ownership, wrapper lifecycle, and aggregate/escape boundaries remain open. This document remains subordinate to `docs/plan/vj-language-grammar-contract-audit.md`.

## Batch 575 synchronization - generic nullable union any native matrix

The existing nested-generic, nullable/union/`any`, and cross-module aggregate fixtures now have matching VM and native product-path evidence. Three VM runs passed, and three native builds plus generated executable runs exited successfully. This remains bounded evidence rather than closure of the broader GAP-033 inference, narrowing, ownership, lifecycle, and escape matrix. This document remains subordinate to `docs/plan/vj-language-grammar-contract-audit.md`.

## Batch 576 synchronization - cross-module nested generic function value

The cross-module function-value fixture now has matching VM and native evidence for `CallbackBox<fn(Inner<int>) -> Inner<int>>`. The stored callable accepted and returned the instantiated generic struct, and the native executable exited successfully. This remains bounded evidence rather than closure of the wider GAP-033 operator/closure, inference, narrowing, ownership, lifecycle, and escape matrix. This document remains subordinate to `docs/plan/vj-language-grammar-contract-audit.md`.

## Batch 577 synchronization - canonical generic closure and inference matrix

Five canonical generic fixtures now have matching VM/native evidence for union/`any` round trips, explicit generic calls inside closures, multi-arity and heterogeneous closures, and compound struct-literal inference. All builds and executable runs succeeded. This remains bounded evidence rather than closure of the wider GAP-033 substitution, operator, narrowing, ownership, lifecycle, and escape matrix. This document remains subordinate to `docs/plan/vj-language-grammar-contract-audit.md`.

## Batch 578 synchronization - generic union nullable any narrowing matrix

Five canonical fixtures now have matching VM/native evidence for generic `any` mutation and JSON narrowing, nullable unions, cross-module unions, and nested union payload narrowing. All builds and executable runs succeeded. This remains bounded evidence rather than closure of the wider GAP-033 substitution, generic operator, broader `any`, ownership, lifecycle, and escape matrix. This document remains subordinate to `docs/plan/vj-language-grammar-contract-audit.md`.

## Batch 579 synchronization - generic equality constraint ownership

The semantic equality owner now permits unresolved generic variables during function-body checking and leaves concrete constraint validation to generic instantiation. The new int/union/`any` equality regression passes VM and native paths, IR/bytecode gates, and grammar contract verification. This is a bounded `Equatable` slice, not closure of the broader GAP-033 operator, inference, ownership, lifecycle, or escape matrix. This document remains subordinate to `docs/plan/vj-language-grammar-contract-audit.md`.

## Batch 580 synchronization - generic comparable operator ownership

The semantic comparison owner now permits unresolved generic variables during constrained function-body checking and retains concrete `Comparable` validation at instantiation. The new int/float `<` regression passes VM and native paths, IR/bytecode gates, and grammar contract verification. This is a bounded `Comparable` slice, not closure of the broader GAP-033 arithmetic/operator, inference, ownership, lifecycle, or escape matrix. This document remains subordinate to `docs/plan/vj-language-grammar-contract-audit.md`.

## Batch 580 synchronization - generic comparable operator ownership

The semantic comparison owner now permits unresolved generic variables during constrained function-body checking and retains concrete `Comparable` validation at instantiation. The new int/float `<` regression passes VM and native paths, IR/bytecode gates, and grammar contract verification. This is a bounded `Comparable` slice, not closure of the broader GAP-033 arithmetic/operator, inference, ownership, lifecycle, or escape matrix. This document remains subordinate to `docs/plan/vj-language-grammar-contract-audit.md`.

## Batch 581 synchronization - generic constrained member dispatch remains open

The constrained generic member probe did not verify: semantic lookup reached the body, but IR/runtime dispatch failed with `Can only call functions and closures`. The incomplete probe was removed and no documentation claim was promoted to complete. This supporting document remains subordinate to the total audit.

## Batch 582 synchronization - constrained generic interface member dispatch

The implementation now has verified VM/native evidence for a custom interface constraint used by a generic member call. The call boundary emits an interface wrapper and the generic body emits interface dispatch. This is bounded evidence only; built-in `Hashable`, union/nullable/`any`, imported ownership, substitution, lifecycle, and aggregate escape cases remain open. This document remains subordinate to the total audit.

## Batch 583 synchronization - union interface constraint member dispatch

The generic member surface now has verified VM/native evidence for a shared method across two interface constraints. Union candidate lookup and interface-owner selection are implemented without a dynamic fallback. Nullable/`any`, imported implementations, signature disagreement, substitution, lifecycle, and aggregate escape cases remain open. This document remains subordinate to the total audit.

## Batch 584 synchronization - nullable narrowing before constrained member dispatch

A nullable local derived from a constrained generic value now has matching VM/native evidence for non-null member dispatch. The evidence does not cover nullable parameter transport, null interface wrappers, `any`, imported implementations, substitution, lifecycle, or aggregate escape. This document remains subordinate to the total audit.
### Batch 585 sync: verification evidence

- The nullable generic parameter contract is now verified end to end: semantic constraint ownership, explicit nullable type arguments, interface ABI wrapping, VM dispatch, and native dispatch.
- Evidence: `tests/misc/testGenericHashableMemberCompositionContract.vj`; VM and native exit code 0; IR tests passed; bytecode tests passed 42/42; grammar-contract inventory passed.
- This supporting scan records evidence only. Task status remains authoritative in `docs/plan/vj-language-grammar-contract-audit.md`; the next auxiliary task is `VJLANG-GAP-033`.
## Batch 586 sync: constrained generic interface argument evidence

- The documentation/evidence scan now records a positive non-zero interface-method argument regression in the constrained generic nullable composition fixture.
- VM/native execution, IR, bytecode, project build, and grammar-contract verification passed.
- This is supporting evidence only: `VJLANG-GAP-033` remains open and its status is governed solely by `docs/plan/vj-language-grammar-contract-audit.md`.
## Batch 587 sync: VM interface-wrapper lifecycle evidence

- The scan now records explicit VM ownership for interface vtables: `vj_interface_new` transfers ownership and interface-object reclamation destroys the vtable.
- VM `45/45`, C++20 VM `182/182`, project build, constrained generic interface VM/native execution, and grammar-contract verification passed.
- This supporting evidence does not close `VJLANG-GAP-033`; native wrapper lifetime and broader ownership/lifecycle boundaries remain subject to the authoritative audit.
## Batch 588 sync: native interface-wrapper lifecycle evidence

- Native interface wrappers now have an explicit runtime registry and closure-method ownership contract, with cleanup and live-count evidence.
- The focused native runtime suite passed 30/30, and VM/C++20 VM, project build, generic interface VM/native, and grammar-contract gates passed.
- This supporting scan records evidence only; GAP-033 remains open for native concrete-data ownership and broader aggregate/lifecycle composition.
## Batch 589 sync: native interface concrete aggregate ownership

- Native interface wrappers now retain recursively reachable closure ownership from their concrete aggregate receiver data and release it with the wrapper.
- The focused native runtime, VM/C++20 VM, project build, generic interface product path, and grammar-contract gates passed.
- This supporting scan records a narrow lifecycle slice only; GAP-033 remains open for allocation lifetime and broader aggregate escape coverage.
## Batch 590 - Documentation synchronization (2026-07-14)

- The implementation evidence now includes an explicit native interface-wrapper release API and zero-use lowering for discarded `IR_INTERFACE_WRAP` results.
- This is recorded as partial progress only. `VJLANG-GAP-033` remains open because the zero-use proof does not cover wrappers passed to callees or other escaping ownership paths.
- Verified evidence: native runtime `30/30`, VM `45/45`, C++20 VM `182/182`, `zig build`, grammar contract inventory/checker green, and the generic interface-composition fixture passed in VM and native modes.
## Batch 591 - Documentation synchronization (2026-07-14)

- The native ownership evidence now covers a direct call-only interface parameter, not only explicit runtime release and zero-use wrapper cleanup.
- The implementation distinguishes interface-wrapper pointers from callable pointers and recognizes `IR_CALL_INTERFACE.receiver` during escape analysis.
- Supporting evidence only: `VJLANG-GAP-033` remains open for return/storage/unknown-callee escapes and broader aggregate lifetime. Focused VM/native, runtime, VM, C++20 VM, and grammar gates passed; the full native pipeline still stops at the pre-existing JSON object-keys stack-frame failure.
## Batch 592 - Documentation synchronization (2026-07-14)

- The scan now records typed local concrete-to-interface conversion as an IR-backed path, not merely a semantic acceptance rule.
- `let speaker: Speaker = dog` is covered through VM and native execution, including subsequent interface dispatch and call-only cleanup.
- Supporting evidence only: `VJLANG-GAP-033` remains open for aggregate fields, returns, imported boundaries, and broader escape/lifecycle composition. Existing interface return-shape and grammar gates remain green.
## Batch 593 - Documentation synchronization (2026-07-14)

- The supporting scan now interface records conversion in struct literal fields and nested interface dispatch as executable IR paths.
- The canonical regression covers `SpeakerBox { speaker: dog }` followed by `box.speaker.speak()` in both VM and native execution.
- Supporting evidence only: `VJLANG-GAP-033` remains open for interface-valued returns, imported/module fields, composed types, and escape/lifecycle ownership.

## Batch 594 - Documentation synchronization (2026-07-14)

- The scan now records a verified interface-valued function return path: a concrete `CounterBox` is wrapped as `Counter` at `makeCounter()`'s declared return boundary and dispatched after the call.
- The native failure was traced to semantic `any` result refinement overwriting a concrete IR ABI result; the root fix preserves concrete IR types and does not add a runtime fallback.
- VM/native fixture execution, native interface ABI regression, IR, bytecode `42/42`, and grammar-contract verification passed.
- This supporting scan records evidence only; `VJLANG-GAP-033` remains open for imported/module returns, dynamic compositions, and complete ownership/escape lifecycle semantics.

## Batch 595 - Documentation synchronization (2026-07-14)

- The scan records now positive local and cross-module interface dispatch contracts; stale `Unsupported` fixture names and comments were removed from the active test surface.
- The implementation fixes two IR ownership/type boundaries: interface-declared local storage remains pointer-shaped, and an existing interface pointer is not wrapped again when passed to an interface parameter.
- VM/native fixture execution, project build, IR, bytecode `42/42`, and grammar-contract checks passed. The native pipeline target compiled the new registration but remains blocked by the known JSON object-keys stack-frame failure before that test runs.
- This supporting scan records evidence only; `VJLANG-GAP-033` remains open for imported returns, broader composed types, and complete ownership/escape lifecycle semantics.

## Batch 596 - Documentation synchronization (2026-07-14)

- The scan now records an imported interface-valued return: `makeSpeaker()` returns `Speaker`, and the importing module dispatches `returnedSpeaker.speak()` successfully.
- The native ABI defect was traced to stale `any` call inference; interface method return recovery now owns the concrete return type instead of allowing placeholder inference to overwrite it.
- Cross-module/local VM-native execution, project build, IR, bytecode `42/42`, and grammar-contract verification passed.
- This supporting scan records evidence only; `VJLANG-GAP-033` remains open for broader dynamic composition and ownership/escape lifecycle semantics.

## Batch 597 - Documentation synchronization (2026-07-14)

- The scan now records an interface value round-trip through `any`: a `Counter` wrapper is boxed, recovered as an explicitly typed `Counter`, and dispatched successfully.
- The native defect was traced to member-call lowering losing the declared interface owner after dynamic type inference. The root fix restores explicit declaration precedence before interface dispatch selection.
- The permanent VM/native contract fixture passes, and the native pipeline registration is in place. This supporting scan records evidence only; `VJLANG-GAP-033` remains open for broader dynamic ownership, escape, and lifecycle matrices.

## Batch 598 - Documentation synchronization (2026-07-14)

- The scan now records nested interface-field transport through `any`: `Holder.counter` retains its interface identity after aggregate boxing and explicit `Holder` recovery.
- The native defect was traced to placeholder `any` inference taking precedence over an identifier's explicit declaration. Semantic recovery now follows the declared aggregate type and preserves nested interface dispatch.
- The permanent VM/native contract fixture passes and the native pipeline registration is in place. This supporting scan records evidence only; `VJLANG-GAP-033` remains open for broader nested dynamic ownership and lifecycle matrices.

## Batch 599 - Documentation synchronization (2026-07-14)

- The scan now records nullable interface transport through `any`, including both non-null method dispatch and null preservation.
- The native failure was traced to nullable interface type-id identity drift. IR lowering now resolves the nullable copy back to the compiler-owned base interface before dispatch.
- The permanent VM/native contract fixture passes and the native pipeline registration is in place. This supporting scan records evidence only; `VJLANG-GAP-033` remains open for broader nullable/dynamic ownership and lifecycle matrices.

### Batch 600 reconciliation documentation

- The implementation and documentation scan now include a named contract for interface values ​​embedded in unions and transported through `any`.
- The native pipeline registration is synchronized with the formal fixture.
- Verification passed across build, VM, native execution, and the grammar contract checker.
- No grammar-contract authority checkbox changed; the remaining gap is still the wider `VJLANG-GAP-033` composition matrix.

### Batch 601 reconciliation documentation

- Added documentation evidence for imported nullable interface values ​​crossing the `any` boundary.
- The scan now records both non-null interface dispatch and null preservation across the imported module boundary.
- VM/native execution and grammar contract verification passed.
- Supporting evidence remains subordinate to the total audit; no grammar-contract authority checkbox changed.

### Batch 602 reconciliation documentation

- The implementation scan now records generic interface ownership as preserved through generic struct instantiation and canonicalized at IR interface boundaries.
- The applied-type local declaration gap is covered by `tests/misc/testGenericInterfaceInstantiationContract.vj` on VM and native paths.
- Verification passed across build, VM, native execution, existing interface-any regression, and the grammar contract checker.
- Supporting evidence remains subordinate to the total audit; no grammar-contract authority checkbox changed.
- Generic interface values ​​embedded in unions or recovered from `any` remain explicitly open and are not claimed by this batch.
## Batch 603 evidence synchronization (2026-07-14)

- Recorded the verified generic-interface union/`any` boundary: tagged union locals retain their ABI, interface type patterns use a disjoint runtime identity, applied generic method signatures stay specialized, and native interface wrappers survive dynamic boxing unchanged.
- VM/native fixture execution and `python3 scripts/checks/language/check_vj_language_grammar_contract.py` passed.
- No grammar-contract checkbox changed. The authoritative audit controls all task status; the wider GAP-033 composition and lifecycle matrix remains open.
## Batch 604 evidence synchronization (2026-07-14)

- Recorded the verified fixed-`int` return slice for generic interface values ​​carried through union and `any` boundaries.
- VM/native execution and the grammar contract checker passed.
- The unresolved `T -> T` implementation/interface ABI mismatch remains explicitly open; no grammar-contract checkbox changed.
## Batch 605 evidence sync: generic interface union generic return ABI (2026-07-14)

- The implementation now records whether an interface call uses a generic dynamic return ABI, while preserving the applied interface method result type for semantic and codegen recovery.
- Added formal coverage in `tests/misc/testGenericInterfaceUnionGenericReturnContract.vj` and native pipeline registration.
- `zig build`, VM/native new-fixture verification, Batch 603/604 regressions, and the grammar contract checker all passed.
- Documentation remains subordinate to `vj-language-grammar-contract-audit.md`; no grammar-contract checkbox changed.
## Batch 606 evidence sync: generic interface union generic parameter ABI (2026-07-14)

- Added formal coverage for `[int]` as the generic interface parameter after union construction and `any` round trip.
- VM/native execution and native-pipeline registration provide focused product-path evidence. The full native-pipeline target remains blocked earlier by the pre-existing JSON object-keys failure at `tests/codegen/test_native_pipeline.cpp:413`; no grammar-contract authority checkbox changed.
- The supporting records scan this as one GAP-033 composition slice only; the total audit remains the sole status authority.
## Batch 607 evidence sync: nullable generic interface union parameter ABI (2026-07-14)

- Added formal nullable generic interface coverage for `Transform<int?>` after union construction and `any` round trip.
- Direct VM/native execution passed and the fixture is registered in the native pipeline source; the full pipeline's earlier JSON object-keys blocker remains recorded and no grammar-contract authority checkbox changed.
- This supporting evidence narrows GAP-033 only and does not change the total audit status.
## Batch 608 evidence sync: imported nullable generic interface any round trip (2026-07-14)

- Added formal cross-module evidence for an exported `Transform<T>` returning nullable `Transform<int?>` through `any` recovery and interface dispatch.
- Direct VM/native execution passed and the fixture is registered in the native pipeline source; the earlier full-pipeline JSON object-keys blocker remains recorded.
- This supporting scan does not change the authoritative grammar-contract status.
## Batch 609 evidence sync: imported generic interface union any round trip (2026-07-14)

- Added formal evidence for an imported `Transform<int>` value carried as a union member through `any` recovery and generic interface dispatch.
- Direct VM/native execution passed and the fixture is registered in the native pipeline source; the known earlier full-pipeline blocker remains recorded.
- This supporting scan does not change the authoritative grammar-contract status.
## Batch 610 evidence sync: imported nullable generic interface union any round trip (2026-07-14)

- Added formal evidence for imported nullable generic interface values ​​entering a union and crossing an `any` round trip before dispatch.
- Direct VM/native execution passed and the fixture is registered in the native pipeline source; the known earlier full-pipeline blocker remains recorded.
- This supporting scan does not change the authoritative grammar-contract status.

## 2026-07-14 Cross-module generic interface field investigation

- Status: **incomplete; no task checkbox changed**.
- Authoritative scan result: all 43 `VJLANG-GRAMMAR-*` entries in `vj-language-grammar-contract-audit.md` are complete; no grammar-contract task was selected or closed in this investigation.
- Supporting queue context: `VJLANG-GAP-033` remains unchecked and is not authoritative for grammar-contract status.
- Temporary probe covered an imported generic aggregate field `Holder<int?>.counter: Transform<int?>`, conversion through `any`, and interface dispatch after recovery.
- The first failure was a real duplicate interface wrapping at the aggregate field boundary; the guarded no-double-wrap change remains in `src/ir/ir_builder.cpp`.
- After that change, the probe still fails because the wrapper stores interface identity `324` while the recovered member call requests identity `331`. This is an unresolved cross-module generic interface identity issue, not a passing verification.
- Temporary debug logging was No completion claim, grammar status change, or supporting-task completion was made.
- Required next step: fix the interface identity ownership at the semantic/IR boundary, then rerun focused VM/native verification before recording completion.

## Batch 611: cross-module generic interface field through `any` (2026-07-14)

- Completed one focused auxiliary `VJLANG-GAP-033` composition slice; the parent GAP-033 checkbox remains open.
- Root fixed cause in `src/semantic/type.cpp` and `src/ir/ir_builder.cpp`: generic interface substitution created allocation-local interface IDs and aggregate lowering could wrap an already wrapped interface value a second time. Runtime identity now belongs to the declared interface owner, and struct literal lowering preserves existing interface wrappers.
- Added `tests/misc/importedGenericInterfaceFieldModuleHelper.vj` and `tests/misc/testImportedGenericInterfaceFieldAnyRoundtripContract.vj`. The fixture exercises `Holder<int?>.counter: Transform<int?>` across an import boundary, aggregate boxing to `any`, explicit aggregate recovery, nullable argument transport, and interface dispatch.
- Registered the fixture in `tests/codegen/test_native_pipeline.cpp`.
- Verification passed: `zig build`, VM fixture execution, native fixture build/execution, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- The full native-pipeline target remains subject to the previously recorded JSON object-keys failure at `tests/codegen/test_native_pipeline.cpp:413`; direct evidence for this fixture is green.
- No `VJLANG-GRAMMAR-*` checkbox changed. The total audit remains the sole grammar-contract status authority; GAP-033 ownership, escape, and lifecycle matrices broader remain open.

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

## Batch 614 documentation synchronization (2026-07-14)

- The previous cross-module generic-interface investigation is superseded by the completed Batch 614 slice.
- Current evidence is green for `zig build`, VM/native execution of `testImportedGenericInterfaceFieldAnyRoundtripContract.vj`, and `check_vj_language_grammar_contract.py`.
- The authoritative audit still has all 43 `VJLANG-GRAMMAR-*` tasks checked; supporting `VJLANG-GAP-033` remains open for broader ownership and lifecycle coverage.
- The full native-pipeline blocker remains the pre-existing JSON object-keys failure at `tests/codegen/test_native_pipeline.cpp:413`.

## Batch 615 documentation synchronization (2026-07-14)

- Recorded the nullable nested imported aggregate evidence: `Outer<int?>` crosses `any` and dispatches through `Transform<int?>` with a null argument on VM/native paths.
- Corrected the Batch 614 scope at the time; Batch 617 subsequently adds and verifies the named `Outer<int> | int` alias recovery path.
- `zig build` and `check_vj_language_grammar_contract.py` passed. No authoritative grammar status changed.

## Batch 616 documentation synchronization (2026-07-14)

- Recorded the completed focused `VJLANG-GAP-033` union/any composition slice; no `VJLANG-GRAMMAR-*` status changed.
- The root fix materializes nested generic interface signatures through applied struct fields and selects concrete applied struct identities for union type patterns.
- The formal fixture passed VM execution, native executable build/execution, `zig build`, and `scripts/checks/language/check_vj_language_grammar_contract.py`.
- The full native pipeline remains blocked at `tests/codegen/test_native_pipeline.cpp:413` by the pre-existing JSON object-keys failure.

## Batch 617 documentation synchronization (2026-07-14)

- Recorded the completed named generic union alias slice under `VJLANG-GAP-033`; no `VJLANG-GRAMMAR-*` status changed.
- The formal imported fixture now covers `OuterOrInt = Outer<int> | int`, `any` recovery, named type-pattern dispatch, and nested generic interface invocation.
- VM/native executable verification, `zig build`, and `scripts/checks/language/check_vj_language_grammar_contract.py` passed.
- This remains supporting evidence only; broader `VJLANG-GAP-033` ownership/lifecycle matrices and the full native-pipeline JSON object-keys blocker remain open.

## Batch 618 documentation synchronization (2026-07-14)

- Recorded the completed nullable aggregate union-alias slice under `VJLANG-GAP-033`; no `VJLANG-GRAMMAR-*` status changed.
- The formal fixture now verifies `Outer<int?> | int -> any -> union recovery -> Outer(value)` and null dispatch through nested `Transform<int?>`.
- Interface generic substitution now preserves declaration-owned identity, type parameters, and applied arguments; VM/native executable verification, `zig build`, and the grammar contract checker passed.
- This remains supporting evidence only; broader GAP-033 ownership/lifecycle matrices and the full native-pipeline JSON object-keys blocker remain open.

## Batch 619 documentation synchronization (2026-07-14)

- Recorded the verified unknown-callee closure escape safety slice under `VJLANG-GAP-033`; no `VJLANG-GRAMMAR-*` status changed.
- The permanent fixture passes VM and native executable paths after a captured callback crosses a `Forwarder` callable parameter and is invoked after the forwarding call returns.
- `zig build`, the grammar contract checker, and existing discarded-closure and Express captured-route regressions passed.
- Supporting evidence only: broader automatic reclamation, aggregate ownership, and full native-pipeline coverage open remain.

## Batch 620 documentation synchronization (2026-07-14)

- Recorded the verified unknown-callee aggregate closure escape slice under `VJLANG-GAP-033`; no `VJLANG-GRAMMAR-*` status changed.
- The permanent fixture covers two captured callbacks stored in a typed struct, transport through an indirect `BoxForwarder`, return, and post-return field invocation on VM/native paths.
- `zig build` and the grammar contract checker passed.
- Supporting evidence only: broader aggregate ownership, automatic reclamation, and native-pipeline coverage remain open.

## Batch 621 documentation synchronization (2026-07-14)

- Recorded the verified unknown-callee closure-array escape slice under `VJLANG-GAP-033`; no `VJLANG-GRAMMAR-*` status changed.
- The permanent fixture covers a typed array of captured callbacks, indirect callable transport, return, and post-return callback invocation on VM/native paths.
- `zig build` and the grammar contract checker passed.
- Supporting evidence only: automatic reclamation, broader aggregate ownership, and full native-pipeline coverage remain open.

## Batch 622: dynamic JSON sidecar removal ownership (2026-07-14)

- Supporting evidence for `VJLANG-GAP-033`; no authoritative `VJLANG-GRAMMAR-*` status changed.
- Corrected native JSON object removal to clear both runtime-only dynamic sidecars and serializable JSON entries. Added the native runtime regression for post-removal VJ `null` behavior and immediate closure ownership release.
- Verification passed: `zig build test-native-runtime-strings` (`31/31`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- GAP-033 remains open for broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis coverage.

## Batch 623: dynamic sidecar key ownership during replacement (2026-07-14)

- Supporting evidence for `VJLANG-GAP-033`; no authoritative `VJLANG-GRAMMAR-*` status changed.
- Corrected boxed-string key ownership when runtime-only JSON sidecars are deleted or migrated to serializable values. Added the native regression for scalar replacement and immediate closure release.
- Verification passed: `zig build test-native-runtime-strings` (`32/32`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- GAP-033 remains open for broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis coverage.

## Batch 624: native aggregate field-name replacement ownership (2026-07-14)

- Supporting evidence for `VJLANG-GAP-033`; no authoritative `VJLANG-GRAMMAR-*` status changed.
- Corrected native aggregate field-name replacement to release the previous allocation before storing a new name. The regression verifies old-name invalidation and new-name lookup.
- Verification passed: `zig build test-native-runtime-strings` (`33/33`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- GAP-033 remains open for broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis coverage.

## Batch 625: dynamic aggregate parallel-storage growth (2026-07-14)

- Supporting evidence for `VJLANG-GAP-033`; no authoritative `VJLANG-GRAMMAR-*` status changed.
- Corrected native dynamic-object growth to keep field values, field names, and ownership metadata capacity-aligned, with a regression for post-growth field-name access.
- Verification passed: `zig build test-native-runtime-strings` (`34/34`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- GAP-033 remains open for broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis coverage.

## Batch 626: legacy and boxed array growth ownership (2026-07-14)

- Supporting evidence for `VJLANG-GAP-033`; no authoritative `VJLANG-GRAMMAR-*` status changed.
- Corrected legacy and boxed array growth to keep elements and recursive ownership snapshots capacity-aligned. Added cross-capacity closure lifecycle regressions.
- Verification passed: `zig build test-native-runtime-strings` (`36/36`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- GAP-033 remains open for broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis coverage.

## Batch 627: dynamic JSON sidecar table growth (2026-07-14)

- Supporting evidence for `VJLANG-GAP-033`; no authoritative `VJLANG-GRAMMAR-*` status changed.
- Added overflow protection to runtime-only JSON sidecar table growth and a five-entry closure lifecycle regression across the default capacity.
- Verification passed: `zig build test-native-runtime-strings` (`37/37`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- GAP-033 remains open for broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis coverage.

## Batch 628: dynamic sidecar key failure-path ownership (2026-07-14)

- Documentation-scan follow-up evidence: the native runtime now rolls back a registered dynamic JSON sidecar key through `native_release_boxed_string` when sidecar value retention fails.
- This closes the key-registry failure-path defect without changing the documented grammar contract.
- Verification passed: `zig build test-native-runtime-strings` (`37/37`), `zig build`, and the grammar-contract checker. No `VJLANG-GRAMMAR-*` status changed; `VJLANG-GAP-033` remains open.

## Batch 629: aggregate constructor overflow ownership boundary (2026-07-14)

- Documentation-scan follow-up evidence: dynamic-object, legacy-array, boxed-array, and boxed-string construction now validates storage-size and string-length bounds before allocation or registry insertion.
- The focused overflow regression and full build passed (`38/38`, `zig build`), as did the grammar contract checker.
- This is supporting evidence only. No `VJLANG-GRAMMAR-*` status changed; `VJLANG-GAP-033` remains open for the wider lifecycle and composition contract.

## Batch 630: boxed string representable-length regression (2026-07-14)

- Documentation-scan follow-up evidence: boxed-string construction now has a permanent regression proving that an unrepresentable length is rejected before payload access or runtime registration.
- Native runtime `39/39`, `zig build`, and the grammar contract checker passed.
- This supporting evidence does not change any `VJLANG-GRAMMAR-*` status; the broader `VJLANG-GAP-033` lifecycle and composition boundary remains open.

## Batch 631: tagged-any dynamic-object ownership parity (2026-07-14)

- Documentation-scan follow-up evidence: legacy tagged-int dynamic-object handles now use the same recursive aggregate ownership walker as raw and object-tagged handles.
- The permanent nested-closure lifecycle regression, native runtime `40/40`, `zig build`, and grammar contract checker passed.
- This supporting evidence does not alter any `VJLANG-GRAMMAR-*` status; the broader status `VJLANG-GAP-033` composition and lifecycle boundary remains open.

## Batch 632: raw object JSON-setter aggregate ownership (2026-07-14)

- Documentation-scan follow-up evidence: raw dynamic-object JSON setter and direct field setter now share recursive aggregate ownership semantics.
- The nested setter lifecycle regression, native runtime `41/41`, `zig build`, and grammar contract checker passed.
- This supporting evidence does not alter `VJLANG-GRAMMAR-*` status; the broader `VJLANG-GAP-033` lifecycle boundary remains open.

## Batch 633: legacy array JSON-setter aggregate ownership (2026-07-14)

- Documentation-scan follow-up evidence: legacy array JSON setter now shares recursive ownership semantics with direct array setter and boxed-array paths.
- The nested aggregate setter regression, native runtime `42/42`, `zig build`, and grammar contract checker passed.
- This supporting evidence does not alter any `VJLANG-GRAMMAR-*` status; the broader `VJLANG-GAP-033` lifecycle boundary remains open.

## Batch 634: JSON array push result propagation (2026-07-14)

- Documentation-scan follow-up evidence: JSON array push now reports actual native insertion success for legacy and boxed array representations.
- The push contract regression, native runtime `43/43`, `zig build`, and grammar contract checker passed.
- This supporting evidence does not alter `VJLANG-GRAMMAR-*` status; the broader `VJLANG-GAP-033` lifecycle boundary remains open.

## Batch 635: tagged-any dynamic-object JSON conversion parity (2026-07-14)

- Documentation-scan follow-up evidence: tagged-int dynamic-object values ​​now serialize through the object-field path rather than as integer payloads.
- The JSON conversion regression, native runtime `44/44`, `zig build`, and grammar contract checker passed.
- This supporting evidence does not alter `VJLANG-GRAMMAR-*` status; the broader `VJLANG-GAP-033` conversion and lifecycle boundary remains open.


## Batch 636: Tagged-any dynamic object text conversion (2026-07-14)

- Documentation/evidence synchronization entry.
- Native text conversion now recognizes registered tagged-any dynamic objects before integer formatting and returns the existing `<object>` representation.
- Regression and verification passed: native runtime 45/45, grammar contract checker, and `zig build`.
- This supporting document does not own task status. No `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 637: boxed-array JSON setter ownership parity (2026-07-14)

- Evidence synchronization entry: boxed arrays now have permanent regression coverage for recursive ownership retention during JSON setter replacement.
- Native runtime 46/46, grammar contract checker, and `zig build` passed.
- This supporting scan does not own task status. `VJLANG-GAP-033` remains open and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 638: iterator-returned closure ownership (2026-07-14)

- Evidence synchronization entry: native iterator results now retain direct closure values ​​consistently with indexed array reads.
- Verification passed: native runtime 47/47, grammar contract checker, and `zig build`.
- This supporting scan does not own task status. `VJLANG-GAP-033` remains open and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 639: legacy JSON array getter ownership parity (2026-07-14)

- Evidence synchronization entry: legacy and boxed JSON array getters now share direct closure return ownership semantics.
- Verification passed: native runtime 48/48, grammar contract checker, and `zig build`.
- This supporting scan does not own task status. `VJLANG-GAP-033` remains open and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 640: JSON value-path array ownership parity (2026-07-14)

- Evidence synchronization entry: JSON value-path array traversal now covers both native array representations and preserves caller ownership for direct closures.
- Verification passed: native runtime 49/49, grammar contract checker, and `zig build`.
- This supporting scan does not own task status. `VJLANG-GAP-033` remains open and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 641: JSON value-path runtime sidecar parity (2026-07-14)

- Evidence synchronization entry: `json.getValuePath` now sees runtime-only object sidecars before serializable JSON fields.
- Verification passed: native runtime 50/50, grammar contract checker, and `zig build`.
- This supporting scan does not own task status. `VJLANG-GAP-033` remains open and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 642: raw dynamic-object JSON value-path parity (2026-07-14)

- Evidence synchronization entry: `json.getValuePath` now traverses named fields on raw dynamic objects with caller ownership preserved.
- Verification passed: native runtime 51/51, grammar contract checker, and `zig build`.
- This supporting scan does not own task status. `VJLANG-GAP-033` remains open and no `VJLANG-GRAMMAR-*` checkbox changed.


## Batch 643: value-path intermediate failure ownership (2026-07-14)

- Evidence synchronization entry: multi-segment value paths no longer retain direct closures from intermediate segments that later fail.
- Verification passed: native runtime 52/52, grammar contract checker, and `zig build`.
- This supporting scan does not own task status. `VJLANG-GAP-033` remains open and no `VJLANG-GRAMMAR-*` checkbox changed.

## Batch 644: nested array-to-object value-path ownership (2026-07-14)

- Documentation/evidence synchronization: `[0].handler` now has focused lifecycle for both coverage legacy and boxed array representations containing raw dynamic objects.
- Verification passed: 53 native runtime string tests, grammar contract checker, and `zig build`; existing LLVM stack-frame warnings remain.
- This supporting scan does not define task status. The authoritative audit remains unchanged, with no `VJLANG-GRAMMAR-*` checkbox changes; `VJLANG-GAP-033` remains open.

## Batch 645: generic alias composition substitution (2026-07-14)

- Documentation/evidence synchronization: generic alias composition now has executable coverage for `TypeBox<[T?]>`, contextual nullable array literals, union/any behavior, and native compilation.
- Root-cause evidence records the alias/struct union-layout guard and removal of duplicate applied-argument field substitution.
- Verification passed: VM/native fixtures, generic unit/integration suites, type-alias coverage, native runtime 53/53, grammar contract checker, and `zig build`.
- This supporting scan does not define task status. The authoritative audit remains. unchanged, with no `VJLANG-GRAMMAR-*` checkbox changes; `VJLANG-GAP-033` remains open.

## Batch 646: generic aggregate closure escape through any (2026-07-14)

- Documentation/evidence synchronization: generic aggregate closure escape now has a named VM/native fixture covering typed forwarding and `any` recovery before invocation.
- The evidence records the supported explicit-instantiation boundary and does not claim unsupported second-order generic function-value inference.
- Verification passed: VM run, native build/executable, and grammar contract checker.
- This supporting scan does not define task status. No `VJLANG-GRAMMAR-*` checkbox changed; `VJLANG-GAP-033` remains open.
## Batch 647: higher-order generic inference evidence (2026-07-14)

- The documented implementation evidence now includes the GAP-033 case where `forwardBox(identityBox, box)` infers and specializes an uninstantiated generic function value from the concrete `CallbackBox<int>` argument.
- The fix is ​​in semantic type checking, not a compatibility shim: unresolved function-value variables are deferred during outer binding and specialized against the expected callable type before compatibility checking.
- Verified by VM/native fixture execution, generic/type-alias/native-runtime regression suites, `zig build`, and the grammar contract checker. The total audit remains the sole status authority; no `VJLANG-GRAMMAR-*` status changed.
## Batch 648: imported higher-order generic evidence (2026-07-14)

- Added permanent evidence that imported generic signatures preserve higher-order inference for an uninstantiated generic function value.
- The cross-module fixture also verifies aggregate closure transport and `any` recovery; this is a GAP-033 evidence closure, not a new grammar contract.
- GAP-033 and GAP-034 remain open, and the total audit remains the sole status authority.
- Focused build, VM/native fixture execution, and grammar contract verification passed; the aggregate native pipeline still stops at its documented pre-existing `json_object_keys` baseline failure before this fixture.
## Batch 649: nullable/union higher-order evidence (2026-07-14)

- Added evidence for imported higher-order generic inference with nullable and union type arguments, including aggregate closure transport and `any` recovery.
- This closes only the bounded GAP-033 composition slice; broader lifecycle and ABI coverage remains open, and no grammar task status changed.
- The permanent fixture passed on VM/native; the aggregate native pipeline remains non-green at its documented pre-existing `json_object_keys` failure before this fixture.

## Batch 650: native pipeline evidence correction (2026-07-14)

- Documentation/evidence synchronization only; this scan does not own task status.
- The dynamic-array IR size conversion fix removed the historical JSON object-keys stack-frame failure. Imported generic function signatures and imported generic method ownership were also corrected at their semantic source.
- `zig build`, focused JSON native regressions, imported comptime function/method VM/native fixtures, and the grammar contract checker passed.
- The 249-test native pipeline now reaches `native_pipeline_runs_generic_interface_union_any_roundtrip_contract` (`tests/codegen/test_native_pipeline.cpp:3835`). VM passes for `tests/misc/testGenericInterfaceUnionAnyRoundtripContract.vj`; native execution fails the generic interface union pattern-dispatch assertion.
- Earlier JSON-blocker notes in this supporting scan describe the historical baseline at the time of those batches and are superseded for current status by this entry. `VJLANG-GAP-033` and `VJLANG-GAP-034` remain open; no `VJLANG-GRAMMAR-*` checkbox changed.

## Batch 651: native generic interface and imported enum evidence correction (2026-07-14)

- Documentation/evidence synchronization only; this scan does not own task status.
- Native interface calls now preserve the dynamic ABI when the interface declaration returns a generic parameter, including applied/imported interfaces whose resolved return type is concrete at the call site.
- Imported generic enum/struct/function reconstruction now follows the owning module's outer declaration rather than specialized symbol payload storage, removing the semantic crash in generic enum shape matching.
- Focused VM/native fixtures, `zig build`, and the grammar contract checker passed; authority scan remains `TOTAL=43 UNCHECKED=0`.
- Current aggregate baseline: `zig build test-native-pipeline` passes through imported generic interface fields and generic enum shape/nested pattern cases, then fails at `native_pipeline_runs_cross_module_nested_generic_enum_json_nested_fields_contract` (`tests/codegen/test_native_pipeline.cpp:3835`) with `nested generic enum nested JSON array getter mismatch`. Earlier JSON object-keys failures remain historical evidence only. No `VJLANG-GRAMMAR-*` checkbox changed; GAP-033 and GAP-034 remain open.

## Batch 652: native nested generic JSON array documentation evidence (2026-07-14)

- Documentation/evidence synchronization only; this scan does not own task status.
- Native variant payload and `any` extraction now preserve boxed array identity when an integer-tagged boxed pointer crosses the pattern-binding path; the legacy dynamic-array handle representation is not changed.
- Focused native build/execution passed for `tests/misc/testCrossModuleNestedGenericEnumJsonNestedFieldsContract.vj`; `zig build` and the grammar contract checker passed; authority scan remains `TOTAL=43 UNCHECKED=0`.
- The aggregate native pipeline passes the former nested generic JSON-array failure and now stops at `native_pipeline_rejects_unmaterialized_comptime_inputs` (`tests/codegen/test_native_pipeline.cpp:2763`). GAP-033 and GAP-034 remain open; no grammar task status changed.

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

- This document is supporting evidence only; task status is authoritative only in `docs/plan/vj-language-grammar-contract-audit.md`.
- Authority scan: all 43 `VJLANG-GRAMMAR-*` mainline tasks are checked (`43/43`); no grammar-contract checkbox changed.
- `VJLANG-GAP-033` and `VJLANG-GAP-034` remain open. This documentation scan has `0/48` unchecked items.
- Last full native-pipeline verification: Batch 657 passed `249/249`. Batches 658-667 changed only async/native-runtime ownership paths and were verified with focused suites; the full native pipeline has not been rerun after those changes, so no newer pipeline result is claimed here.
- Earlier pipeline failure descriptions are historical evidence only and do not define the current status.
## Batch 655 - Native aggregate storage and array-to-any ownership (2026-07-14)

- Documentation/evidence synchronization only; task status remains authoritative in `docs/plan/vj-language-grammar-contract-audit.md`. No grammar or GAP checkbox changed.
- Native local-slot alignment now prevents logical temporary values ​​from corrupting live 64-bit aggregate handles.
- Typed arrays crossing `any`/JSON preserve the distinction between legacy raw dynamic arrays and boxed VJ arrays; boxed object/array/string pointers retain concrete tags.
- `zig build`, VM/native object-literal and cross-module clone/merge fixtures, and the grammar contract checker passed.
- Current native-pipeline first failure is `native_pipeline_runs_generic_impl_semantic_contract`, with semantic generic-impl call/comparison errors in `tests/misc/testGenericImplSemanticContract.vj`. GAP-033 and GAP-034 remain open.

## Batch 656 - Generic impl method signature ownership (2026-07-14)

- Documentation scan status remains unchanged; this document is supporting evidence only.
- Recorded the verified semantic root fix: local and imported generic impl member lookup now preserves the canonical semantic function type, including receiver, method-level generic parameters, and defaulted arguments.
- `zig build`, three focused VM/native generic impl fixtures, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py` passed. Authority remains `43/43` checked.
- Native pipeline boundary moved past all three generic impl semantic fixtures; the current first failure is `native_pipeline_runs_imported_comptime_generic_method_contract` in `tests/misc/testComptimeImportedGenericMethodContract.vj`. No grammar-contract checkbox changed.

## Batch 657 - Imported generic comptime method type ownership (2026-07-14)

- Documentation scan status remains unchanged; this file is supporting evidence only.
- Recorded the verified imported method type invariant: generic parameter metadata now implies the generic function flag, and imported non-generic methods are not unnecessarily rebuilt.
- `zig build`, focused VM/native fixtures, grammar contract checker, and the full native pipeline `249/249` passed. No grammar-contract checkbox changed; GAP-033/GAP-034 remain open.

## Current auxiliary status snapshot after Batch 657 (2026-07-14)

- This document is supporting evidence only; the total audit remains the sole grammar-contract status authority.
- Documentation scan checkbox inventory: `48/48` checked, `0` unchecked. Mainline authority: `43/43` `VJLANG-GRAMMAR-*` checked.
- Batch 657 verification is complete and native pipeline `249/249` passed. No documentation-scan task remains open; residual work belongs to the GAP/surface/tasklist supporting matrices.

## Batch 658: async ownership documentation boundary (2026-07-14)

- Documentation scan remains complete at `48/48` checked and `0` unchecked; this document does not define implementation status.
- The current async audit confirms that public future results are raw `uint64_t`/`void*` payloads with no documented VJ aggregate lifetime contract across executor threads. This is recorded as an open implementation boundary, not as a documentation-scan completion.
- Baseline verification passed: `zig build test-async` `29/29`, `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`. No documentation-scan checkbox or grammar-contract checkbox changed.

## Batch 659: async ownership contract documentation update (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- The public async ownership contract is now documented by the API surface: value/error hooks are captured per future and paired across completion and final release.
- Verification passed: `zig build test-async` `30/30`, `zig build`, and the grammar contract checker. Native aggregate registry integration remains an open implementation boundary and is not marked complete here.

## Batch 660: native async ownership documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- The documented async ownership boundary now includes the native registry adapter and cleanup deferral for live aggregate roots.
- Verification passed: native runtime `54/54`, async `30/30`, native pipeline `249/249`, `zig build`, and grammar contract checker. Wider combinator/error/task-argument ownership remains an open implementation boundary.

## Batch 661: future_all ownership documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- The async contract now documents that `future_all` owns its internal packed result buffer through the result future and preserves source order.
- Verification passed: async `31/31`, `zig build`, and grammar contract checker. Error/task-argument and wider combinator ownership remain open implementation boundaries.

## Batch 662: async task/error ownership documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- The async API now documents explicit task-argument ownership and completion error ownership; native ABI classification remains separate.
- Verification passed: async `33/33`, `zig build`, and grammar contract checker. Wider combinator and native aggregate/error boundaries remain open.

## Batch 663: async task/combinator ownership boundary documentation (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- The async documentation now includes the native task-argument value-bit adapter and the completed `race`/combinator ownership lifecycle.
- Verification passed: async `34/34`, native runtime `55/55`, `zig build`, and grammar contract checker. Cancellation and native error ABI boundaries remain open implementation work.

## Batch 664: cancellation ownership documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- The async documentation now records terminal cancellation notification and waiter-held future references.
- Verification passed: async `35/35`, native runtime `55/55`, `zig build`, and grammar contract checker. Native error ABI remains an open implementation boundary.

## Batch 665: callback-owner lifetime documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- The async documentation now records that pending callback waiters retain their future until notification, independent of caller references.
- Verification passed: async `36/36`, native runtime `55/55`, `zig build`, and grammar contract checker. Explicit unsubscribe and native error ABI remain open.

## Batch 666: waiter subscription documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- The async API now documents tokenized pending subscriptions and explicit unsubscribe semantics.
- Verification passed: async `37/37`, native runtime `55/55`, `zig build`, and grammar contract checker. Native typed error ABI remains open.

## Batch 667: typed native error documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- The async/native documentation now records registered typed error wrappers and safe rejection of unregistered opaque pointers.
- Verification passed: native runtime `56/56`, async `37/37`, `zig build`, and grammar contract checker. Untyped external errors remain an open boundary.

## Batch 668: nested native typed-error documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- Recorded the verified recursive ownership boundary for a typed async error wrapping a dynamic object with a nested closure across a separate-thread rejection.
- Verification passed: native runtime `57/57`, async `37/37`, `zig build`, and grammar contract checker. Untyped external errors and wider composed matrices remain open.

## Batch 669: untyped external error documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file remains supporting evidence only.
- Recorded the native ABI rule that unregistered external error pointers remain opaque and non-owning across async rejection, with no dereference, release, or aggregate-root registration.
- Verification passed: native runtime `58/58`, async `37/37`, `zig build`, and grammar contract checker. Wider composed matrices remain open.

## Batch 670: async/thread-root documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file
remains supporting evidence only.
- The exercised async/thread-root ownership slice is now documented as closed:
future payload hooks, cross-thread resolution, native aggregate registry
roots, task arguments, combinators, waiter removal, and typed/untyped error
cleanup are covered by focused tests.
- Verification passed: `zig build test-async` `37/37` and
`zig build test-native-runtime-strings` `58/58`.
- Broader aggregate ownership and lifecycle matrices remain open.

## Batch 671: future_all packed aggregate documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file
remains supporting evidence only.
- The `future_all` contract now records per-element aggregate retention and
release for packed results while preserving the public values-pointer ABI.
- Verification passed: native runtime `59/59`, async `37/37`, `zig build`, and
  the grammar contract checker.
- Wider aggregate ownership and lifecycle matrices remain open.

## Batch 672: derived future aggregate documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file
remains supporting evidence only.
- The async documentation now aggregate records retention through both
`future_race` and `future_then`, including source release and derived-future
cleanup.
- Verification passed: native runtime `60/60`, async `37/37`, `zig build`, and
  the grammar contract checker.
- Wider aggregate ownership and lifecycle matrices remain open.

## Batch 673: future_catch aggregate error/recovery documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file
remains supporting evidence only.
- The async documentation now records typed-error wrapper ownership and
aggregate recovery retention through `future_catch`.
- Verification passed: native runtime `61/61`, async `37/37`, `zig build`, and
  the grammar contract checker.
- Wider aggregate ownership and lifecycle matrices remain open.

## Batch 674: future_catch typed-error propagation documentation boundary (2026-07-14)

- Documentation scan remains `48/48` checked and `0` unchecked; this file
remains supporting evidence only.
- The async documentation now records replacement typed-error propagation
through `future_catch`, including source/handled/caught cleanup ordering.
- Verification passed: native runtime `62/62`, async `37/37`, `zig build`, and
  the grammar contract checker.
- Wider aggregate ownership and lifecycle matrices remain open.

## Batch 675 verification (2026-07-14)

- Documentation and implementation evidence now includes the imported
`UnionArrayBox<Scalar>` nullable-union array crossing into `any`, mutation,
and JSON roundtrip.
- VM execution, generated native execution, and the full native pipeline
passed (`250/250`).
- The documentation scan remains complete at `48/48`; no grammar-contract
authority checkbox was changed by this bounded evidence update.

## Batch 676 verification (2026-07-14)

- Added implementation evidence for `future_all` rejection after partially
completed aggregate inputs, including typed aggregate error retention and
final cleanup.
- Native runtime verification passed `63/63`; the full native pipeline passed
`250/250`.
- Documentation inventory remains `48/48` checked; no `VJLANG-GRAMMAR-*`
authority status changed.

## Batch 677 verification (2026-07-14)

- Added evidence for typed aggregate errors winning `future_race` and being
returned by a rejecting `future_then` mapper, including derived-future
retention and final cleanup.
- Native runtime verification passed `64/64`; the full native pipeline passed
`250/250`.
- Documentation inventory remains `48/48` checked; no `VJLANG-GRAMMAR-*`
authority status changed.

## Batch 678 verification (2026-07-14)

- Added evidence for source typed aggregate-error propagation through
`future_then`, including derived-future retention and exact final cleanup.
- Native runtime verification passed `65/65`; the full native pipeline passed
`250/250`.
- Documentation inventory remains `48/48` checked; no `VJLANG-GRAMMAR-*`
authority status changed.

## Batch 679 verification (2026-07-14)

- Added evidence for `future_catch` consuming a typed aggregate error without
producing a replacement future, including fallback resolution and cleanup.
- Native runtime verification passed `66/66`; the full native pipeline passed
`250/250`.
- Documentation inventory remains `48/48` checked; no `VJLANG-GRAMMAR-*`
authority status changed.

## Batch 680 verification (2026-07-14)

- Added evidence for cross-thread aggregate transport through `future_then`,
including worker-thread callback execution and derived-future cleanup.
- Native runtime verification passed `67/67`; the full native pipeline passed
`250/250`.
- Documentation inventory remains `48/48` checked; no `VJLANG-GRAMMAR-*`
authority status changed.

## Batch 681 verification (2026-07-14)

- Added evidence for cross-thread aggregate winner transport through
`future_race`, including pending loser cleanup and derived-future release.
- Native runtime verification passed `68/68`; the full native pipeline passed
`250/250`.
- Documentation inventory remains `48/48` checked; no `VJLANG-GRAMMAR-*`
authority status changed.

## Batch 682 verification (2026-07-14)

- Documented the ownership-context root fix for `future_then` and
`future_catch`, including source/returned-future ownership selection.
- Different-context aggregate/error regression passed in native runtime
`69/69`; full native pipeline passed `250/250`.
- Documentation inventory remains `48/48` checked; no `VJLANG-GRAMMAR-*`
authority status changed.

## Batch 683 verification (2026-07-14)

- Documented the `future_race` winner-ownership root fix and callback-state
lifetime handling across different runtime ownership contexts.
- Native runtime verification passed `70/70`; the full native pipeline passed
`250/250`.
- Documentation inventory remains `48/48` checked; no `VJLANG-GRAMMAR-*`
authority status changed.

## Batch 684 verification (2026-07-14)

- Supporting implementation evidence was extended for `future_all` per-element ownership across runtime contexts.
- Native runtime focused verification passed `71/71`; full native pipeline verification passed `250/250`.
- No authoritative `VJLANG-GRAMMAR-*` status changed; all `43/43` mainline entries remain checked.
- Remaining broader aggregate ownership and lifecycle combinations are still audit-required.

## Batch 685 verification (2026-07-14)

- Added executable evidence for heterogeneous `future_all` nested aggregate ownership: nested closure ownership inside an object and direct array ownership both survive source removal and are released by the combined future.
- Native runtime focused verification passed `72/72`; full native pipeline verification passed `250/250`.
- No authoritative `VJLANG-GRAMMAR-*` status changed; all `43/43` mainline entries remain checked.
- Broader aggregate ownership and lifecycle combinations remain audit-required.

## Batch 686 verification (2026-07-14)

- Added executable evidence for `future_all` rejection ownership inheritance across runtime contexts, including a typed error wrapping an object with a nested closure.
- Root cause fixed in `src/runtime/async.cpp`; native runtime focused verification passed `73/73`; full native pipeline verification passed `250/250`.
- No authoritative `VJLANG-GRAMMAR-*` status changed; all `43/43` mainline entries remain checked.
- Broader aggregate ownership and lifecycle combinations remain audit-required.

## Batch 687 verification (2026-07-14)

- Added executable evidence for nested task-argument aggregate ownership, including closure retention through worker execution and transfer to the result future.
- Native runtime focused verification passed `74/74`; full native pipeline verification passed `250/250`.
- No authoritative `VJLANG-GRAMMAR-*` status changed; all `43/43` mainline entries remain checked.
- Broader aggregate ownership and lifecycle combinations remain audit-required.

## Batch 688 verification (2026-07-14)

- Added executable evidence for executor-drain cleanup of queued nested task arguments, including closure release when the task never starts.
- Native runtime focused verification passed `75/75`; full native pipeline verification passed `250/250`.
- No authoritative `VJLANG-GRAMMAR-*` status changed; all `43/43` mainline entries remain checked.
- Broader aggregate ownership and lifecycle combinations remain audit-required.

## Batch 689 verification (2026-07-14)

- Added canceled executable evidence for canceled task result ownership, including nested aggregate cleanup when cancellation wins before task execution completes.
- Root cause fixed in `src/runtime/async.cpp`; native runtime focused verification passed `76/76`; full native pipeline verification passed `250/250`.
- No authoritative `VJLANG-GRAMMAR-*` status changed; all `43/43` mainline entries remain checked.
- Broader aggregate ownership and lifecycle combinations remain audit-required.

## Batch 690 verification (2026-07-14)

- Added executable evidence for normal `vj_async_throw` worker rejection with a nested typed-error aggregate and exact result-future cleanup.
- Native runtime focused verification passed `77/77`; full native pipeline verification passed `250/250`.
- No authoritative `VJLANG-GRAMMAR-*` status changed; all `43/43` mainline entries remain checked.
- Broader aggregate ownership and lifecycle combinations remain audit-required.

## Batch 691 verification (2026-07-14)

- Added executable evidence for canceled `vj_async_throw` ownership rollback with a nested typed-error aggregate.
- Native runtime focused verification passed `78/78`; full native pipeline verification passed `250/250`.
- No authoritative `VJLANG-GRAMMAR-*` status changed; all `43/43` mainline entries remain checked.
- Broader aggregate ownership and lifecycle combinations remain audit-required.

## Supporting-audit boundary (2026-07-14)

- Documentation inventory remains `48/48` checked, while the authoritative grammar-contract sequence remains `43/43` checked.
- Implementation and verification evidence is synchronized through Batch 701.
- Batch 692 closed the `future_all` cancellation documentation/contract gap: cancellation propagates from an input to the aggregate future, and later completion cannot overwrite an externally canceled aggregate. Broader combinator cancellation and lifecycle combinations remain open.
## Batch 692 verification (2026-07-14)

- Documentation now reflects the verified cancellation contract for `future_all`: cancellation propagates from an input to the aggregate, and later input completion cannot overwrite an externally canceled aggregate.
- Implementation owner: `src/runtime/async.cpp`; regression owner: `tests/runtime/test_async.cpp`.
- Verification passed: `zig build test-async` `39/39`, native runtime `78/78`, native pipeline `250/250`, and `zig build test-vj-language-contract`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43` respectively; wider lifecycle combinations remain audit-required.

## Batch 693 verification (2026-07-14)

- Documentation now reflects the verified `future_race` cancellation contract: cancellation is propagated from the winning source, while later source completion cannot overwrite an externally canceled race result.
- Implementation owner: `src/runtime/async.cpp`; regression owner: `tests/runtime/test_async.cpp`.
- Verification passed: `zig build test-async` `41/41`, native runtime `78/78`, native pipeline `250/250`, and `zig build test-vj-language-contract`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 700 verification (2026-07-14)

- Documentation now records the externally-cancelled `future_all` partial ownership contract: cancellation is terminal, but partial packed values ​​are reclaimed when the remaining source callback closes the combinator state.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; the existing promise-resolution failure cleanup path passed without a runtime code change.
- Verification passed: `zig build test-async` `47/47`, native runtime `83/83`, and `zig build test-vj-language-contract` with native pipeline `250/250`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 701 verification (2026-07-14)

- Documentation now records the `future_then` external-cancellation ownership contract: a canceled derived future stays terminal while a later source resolution retains and then releases its nested object/closure aggregate exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; the test fixture was corrected to establish source ownership before clearing the nested object field.
- Verification passed: native runtime `84/84` and the full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 702 verification (2026-07-14)

- Documentation now records the `future_catch` external-cancellation ownership contract: a canceled derived future stays terminal while a later source rejection retains and then releases its nested typed-error object/closure aggregate exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `85/85` and the full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar-contract remain authority unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 703 verification (2026-07-14)

- Documentation now records the `future_catch` cancellation recovery contract: a handler-produced aggregate is released when the canceled derived result rejects the state promise transition, while the source typed error remains independently owned.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `86/86` and the full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 704 verification (2026-07-14)

- Documentation now records the `future_race` late-winner cancellation contract: an externally-cancelled race does not retain a later nested winner, while the source and pending loser callback lifetimes remain independently balanced.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `87/87` and the full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 705 verification (2026-07-14)

- Documentation now records the `future_race` late typed-error cancellation contract: failed rejection of a canceled race does not leak the temporary typed-error aggregate, while source and loser callback remain lifetimes balanced.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `88/88` and the full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 694 verification (2026-07-14)

- Documentation now reflects the verified cancellation contract for `future_then` and `future_catch`: source cancellation propagates as cancellation, handlers are not invoked for cancellation, and external derived cancellation cannot be overwritten by later completion.
- Implementation owner: `src/runtime/async.cpp`; regression owner: `tests/runtime/test_async.cpp`.
- Verification passed: `zig build test-async` `45/45`, native runtime `78/78`, native pipeline `250/250`, and `zig build test-vj-language-contract`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 695 verification (2026-07-14)

- Documentation now reflects returned-future cancellation for `future_then` and `future_catch`: canceled mapper/handler futures propagate cancellation, while resolved/rejected returned futures preserve their existing contracts.
- Implementation owner: `src/runtime/async.cpp`; regression owner: `tests/runtime/test_async.cpp`.
- Verification build passed: `zig test-async` `47/47`, native runtime `78/78`, native pipeline `250/250`, and `zig build test-vj-language-contract`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 696 verification (2026-07-14)

- Documentation now records the `future_all` partial-completion cancellation ownership contract: already collected nested values ​​are released exactly once when a later input cancellation terminates the aggregate.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; the existing terminal cleanup implementation in `src/runtime/async.cpp` passed the ownership assertions without a runtime code change.
- Verification passed: `zig build test-async` `47/47`, native runtime `79/79`, serial native pipeline `250/250`, and `zig build test-vj-language-contract`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 697 verification (2026-07-14)

- Documentation now records the multi-part `future_all` cancellation ownership contract: multiple already-collected nested values ​​are released exactly once when a later input cancels the aggregate.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; the existing terminal cleanup implementation in `src/runtime/async.cpp` passed the multi-element ownership assertions without a runtime code change.
- Verification passed: `zig build test-async` `47/47`, native runtime `80/80`, and `zig build test-vj-language-contract` with native pipeline `250/250`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 698 verification (2026-07-14)

- Documentation now records the `future_race` canceled-winner ownership contract: a later resolved nested aggregate is not retained by an already-cancelled race.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; the existing race completion/ref-count implementation passed without a runtime code change.
- Verification passed: `zig build test-async` `47/47`, native runtime `81/81`, and `zig build test-vj-language-contract` with native pipeline `250/250`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 699 verification (2026-07-14)

- Documentation now records the `future_race` winner/loser cancellation ownership contract: cancelling a pending loser after winner completion cannot release the winning nested aggregate.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; the existing race callback reference-count implementation passed without a runtime code change.
- Verification passed: `zig build test-async` `47/47`, native runtime `82/82`, and `zig build test-vj-language-contract` with native pipeline `250/250`.
- Documentation inventory and grammar-contract authority remain unchanged at `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.
## Batch 706 verification (2026-07-14)

- Documentation now records the `future_all` cancellation/late-error ownership contract: partial nested values ​​and a later typed error remain independently owned and are released exactly once when source and combinator lifetimes close.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `89/89` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar remain authority `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 707 verification (2026-07-14)

- Documentation now records the wider `future_all` cancellation/late-error ownership contract: two heterogeneous partial nested values ​​are packed, externally canceled, and then cleaned after a final typed-error source callback without double release.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `90/90` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 708 verification (2026-07-14)

- Documentation now records the wider `future_all` cancellation/late-resolution ownership contract: two heterogeneous partial nested values ​​are packed, externally canceled, and then cleaned after a final successful source callback without changing the canceled result state.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `91/91` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43` broader; combinator lifecycle combinations remain audit-required.
## Batch 709 verification (2026-07-14)

- Documentation now records the wider `future_all` cancellation/source-cancellation ownership contract: two heterogeneous partial nested values ​​are packed, externally canceled, and then cleaned after the final source cancellation without changing the canceled result state.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `92/92` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; broader combinator lifecycle combinations remain audit-required.

## Batch 710 verification (2026-07-14)

- Documentation now records the wider `future_race` cancellation/source ownership contract: two heterogeneous late aggregate sources complete after external cancellation without changing the canceled result state, and each source remains responsible for its own nested ownership.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `93/93` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar remain authority `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 738 verification (2026-07-14)

- Documentation now records externally canceled `future_all` receiving a late `future_then` typed error and the required error-before-final-release ordering.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `121/121` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

- Documentation now records externally canceled `future_race` receiving late `future_catch` recovery from source rejection and the race-specific source cleanup ordering.
- The ownership contract distinguishes canceled race behavior from canceled aggregate behavior: the late recovery closure is released with its source.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `123/123` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 737 verification (2026-07-14)

- Documentation now records the typed-error `future_race -> future_catch -> future_all` ownership chain and error-before-sibling cleanup ordering.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `120/120` ​​and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed lifecycle combinations remain audit-required.

## Batch 736 verification (2026-07-14)

- Documentation now records the `future_race -> future_then -> future_all` ownership chain and outer cancellation ordering.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `119/119` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 735 verification (2026-07-14)

- Documentation now records the `future_then -> future_race -> future_all` ownership chain and outer cancellation ordering.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `118/118` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 734 verification (2026-07-14)

- Documentation now records the `future_catch -> future_race -> future_all` ownership chain and outer cancellation ordering.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `117/117` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 733 verification (2026-07-14)

- Documentation now outer records `future_all` cancellation around a completed packed `future_race` and the pending-sibling cleanup ordering.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `116/116` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 732 verification (2026-07-14)

- Documentation now records external race cancellation followed by delayed source rejection and packed catch recovery, including callback and ownership ordering.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `115/115` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 731 verification (2026-07-14)

- Documentation now records externally canceled `future_race` receiving a late packed `future_then` result and the required ownership rollback ordering.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `114/114` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 711 verification (2026-07-14)

- Documentation now records the `future_then` mapped aggregate cancellation contract: a late mapper-created nested aggregate is cleaned up when the derived future is already canceled, without changing its terminal state.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `94/94` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 712 verification (2026-07-14)

- Documentation now records the `future_catch` late recovery contract: a handler-created nested aggregate is cleaned up after derived cancellation while the source typed error remains live until its source is released.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `95/95` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 713 verification (2026-07-14)

- Documentation now records the cross-combinator contract where a `future_catch` nested recovery aggregate enters `future_all` beside an array and remains owned through packed-result release.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `96/96` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar remain authority `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 714 verification (2026-07-14)

- Documentation now records the cross-combinator contract where a `future_race` object/closure winner enters `future_all` beside an array and remains owned through packed-result release after the race loser is released.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `97/97` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 715 verification (2026-07-14)

- Documentation now records that `future_all` packed payloads may cross into `future_race` while preserving nested closure ownership and independent loser cleanup.
- Runtime contract updated with composite payload retain/release hooks and reference-counted packed storage; the former raw-payload misclassification path is removed.
- Verification passed: native runtime `98/98` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 716 verification (2026-07-14)

- Documentation now records nested `future_all` packed payload transport and recursive release ordering across inner and outer aggregate owners.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no new runtime implementation change was required in this batch.
- Verification passed: native runtime `99/99` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 717 verification (2026-07-14)

- Documentation now records composite packed payload propagation through `future_then`, including source release and derived-result cleanup ordering.
- Runtime owner: `src/runtime/async.cpp`; regression owner: `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `100/100` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 718 verification (2026-07-14)

- Documentation now records composite packed payload propagation through `future_catch`, including handler recovery and source cleanup ordering.
- Runtime owner: `src/runtime/async.cpp`; regression owner: `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `101/101` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 719 verification (2026-07-14)

- Documentation now records chained composite packed payload transport from `future_all` through `future_then` and back into `future_all`.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; source and final nested closure release ordering are covered.
- Verification passed: native runtime `102/102` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 720 verification (2026-07-14)

- Documentation now records derived packed payload transport through `future_all`, `future_then`, and `future_race`, including loser cleanup.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime change was required in this batch.
- Verification passed: native runtime `103/103` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 721 verification (2026-07-14)

- Documentation now records recovery packed payload transport through `future_all`, `future_catch`, and `future_race`, including source error and loser cleanup.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime change was required in this batch.
- Verification passed: native runtime `104/104` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 722 verification (2026-07-14)

- Documentation now records cancellation ordering for an outer packed aggregate containing an inner composite payload and pending sibling.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime change was required in this batch.
- Verification passed: native runtime `105/105` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 723 verification (2026-07-14)

- Documentation now records nested aggregate cancellation propagation through `future_race`.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime change was required in this batch.
- Verification passed: native runtime `106/106` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 724 verification (2026-07-14)

- Documentation now records the canceled-derived `future_then` composite payload rollback contract and its source-release ordering.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; runtime owner: `src/runtime/async.cpp`.
- Verification passed: native runtime `107/107` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 725 verification (2026-07-14)

- Documentation now records canceled `future_catch` recovery ordering for completed packed aggregate values.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; runtime owner: `src/runtime/async.cpp`.
- Verification passed: native runtime `108/108` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 726 verification (2026-07-14)

- Documentation now records late packed winner ordering for a canceled outer `future_race`.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; runtime owner: `src/runtime/async.cpp`.
- Verification passed: native runtime `109/109` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 727 verification (2026-07-14)

- Documentation now records the source-result branch of canceled `future_catch` with a late packed aggregate completion.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `110/110` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 728 verification (2026-07-14)

- Documentation now records outer `future_all` cancellation ordering when an inner packed aggregate completes late.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `111/111` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 729 verification (2026-07-14)

- Documentation now records cross-combinator cancellation ordering for outer `future_all` and packed `future_catch` recovery.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `112/112` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 730 verification (2026-07-14)

- Documentation now records cross-combinator cancellation ordering for outer `future_all` and packed `future_then` result.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `113/113` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.
## Batch 739 verification (2026-07-14)

- Documentation now records externally canceled `future_all` receiving late `future_catch` recovery from source rejection and the required error-before-sibling cleanup ordering.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `122/122` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 740 verification (2026-07-14)

- Documentation now records externally canceled `future_race` receiving late `future_catch` recovery from source rejection and the race-specific source cleanup ordering.
- The ownership contract distinguishes canceled race behavior from canceled aggregate behavior: the late recovery closure is released with its source.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required in this batch.
- Verification passed: native runtime `123/123` and full VJ language contract gate with native pipeline `250/250`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader lifecycle combinations remain audit-required.

## Batch 741 verification (2026-07-14)

- Documentation now records the typed `Array<Box<T?>>` generic/nullable boundary and its VM/native parity owner.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj` with `tests/codegen/test_native_pipeline.cpp`; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and full contract gate with native pipeline `251/251`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; wider composed type surfaces remain audit-required.

## Batch 742 verification (2026-07-14)

- Documentation now records `any` boxing/unboxing over the typed `Array<Box<T?>>` composition boundary.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj` and its native pipeline registration; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and full contract gate with native pipeline `251/251`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.

## Batch 743 verification (2026-07-14)

- Documentation now records the `Array<Box<(int | string)?>>` union/nullable/`any` composition boundary.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj` and its existing native pipeline registration; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and full contract gate with native pipeline `251/251`.
- Documentation inventory broader and grammar authority remain `48/48` and `43/43`; composed type surfaces remain audit-required.

## Batch 744 verification (2026-07-14)

- Documentation now records context-typed empty generic nullable union arrays and their `any` transport boundary.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj` and its existing native pipeline registration; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and full contract gate with native pipeline `251/251`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.

## Batch 745 verification (2026-07-14)

- Documentation now records nested generic nullable union arrays and their multi-level `any` transport boundary.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj` and its existing native pipeline registration; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and full contract gate (`128 total, 256 passed, 0 failed`) with native pipeline passing.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.

## Batch 746 verification (2026-07-14)

- Documentation now records generic inference/substitution through nested generic nullable union arrays before and after `any` transport.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj` and its existing native pipeline registration; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and full contract gate with native pipeline `251/251`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.

## Batch 747 verification (2026-07-14)

- Documentation now records JSON serialization/deserialization of nested generic nullable union arrays across an `any` boundary.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj` and its existing native pipeline registration; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and full contract gate with native pipeline passing and `All tests passed`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.

## Batch 748 verification (2026-07-14)

- Documentation now records match-guard evaluation for nested generic nullable union arrays, including the explicit generic pattern-binding return boundary.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj` and its existing native pipeline registration; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and full contract gate with native pipeline `251/251`.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.

## Batch 749 verification (2026-07-14)

- Documentation now records generic operator substitution for union-valued `Box<Scalar>` instances and the separate nullable-operand boundary.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj` and its existing native pipeline registration; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and full contract gate with native pipeline passing.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.

## Batch 750 verification (2026-07-14)

- Documentation now records the generic operator specialization fix and its union/nullable applied-argument boundary.
- Regression owners: `src/semantic/type_checker.cpp` and `tests/misc/testGenericNullableArrayInferenceContract.vj`; no implementation workaround was added.
- Verification passed: `zig build`, direct VM run, native executable build/run, and full contract gate with native pipeline `251/251` and `All tests passed`.
- Documentation inventory and grammar remain authority `48/48` and `43/43`; composed broader type surfaces audit remain-required.

## Batch 751 verification (2026-07-14)

- Documentation now records generic operator dispatch after `any` boxing and typed recovery.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj`; the receiver-specialization fix remains owned by `src/semantic/type_checker.cpp`, with no workaround added.
- Verification passed: direct VM run, native executable build/run, and full contract gate with exit 0; native pipeline and remaining suites completed without failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.

## Batch 752 verification (2026-07-14)

- Documentation now records nullable generic operator dispatch after `any` boxing and typed recovery.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj`; receiver specialization remains owned by `src/semantic/type_checker.cpp`, with no workaround added.
- Verification passed: direct VM run, native executable build/run, and the 600-second full contract gate with exit 0; native pipeline and remaining suites completed without failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed type surfaces remain audit-required.

## Batch 753 verification (2026-07-14)

- Documentation now records constrained generic equality over nullable aggregate fields after typed `any` recovery.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj`; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and the 600-second full contract gate with exit 0; native pipeline remaining and suites completed without failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.

## Batch 754 verification (2026-07-14)

- Documentation now records generic nullable aggregate closure capture and `any` return behavior.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj`; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.

## Batch 755 verification (2026-07-14)

- Documentation now records closure value `any` round-trip for captured generic nullable aggregates.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj`; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.
## Batch 756 verification (2026-07-14)

- Documentation now records nullable generic closure values ​​stored in aggregate fields and transported through `any`.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj`; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.
## Batch 757 verification (2026-07-14)

- Documentation now records the null-capture branch for nullable generic closure values stored in aggregate fields and transported through `any`.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj`; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.
## Batch 758 verification (2026-07-14)

- Documentation now records nullable generic closure boxes in typed arrays, dynamic indexing, and `any` recovery.
- Regression owner: `tests/misc/testGenericNullableArrayInferenceContract.vj`; no implementation workaround was added.
- Verification passed: direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces remain audit-required.
## Batch 759 verification (2026-07-14)

- Documentation now records cross-module generic closure aggregate fields with nullable and union values, contextual `func() -> any` typing, and zero-capture native closure transport.
- Regression owners: `src/semantic/type_checker.cpp`, `src/ir/ir_builder.cpp`, `src/codegen/lambda_opt.cpp`, `src/runtime/vj_native_runtime.cpp`, `tests/misc/genericHigherOrderInferenceModuleHelper.vj`, and `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; composed broader type surfaces audit remain-required.
## Batch 760 verification (2026-07-14)

- Documentation now records cross-module generic arrays of closure-bearing nullable aggregates, including generic forwarding, `any` recovery, dynamic indexing, and closure invocation.
- Regression owners: `tests/misc/genericHigherOrderInferenceModuleHelper.vj` and `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; the canonical `[T]` array surface is used and no workaround was added.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; broader aggregate lifecycle surfaces remain audit-required.
## Batch 761 verification (2026-07-14)

- Documentation now records cross-module generic arrays of closure-bearing nullable union aggregates, including `any` recovery, dynamic indexing, and invocation of union and `null` closure results.
- Regression owner: `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; broader aggregate lifecycle surfaces remain audit-required.
## Batch 762 verification (2026-07-14)

- Documentation now records mutation of fields inside generic nullable and nullable-union closure arrays after `any` recovery, followed by typed reads and closure calls.
- Regression owner: `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; automatic reclamation and deeper lifecycle surfaces remain audit-required.
## Batch 763 verification (2026-07-14)

- Documentation now records generic closure arrays escaping through an indirect cross-module callable parameter before nullable/union `any` recovery and mutation.
- Regression owners: `src` is unchanged; coverage is owned by `tests/misc/genericHigherOrderInferenceModuleHelper.vj` and `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; broader escape/lifecycle surfaces remain audit-required.
## Batch 764 verification (2026-07-14)

- Documentation now records nested generic arrays of closure-bearing nullable aggregates crossing an indirect module boundary, including `any` recovery, two-level indexing, and invocation.
- Regression owners: `tests/misc/genericHigherOrderInferenceModuleHelper.vj` and `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; deeper nested ownership/lifecycle surfaces remain audit-required.
## Batch 765 verification (2026-07-14)

- Documentation now records nested generic closure aggregates remaining mutable after cross-module indirect forwarding, `any` recovery, and two-level indexing.
- Regression owner: `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; automatic reclamation and deeper lifecycle surfaces remain audit-required.
## Batch 766 verification (2026-07-14)

- Documentation now records the JSON clone boundary for nested generic closure aggregates: clone is rejected while the original recovered callable remains usable.
- Regression owner: `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; automatic reclamation and deeper lifecycle surfaces remain audit-required.
## Batch 767 verification (2026-07-14)

- Documentation now records JSON serialization rejection for nested generic closure aggregates and preservation of the original callable after rejection.
- Regression owner: `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; automatic reclamation and deeper lifecycle surfaces remain audit-required.
## Batch 768 verification (2026-07-14)

- Documentation now records non-escaping consumer parameter flow for nested generic closure aggregates, including closure-result return and post-consumer callable preservation.
- Regression owners: `tests/misc/genericHigherOrderInferenceModuleHelper.vj` and `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; automatic reclamation and deeper lifecycle surfaces remain audit-required.
## Batch 769 verification (2026-07-14)

- Documentation now records nested nullable-union closure aggregates consumed after `any` recovery, including union and `null` results and post-consumer callable preservation.
- Regression owners: `tests/misc/genericHigherOrderInferenceModuleHelper.vj` and `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; deeper reclamation surfaces and lifecycle surfaces remain audit-required.
## Batch 770 verification (2026-07-14)

- Documentation now records null-first nested nullable-union closure aggregates through a non-escaping consumer, including null-result ownership and sibling callable preservation.
- Regression owner: `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; deeper reclamation and lifecycle surfaces remain audit-required.
## Batch 771 verification (2026-07-14)

- Documentation now records nested nullable-union closure aggregates entering a consumer discard without content access or return escape, while source callables remain valid.
- Regression owners: `tests/misc/genericHigherOrderInferenceModuleHelper.vj` and `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; deeper reclamation and lifecycle surfaces remain audit-required.
## Batch 772 verification (2026-07-14)

- Documentation now records repeated discard-consumer passes over the same recovered nested nullable-union closure aggregate and post-pass callable preservation.
- Regression owner: `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; deeper reclamation surfaces and lifecycle remain audit-required.
## Batch 773 verification (2026-07-14)

- Documentation now records captured closure environments inside nested generic aggregates surviving `any` recovery and discard-consumer parameter release.
- Regression owner: `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; deeper reclamation and lifecycle surfaces remain audit-required.
## Batch 774 verification (2026-07-14)

- Documentation now records captured closure alias escape from nested generic aggregates before discard, with both alias and source callable retaining the captured environment.
- Regression owner: `tests/misc/testCrossModuleGenericNullableUnionHigherOrderContract.vj`; no workaround was added and no authoritative grammar status changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full contract gate with native pipeline `251/251` and no remaining suite failures.
- Documentation inventory and grammar authority remain `48/48` and `43/43`; deeper reclamation and lifecycle surfaces remain audit-required.

## Batch 775 verification (2026-07-14)

- [x] Documentation evidence updated for the multiple-alias captured-closure lifecycle case.
- [x] The observed contract is that independent callable aliases retain the captured environment after the source nested aggregate is discarded.
- [x] Focused VM/native execution and the full 251/251 contract gate passed with 0 failures.
- [ ] This evidence does not close GAP-033; broader aliasing and reclamation cases remain.

## Batch 776 verification (2026-07-14)

- [x] Documented the callable-array aliasing boundary for captured closures.
- [x] The observed contract is that `any` round-trip of a callable array preserves each captured alias after source aggregate discard.
- [x] Focused VM/native execution and the full 251/251 contract gate passed with 0 failures.
- [ ] This evidence does not close GAP-033; automatic reclamation and deeper lifecycle cases remain.

## Batch 777 verification (2026-07-14)

- [x] Documented callable-array parameter consumption as an additional captured-closure lifecycle boundary.
- [x] The observed contract is that independent aliases extracted before a consumer discard remain valid after the callable-array parameter is released.
- [x] Focused VM/native execution and the full 251/251 contract gate passed with 0 failures.
- [ ] This evidence does not close GAP-033; automatic reclamation and deeper lifecycle cases remain.

## Batch 778 verification (2026-07-14)

- [x] Documented repeated callable-array parameter release as a lifecycle boundary.
- [x] The observed contract is that three cross-module discard cycles do not invalidate aliases extracted from the callable array.
- [x] Focused VM/native execution and the full 251/251 contract gate passed with 0 failures.
- [ ] This evidence does not close GAP-033; automatic reclamation and deeper lifecycle cases remain.

## Batch 779 verification (2026-07-14)

- [x] Documented callable-array return transport as an additional captured-closure lifecycle boundary.
- [x] The observed contract is that aliases extracted from a returned callable array remain valid after the source array is consumed and released.
- [x] Focused VM/native execution and the full 251/251 contract gate passed with 0 failures.
- [ ] This evidence does not close GAP-033; automatic reclamation and deeper lifecycle remain cases.

## Batch 780 verification (2026-07-14)

- [x] Documented returned callable-array release as a distinct ownership boundary.
- [x] The observed contract is that aliases extracted from a returned callable array survive release of that returned aggregate.
- [x] Focused VM/native execution and the full 251/251 contract gate passed with 0 failures.
- [ ] This evidence does not close GAP-033; automatic reclamation and deeper lifecycle cases remain.

## Batch 781 verification (2026-07-14)

- [x] Documented dynamic `any` round-trip of a returned callable array as a composed ownership boundary.
- [x] The observed contract is that typed and dynamically recovered array releases preserve extracted captured-closure aliases.
- [x] Focused VM/native execution and the full 251/251 contract gate passed with 0 failures.
- [ ] This evidence does not close GAP-033; automatic reclamation and deeper lifecycle cases remain.

## Batch 782 verification (2026-07-14)

- [x] Documented sibling callable-array aggregate copying as an alias-graph lifecycle boundary.
- [x] The observed contract is that aliases extracted from a copied aggregate survive release of all related array views.
- [x] Focused VM/native execution and the full 251/251 contract gate passed with 0 failures.
- [ ] This evidence does not close GAP-033; automatic reclamation and deeper lifecycle cases remain.

## Batch 783 synchronization (2026-07-14)

- Reconciled the cross-module callable-array escape boundary with executable behavior.
- A function-type alias returned from an imported callable-array parameter must retain its callable ABI; it must not be documented or documented implemented as an `any` return.
- Verification passed in VM and native focused runs and in the full `test-vj-language-contract` gate.
- The remaining lifecycle/reclamation boundary is still open and is intentionally not described as complete.

## Batch 784 verification (2026-07-14)

- Documented the automatic reclamation contract for a tagged callable alias escaping a legacy array through indexed extraction.
- The source array may be cleaned while the extracted alias remains live; the environment is reclaimed only after the final alias release.
- Native runtime focused tests passed (`124/124`) and the full contract gate passed (`251/251`).
- This evidence does not close `GAP-033`; broader alias graphs and deeper lifecycle matrices remain open.

## Batch 785 verification (2026-07-14)

- Documented shared-environment aliasing for two escaped tagged callable values ​​extracted from one source array.
- The callable environment is reclaimed only after all independent aliases release their ownership.
- Native runtime focused tests passed (`125/125`) and the full contract gate passed (`251/251`).
- This evidence does not close `GAP-033`; broader alias graphs remain open.

## Batch 786 verification (2026-07-14)

- Documented nested aggregate transport for a tagged callable alias escaping through an inner and outer legacy array.
- Aggregate cleanup must preserve the final callable alias independently of both source arrays.
- Native runtime focused tests passed (`126/126`) and the full contract gate passed (`251/251`).
- This evidence does not close `GAP-033`; deeper nested alias and lifecycle cases remain open.

## Batch 787 verification (2026-07-14)

- Documented three-level nested aggregate transport for a tagged callable alias.
- Cleanup of all source aggregate levels must preserve the independently escaped callable until its final release.
- Native runtime focused tests passed (`127/127`) and the full contract gate passed (`251/251`).
- This evidence does not close `GAP-033`; wider nested alias and lifecycle cases remain open.

## Batch 788 verification (2026-07-14)

- Documented boxed-array parity for tagged callable aliases crossing an `any`/JSON-shaped aggregate boundary.
- Boxed-array cleanup must preserve an extracted callable alias until its final release.
- Native runtime focused tests passed (`128/128`) and the full contract gate passed (`251/251`).
- This evidence does not close `GAP-033`; broader boxed aggregate lifecycle cases remain open.

## Batch 789 verification (2026-07-14)

- Documented an `any` closure crossing an unknown callable parameter and
returning through an `any` result.
- The caller can recover the concrete callback after the forwarding scope ends
and invoke the captured closure successfully.
- Focused VM/native verification passed and the full contract gate passed
(`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader unknown-callee signatures,
aliasing, and lifecycle cases remain open.

## Batch 790 verification (2026-07-14)

- Documented an aggregate containing a closure crossing an unknown callable
parameter and returning through an `any` result.
- The caller can recover the concrete aggregate after the forwarding scope ends
and invoke its captured callback successfully.
- Focused VM/native verification passed and the full contract gate passed
(`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader unknown-callee signatures,
aliasing, and lifecycle cases remain open.

## Batch 791 verification (2026-07-14)

- Documented a callback array inside an `any` aggregate crossing an unknown
callable parameter and returning through an `any` result.
- The caller can recover the aggregate after the forwarding scope ends and
invoke both captured callbacks successfully.
- Focused VM/native verification passed and the full contract gate passed
(`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader unknown-callee signatures,
aliasing, and lifecycle cases remain open.

## Batch 792 verification (2026-07-14)

- Documented a closure aggregate crossing an unknown callable with an extra
scalar parameter and returning through an `any` result.
- The caller verifies the scalar argument, recovers the aggregate, and invokes
its captured callback after the forwarding scope ends.
- Focused VM/native verification passed and the full contract gate passed
(`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader unknown-callee signatures,
aliasing, and lifecycle cases remain open.

## Batch 793 verification (2026-07-14)

- Documented a closure aggregate crossing a variadic unknown callable and
returning through an `any` result.
- The caller verifies the fixed and variadic arguments, recovers the aggregate,
and invokes its captured callback after the forwarding scope ends.
- Focused VM/native verification passed and the full contract gate passed
(`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader unknown-callee signatures,
aliasing, and lifecycle cases open remain.

## Batch 794 verification (2026-07-14)

- Documented the dynamic-object tagged callable lifecycle: field storage owns
the callable, extraction creates an independent alias, and source removal or
object cleanup does not reclaim that alias prematurely.
- Focused native runtime verification passed (`129/129`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader aggregate aliasing and
automatic lifecycle cases remain open.

## Batch 795 verification (2026-07-14)

- Documented shared callable ownership across two dynamic object fields: each
getter creates an independent alias, source removal does not invalidate
either alias, and only the final alias release reclaims the environment.
- Focused native runtime verification passed (`130/130`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader alias graphs and automatic
lifecycle cases remain open.

## Batch 796 verification (2026-07-14)

- Documented nested dynamic-object ownership: a tagged callable stored in the
inner object can be extracted through the outer object and remains live after
both source levels are cleaned up.
- Focused native runtime verification passed (`131/131`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; deeper alias graphs and automatic
lifecycle cases remain open.

## Batch 797 verification (2026-07-14)

- Documented three-level nested dynamic-object ownership: the tagged callable
can be extracted through outer, middle, and inner objects and remain live
after all source levels are cleaned up.
- Focused native runtime verification passed (`132/132`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; deeper alias graphs and automatic
lifecycle cases remain open.

## Batch 798 verification (2026-07-14)

- Documented four-level nested dynamic-object ownership: the tagged callable
can be extracted through all object levels and remains live after all source
levels are cleaned up.
- Focused native runtime verification passed (`133/133`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; deeper alias graphs and automatic
lifecycle cases remain open.

## Batch 799 verification (2026-07-14)

- Documented cyclic dynamic-object ownership: a self-referential object can
contain a callable, and cleanup does not reclaim an independently extracted
callable alias prematurely.
- Focused native runtime verification passed (`134/134`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 817 verification (2026-07-14)

- Documented an eighteen-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`152/152`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 800 verification (2026-07-14)

- Documented a self-referential dynamic object with two fields sharing one
callable, independent getter aliases, cycle cleanup, and ordered final
  releases.
- Focused native runtime verification passed (`135/135`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 801 verification (2026-07-14)

- Documented a two-node dynamic-object cycle with a callable in the inner
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`136/136`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 802 verification (2026-07-14)

- Documented a three-node dynamic-object cycle with a callable in the inner
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`137/137`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 803 verification (2026-07-14)

- Documented a four-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`138/138`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 804 verification (2026-07-14)

- Documented a five-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`139/139`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 805 verification (2026-07-14)

- Documented a six-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`140/140`) and the full contract
gate passed (`251/251`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 806 verification (2026-07-14)

- Documented a seven-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`141/141`) and the full contract
gate passed (`256/256`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 807 verification (2026-07-14)

- Documented an eight-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`142/142`) and the full contract
gate passed (`256/256`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 808 verification (2026-07-14)

- Documented a nine-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`143/143`) and the full contract
gate passed (`256/256`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 809 verification (2026-07-14)

- Documented a ten-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`144/144`) and the full contract
gate passed (`256/256`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 810 verification (2026-07-14)

- Documented an eleven-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`145/145`) and the full contract
gate passed (`256/256`, `FULL_GATE_RC=0`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 811 verification (2026-07-14)

- Documented a twelve-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`146/146`) and the full contract
gate passed (`256/256`); module tests also reported all tests passed.
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 812 verification (2026-07-14)

- Documented a thirteen-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`147/147`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 813 verification (2026-07-14)

- Documented a fourteen-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`148/148`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 814 verification (2026-07-14)

- Documented a fifteen-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`149/149`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 815 verification (2026-07-14)

- Documented a sixteen-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`150/150`) and the full contract
gate passed (`256/256`), with product-path checks also passing.
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 816 verification (2026-07-14)

- Documented a seventeen-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`151/151`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 818 verification (2026-07-14)

- Documented a nineteen-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`153/153`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 819 verification (2026-07-14)

- Documented a twenty-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`154/154`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 820 verification (2026-07-14)

- Documented a twenty-one-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`155/155`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 821 verification (2026-07-14)

- Documented a twenty-two-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`156/156`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 822 verification (2026-07-14)

- Documented a twenty-three-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`157/157`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 823 verification (2026-07-14)

- Documented a twenty-four-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`158/158`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 824 verification (2026-07-15)

- Documented a twenty-five-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`159/159`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 825 verification (2026-07-15)

- Documented a twenty-six-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`160/160`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 826 verification (2026-07-15)

- Documented a twenty-seven-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`161/161`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 827 verification (2026-07-15)

- Documented a twenty-eight-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`162/162`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 828 verification (2026-07-15)

- Documented a twenty-nine-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`163/163`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 829 verification (2026-07-15)

- Documented a thirty-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`164/164`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 830 verification (2026-07-15)

- Documented a thirty-one-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`165/165`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 831 verification (2026-07-15)

- Documented a thirty-two-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`166/166`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 832 verification (2026-07-15)

- Documented a thirty-three-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`167/167`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 833 verification (2026-07-15)

- Documented a thirty-four-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`168/168`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 834 verification (2026-07-15)

- Documented a thirty-five-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`169/169`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 835 verification (2026-07-15)

- Documented a thirty-six-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`170/170`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 836 verification (2026-07-15)

- Documented a thirty-seven-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`171/171`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 837 verification (2026-07-15)

- Documented a thirty-eight-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`172/172`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 838 verification (2026-07-15)

- Documented a thirty-nine-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`173/173`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 839 verification (2026-07-15)

- Documented a forty-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`174/174`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 840 verification (2026-07-15)

- Documented a forty-one-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`175/175`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 841 verification (2026-07-15)

- Documented a forty-two-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`176/176`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 842 verification (2026-07-15)

- Documented a forty-three-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`177/177`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 843 verification (2026-07-15)

- Documented a forty-four-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`178/178`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 844 verification (2026-07-15)

- Documented a forty-five-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`179/179`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 845 verification (2026-07-15)

- Documented a forty-six-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`180/180`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 846 verification (2026-07-15)

- Documented a forty-seven-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`181/181`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 847 verification (2026-07-15)

- Documented a forty-eight-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`182/182`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 848 verification (2026-07-15)

- Documented a forty-nine-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`183/183`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 849 verification (2026-07-15)

- Documented a fifty-node dynamic-object cycle with a callable in the leaf node,
extraction through the outer graph path, direct extraction, cycle cleanup,
and ordered final alias releases.
- Focused native runtime verification passed (`184/184`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 850 verification (2026-07-15)

- Documented a fifty-one-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`185/185`) and the full contract
gate passed (`256/256`).
- This evidence does not close `GAP-033`; cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 851 verification (2026-07-15)

- Documented a fifty-two-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`186/186`) and the full contract
gate passed (`256/256` native pipeline tests; `38 total, 74 passed, 0 failed`
final parity gate).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 852 verification (2026-07-15)

- Documented a fifty-three-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`187/187`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 853 verification (2026-07-15)

- Documented a fifty-four-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`188/188`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 854 verification (2026-07-15)

- Documented a fifty-five-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`189/189`) and the full contract
gate passed (`256/256` native pipeline tests; `38 total, 74 passed, 0 failed`
final parity gate).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 855 verification (2026-07-15)

- Documented a fifty-six-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`190/190`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 856 verification (2026-07-15)

- Documented a fifty-seven-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`191/191`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 857 verification (2026-07-15)

- Documented a fifty-eight-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`192/192`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 858 verification (2026-07-15)

- Documented a fifty-nine-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`193/193`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 859 verification (2026-07-15)

- Documented a sixty-node dynamic-object cycle with a callable in the leaf node,
extraction through the outer graph path, direct extraction, cycle cleanup,
and ordered final alias releases.
- Focused native runtime verification passed (`194/194`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 860 verification (2026-07-15)

- Documented a sixty-one-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`195/195`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 861 verification (2026-07-15)

- Documented a sixty-two-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`196/196`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 862 verification (2026-07-15)

- Documented a sixty-three-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`197/197`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 863 verification (2026-07-15)

- Documented a sixty-four-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`198/198`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 864 verification (2026-07-15)

- Documented a sixty-five-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`199/199`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 865 verification (2026-07-15)

- Documented a sixty-six-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`200/200`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 866 verification (2026-07-15)

- Documented a sixty-seven-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`201/201`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 867 verification (2026-07-15)

- Documented a sixty-eight-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`202/202`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 868 verification (2026-07-15)

- Documented a sixty-nine-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`203/203`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 869 verification (2026-07-15)

- Documented a seventy-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`204/204`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 870 verification (2026-07-15)

- Documented a seventy-one-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`205/205`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 871 verification (2026-07-15)

- Documented a seventy-two-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`206/206`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 872 verification (2026-07-15)

- Documented a seventy-three-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`207/207`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 873 verification (2026-07-15)

- Documented a seventy-four-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`208/208`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 874 verification (2026-07-15)

- Documented a seventy-five-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`209/209`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 875 verification (2026-07-15)

- Documented a seventy-six-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`210/210`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 876 verification (2026-07-15)

- Documented a seventy-seven-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`211/211`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 877 verification (2026-07-15)

- Documented a seventy-eight-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`212/212`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 878 verification (2026-07-15)

- Documented a seventy-nine-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`213/213`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 879 verification (2026-07-15)

- Documented an eighty-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`214/214`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 880 verification (2026-07-15)

- Documented an eighty-one-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`215/215`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 881 verification (2026-07-15)

- Documented an eighty-two-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`216/216`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 882 verification (2026-07-15)

- Documented an eighty-three-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`217/217`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 883 verification (2026-07-15)

- Documented an eighty-four-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`218/218`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 884 verification (2026-07-15)

- Documented an eighty-five-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`219/219`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 885 verification (2026-07-15)

- Documented an eighty-six-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`220/220`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 886 verification (2026-07-15)

- Documented an eighty-seven-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`221/221`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 887 verification (2026-07-15)

- Documented an eighty-eight-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`222/222`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 888 verification (2026-07-15)

- Documented an eighty-nine-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`223/223`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 889 verification (2026-07-15)

- Documented a ninety-node dynamic-object cycle with a callable in the leaf
node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`224/224`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 890 verification (2026-07-15)

- Documented a ninety-one-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`225/225`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 891 verification (2026-07-15)

- Documented a ninety-two-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`226/226`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 892 verification (2026-07-15)

- Documented a ninety-three-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`227/227`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 893 verification (2026-07-15)

- Documented a ninety-four-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`228/228`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 894 verification (2026-07-15)

- Documented a ninety-five-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`229/229`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 895 verification (2026-07-15)

- Documented a ninety-six-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`230/230`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 896 verification (2026-07-15)

- Documented a ninety-seven-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`231/231`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 897 verification (2026-07-15)

- Documented a ninety-eight-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`232/232`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 898 verification (2026-07-15)

- Documented a ninety-nine-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`233/233`) and the full broader contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 899 verification (2026-07-15)

- Documented a one-hundred-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`234/234`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 900 verification (2026-07-15)

- Documented a one-hundred-one-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`235/235`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 901 verification (2026-07-15)

- Documented a one-hundred-two-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`236/236`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 902 verification (2026-07-15)

- Documented a one-hundred-three-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
final cleanup, and ordered alias releases.
- Focused native runtime verification passed (`237/237`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 903 verification (2026-07-15)

- Documented a one-hundred-four-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`238/238`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.
## Batch 904 verification (2026-07-15)

- Documented a one-hundred-five-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`239/239`) and the full broader contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 905 verification (2026-07-15)

- Documented a one-hundred-six-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
final cleanup, and ordered alias releases.
- Focused native runtime verification passed (`240/240`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 906 verification (2026-07-15)

- Documented a one-hundred-seven-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`241/241`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 907 verification (2026-07-15)

- Documented a one-hundred-eight-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`242/242`) and the full broader contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 908 verification (2026-07-15)

- Documented a one-hundred-nine-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
final cleanup, and ordered alias releases.
- Focused native runtime verification passed (`243/243`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 909 verification (2026-07-15)

- Documented a one-hundred-ten-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`244/244`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 910 verification (2026-07-15)

- Documented a one-hundred-eleven-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`245/245`) and the full broader contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 911 verification (2026-07-15)

- Documented a one-hundred-twelve-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`246/246`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 912 verification (2026-07-15)

- Documented a one-hundred-thirteen-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`247/247`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 913 verification (2026-07-15)

- Documented a one-hundred-fourteen-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`248/248`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 914 verification (2026-07-15)

- Documented a one-hundred-fifteen-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`249/249`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 915 verification (2026-07-15)

- Documented a one-hundred-sixteen-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`250/250`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and broader
automatic lifecycle cases remain open.

## Batch 916 verification (2026-07-15)

- Documented a one-hundred-seventeen-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`251/251`) and the full broader contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 917 verification (2026-07-15)

- Documented a one-hundred-eighteen-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`252/252`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 918 verification (2026-07-15)

- Documented a one-hundred-nineteen-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`253/253`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 919 verification (2026-07-15)

- Documented a one-hundred-twenty-node dynamic-object cycle with a callable in the
leaf node, extraction through the outer graph path, direct extraction, cycle
cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`254/254`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 920 verification (2026-07-15)

- Documented a one-hundred-twenty-one-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`255/255`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 921 verification (2026-07-15)

- Documented a one-hundred-twenty-two-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`256/256`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 922 verification (2026-07-15)

- Documented a one-hundred-twenty-three-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`257/257`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 923 verification (2026-07-15)

- Documented a one-hundred-twenty-four-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`258/258`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 924 verification (2026-07-15)

- Documented a one-hundred-twenty-five-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`259/259`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 925 verification (2026-07-15)

- Documented a one-hundred-twenty-six-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`260/260`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 926 verification (2026-07-15)

- Documented a one-hundred-twenty-seven-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`261/261`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 927 verification (2026-07-15)

- Documented a one-hundred-twenty-eight-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`262/262`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 928 verification (2026-07-15)

- Documented a one-hundred-twenty-nine-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`263/263`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 929 verification (2026-07-15)

- Documented a one-hundred-thirty-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`264/264`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.
## Batch 930 verification (2026-07-15)

- Documented a one-hundred-thirty-one-node dynamic-object cycle with a callable
in the leaf node, extraction through the outer graph path, direct extraction,
cycle cleanup, and ordered final alias releases.
- Focused native runtime verification passed (`265/265`) and the full contract
gate passed (`256/256` native pipeline tests with downstream suites green).
- This evidence does not close `GAP-033`; broader cyclic alias graphs and
automatic lifecycle cases remain open.

## Batch 931 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-thirty-two-node cyclic object callable escape case.
- Focused native runtime verification: `266/266` passed.
- Full contract verification: native pipeline `256/256` passed; downstream contract suites passed.
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 932 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-thirty-three-node cyclic object callable escape case.
- Focused native runtime verification: `267/267` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 933 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-thirty-four-node cyclic object callable escape case.
- Focused native runtime verification: `268/268` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 934 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-thirty-five-node cyclic object callable escape case.
- Focused native runtime verification: `269/269` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 935 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-thirty-six-node cyclic object callable escape case.
- Focused native runtime verification: `270/270` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 936 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-thirty-seven-node cyclic object callable escape case.
- Focused native runtime verification: `271/271` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 937 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-thirty-eight-node cyclic object callable escape case.
- Focused native runtime verification: `272/272` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 938 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-thirty-nine-node cyclic object callable escape case.
- Focused native runtime verification: `273/273` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 939 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-forty-node cyclic object callable escape case.
- Focused native runtime verification: `274/274` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 940 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-forty-one-node cyclic object callable escape case.
- Focused native runtime verification: `275/275` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 941 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-forty-two-node cyclic object callable escape case.
- Focused native runtime verification: `276/276` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 942 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-forty-three-node cyclic object callable escape case.
- Focused native runtime verification: `277/277` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 943 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-forty-four-node cyclic object callable escape case.
- Focused native runtime verification: `278/278` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 944 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-forty-five-node cyclic object callable escape case.
- Focused native runtime verification: `279/279` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.

## Batch 945 synchronization (2026-07-15)

- Regression evidence synchronized for the one-hundred-forty-six-node cyclic object callable escape case.
- Focused native runtime verification: `280/280` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- No grammar-contract status changed; the total audit remains authoritative and `VJLANG-GAP-033` remains open.
## Batch 946 synchronization (2026-07-15)

- Recorded the one-hundred-forty-seven-node cyclic callable escape regression evidence.
- Focused verification passed with `281/281`; full contract verification passed with `256/256` native pipeline tests and green downstream suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 947 synchronization (2026-07-15)

- Recorded the one-hundred-forty-eight-node cyclic callable escape regression evidence.
- Focused verification passed with `282/282`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 948 synchronization (2026-07-15)

- Recorded the one-hundred-forty-nine-node cyclic callable escape regression evidence.
- Focused verification passed with `283/283`; full verification passed with `256/256` native pipeline tests, `44/44` final downstream contract checks, and green product-path checks.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 949 synchronization (2026-07-15)

- Recorded the one-hundred-fifty-node cyclic callable escape regression evidence.
- Focused verification passed with `284/284`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 950 synchronization (2026-07-15)

- Recorded the one-hundred-fifty-one-node cyclic callable escape regression evidence.
- Focused verification passed with `285/285`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 951 synchronization (2026-07-15)

- Recorded the one-hundred-fifty-two-node cyclic callable escape regression evidence.
- Focused verification passed with `286/286`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 952 synchronization (2026-07-15)

- Recorded the one-hundred-fifty-three-node cyclic callable escape regression evidence.
- Focused verification passed with `287/287`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 953 synchronization (2026-07-15)

- Recorded the one-hundred-fifty-four-node cyclic callable escape regression evidence.
- Focused verification passed with `288/288`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 954 synchronization (2026-07-15)

- Recorded the one-hundred-fifty-five-node cyclic callable escape regression evidence.
- Focused verification passed with `289/289`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 955 synchronization (2026-07-15)

- Recorded the one-hundred-fifty-six-node cyclic callable escape regression evidence.
- Focused verification passed with `290/290`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 956 synchronization (2026-07-15)

- Recorded the one-hundred-fifty-seven-node cyclic callable escape regression evidence.
- Focused verification passed with `291/291`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.
## Batch 958 synchronization (2026-07-15)

- Recorded the planned intersecting-cycle/shared-node callable ownership class, not a node-count-only expansion.
- Focused verification passed with `293/293`; full contract verification passed with `256/256` native pipeline tests and green downstream contract/product-path suites.
- No grammar-contract task status changed; the total audit remains authoritative at `43/43` completed `VJLANG-GRAMMAR-*` entries.

## Batch 959 synchronized evidence (2026-07-15)

- Recorded the cross-module callable alias ownership boundary as the next structural increment after intersecting-cycle coverage.
- Focused native pipeline verification passed `257/257`; full contract verification passed `128 total, 256 passed, 0 failed`, including the product path.
- No grammar-contract checkbox changed: the authoritative audit remains `43/43` complete.
- Do not create a follow-up from node-count growth alone; continue only with a new ownership class.

## Batch 960 synchronized evidence (2026-07-15)

- Recorded the automatic async lifecycle-root integration slice over a shared-node intersecting cycle.
- Focused native runtime verification passed `294/294`; full contract verification passed `128 total, 256 passed, 0 failed`, with native pipeline `257/257` and product path passing.
- The evidence separates async-root release from final dynamic-object cleanup; complete automatic unrooted-graph reclamation remains open.
- No grammar-contract checkbox changed; authoritative status remains `43/43`. The next planned class is mixed payload ownership, not `N+1` graph growth.

## Batch 961 synchronized evidence (2026-07-15)

- Recorded mixed callable/scalar/nested-object/dynamic-array ownership across a shared-node intersecting cycle.
- Focused native runtime verification passed `295/295`; full contract verification passed `128 total, 256 passed, 0 failed`, with native pipeline `257/257` and product path passing.
- No grammar-contract checkbox changed; authoritative status remains `43/43`.
- The next structural class is async/concurrent release ordering for shared mixed payload roots, not another graph-size increment.

## Batch 962 synchronized evidence (2026-07-15)

- Recorded shared mixed payload ownership across async race winner, source release, and canceled loser ordering.
- Focused native runtime verification passed `296/296`; full contract verification passed `128 total, 256 passed, 0 failed`, with native pipeline `257/257` and product path passing.
- No grammar-contract checkbox changed; authoritative status remains `43/43`.
- The next structural class is future_all multi-source partial-cancellation and late-resolution ordering, not another race graph or node-count increment.

## Batch 963 evidence sync (2026-07-15)

- Added native coverage for `future_all` multi-source partial cancellation and late resolution over shared mixed payload roots.
- Verification passed: focused native runtime `297/297`; full contract gate `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- No `VJLANG-GRAMMAR-*` checkbox changed; authoritative status remains `43/43` complete.
- Next evidence class is cross-combinator concurrent settlement and release ordering across `future_all`, `future_then`, and `future_catch`, not same-shape graph growth.

## Batch 964 evidence sync (2026-07-15)

- Added native coverage for cross-combinator concurrent settlement and release ordering across `future_all`, `future_catch`, and `future_then` over shared mixed payload roots.
- Verification passed: focused native runtime `298/298`; full contract gate `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- No `VJLANG-GRAMMAR-*` checkbox changed; authoritative status remains `43/43` complete.
- The next scope must be a newly documented async ownership boundary or the earliest remaining GAP-033 evidence gap, not same-shape graph growth.

## Batch 965 evidence sync (2026-07-15)

- Added native coverage for executor task-argument ownership crossing derived-future cancellation on shared mixed payload roots.
- Verification passed: focused native runtime `299/299`; full contract gate `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- No `VJLANG-GRAMMAR-*` checkbox changed; authoritative status remains `43/43` complete.
- The next scope is automatic reclamation of an unrooted dynamic object graph after async roots are released, not node-count growth.

## Batch 966 evidence sync (2026-07-15)

- Added the automatic last-async-root reclamation contract for unrooted dynamic object/array graphs and updated existing lifecycle regressions.
- Verification passed: focused native runtime `299/299`; full contract gate `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- No `VJLANG-GRAMMAR-*` checkbox changed; authoritative status remains `43/43` complete.
- The next scope is the earliest remaining non-async aggregate escape/lifecycle boundary, not node-count growth.
## Batch 967 evidence (2026-07-15)

- The native interface release boundary now triggers aggregate reclamation after the last interface owner is released, covering a cyclic object/array/closure graph without explicit cleanup.
- Focused verification passed: `300/300`. Full contract verification passed: `128 total, 256 passed, 0 failed`; native pipeline `257/257`.
- The authoritative audit remains the only source of grammar-contract checkbox status: `43/43` `VJLANG-GRAMMAR-*` complete.

## Batch 967 follow-up rule (2026-07-15)

- The next scope must be a distinct remaining non-async ownership boundary, not another graph-size increment.
## Batch 968 evidence (2026-07-15)

- Native closure-returned dynamic aggregates now carry an explicit returned-root owner, preventing premature cleanup while the caller retains the returned value.
- Focused verification passed: `301/301`. Full contract verification passed: `128 total, 256 passed, 0 failed`; native pipeline `257/257`.
- The authoritative audit remains the only grammar-contract status source: `43/43` `VJLANG-GRAMMAR-*` complete.

## Batch 968 follow-up rule (2026-07-15)

- Continue with a distinct remaining non-async ownership boundary, with unknown-callee aggregate escape as the next candidate; do not use same-shape `N + 1` growth.
## Batch 969 evidence (2026-07-15)

- The mixed `any` unknown-callee return surface now has end-to-end evidence for callable, scalar, nested struct, and nested array ownership.
- Focused native pipeline passed `258/258`; full contract passed `128 total, 256 passed, 0 failed`; product pipeline passed `258/258`.
- The authoritative audit remains the only grammar-contract status source: `43/43` `VJLANG-GRAMMAR-*` complete.

## Batch 969 follow-up rule (2026-07-15)

- Continue with a distinct typed unknown-callee or stored aggregate lifecycle boundary; do not use same-shape `N + 1` growth.
## Batch 970 evidence (2026-07-15)

- Typed unknown-callee return transport now has mixed aggregate evidence for callable, scalar, nested struct, and nested array ownership.
- Focused native pipeline passed `259/259`; full contract passed `128 total, 256 passed, 0 failed`; product pipeline passed `259/259`.
- The authoritative audit remains the only grammar-contract status source: `43/43` `VJLANG-GRAMMAR-*` complete.

## Batch 970 follow-up rule (2026-07-15)

- Continue with stored aggregate ownership or another distinct non-async lifecycle boundary; do not use same-shape `N + 1` growth.

## Batch 971 evidence (2026-07-15)

- The documentation scan now records the stored aggregate owner-transfer boundary: only a returned-root value entering a persistent object/array/JSON slot receives a stored runtime owner; ordinary field sidecars do not become global roots.
- Focused native runtime passed `302/302`; focused native pipeline passed `259/259`; full contract passed `128 total, 256 passed, 0 failed`.
- The authoritative audit remains the only grammar-contract status source: `43/43` `VJLANG-GRAMMAR-*` complete.

## Batch 971 follow-up rule (2026-07-15)

- Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`; do not use same-shape `N + 1` growth.

## Batch 972 evidence (2026-07-15)

- The documentation scan now records typed aggregate argument escape through an unknown callee: the call establishes a temporary aggregate root, and a persistent storage write transfers ownership into the stored slot.
- Focused native runtime passed `302/302`; focused native pipeline passed `260/260`; full contract passed `128 total, 256 passed, 0 failed`.
- The authoritative audit remains the only grammar-contract status source: `43/43` `VJLANG-GRAMMAR-*` complete.

## Batch 972 follow-up rule (2026-07-15)

- Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`; do not use same-shape `N + 1` growth.
## Batch 973 synchronization note (2026-07-15)

- Documentation evidence synchronized after successful verification of the
direct known-callee typed aggregate argument lifecycle boundary.
- The implementation now gives direct native calls the same aggregate argument
root protection already used by indirect/interface dispatch.
- Verification: native pipeline `260/260`, native runtime `302/302`, full
contract `128 total, 256 passed, 0 failed`, grammar authority `43/43`.
- This supporting scan does not define checkbox status; the total audit remains
authoritative and GAP-033 remain open.

## Batch 976 synchronization note (2026-07-15)

- Synchronized evidence for multiple storage aliases of one returned aggregate
  graph.
- Stored-root counts are now keyed by aggregate identity, so clearing one slot
  cannot reclaim a graph still held by another slot.
- Verification: native runtime `302/302`, native pipeline `262/262`, full
contract `128 total, 256 passed, 0 failed`, grammar authority `43/43`.
- This supporting scan does not define checkbox status; the total audit remains
authoritative and GAP-033 remain open.

## Batch 974 synchronization note (2026-07-15)

- Synchronized evidence for direct known-callee typed aggregate return values
escaping into public JSON object storage.
- Direct native calls now register typed aggregate return roots before the
following storage operation.
- Verification: focused native pipeline `262/262`, native runtime `302/302`,
full contract `128 total, 256 passed, 0 failed`, grammar authority `43/43`.
- Batch 973's earlier `260/260` evidence did not include its unregistered
direct fixture; Batch 974 corrected the runner and verified both direct
fixtures. This supporting scan does not define checkbox status.

## Batch 975 synchronization note (2026-07-15)

- Synchronized evidence for automatic returned-root transfer when a typed
aggregate enters public object, array, or JSON storage.
- Storage now establishes its own owner before removing the matching returned
root, so no unreachable external release is needed after storage; slot
  replacement and clearing retain the existing release behavior.
- Verification: native runtime `302/302`, native pipeline `262/262`, full
contract `128 total, 256 passed, 0 failed`, grammar authority `43/43`.
- This supporting scan does not define checkbox status; the total audit remains
authoritative and GAP-033 remain open.

## Batch 977 synchronization (2026-07-15)

- Synchronized with the authoritative audit after verification of nested aggregate alias ownership.
- The implementation now tracks recursively reachable aggregate identities for stored roots; no grammar surface or documentation contract changed.
- Verification: native runtime `303/303`, native pipeline `262/262`, full contract `128 total, 256 passed, 0 failed`, grammar sequence `43/43`.

## Batch 978 synchronization (2026-07-15)

- Synchronized with the authoritative audit after verifying post-storage aggregate mutation and late child alias discovery.
- Stored-root lookup now walks the current graph of registered top-level storage handles; no grammar surface or documentation contract changed.
- Verification: native runtime `304/304`, native pipeline `262/262`, full contract `128 total, 256 passed, 0 failed`, grammar sequence `43/43`.
## Batch 979 synchronization (2026-07-15)

- Synchronized with the authoritative audit after verifying aggregate clone/merge result ownership across storage boundaries.
- Clone and merge results now enter the returned-root ownership lane before storage; no grammar surface or documentation contract changed.
- Verification: native runtime `305/305`, native pipeline `262/262`, full contract `128 total, 256 passed, 0 failed`, grammar sequence `43/43`.
## Batch 980 synchronization (2026-07-15)

- Synchronized with the authoritative audit after verifying JSON parse aggregate ownership across storage boundaries.
- Parse-created aggregate results now enter the returned-root ownership lane before storage; no grammar surface or documentation contract changed.
- Verification: native runtime `306/306`, native pipeline `262/262`, full contract completed with zero failures, grammar sequence `43/43`.

## Batch 981 synchronization (2026-07-15)

- Synchronized with the authoritative audit after verifying aggregate child extraction from existing JSON values ​​across getter, path, and storage boundaries.
- Aggregate-only returned-root registration now covers both newly materialized JSON children and existing nested aggregate handles without changing scalar or closure sidecar semantics.
- Verification: native runtime `307/307`, native pipeline `262/262`, full contract completed with zero observed failures, grammar sequence `43/43`.

## Batch 982 synchronization (2026-07-15)

- Synchronized with the authoritative audit after verifying JSON/boxed array slice aggregate ownership across returned, storage, and cleanup boundaries.
- Boxed slice copying now preserves source-slot closure ownership while returned-root tracking prevents premature cleanup and avoids orphan stored roots.
- Verification: native runtime `308/308`, native pipeline `262/262`, full contract completed successfully with VM/native parity, grammar sequence `43/43`.

## Batch 983 synchronization (2026-07-15)

- Synchronized with the authoritative audit after verifying `json.objectKeys` derived aggregate ownership across returned, storage, and cleanup boundaries.
- Object-key enumeration now enters the returned-root ownership lane before storage; no grammar surface or checkbox status changed.
- Verification: native runtime `309/309`, native pipeline `262/262`, full contract completed successfully with VM/native parity, grammar sequence `43/43`.

## Batch 984 synchronization (2026-07-15)

- Synchronized with the authoritative audit after verifying typed JSON aggregate accessor fallback ownership across returned, storage, and cleanup boundaries.
- Newly created fallback object/array results now enter the returned-root ownership lane; no grammar surface or documentation contract changed.
- Verification: native runtime `310/310`, native pipeline `262/262`, full contract completed with exit code `0`, VM/native parity and product-path checks passed, grammar sequence `43/43`.
## Batch 985 synchronization (2026-07-15)

- Synchronized evidence for VM pending-exception aggregate payload rooting across GC.
- `vj_vm_collect_garbage()` now pending marks and chained exception payloads directly; no grammar surface or documentation contract changed.
- Verification: focused VM exception `22/22`, native pipeline `262/262`, full `zig build test-vj-language-contract` exit `0`, grammar authority `VJLANG-GRAMMAR-001..043` at `43/43`.
- This scan is supporting evidence only; the total audit remains the sole task-status authority and `VJLANG-GAP-033` remains open.

## Batch 986 synchronization note (2026-07-15)

- The VM/native lifecycle scan now records iterator-held collection rooting: `vm_mark_object()` marks `VjIterator::collection` across GC.
- This is a runtime ownership fix only; no grammar surface or `VJLANG-GRAMMAR-*` status changed.
- Verification passed: focused VM `46/46`, grammar `43/43`, native pipeline `262/262`, and full `zig build test-vj-language-contract` exit `0`.
- Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`; do not create a same-shape iterator-rooting follow-up.

## Batch 987 synchronization note (2026-07-15)

- Synchronized evidence for the native iterator aggregate collection ownership boundary.
- No grammar surface or authoritative grammar task status changed.
- Focused native runtime: `311/311`; grammar sequence: `VJLANG-GRAMMAR-001..043`, `43/43`; native pipeline: `262/262`; full `zig build test-vj-language-contract`: exit `0`.
- The authoritative audit remains the only status source. The next review must select the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.
## Batch 988 synchronization (2026-07-15)

- Synchronized the native closure environment direct aggregate capture ownership result.
- No grammar surface or `VJLANG-GRAMMAR-*` status changed.
- Verification passed: focused native runtime `312/312`, grammar sequence `43/43`, grammar checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, and full contract exit `0`.
- The total audit remains authoritative for task status; this document records supporting evidence only.
## Batch 989 synchronization (2026-07-15)

- Synchronized with the authoritative audit after successful verification of native closure-cell aggregate ownership mutation.
- No grammar-contract task status changed. Evidence: focused native runtime `313/313`, authoritative grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, full language contract exit `0`.
- Supporting documentation does not override the total audit; the next scope remains the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.

## Batch 990 synchronization (2026-07-15)

- Synchronized with the authoritative audit after successful verification of automatic reclamation for the final non-async stored object/array owner.
- No grammar-contract task status changed. Evidence: focused native runtime `313/313`, authoritative grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, and all three full language contract dependencies exited `0`.
- Supporting documentation does not override the total audit; the next scope remains the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding stored-owner automatic cleanup.

## Batch 991 synchronization (2026-07-15)

- Synchronized with the authoritative audit after successful verification of native landing-pad pending-exception aggregate ownership.
- No grammar-contract task status changed. Evidence: focused native runtime `314/314`, authoritative grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, and all three full language contract dependencies exited `0`.
- Supporting documentation does not override the total audit; the next scope remains the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding native pending-exception ownership.

## Batch 992 synchronization (2026-07-15)

- Evidence synchronized for the native interface-wrapper concrete aggregate ownership boundary.
- The implementation now separates interface-root automatic cleanup protection from ordinary stored-root accounting; the focused runtime suite passed `314/314`, grammar authority remains `43/43`, detailed grammar checks passed `128 total / 256 passed / 0 failed`, native pipeline passed `262/262`, and all three full contract dependencies exited `0`.
- No `VJLANG-GRAMMAR-*` status changed. The next scope remains the earliest distinct non-async GAP-033 lifecycle class, excluding interface-wrapper ownership and same-shape `N + 1` variants.
## Batch 993 evidence (2026-07-15)

- Documentation/implementation scan updated for the distinct interface-in-aggregate-storage ownership boundary under GAP-033.
- The runtime now retains nested interface references and defers cleanup during aggregate field replacement; focused regression and full contract checks passed.
- Status authority remains the total audit; no `VJLANG-GRAMMAR-*` status changed.

## Batch 994 synchronization note (2026-07-15)

- Synchronized the distinct interface returned-root ownership boundary under GAP-033.
- LLVM pointer-return results now pass through the native returned-value ownership lane, and aggregate storage transfer releases the returned interface owner only after storage ownership is established.
- Focused native runtime `316/316`, grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, and language/module/editor checks all passed.
- The total audit remains authoritative; no `VJLANG-GRAMMAR-*` status changed.

## Batch 995 synchronization note (2026-07-15)

- Synchronized the interface-dispatch aggregate-return ownership boundary under GAP-033.
- `vj_native_interface_call_values` now closes the returned-root gap without duplicate registration when the callable path already owns the result.
- Focused native runtime `317/317`, grammar `43/43`, detailed checker `128 total / 256 passed / 0 failed`, native pipeline `262/262`, and language/module/editor checks all passed.
- The total audit remains authoritative; no `VJLANG-GRAMMAR-*` status changed.

## Batch 996 synchronization note (2026-07-15)

- Added the distinct variadic unknown-callee aggregate escape evidence: a mixed aggregate with nested array and callback payload crosses `any...`, is stored by the callee, and remains callable after the forwarder returns.
- No runtime/lowering change was required; native variadic packing and argument-root ownership passed the new case.
- Verification passed: native runtime `317/317`, native pipeline `263/263`, detailed grammar `128 total / 256 passed / 0 failed`, full language contract exit `0`, module/inheritance and editor grammar checks exit `0`.
- The authoritative audit remains the sole status source. No `VJLANG-GRAMMAR-*` checkbox changed; `VJLANG-GAP-033` remains open.

## Batch 997 synchronization note (2026-07-15)

- Synchronized the closure-environment final-owner reclamation boundary under GAP-033.
- Final native closure release now reaches automatic no-root aggregate cleanup; nested dynamic-object mutation defers cleanup until its ownership transaction is complete.
- Verification passed: native runtime `318/318`, native pipeline `263/263`, detailed grammar `128 total / 256 passed / 0 failed`, full language contract exit `0`, module/inheritance and editor checks grammar exit `0`.
- The authoritative audit remains the sole status source. No `VJLANG-GRAMMAR-*` status changed; GAP-033 remains open.

## Batch 998 synchronization note (2026-07-15)

- Synchronized the closure-cell final-owner automatic reclamation boundary under GAP-033.
- The regression verifies that a captured aggregate stored in a closure cell is reclaimed when the final closure environment releases the cell owner, without an explicit global cleanup call.
- Verification passed: native runtime `319/319`, native pipeline `263/263`, detailed grammar `128 total / 256 passed / 0 failed`, grammar authority `43/43`, and full language/module/editor contract execution completed without observed failures.
- The authoritative audit remains the sole status source. No `VJLANG-GRAMMAR-*` status changed; GAP-033 remains open.

## Batch 999 synchronization (2026-07-15)

- Synchronized evidence for the raw dynamic-object runtime-only closure sidecar replacement/removal transaction boundary.
- Root fix: `src/runtime/vj_native_runtime.cpp` now keeps raw dynamic-object mutation inside the non-cleaning ownership transaction until release and field writeback/clear are complete.
- Regression and verification: focused native runtime `320/320`; grammar authority `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full contract completed without observed failures.
- This document is supporting evidence only. The total audit remains the sole status authority; no grammar-contract checkbox changed and `VJLANG-GAP-033` remains open.
- Continue with the earliest distinct non-async lifecycle class; do not reopen raw dynamic-object sidecar transactions or add same-shape `N + 1` variants.

## Batch 1000 synchronization (2026-07-15)

- Synchronized evidence for the raw legacy `VjDynArray` runtime-only closure sidecar replacement transaction boundary.
- Root fix: `src/runtime/vj_native_runtime.cpp` now keeps legacy dynamic-array mutation inside a non-cleaning ownership transaction until sidecar release and replacement writeback complete.
- Regression and verification: focused native runtime `321/321`; grammar authority `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full contract completed without observed failures.
- This document is supporting evidence only. The total audit remains the sole status authority; no grammar-contract checkbox changed and `VJLANG-GAP-033` remains open.
- Continue with the earliest distinct non-async lifecycle class; do not reopen raw array/object sidecar transactions or add same-shape `N + 1` variants.

## Batch 1001 synchronization (2026-07-15)

- Synchronized the VM host-call aggregate returned-root ownership boundary under GAP-033.
- `vj_vm_call_value()` now keeps heap-backed returned values ​​marked after they leave the VM stack; `vj_vm_push()` transfers ownership into the VM stack and host code releases external results with `vj_vm_release_returned_value()`.
- Regression and verification: `vm_returned_aggregate_root`; focused VM `47/47`; grammar authority `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full contract exit `0`.
- This document is supporting evidence only. The total audit remains the sole status authority; no grammar-contract checkbox changed and `VJLANG-GAP-033` remains open.
- Continue with the earliest distinct non-async lifecycle class; do not reopen VM returned-root ownership or add same-shape `N + 1` variants.

## Batch 1002 synchronization (2026-07-15)

- Synchronized the VM reset lifecycle release boundary for host-call aggregate returned roots under GAP-033.
- `vj_vm_reset()` now clears returned-root ownership introduced by Batch 1001, so reset no longer retains aggregate results from the previous VM state.
- Regression and verification: `vm_reset_releases_returned_aggregate_root`; focused VM `48/48`; grammar authority `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full contract exit `0`.
- This document is supporting evidence only. The total audit remains the sole status authority; no grammar-contract checkbox changed and `VJLANG-GAP-033` remains open.
- Continue with the earliest distinct non-async lifecycle class; do not reopen VM reset returned-root release or add same-shape `N + 1` variants.

## Batch 1003 synchronization (2026-07-15)

- Batch 1003 closed the distinct VM reset pending-exception aggregate lifecycle boundary at the owning VM layer; this is not a new grammar surface and does not change any `VJLANG-GRAMMAR-*` status.
- Focused VM verification passed `49/49`; full contract verification passed with detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and exit `0`.
- The authoritative audit remains the only task-status source. `VJLANG-GAP-033` remains open; follow-up scope must select a distinct non-async boundary and must not grow a same-shape `N + 1` graph.

## Batch 1004 synchronization (2026-07-15)

- Synchronized the distinct VM iterator reset lifecycle evidence under GAP-033. Batch 986 already covered GC retention while an iterator remains rooted; Batch 1004 covers reset removing that root and subsequent collection of the iterator plus its collection.
- Added `vm_reset_releases_iterator_collection_root`; focused VM verification passed `50/50`.
- Full contract verification passed with detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and exit `0`.
- The total audit remains the only task-status source. No `VJLANG-GRAMMAR-*` status changed and `VJLANG-GAP-033` remains open.

## Batch 1005 synchronization (2026-07-15)

- Synchronized the distinct VM closure/upvalue/aggregate reset lifecycle evidence under GAP-033. The closure GC path already marks the function, upvalue, and closed aggregate recursively; Batch 1005 covers reset removing the closure root and subsequent reclamation.
- Added `vm_reset_releases_closure_upvalue_aggregate_root`; focused VM verification passed `51/51`.
- Full contract verification passed with detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and exit `0`.
- The total audit remains the only task-status source. No `VJLANG-GRAMMAR-*` status changed and `VJLANG-GAP-033` remains open.

## Batch 1006 synchronization (2026-07-15)

- Synchronized the distinct VM object-field aggregate reset lifecycle evidence under GAP-033. The VM GC already traverses object fields recursively; Batch 1006 covers reset removing the object root and subsequent reclamation of its nested aggregate graph.
- Added `vm_reset_releases_object_field_aggregate_root`; focused VM verification passed `52/52`.
- Full contract verification passed with detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and exit `0`.
- The total audit remains the only task-status source. No `VJLANG-GRAMMAR-*` status changed and `VJLANG-GAP-033` remains open.
## Batch 1007 synchronization (2026-07-15)

- Synchronized the distinct VM interface-wrapper concrete aggregate reset lifecycle evidence under GAP-033. The VM GC already traverses interface concrete data recursively; Batch 1007 covers reset removing the interface root and subsequent reclamation of its concrete aggregate graph.
- Added `vm_reset_releases_interface_concrete_aggregate_root`; focused VM verification passed `53/53`.
- Full contract verification passed with detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and exit `0`.
- The total audit remains the only task-status source. No `VJLANG-GRAMMAR-*` status changed and `VJLANG-GAP-033` remains open.

## Batch 1008 synchronization (2026-07-15)

- Synchronized the distinct active VM call-frame closure -> closed upvalue -> aggregate lifecycle evidence under GAP-033. The existing VM mark path already traverses call-frame closures recursively; Batch 1008 covers survival while the call frame is the sole owner and reclamation after frame removal.
- Added `vm_gc_preserves_call_frame_closure_aggregate_root`; focused VM verification passed `54/54`.
- Full contract verification passed with detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and exit `0`.
- The total audit remains the only task-status source. No `VJLANG-GRAMMAR-*` status changed and `VJLANG-GAP-033` remains open.

## Batch 1009 synchronization (2026-07-15)

- Synchronized the distinct VM global binding -> nested aggregate lifecycle evidence under GAP-033. The existing VM mark path already traverses global values ​​recursively; Batch 1009 covers retention while the global is the sole owner and reclamation after replacement with `null`.
- Added `vm_gc_preserves_global_aggregate_root`; focused VM verification passed `55/55`.
- Full contract verification passed with detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and exit `0`.
- The total audit remains the only task-status source. No `VJLANG-GRAMMAR-*` status changed and `VJLANG-GAP-033` remains open.

## Batch 1010 synchronization (2026-07-15)

- Synchronized the distinct VM stdlib middleware-error external map -> aggregate details lifecycle evidence under GAP-033. The existing `vj_stdlib_net_mark_roots()` path already marks middleware detail values; Batch 1010 covers retention after VM-stack escape and reclamation after record clear plus returned-root release.
- Added `vm_gc_preserves_middleware_error_details_root`; focused VM verification passed `56/56`.
- Full contract verification passed with detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and exit `0`.
- The total audit remains the only task-status source. No `VJLANG-GRAMMAR-*` status changed and `VJLANG-GAP-033` remains open.
## Batch 1011 synchronization (2026-07-15)

- Synchronized the distinct VM active pending-exception -> nested aggregate lifecycle evidence under GAP-033. The existing VM mark path already traverses current and chained exception payloads; Batch 1011 covers retention during active GC and reclamation after exception clear.
- Added `vm_gc_preserves_pending_exception_aggregate_root`; focused VM verification passed `57/57`.
- Full contract verification passed with detailed grammar `128 total / 256 passed / 0 failed`, native pipeline `263/263`, and exit `0`.
- The total audit remains the only task-status source. No `VJLANG-GRAMMAR-*` status changed and `VJLANG-GAP-033` remains open.
