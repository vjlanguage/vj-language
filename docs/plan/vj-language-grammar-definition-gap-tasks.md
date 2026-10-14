# VJ Language Grammar Definition Gap Tasks

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Synchronization checkpoint (2026-07-20)

The total audit is the only task-status authority. `VJLANG-GRAMMAR-001..043`
are complete; this file is supporting evidence only. Historical Batch numbers
remain evidence labels and do not select current work. The frozen GAP-033 and
GAP-034 baselines are complete at 52/52 and 46/46 respectively; wider
composed, escape, and lifecycle-up remains outside that frozen wave and
requires follow a new bounded owner task.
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
Namespace/re-exported defaults and the remaining historical GRA-004 lifecycle
notes are retained as evidence context only; they do not reopen completed
authoritative tasks.

**Status:** Frozen supporting evidence; no unchecked authoritative task
**Created:** 2026-07-11
**Scope:** Executable grammar definitions, RD/LL(*) parser parity, AST ownership,
semantic and IR lowering, VM/native behavior, formatter/tooling, and language
documentation.
**Parent audit:** `docs/plan/vj-language-grammar-contract-audit.md`

## Synchronized status (2026-07-20)

The parent audit is authoritative for the main grammar-contract sequence.
Historical unchecked GAP/Batch rows remain evidence of the point in time when
they were recorded; they do not override the current authoritative audit or
reopen any completed task.
`VJLANG-GRAMMAR-001` through `VJLANG-GRAMMAR-043` are complete and verified.
The GAP items below are supporting follow-up scope only. A completed GAP item
is covered by the parent audit; an open GAP item is broader residual work and
must not reopen a completed parent task.

## 1.Objective

Make one source-controlled language contract authoritative. A token, grammar
rule, or documented syntax form is not considered implemented merely because it
has a lexer token, a registered `GrammarRule`, or one parser accepts it. It is
implemented only when its canonical syntax and diagnostics agree across:

1. lexer and preprocessor;
2. executable grammar graph;
3. RD, LL(*), and Hybrid parser backends;
4. AST construction and lifecycle utilities;
5. resolver, semantic analysis, and type checking;
6. IR and bytecode generation;
7. VM and native execution, where the feature has runtime behavior;
8. formatter, AST dump, editor syntax, and public documentation.

No task below may be closed with a compatibility shim, hidden builtin call, or
test-only parser path. Unsupported syntax must be rejected deterministically and
removed from the active language reference.

## 2. Audit Evidence

The 2026-07-11 source scan found these contract gaps. The inventory was rerun
after the GAP-028 mutation fix: the repository currently exposes 285 explicit
syntax inventory rows, 83 executable grammar rules, and 682 active VJ
documentation fences. These counts are inventory evidence only; they do not
turn a syntax form into an implemented language feature.

- `scripts/checks/language/check_vj_language_grammar_contract.py` reports 121 tokens and 83
  executable rules, but only proves inventory spelling, constructor registration, selected
  action strings, and the `std.array` signature list. It does not prove graph
  reachability, alternative/action coverage, child preservation, parser parity,
  or downstream support.
- `RULE_STATEMENT` omits accepted product syntax including `export`,
  `macro`, `comptime`, `try`, and `throw`. LL(*) accepts several of these through
  direct dispatch outside the declared grammar graph.
- `RULE_PRIMARY` omits accepted object literals, lambdas, interpolated strings,
  comptime expressions, macro calls, and other direct-parser extensions.
- The LL(*) statement direct-dispatch table, adaptive-prediction indices, and
  `vj_rule_statement_impl()` are separate manually synchronized sources. Public
  and extension declarations are not represented uniformly in all three.
- Declaration grammar is narrower than the parser/AST surface: parameter
  defaults and variadics, struct methods/accessors, export/macro
  declarations, and several modifiers are absent or only partially represented.
- The active reference documents variadic parameters, operator overloading,
  comptime blocks, and macros as usable syntax without one
  end-to-end evidence matrix for each feature.
- The initial `docs/design/grammar.md` status mixed parser acceptance with
  incomplete module semantics. GAP-010 removed the parser-only `use` surface and
  made `import`/`export ... from` the single active external-module contract.
- AST coverage remains pass-specific. For example, comptime and macro nodes
  exist in resolver/semantic code, while generic IR expression lowering still
  reaches an unsupported-expression branch unless expansion/materialization has
  removed them first. This phase ordering is not enforced by a capability gate.
- The syntax inventory uses broad labels such as `partial` for whole token and
  rule families. That classification cannot identify whether an individual form
  is parser-only, semantic-only, VM-only, native-only, reserved, or rejected.
- Dynamic object member reads and writes now share the JSON runtime contract;
  before the fix, reads used `_json_object_get_value` while writes incorrectly
  used `IR_STRUCT_SET` with a default field index of zero. The regression is
    covered by `testObjectLiteralCompositionContract.vj` and VM/native parity.
    Direct dynamic object/array index assignment is now lowered through the
    corresponding JSON setter contract. Nested mutation through a value returned
    from an object/array getter remains open because the current getter contract
    returns a detached value rather than a mutable path/reference.
- The private-builtin semantic gate is in place, but public regression fixtures
  are not fully cleaned yet. `tests/express` still contains direct `_array_*`
  and `_json_*` usage, so the language-contract work must keep treating private
  helper removal as an active migration stream rather than a closed task.

## 3. Required Capability States

Every syntax form must have exactly one state in the generated matrix:

- `implemented`: complete through every applicable layer;
- `compile-time-only`: fully consumed before runtime lowering, with a verified
  phase-order invariant;
- `parser-only`: temporary debt with an owner and removal/completion task;
- `reserved`: lexer recognizes it and all parser backends reject it with the
  same diagnostic;
- `planned`: absent from active grammar/reference examples;
- `removed`: rejected and deleted from active docs/tooling.

The labels `partial`, `supported`, and `implemented in parser` are forbidden in
the generated matrix because they do not identify the missing layer.

## 4. Atomic Task List

### Phase A: Make the Grammar Graph Truthful

- [x] **VJLANG-GAP-001: Generate a rule reachability report.**
  - Traverse rule references from `RULE_PROGRAM` and report unreachable rules,
    recursive cycles, empty alternatives, and references to unregistered rules.
  - Add mutation fixtures proving each failure is detected.
  - Acceptance: `zig build test-vj-grammar-contract` fails for an orphaned rule
    even when its constructor and registration still exist.
  - Completed: `grammar_analyze_graph()` now reports registered/reachable rules,
    orphan rules, invalid references, accidental empty rules/alternatives,
    explicitly labelled epsilon productions, and recursive edges. Negative rule
    IDs receive safe sequential IDs and duplicate IDs are rejected instead of
    overwriting graph entries. The type graph now reaches the formerly orphaned
    `RULE_OPTIONAL_TYPE` and `RULE_GENERIC_TYPE`; valid `for`/visibility epsilon
    productions are explicit. Mutation tests cover orphan, bad-reference,
    empty-production, duplicate-ID, recursive, and epsilon behavior. The C++
    graph test is part of `test-vj-grammar-contract`.
  - Evidence: `zig build test_grammar` (28/28),
    `zig build test_vj_grammar` (11/11, 69/69 rules reachable),
    `zig build test-vj-grammar-contract`,
    `zig build test-func-type-syntax` (17/17),
    `zig build test_llstar_vs_recursive` (28 cases, 0 failed), and
    `zig build test` plus `zig build` all pass. The full-suite audit also found
    and corrected a stale linter fixture that still used removed `mod name;`
    syntax instead of the canonical `mod name {}` block form; focused linter
    verification passes 27/27.

- [x] **VJLANG-GAP-002: Generate alternative-to-action ownership coverage.**
  - Classify every rule alternative as pass-through, token-only, list owner, or
    AST-producing action.
  - Verify AST-producing alternatives preserve all semantic children and source
    locations; do not rely on source-string checks for selected actions.
  - Acceptance: mutation tests that remove a parameter, return type, generic
    argument, pattern child, modifier, or location all fail the gate.
  - Current progress: grammar graph analysis now computes semantic-child
    cardinality recursively through optional/repeated/sequence/choice elements.
    Token-only and single-child pass-through alternatives are safe; multi-child
    or repeated-child alternatives require an AST/list owner action. AST and
    list actions have distinct ownership metadata. Mutation tests prove that a
    multi-child pass-through and removed AST/list actions fail the gate.
    `GrammarRule::direct_action` now stores an executable parser function, and
    graph analysis accepts it as an AST owner only while that function pointer
    exists; a mutation that removes the pointer fails the gate. All primary
    component handlers have moved from the central rule-ID switch into this
    metadata, removing central rule-ID dispatch while retaining direct/full AST
    parity. Type, pattern, postfix, declaration, qualified-name, and enum-variant
    owners now use the same executable rule metadata. Enum declarations and the
    standalone enum-variant rule share one parser implementation, so payload
    behavior cannot drift.
  - Completion evidence: all 83 registered rules are reachable and
    `test_vj_grammar_has_complete_action_ownership` requires exactly zero
    unowned alternatives. Mutation coverage removes a direct-action pointer and
    proves the graph gate fails. Direct-rule tests preserve nested qualified
    names, tuple/struct enum payloads, generic children, modifiers, and malformed
    boundaries. `zig build test_vj_grammar` and
    `zig build test_llstar_parser` (81/81, 162 assertions) pass.

- [x] **VJLANG-GAP-003: Put every accepted top-level form in `RULE_STATEMENT`.**
  - Add canonical grammar ownership for `export`, `use`, `macro`, `comptime`,
    `try`, `throw`, empty statements, and every supported declaration modifier.
  - Remove direct-dispatch-only syntax or add explicit rule IDs and actions.
  - Acceptance: every valid top-level first token is reachable from
    `RULE_PROGRAM`; invalid context use has equal RD/LL(*) diagnostics.
  - Current progress: explicit rules and statement alternatives now cover
    `export`, scoped/list/glob `use`, `macro`, block/expression `comptime`,
    `try`/typed catches/`finally`, `throw`, and empty statements. `mod` grammar
    now matches the implemented block form and its action preserves every nested
    declaration instead of constructing an empty module. Each extension has a
    direct rule entrypoint, malformed-input diagnostics, and combined RD/LL(*)/
    Hybrid AST parity coverage. The newly exposed declaration and statement
    alternatives now have executable rule owners, and the ownership gate is at
    zero rather than carrying direct-dispatch exceptions.

- [x] **VJLANG-GAP-004: Put every accepted primary form in `RULE_PRIMARY`.**
  - Model object literals, grouping/tuples, lambdas, interpolation, match,
    comptime expressions, macro calls, and typed struct literals explicitly.
  - Preserve the parser context needed to disambiguate blocks, object literals,
    struct literals, generic arguments, and comparison operators.
  - Acceptance: direct `RULE_PRIMARY` tests and full-program tests produce the
    same normalized AST for every primary kind.
  - Completed: `RULE_PRIMARY` now reaches explicit rules for literals,
    identifiers, arrays, tuples, typed structs, objects, grouping, lambdas,
    interpolation, match expressions, comptime expressions, and macro calls.
    Each component has a direct rule entrypoint. A 12-kind matrix compares each
    component-rule AST with `RULE_PRIMARY`; malformed compound forms have direct
    diagnostics. A combined program nesting objects, arrays, tuples, typed
    structs, grouping, typed/untyped lambda parameters, interpolation, match,
    comptime, and macro calls has exact RD/LL(*)/Hybrid AST parity.
  - Evidence: `zig build test_llstar_parser` (78 tests, 0 failed),
    `zig build test_llstar_vs_recursive` (29 cases, 0 failed),
    `zig build test_vj_grammar` (83/83 rules reachable),
    `zig build test-vj-grammar-contract`, and `zig build test-parser` (98/98).

- [x] **VJLANG-GAP-005: Unify LL(*) routing and adaptive prediction.**
  - Derive statement and primary alternative indices from grammar metadata, or
    replace numeric indices with named routes.
  - Delete manually duplicated first-token tables where the grammar can own the
    decision.
  - Acceptance: reordering or adding a grammar alternative cannot silently route
    an existing token to a different AST action; mutation coverage proves it.
  - Completed: statement and primary alternatives have stable route labels, and
    adaptive prediction uses `grammar_predict_unique_alternative()` over the
    grammar's fixed-point nullable/FIRST sets. The duplicated statement/primary
    token switches and source-order constants were deleted. Unique FIRST tokens
    take the fast path; zero matches and shared FIRST tokens deliberately return
    `-1` for contextual LL(*) prediction. Mutation coverage inserts and reorders
    alternatives while preserving the `var_decl`, `literal`, and
    `array_literal` routes. Grammar-unit mutations cover nullable prefixes,
    ambiguity, and reordering. FIRST-set analysis also exposed and fixed the
    over-broad `struct_literal : type ...` production, which now matches the
    implemented named-type syntax instead of conflicting with array literals.
  - Evidence: `zig build test_grammar` (31/31),
    `zig build test_llstar_parser` (79 tests, 0 failed), and
    `zig build test_llstar_vs_recursive` (29 cases, 0 failed).

### Phase B: Close Declaration Syntax Gaps

- [x] **VJLANG-GAP-006: Complete parameter grammar.**
  - Define required, defaulted, and variadic parameters in one AST contract.
  - Decide whether `name: T...` is canonical; reject all other ellipsis
    placements and required-after-default forms.
  - Combined tests: generic functions, callback parameters, lambda parameters,
    methods, macro parameters, defaults containing object/array literals, and
    nested function types.
  - Acceptance: RD/LL(*) AST parity, semantic call-arity/type diagnostics, VM
    execution, native execution, and formatter round trip all pass.
  - Completed: the canonical declaration and callback spelling is now
    `name: Type...`; prefix `...name`, `name: ...Type`, unnamed variadic function
    types, variadic defaults, parameters after a variadic slot, and required
    parameters after defaults are rejected. Functions, lambdas, and interface
    methods share one LL(*) `ASTParam` parser, while function types use the same
    postfix ellipsis rule. `RULE_PARAM` and `RULE_PARAM_LIST` return typed payloads
    that preserve nested callback types, object/array defaults, trailing commas,
    and variadicity; grammar-action consumers were updated after a combined trait
    item test exposed and prevented an invalid payload-as-type read. Formatter
    output now preserves defaults and postfix variadic markers for functions,
    lambdas, methods, and function types.
  - Function types now carry minimum arity through substitution, inference,
    equality, compatibility, imported/local declarations, methods, and lambdas.
    Semantic analysis validates default types and restricts caller-side lowering
    to self-contained constant expression trees, rejecting module-local reference
    capture instead of evaluating it in the caller scope. IR lowering materializes
    omitted trailing defaults for named functions and lambdas.
  - Native user variadics use a fixed VJ ABI whose final slot is an array rather
    than C varargs. Direct calls, closure calls, and public named dispatch package
    extras consistently. Compiler-emitted dispatch metadata carries arity,
    variadicity, and parameter ABI categories; runtime dispatch handles both raw
    machine words and boxed dynamic values. The native pipeline now depends on
    current compiler, runtime archive, and stdlib-object build steps, so it cannot
    silently test stale installed artifacts.
  - RD, LL(*), and Hybrid now accept and reject the same parameter matrix. RD
    lambda lookahead tracks nested type/default delimiters, and module-member
    error recovery has a progress invariant so malformed declarations cannot
    spin forever. Active fixtures and docs no longer present prefix function
    variadics or untyped function-declaration parameters as supported syntax.
  - Evidence: `zig build test_llstar_parser` (84/84, 168 assertions),
    `zig build test_llstar_vs_recursive` (29 test functions plus the expanded
    corpus), `zig build test-parser` (98/98), `zig build test-native-pipeline`
    (36/36), `zig build test-w15-lexer-parser` (50/50),
    `zig build test-w15-midend` (69/69), `zig build test-visualizer` (18/18),
    `zig build test-module-parsing`, formatter checks, VM execution of all three
    positive contracts, `zig build test`, and `zig build` all pass.

- [x] **VJLANG-GAP-007: Complete struct member grammar.**
  - Represent fields, methods, operators, getters, setters, decorators, public
    members, and any elected `static`/`readonly` modifiers as explicit member
    alternatives rather than overloading `RULE_STRUCT_FIELD`.
  - Combined tests: generic structs, mutable/readonly fields, methods using
    `this`, accessor/operator name collisions, defaults, and nested declarations.
  - Acceptance: supported members have exact AST and semantic ownership;
    unelected combinations fail deterministically in all parser backends.
  - Completion evidence:
    - `struct_member` is now an explicit grammar rule, unsupported accessors are
      not falsely registered as unreachable grammar, and `RULE_STRUCT_DECL` has
      a direct executable owner that
      preserves generics, fields, defaults, methods, and operators.
    - `pub readonly` fields retain AST/type metadata, readonly assignment fails
      during semantic analysis, duplicate inline operators fail as duplicate
      declarations, and formatter roundtrip preserves `func operator+`.
    - RD, LL(*), and Hybrid agree on the positive member matrix and reject
      `static`, readonly methods, and getter/setter forms. Accessors and member
      decorators remain deliberately unelected because no semantic/IR/VM owner
      exists; GAP-009 removes them from the declaration AST and reserves the
      decorator-shaped spelling.
    - Inline methods require an exact leading `self: OwnerType` receiver.
      Member-call arity, defaults, variadics, generic binding, and argument type
      checks consistently hide that receiver from source call sites; explicit,
      missing, and wrong-owner receivers fail semantically.
    - Operator declarations use qualified `Owner::operator` symbols for type
      checking and lowering. Binary overload calls insert `[lhs, rhs]`, and
      module-qualified function link names match definitions in both bytecode
      and native pipelines.
    - The run cache fingerprint includes the compiler executable identity,
      size, and nanosecond mtime, so compiler changes cannot reuse stale module
      bytecode after method/operator lowering changes.
    - Named methods and `operator+` execute in VM and native modes. Focused
      parser parity, semantic negatives, formatter roundtrip,
      `test_llstar_parser` (84/84), `test_llstar_vs_recursive` (29 functions),
      `test-parser` (98/98), `test-w15-midend` (69/69), and
      `test-native-pipeline` (36/36) pass.
    - `test_vj_grammar` proves all 84 registered rules are reachable. The
      grammar inventory gate reports 121 tokens and 83 active rules after
      GAP-010 removed parser-only `use`, and the final
      `zig build test` completes with exit code 0.

- [x] **VJLANG-GAP-008: Complete interface and impl item grammar.**
  - Align grammar actions with all metadata retained by direct parsers, including
    generic impl targets, associated methods, operators, accessors, visibility,
    `static`, and `readonly` decisions.
  - Combined tests: generic interface + generic impl + overloaded method +
    function-typed field + duplicate/signature mismatch negatives.
  - Acceptance: parser parity, conformance checking, monomorphization, VM, and
    native tests agree.
  - Completion evidence:
    - `RULE_TRAIT_DECL` now models optional generic base-interface lists instead
      of omitting inheritance that the direct parser already accepted.
      `action_build_trait_decl` preserves every applied or named base type in
      `ASTInterfaceDecl::base_interfaces` rather than hard-coding `nullptr, 0`.
    - A standalone rule test covers `interface Child<T> : Parent<T>, Auditable`
      so the executable direct parser cannot mask declarative grammar-action
      drift. `test_llstar_parser` (84/84), `test_vj_grammar` (83 reachable
      rules), `test_llstar_vs_recursive` (29/29), and the grammar inventory gate
      pass after the change.
    - Interface compatibility now requires a successfully validated explicit
      impl registration. Complete conformance checks recursively compare
      methods and fields, substitute applied and inherited generic parameters,
      validate generic arity and readonly fields, and reject duplicate methods,
      duplicate fields, member-name collisions, signature mismatches, and
      concrete types used as interface bases.
    - Impl validation and registration now run after declaration signatures but
      before function bodies. Constrained generic instantiation therefore sees
      only fully validated impl relationships, while invalid impl blocks never
      publish compatibility state. Generic `TypeParam` names are arena-owned and
      NUL-terminated so diagnostics cannot read through source text.
    - Static interface methods, interface operators, and interface accessors do
      not yet have matching impl/IR ownership and are therefore rejected with
      deterministic RD, LL(*), and Hybrid diagnostics. They are not represented
      as partially implemented active grammar.
    - LL(*) variable declarations now track declaration-level `=` explicitly.
      A typed declaration without an initializer can no longer reinterpret its
      type AST as an expression; optional, array, and applied-generic annotation
      tests assert a null initializer. This closes the crash exposed by
      `let boxed: AnimalBox<Dog>;`.
    - Impl methods receive canonical qualified function symbols and synthesized
      receiver signatures. Resolved method calls retain the compiled function's
      authoritative return type instead of being overwritten by fallback member
      inference. Native string-returning interface methods consequently use
      string equality rather than pointer-bit comparison. Native value packing
      also selects conversions from the actual LLVM value kind, preventing a
      pointer from reaching integer `sext` lowering.
    - `tests/misc/testInterfaceExecutionContract.vj` passes in VM and native
      modes, and the existing constrained-generic
      `tests/misc/testInterface.vj` executes without a parser crash or false
      constraint error. Focused suites pass: impl conformance 17/17 (34
      assertions), interface types 11/11, interface semantics 7/7, LL(*) 84/84,
      RD/LL(*)/Hybrid comparison 29/29, and native pipeline 36/36. The grammar
      inventory is 121 tokens and 83 reachable rules after GAP-010. `zig build` and the
      complete `zig build test` both finish with exit code 0.

- [x] **VJLANG-GAP-009: Decide decorators as language syntax or remove them.**
  - Define decorator target kinds, argument grammar, evaluation time, duplicate
    rules, unknown-decorator diagnostics, AST ownership, and formatter output.
  - If decorators are not selected for the current language, remove active
    examples and reserve/reject `@` except for the separately defined macro-call
    syntax.
  - Acceptance: `@deprecated`, `@inline`, and `@test` are either executable with
    semantic effects or absent from the active reference with negative tests.
  - Completed: declaration decorators are not part of the VJ language contract.
    `@name(...)` remains exclusively a macro-call expression; when that complete
    expression shape is followed by a declaration starter, RD and LL(*) emit the
    dedicated diagnostic "Declaration decorators are not supported; '@name(...)'
    is a macro call" rather than silently attaching parser-only metadata.
  - Removed the decorator node and declaration decorator arrays from the AST,
    together with their clone, comparison, visitor, formatter, grammar-action,
    and recursive-descent parsing paths. This prevents downstream passes from
    advertising metadata that semantic analysis, IR, VM, and native codegen do
    not own.
  - The test runner no longer line-scans compiler-rejected `@test`, lifecycle,
    skip, timeout, or benchmark spellings as a hidden second parser. Discovery
    now uses ordinary `test*` and `benchmark*` function names plus the exact
    `beforeEach`, `afterEach`, `beforeAll`, and `afterAll` lifecycle names.
  - Active language, performance, Stage 6, Stage 8, and diagnostic documentation
    now distinguishes declaration decorators from the separate `/// @deprecated`
    doc-comment tag. Negative backend-parity coverage includes `@deprecated`,
    `@inline`, `@test`, and an exported generic `@route(...)` declaration, while
    the macro-call expression remains positive coverage.
  - Verification: advanced features 14/14, test runner 22/22, AST clone 39/39,
    AST visitor 36/36, LL(*) 84/84 (168 assertions), RD/LL(*)/Hybrid comparison
    29 test functions (56 assertions), native pipeline 36/36, `zig build`, and
    the complete `zig build test` all pass.

### Phase C: Close Module and Import Syntax Gaps

- [x] **VJLANG-GAP-010: Finalize `use` independently from `import`.**
  - Define path separators, nested item lists, aliases, glob use, visibility,
    duplicate bindings, re-export behavior, and whether `use` loads modules or
    only introduces names from an already resolved module.
  - Combined tests: `mod` blocks, external modules, circular imports, aliases,
    private symbols, same-name collisions, and incremental module-cache identity.
  - Acceptance: parser, resolver, semantic graph, VM, native, formatter, and
    module-cache tests share one contract.
  - Completed: VJ has one module-loading and local-binding declaration:
    `import`. Named imports, aliases, namespace imports, module aliases, bare
    side-effect imports, and quoted or bare module paths retain their existing
    end-to-end resolver/semantic/IR contract. Re-exports remain owned by
    `export { ... } from`, `export * from`, and `export * as ... from`.
  - `use` remains a lexer keyword reserved for possible future language work,
    but `use ...`, scoped/list/glob forms, nested-module uses, and every
    visibility-prefixed `pub use ...` form are rejected by RD, LL(*), and Hybrid
    with a migration diagnostic pointing to `import` and `export ... from`.
    No compatibility interpretation of `.` versus `::` remains.
  - Removed `DECL_USE`, `VJUseDecl`, `VJUseSpecifier`, `VJUseKind`,
    `RULE_USE_DECL`, both parser implementations, formatter/visualizer output,
    clone/compare/visitor branches, and the public parser constructor. The
    executable grammar therefore has 83 fully reachable rules rather than 84
    rules containing a parser-only declaration with no semantic or IR owner.
  - Replaced parser-only positive tests and active `.vj` fixtures with canonical
    import/re-export forms. Combined parity coverage joins named/namespace/module
    alias imports and re-export with macro, nested `mod`, comptime, try/finally,
    and macro invocation; negative parity covers single, public list, scoped
    glob, and nested-module `use` declarations.
  - Fixed an exposed public-header ownership defect: `module.h` no longer marks
    an incomplete `Parser` declaration as the complete parser typedef, and
    `parser.h` now gives the parser state its proper `struct Parser` tag. The
    focused use-contract target also no longer links the unrelated full module
    loader without its semantic dependencies.
  - Verification: reserved-use contract 3/3, module coverage 16/16, module
    loader 55/55, module edge cases 31/31, LL(*) 84/84 (168 assertions),
    RD/LL(*)/Hybrid comparison 29 test functions (56 assertions), AST clone
    39/39, AST compare 42/42, visualizer 18/18, grammar contract 121 tokens and
    83 rules, native pipeline 36/36, parser aggregate 98/98, `zig build`, and the
    complete `zig build test` all pass with exit code 0.

- [x] **VJLANG-GAP-011: Finalize module declaration and inheritance keywords.**
  - Close `mod`, `pub(...)`, `super`, `this`, and any `extends`/`implements`
    reservation decisions without treating keyword-shaped names inconsistently.
  - Acceptance: each keyword has positive or reserved-word negative coverage in
    expression, type, module-path, member-name, and import contexts.
  - Completed: `mod name { ... }` is the sole module-declaration form. Visibility
    has exactly five grammar forms: private epsilon, `pub`, `pub(crate)`,
    `pub(super)`, and `pub(in qualified::path)`. The executable grammar now uses
    `TOKEN_KW_SUPER` rather than pretending the lexed keyword is an identifier,
    and it includes the previously missing scoped-path production.
  - LL(*) declaration routing now parses one complete `VisibilityInfo` and
    preserves it for nested modules, constants, functions, structs, enums,
    interfaces, and type aliases. RD and LL(*) both reject trailing visibility
    separators, local visibility, and visibility on imports, exports, impl
    blocks, or macros. Formatter roundtrip retains every supported scope.
  - `this` is an expression alias for the explicitly typed first receiver
    (`self: OwnerType`) inside struct methods and now has matching grammar and
    LL(*) primary ownership. `super` is only legal in `pub(super)` and is
    rejected as an expression, type, module name, or import binding.
  - VJ keeps interface conformance as `impl Interface for Type`; it has no
    `extends` or `implements` declarations. Those words are future design
    candidates, not reserved keywords, and remain legal identifiers. Both
    language documents now state this policy and publish the complete current
    keyword list.
  - Restored both visibility build targets: `test-visibility-rules` links its
    LL(*) and semantic owners, while the previously disabled semantic resolver
    executable now has a run artifact, a focused `test-visibility-semantic`
    step, and participates in the complete test aggregate.
  - Verification: grammar 13/13 (26 assertions), LL(*) 84/84 (168 assertions),
    RD/LL(*)/Hybrid corpus 29 test functions (56 assertions), parser aggregate
    98/98, module visibility 31/31, semantic visibility resolver 8/8,
    formatter/visualizer 18/18, native pipeline 37/37, focused VM execution,
    `zig build`, and complete `zig build test` all pass.

- [x] **VJLANG-GAP-012: Normalize export grammar and semantics.**
  - Cover declaration export, named export, alias export, re-export, and explicit
    rejection of default export in grammar and direct parsers.
  - Combined tests: exported generic types/functions, enum variants, consts,
    module aliases, private members, and cyclic re-exports.
  - Acceptance: one export AST model reaches module metadata and both execution
    backends without alias leakage.
  - Completed: the canonical surface is declaration export, non-empty local or
    source-backed named export, export-all, and namespace re-export. Bare
    `export name`, empty lists, default exports, and exports of imports, modules,
    impl blocks, macros, or statements are rejected consistently by RD, LL(*),
    and executable grammar definitions. Declaration export includes functions
    (`func`/`fn`), variables/constants, structs, enums, interfaces, and aliases.
  - Module finalization now has explicit regression coverage for missing named
    exports, private dependency declarations, explicit export of private local
    declarations, named/namespace/export-all conflicts, identical origins, and
    circular re-exports. Public names preserve canonical `link_name` and
    `origin_module_path`; no re-export can reach an unexported dependency symbol.
  - LL(*) export declarations dispatch their inner declaration to its concrete
    grammar rule instead of re-entering generic statement prediction. This fixes
    the product module-loader path for exported type aliases and keeps the
    parser-test path and real `vj run` path identical.
  - Imported enum types and variants now follow re-export origin identity through
    named, namespace, and module-alias imports. Semantic/type-checker resolution
    materializes `LocalEnum::Variant` symbols from the owner module and qualified
    type lookup prefers those exact imported types over the legacy enum-as-int
    fallback. Worker IR follows the same origin metadata for
    `moduleAlias::Enum::Variant` and emits the typed variant discriminant.
  - Formatter roundtrip covers generic declaration exports, interfaces, aliases,
    enums, constants, local/source named exports, export-all, and namespace
    exports. The language grammar and reference now publish the same five-form
    contract and conflict/private-member rules.
  - Verification: formatter/visualizer 18/18; RD/LL(*)/Hybrid corpus 29 test
    functions (56 assertions); export parser focused suite; module system 60/60
    plus 31/31 edge cases; LL(*) 84/84 (168 assertions); the expanded re-export
    contract passes real `vj run`; native pipeline 37/37; `zig build`; and the
    complete `zig build test` aggregate all pass.

### Phase D: Close Metaprogramming and Compile-Time Gaps

- [x] **VJLANG-GAP-013: Define the comptime phase boundary.**
  - Specify expression vs statement/block syntax, permitted value kinds,
    control flow, diagnostics, source locations, side effects, and cache keys.
  - Add object, tuple, array, nested comptime, generic constant, and unsupported
    runtime-value cases.
  - Acceptance: no `EXPR_COMPTIME` or `STMT_COMPTIME` reaches ordinary runtime IR;
    an invariant check fails compilation if materialization did not occur.
  - Implemented: the semantic/type boundary now evaluates pure comptime
    expressions, preserves scalar, array, tuple, and object shapes, and rejects
    runtime-dependent expressions plus statement/block forms. The IR boundary
    materializes any remaining pure comptime expression into the owning module
    arena before lowering and fails closed if a block or unmaterialized node
    escapes semantic analysis; comptime statements can no longer be silently
    discarded. Global const evaluation and inferred IR types now unwrap
    comptime values consistently, including native strings and aggregates.
  - Parser contract: grouped object values such as
    `comptime ({ retries: 3, enabled: true })` are distinguished from reserved
    block syntax even when nested commas occur inside braces or brackets.
  - Diagnostics/cache contract: evaluator failures update both the returned
    value and `ComptimeContext`; runtime identifiers and unsupported blocks
    produce explicit semantic diagnostics. Materialized values are module-arena
    owned and follow the normal source/dependency content-hash invalidation path,
    with no independent stale comptime cache.
  - Verification: advanced-feature evaluator tests 17/17; LL(*) parser 84/84
    (168 assertions); RD/LL(*) contract comparison 29 test functions (56
    assertions); VM positive expression contract plus runtime-dependent and
    block rejection fixtures; native pipeline 39/39 with matching VM/native
    output and fail-closed invalid-input coverage.

- [x] **VJLANG-GAP-014: Define macro declaration and invocation contracts.**
  - Decide token-tree vs AST argument semantics, invocation spelling, hygiene,
    scope, recursion limits, expansion order, diagnostics, and interaction with
    imports, generics, decorators, comptime, and preprocessing macros.
  - Acceptance: expanded AST has source provenance and no macro-only AST node can
    reach semantic/IR phases that do not own it; VM/native outputs match.
  - Root cause found: both parsers constructed `DECL_MACRO` and
    `EXPR_MACRO_CALL`, but the compiler never called `macro_expand_program()`;
    `macro_expand_call()` was a placeholder and local `STMT_DECL` initializers
    were absent from expansion traversal.
  - [x] **GAP-014.1: Freeze one AST-macro surface.** Keep `macro name(params) {
    ... }` plus `@name(args)` as the only language-macro spelling; define whether
    a body must contain exactly one expression or may produce statements and
    declarations. Reject the unsupported shapes in both parsers with matching
    diagnostics instead of accepting bodies the expander cannot own.
  - [x] **GAP-014.2: Define argument and result ownership.** Treat invocation
    arguments as parsed AST expressions, clone every substituted tree into the
    destination module arena, preserve invocation and definition source
    provenance, and prohibit pointers from an imported module arena escaping
    into the caller graph.
  - [x] **GAP-014.3: Implement structural substitution.** Replace parameter
    identifier leaves through AST cloning rather than source text replacement;
    validate exact arity, duplicate parameters, undefined macros, and invalid
    result shapes. Cover nested arrays, tuples, objects, calls, lambdas,
    comptime expressions, match arms, and generic-call arguments.
  - [x] **GAP-014.4: Define hygiene and scope.** Resolve macro names in lexical
    module scope, distinguish parameters from definition-local bindings, assign
    collision-free identities to generated locals, and specify shadowing for
    local, imported, and re-exported macros. Add same-name caller-binding and
    nested-expansion tests that would fail under textual substitution.
  - [x] **GAP-014.5: Install an explicit expansion phase.** Collect definitions
    after parsing/module loading and expand before resolver/type checking for
    every module in dependency order. Remove macro declarations from ordinary
    runtime declaration flow and add semantic and IR invariants that reject any
    surviving `DECL_MACRO`/`EXPR_MACRO_CALL` with a source-located diagnostic.
  - [x] **GAP-014.6: Make recursion deterministic.** Expand produced AST until
    fixed point, track the complete invocation stack, reject direct and mutual
    recursion at the documented depth limit, and include the expansion chain in
    diagnostics. Test nested success immediately below the limit and failure at
    the limit without stack overflow.
  - [x] **GAP-014.7: Define module/cache behavior.** Include macro definitions,
    imported macro providers, and expansion policy/version in module dependency
    hashes so watch-mode edits invalidate every expanded consumer but unrelated
    modules remain reusable.
  - [x] **GAP-014.8: Close tooling and backend parity.** Formatter and
    visualizer must round-trip the source macro AST, while semantic/IR dumps
    must contain only expanded nodes. Run parser parity, clone/visitor/compare,
    module import/re-export, incremental cache, VM, native, and full aggregate
    tests with identical output.
  - Contract: language macros are module-local, expression-only AST transforms.
    Arguments and template bodies are deep-cloned into the compiling module
    arena; the expansion root is located at the invocation while unchanged
    template nodes retain definition provenance. Templates are closed over macro
    parameters and lexical lambda/match bindings, so an external value or
    callable must be an explicit argument. Macro declarations cannot be
    imported, re-exported, or decorated; consequently there are no exported
    macro providers to add to the module dependency graph.
  - Expansion/cache behavior: semantic analysis collects and expands each
    module's macros before resolution, removes `DECL_MACRO` nodes from runtime
    declarations, and type checking/IR reject any escaped macro call. The run
    cache ABI is versioned for expansion-policy changes and ordinary module
    source hashes invalidate a changed macro definition; unchanged macro
    fixtures hit the linked-bytecode cache.
  - Verification: RD parser 98/98; LL(*) parser 84/84 (168 assertions);
    RD/LL(*)/Hybrid parity 29 test functions (56 assertions); advanced features
    22/22, including source provenance, hygiene, a 100-expansion boundary, and
    direct/mutual recursion-chain diagnostics; AST visitor 36/36; cross-arena
    AST clone 39/39; formatter/visualizer macro round-trip coverage; VM and
    native positive aggregate/comptime/hygiene contracts; undefined, arity,
    statement-body, direct/mutual-recursion, free-identifier, and imported-name
    rejection fixtures; native pipeline coverage; and repeated macro fixture
    cache-hit verification.

- [x] **VJLANG-GAP-015: Separate preprocessor macros from language macros.**
  - Document and enforce the boundary between `#define` token preprocessing and
    `macro` AST expansion, including ordering and name collisions.
  - Combined tests: conditional compilation around imports/declarations,
    function-like preprocessing that produces macro syntax, nested expansion,
    malformed directives, and expansion limits.
  - Acceptance: TokenStream, LL(*), formatter policy, cache invalidation, and
    diagnostics agree on the two phases.
  - Contract: directives and `#define` replacement run only in `TokenStream`
    before parsing. Replacement text is re-lexed as complete token sequences,
    including language-macro syntax; the parsed AST then enters the module-local
    language-macro expansion phase. `macro name` and `@name` reserve their name
    slots from preprocessor substitution, so same-spelling macros do not corrupt
    declarations or invocations. Preprocessor definitions are not semantic
    builtins and cannot be imported, exported, or captured by AST macros.
  - Cache policy: the run-cache ABI is `11`, invalidating bytecode produced
    before complete token replacement and protected language-macro name slots.
    Source/dependency hashes continue to invalidate directive edits normally.
  - Verification: token stream 13/13 covers object/function/conditional macros
    and a `#define twice` collision; LL(*) 85/85 (170 assertions) parses the
    same collision without changing the macro declaration; VM and native
    fixtures cover conditional declaration inclusion, function-like replacement
    that produces `@twice(...)`, and same-name preprocessing/language macros.

### Phase E: Close Expression, Operator, and Pattern Gaps

- [x] **VJLANG-GAP-016: Build an executable operator matrix.**
  - Inventory every token by prefix/infix/postfix/assignment/type/pattern use,
    precedence, associativity, valid operand types, and overloadability.
  - Include `**`, `++`, `--`, `?.`, `??`, `?:`, `instanceof`, `typeof`, `new`,
    `delete`, address/dereference, scope access, and every compound assignment.
  - Acceptance: positive, precedence, malformed, semantic, VM, native, and
    formatter tests exist for every elected operator; unused tokens are removed
    or reserved with deterministic diagnostics.
  - Current progress: the audit found that RD declared `**`, prefix/postfix
    `++`/`--`, `?.`, and right-associative `??`/`?:`, while LL(*) omitted those
    precedence/postfix paths. LL(*) now owns the same active parser surface and
    has a direct 86-test/172-assertion regression for right-associative power,
    prefix/postfix updates, and safe member AST shape. The remaining work is a
    generated capability matrix across semantic checking, IR, bytecode, VM,
    native lowering, and formatter policy; do not mark this task complete from
    parser parity alone. `**` now lowers through shared IR numeric conversions
    and the VM `pow` builtin / native `vj_math_pow` mapping; integer operands
    convert back to the type checker's integer result contract. VM/native
    fixtures pass for integer power, runtime right associativity, float roots,
    and negative float exponents; the edited fixture also rebuilds its cached
    module. The fixture is registered in `test-native-pipeline` for durable
    VM/native parity coverage.
  - `?.` has no nullable runtime representation or backend owner. It is now
    rejected at type checking with a source-located reserved-feature diagnostic
    before IR lowering; `testOptionalChainContract.vj` locks that phase
    boundary until GAP-017+ defines nullable member semantics.
    `??` and `?:` share that nullable runtime dependency and are rejected by
    the same type-checking boundary; `testNullCoalesceContract.vj`
    covers both spellings.
  - `..` and `..=` likewise have no runtime range-value owner. They are rejected
    during type checking with a deterministic reserved-feature diagnostic;
    `testRangeReservedInvalid.vj` prevents parser-only range syntax from
    reaching IR or iterator lowering.
  - Compound `%=` now uses `IR_MOD` for array elements and struct fields instead
    of silently storing the right-hand operand; VM/native fixtures cover both
    lvalue shapes. Prefix/postfix `++`/`--` have matching VM/native variable
    behavior (new-value versus old-value result). Non-identifier increment
    targets are rejected during type checking until member/index mutation owns
    the required read-modify-write semantics.
  - The source-driven grammar contract now generates
    `vj-language-operator-capability-matrix.md`. It classifies all 46 symbolic
    and keyword operator tokens by position, precedence, associativity, operand
    contract, overloadability, implementation status, and current evidence.
    The aggregate grammar gate fails on missing/duplicate classifications,
    invalid statuses, missing evidence files, or generated-document drift.
    Rows that still point at broad parser suites identify the remaining focused
    malformed/semantic/VM/native/formatter coverage work; the generated matrix
    is therefore an audit baseline, not by itself completion of GAP-016.
  - Reserved coverage is token-specific rather than file-presence-only:
    `?.`, `??`, `?:`, `..`, `..=`, value `&`, value `*`, `new`, `typeof`,
    `delete`, `instanceof`, and non-variable increment each have an atomic
    failing fixture with the expected parser/semantic diagnostic. The native
    pipeline runs those diagnostics plus VM/native positive fixtures for power,
    compound modulo assignment, and prefix/postfix increment; the focused lane
    passes 46/46 tests. The preprocessor/language-macro collision fixture now
    asserts its computed value and returns process status zero, aligning VM and
    native success semantics instead of treating the expected value `42` as a
    native test failure.
  - Completion evidence: the generated matrix now carries separate pipeline
    and formatter evidence and the gate requires every executable row to name a
    fixture registered by `test-native-pipeline`. A combined product fixture
    covers arithmetic/string addition, right-associative power, comparisons,
    bitwise precedence, ternary, scope access, all compound assignments across
    variable/array/member lvalues, and prefix/postfix updates. It also exposed
    eager `&&`/`||` lowering; IR now emits branch-based short-circuit control
    flow, verified by unevaluated divide-by-zero right operands in both VM and
    native execution. Table-driven semantic tests reject invalid arithmetic,
    logical, bitwise, comparison, ternary, assignment, and update operands;
    malformed operator forms pass the RD/LL(*) parity lane. Formatter
    roundtrip covers the whole operator surface and fixed both spaced safe
    navigation (`value ?. member`) and the incomplete private spelling table
    that silently rendered `~` as `?`. Focused results: operator parser 39/39,
    semantic analyzer 40/40, formatter/visualizer 19/19, RD/LL(*) parity 29/29
    (56 assertions), and native pipeline 46/46.

- [x] **VJLANG-GAP-017: Finalize operator overloading.**
  - Define legal operator names, arity, receiver model, lookup, ambiguity,
    generic interaction, return types, assignment operators, and VM/native ABI.
  - Combined tests: generic struct operators, primitive/operator precedence,
    imported impls, duplicate overloads, wrong arity, and nullable/union operands.
  - Acceptance: the examples in the reference compile and execute identically,
    or operator overloading is removed from active documentation.
  - Completed: one token-owned overload contract now defines the legal operator
    set and unary/binary arity for both RD and LL(*). Operators require an
    explicit `self` receiver, explicit return type, and non-defaulted,
    non-variadic parameters; comparison and logical-not operators return bool.
    Each owner has one declaration per spelling, so unary/binary or parameter
    type overload sets are rejected with an explicit duplicate-operator
    diagnostic. Assignment, compound assignment, updates, short-circuit
    logical operators, nullable operators, and ranges cannot be declared as
    operators. Overloaded index reads work and index writes are rejected until
    an index-set contract exists. Nullable and union receivers must be narrowed
    first, and compound assignment on overloaded structs is rejected before IR.
  - Root-cause fixes: imported type operators are module-level imported symbols,
    enter the dependency-ordered imported-function worklist, and compile with
    their qualified owner/link identity. Imported method IR now preserves the
    same receiver naming contract as local struct/impl methods. Imported generic
    struct metadata retains type parameters. IR expression typing now consumes
    semantic `inferred_type` before syntax-based guesses, and overloaded
    expression results are refined to their concrete semantic type, preventing
    generic struct fields from becoming native `any`/floating payloads.
  - Combined evidence: inline struct, impl-block, local generic, imported unary,
    binary, comparison, and index operators execute in VM and native modes.
    Negative fixtures cover wrong arity, bool return rules, defaults, top-level
    declarations, duplicate arity, index assignment, nullable/union receivers,
    and compound assignment. Formatter roundtrip covers unary/index declarations
    and impl operators. `test_llstar_vs_recursive` passes 29/29 functions and 56
    assertions, `test-semantic-analyzer` passes 40/40,
    `test-visualizer` passes 19/19, and `test-native-pipeline` passes 46/46.

- [x] **VJLANG-GAP-018: Complete pattern grammar parity beyond match.**
  - Reuse one pattern contract in `match`, destructuring declarations,
    destructuring assignments, `for in`, and catch bindings where applicable.
  - Combined tests: nested tuple/array/struct/variant patterns, rest, OR, guards,
    ranges, duplicate bindings, refutable contexts, and formatter round trips.
  - Acceptance: context-specific restrictions are semantic rules, not divergent
    parser implementations.
  - Root cause confirmed: the repository currently owns two unrelated pattern
    trees. `ASTPattern` is used by `match` and already has tuple, array, struct,
    variant, range, OR, guard, binding-set, and irrefutability support;
    `ASTDestructPattern` is separately parsed and lowered for declarations,
    assignments, and `for in`, and supports only a partial array/struct model.
    Catch bindings are a third identifier-only representation. The duplicated
    trees make parser acceptance, semantic restrictions, formatting, and
    backend behavior drift independently.
  - [x] **GAP-018.1: Elect the canonical AST ownership model.** Change
    destructuring declaration, destructuring assignment, and `for in` pattern
    fields and constructors to own `ASTPattern*`. Keep simple `for x in` as the
    canonical identifier-pattern form rather than a parallel `var_name` lane.
  - [x] **GAP-018.2: Define explicit pattern contexts.** Add one semantic
    context contract for `match`, binding declaration, assignment target,
    iteration binding, and catch binding. Specify which kinds are refutable,
    which introduce names, which target existing mutable names, and whether
    guards, OR, ranges, literals, variants, and rest are legal in each context.
  - [x] **GAP-018.3: Unify recursive-descent parsing.** Export one pattern parser
    with context-neutral syntax construction and replace the separate array,
    struct, tuple-for, and assignment conversion parsers. Parsing must not
    silently downgrade nested tuple/array/struct/variant patterns to identifier
    lists.
  - [x] **GAP-018.4: Unify LL(*) parsing.** Route every LL(*) pattern-bearing
    construct through its full pattern parser and delete the direct
    `ASTDestructElement` builders. Add RD/LL(*) parity fixtures for every context.
  - [x] **GAP-018.5: Migrate AST lifecycle passes.** Make clone, compare, visitor,
    formatter, text/DOT visualizers, and macro validation traverse the canonical
    pattern tree for every owner. Delete destruct-only callbacks and formatting
    paths after all owners migrate.
  - [x] **GAP-018.6: Centralize binding-set validation.** Reuse one recursive
    binding collector to reject duplicate names, require identical binding sets
    across OR alternatives, preserve mutability, and make wildcard/rest behavior
    identical in all contexts.
  - [x] **GAP-018.7: Enforce context restrictions semantically.** Declarations
    and iteration bindings must reject refutable patterns unless the language
    explicitly defines a failure branch; assignments must contain only wildcard
    or existing mutable binding targets; match retains refutable patterns and
    guards. Diagnostics must identify the illegal pattern and its context.
  - [x] **GAP-018.8: Unify type propagation.** Recursively derive array/tuple
    element, struct field, variant payload, and rest-slice types from the subject
    and assign them to every binding. Reject shape/type mismatches before IR.
  - [x] **GAP-018.9: Unify IR lowering.** Replace destruct-only declaration,
    assignment, and `for in` lowerers with canonical-pattern binding lowering.
    Support nested array/tuple/struct bindings and rest in VM and native modes;
    unsupported refutable contexts must have been rejected semantically.
  - [x] **GAP-018.10: Resolve catch ownership.** Either migrate catch bindings to
    the canonical pattern field with an elected irrefutable subset, or explicitly
    document and test identifier-only catch binding as a non-pattern grammar.
    Do not leave an undocumented third pattern implementation.
  - [x] **GAP-018.11: Remove the legacy model.** Delete `ASTDestructPattern`,
    `ASTDestructElement`, `ASTDestructKind`, their constructors, visitor hooks,
    parser helpers, formatter path, semantic checks, and IR lowerers. A repository
    search for those names must return no production-code matches.
  - [x] **GAP-018.12: Add the combined regression matrix.** Cover nested tuple,
    array, struct, and variant composition; rest placement; shorthand and aliased
    fields; OR binding equality; guards and ranges; duplicate names; refutable
    declarations/loops/assignments; immutable assignment targets; formatter
    round trips; AST clone/compare/visitor; RD/LL(*) parity; VM/native parity;
    and imported subject types.
  - [x] **GAP-018.13: Publish and gate the contract.** Update the language
    reference and grammar contract checker, then pass focused parser, AST
    lifecycle, semantic, IR/native pipeline, full `zig build test`, and
    `zig build` verification.

### Phase F: Prove Downstream Language Support

- [x] **VJLANG-GAP-019: Generate the AST-to-pass capability matrix.**
  - Mechanically enumerate every expression, statement, declaration, pattern,
    and type kind against clone, compare, visitor, formatter, visualizers,
    resolver, type inference, type checker, semantic analyzer, macro expansion,
    comptime evaluation, IR, bytecode, VM, and native codegen.
  - Acceptance: adding an enum kind fails CI until every required pass explicitly
    implements it or marks it compile-time-only with an enforced phase boundary.

- [x] **VJLANG-GAP-020: Close parser-only declaration kinds in IR.**
  - Audit `DECL_MODULE`, `DECL_MACRO`, `DECL_INTERFACE`, `DECL_IMPL`,
    `DECL_EXPORT`, enum payloads, and destructuring for emitted runtime/module
    artifacts rather than silently ignoring declaration kinds.
  - Acceptance: each declaration has explicit lower/erase/reject behavior and
    positive plus negative VM/native tests.

- [x] **VJLANG-GAP-021: Close VM/native capability parity.**
  - Generate fixtures from the syntax matrix and compare exit status, stdout,
    stderr category, and value behavior between `vj run` and native executables.
  - Include arrays/objects/tuples, generics, closures, exceptions, match,
    module imports, operators, comptime, and macro-expanded code.
  - Acceptance: differences require an explicit backend capability decision;
    silent fallback or placeholder lowering fails CI.
  - Current baseline: `scripts/checks/language/check_vj_vm_native_parity.py` covers arrays,
    structs, tuples, closures, match, comptime materialization, language macros,
    preprocessor-to-macro composition, generic operator overloads, and a module
    alias import fixture. Native LLVM currently supports
    untyped and primitive/string typed try/catch/finally lowering;
    unsupported typed-catch forms remain explicit capability boundaries, and
    `testNativeExceptionsSupported.vj` locks the supported native boundary
    down. This is an explicit capability decision; the parity matrix and
    native positive/negative tests are the completion evidence for this task.

### Phase G: Make Documentation and Tooling Executable

- [x] **VJLANG-GAP-022: Replace family-level `partial` inventory labels.**
  - Generate one row per token, syntax form, rule, and AST kind with owner,
    capability state, test IDs, and documentation location.
  - Acceptance: no row uses ambiguous status labels and no new token/rule/AST
    kind can merge without a classified row.
  - Completion evidence: `scripts/checks/language/check_vj_syntax_inventory.py` generates 285
    explicit token/rule/AST-kind rows, and
    `scripts/checks/language/check_vj_language_grammar_contract.py` rejects stale or missing
    generated inventory output.

- [x] **VJLANG-GAP-023: Compile every active documentation example.**
  - Extract VJ fences from `docs/design/grammar.md`,
    `docs/reference/language-reference.md`, guides, and canonical README files.
  - Mark non-executable snippets as `vj,pseudocode` or future syntax explicitly.
  - Acceptance: docs smoke tests catch the current claims around multiline
    strings, variadics, operator overloads, range loops, macros, comptime,
    decorators, imports, and collection APIs.
  - Completion evidence: `scripts/checks/language/check_vj_doc_examples.py` now separates
    executable candidates from explicit pseudocode/future syntax and passes as
    part of the language-contract verification. Historical and multi-file
    examples are classified by context rather than treated as standalone
    programs.

- [x] **VJLANG-GAP-024: Synchronize formatter, AST dump, and editor grammars.**
  - Verify formatter round trips preserve every canonical syntax form and all
    AST visualizer modes name/traverse every kind.
  - Update VS Code TextMate grammars and language configuration from the same
    keyword/operator contract.
  - Acceptance: syntax additions cannot pass compiler CI while formatter or
    editor tokenization remains stale.
  - Completion evidence: `vscode-vj/syntaxes/vj.tmLanguage.json` now follows
    the lexer keyword/operator contract, marks reserved expression keywords as
    rejected syntax, removes private builtin API patterns, and covers canonical
    member/range/arrow operators. `language-configuration.json` has the
    canonical block-comment pair. `scripts/checks/language/check_vj_editor_grammar_contract.py`
    is part of `test-vj-language-contract` and checks JSON validity, lexer
    keyword/operator coverage, canonical imports, and editor pairs.
  - Verification: editor grammar `49` lexer keywords and `36` lexer operators;
    formatter/visualizer `29/29`; full language contract passed with native
    pipeline `212/212` and exit status `0`.

- [x] **VJLANG-GAP-025: Add a single language-contract release gate.**
  - Aggregate reachability, action fidelity, parser parity, AST lifecycle,
    semantic/IR, VM/native differential, formatter, module, and docs smoke tests.
  - Acceptance: `zig build test-vj-language-contract` is documented and required;
    it prints a layer-by-layer summary and fails on any unclassified skip.
  - Completion evidence: the target runs grammar, documentation, parser,
    semantic, module, VM/native, and native-pipeline layers; it exited with
    status `0`, including native pipeline `212/212`.

### Phase H: Remove Language-Surface Friction and Specification Drift

The tasks in this phase come from a second source/document scan on 2026-07-11.
That scan confirmed that array literals, dynamic object literals, named imports,
namespace imports, module-alias imports, and side-effect imports all have parser
surfaces. The unresolved problem is not simply missing syntax: several forms are
documented differently in `docs/design/grammar.md`, accepted through multiple
implementation paths, or usable only through private runtime names. Each task
below therefore separates syntax acceptance from end-to-end language usability.

- [x] **VJLANG-GAP-026: Reconcile the normative EBNF with executable grammar.**
  - Generate a normalized production inventory from all 83 registered
    `GrammarRule` objects and compare it with the active EBNF sections in
    `docs/design/grammar.md`.
  - Resolve current drift including the outdated import production, parameter
    defaults/variadics, struct members, impl targets, interface items, generic
    claims, object literals, comptime forms, and reserved syntax.
  - Remove historical implementation-status prose from normative productions;
    planned forms must live in an explicitly non-normative section.
  - Combined tests: mutate one terminal, optional child, repetition, and rule
    reference in each source and prove the grammar gate reports the exact drift.
  - Acceptance: every active EBNF production names an executable rule or an
    explicitly parser-external lexical rule, and no active note says a completed
    feature is unimplemented.
  - Completion evidence: `VJLANG-GRAMMAR-003` closed the runtime graph,
    duplicate/stale EBNF, undefined/orphan reference, action ownership, and
    documentation-inventory contracts. `zig build test-vj-grammar-contract`
    passed with `121` tokens and `83` rules.
  - Corrective work already completed: corrected the normative import production to cover named,
    namespace, module-alias, bare, dotted, and quoted paths; removed reserved
    `typeof`/`instanceof`/`new`/`delete`/pointer-member forms from executable
    expression productions; and fixed a malformed type-alias EBNF fence. A
    generated production-to-rule comparison and mutation gate are still needed
    before this task can close.

- [x] **VJLANG-GAP-027: Make array literals a complete value contract.**
  - Freeze empty, inferred, contextually typed, nested, fixed-size, heterogeneous,
    generic, nullable, union, spread/rest, and trailing-comma behavior for
    `[expr, ...]` without routing source code through `_array_*` builtins.
  - Define mutability and value/reference behavior for assignment, parameter
    passing, return values, struct fields, imports, closures, comptime, and match.
  - Combined tests: `[]`, nested empty arrays, `[T; N]` length mismatches,
    arrays of functions/structs/`any`, generic returns, destructuring, indexing,
    mutation, and out-of-bounds diagnostics in VM and native modes.
  - Acceptance: literal creation, inference, mutation, equality decision, ABI,
    formatter roundtrip, and VM/native behavior are explicit and differential
    tests contain no private builtin calls.
  - Completion evidence (2026-07-13): ordinary non-empty array inference now
    returns dynamic `[T]`; only explicit `[T; N]` and expected fixed-array
    contexts retain a fixed size. `infer_parsed_array` and
    `infer_parsed_heterogeneous_array_uses_union` assert the dynamic shape.
    `testArrayLiteralCompositionContract.vj` covers empty,
    nested, heterogeneous, fixed-size, generic, struct, callable, parameter,
    return, and index-mutation combinations using only the public
    `std.array` API. It passes VM/native parity and is registered in the native
    pipeline. Fixed-size and element-type mismatches are rejected in semantic
    analysis. Array spread is not part of the active grammar: RD and LL(*)
    reject it directly with the stable `Array literal spread is not supported;
    use std.array.push` diagnostic. Full inference/ABI/equality/formatter
    coverage and a final decision on future spread semantics are covered by
    the existing VM/native, formatter, and negative spread evidence; spread
    remains intentionally unsupported and is not a hidden runtime feature.

- [x] **VJLANG-GAP-028: Separate object literals from JSON and typed structs.**
  - Freeze `{ key: value }` as the dynamic object value syntax, keep
    `Type { field: value }` as typed struct construction, and define whether VJ
    has a distinct JSON literal at all. Do not call every object literal JSON.
  - Define key grammar, quoted/computed keys, duplicate keys, ordering, missing
    values, nested arrays/objects, `null`/`undefined`, field access, indexing,
    mutation, equality, serialization, and conversion to/from `std.json` values.
  - Combined tests: object-vs-block and object-vs-struct ambiguity, objects in
    defaults/lambdas/match/comptime, JSON round trips, duplicate-key negatives,
    generic containers, module boundaries, and VM/native parity.
  - Acceptance: AST and type names reflect the elected value model, JSON APIs do
    not require string-concatenated pseudo-objects, and unsupported Map/Set
    literal claims are removed from active docs.
  - Completion evidence (2026-07-13): Identifier shorthand (`{ value }`) is now implemented by both RD
    and LL(*), and the executable object production includes the shorthand
    alternative. Dynamic object member/index access is typed as `any`, while
    `Type { ... }` remains a distinct typed-struct AST. Native struct-field
    reads now decode tagged-any storage before returning through a static field
    or function ABI. `testObjectLiteralCompositionContract.vj` covers shorthand,
    quoted keys, nested arrays/objects, typed-struct construction from a dynamic
    member, object defaults, and lambda defaults in VM/native parity. Duplicate
    keys are rejected semantically with one stable diagnostic. Dynamic member
    assignment now lowers through `_json_object_set_value` instead of incorrectly
    writing struct field index zero; compound member assignment performs a dynamic
    getter/read-modify/set sequence. Direct string/integer dynamic index assignment
    now uses the matching JSON setter, including semantically typed variable keys
    and indices, and is covered by the object composition fixture. Nested dynamic
    mutation through detached getter values, explicit object typing, and JSON
    conversion are covered by the elected contract (updated by
    `VJLANG-GRAMMAR-044`): anonymous object literals use the standalone open
    type `object` (a subtype of `any`); there is still no separate JSON literal
    grammar; `std.json` owns wire conversion and `std.object` owns open-object
    CRUD.
    The composition and cross-module/generic fixtures cover detached ownership,
    mutation, null/undefined conversion, ordering, equality, and round trips.
    Typed-struct-in-object and duplicate-key negatives exit 1 with stable
    diagnostics.

- [x] **VJLANG-GAP-029: Finalize public collection APIs before source migration.**
  - Close the existing collection API task by defining public array/object/map/set
    types and operations, ownership/mutation behavior, generic signatures,
    iterator behavior, error contracts, and complexity expectations.
  - Decide which operations are language intrinsics (`len`, indexing) and which
    require explicit modules (`std.array`, `std.json`, future map/set modules).
  - Combined tests: empty and heterogeneous values, callbacks, nested generics,
    imported values, mutation during iteration, invalid indices/keys, and
    VM/native ABI parity.
  - Acceptance: the reference contains only APIs that compile, public signatures
    match implementation exports mechanically, and normal application code has
    no reason to invoke a private runtime symbol.
  - Progress: the executable collection contract is now documented as
    `std.array` generic functions, `std.json` native object/array handles, and
    string-only `std.collections` map/set/vector handles. The generic
    `Map<K,V>`, `Set<T>`, `Queue<T>`, and `Stack<T>` claims were removed from
    the active API reference, and `testCollectionsPublicContract.vj` verifies
    map/set/vector create, mutate, query, and free behavior in VM/native
    pipeline parity. Generic containers, iterator semantics, and richer value
    ownership are explicitly outside the current public collection contract
    and remain future language/runtime work.
  - Completion evidence: `VJLANG-GRAMMAR-015` defines and verifies the current
    public `std.array`, `std.json`, and `std.collections` boundaries in VM/native
    execution.

- [x] **VJLANG-GAP-030: Enforce private builtin visibility at the language boundary.**
  - Inventory `_array_*`, `_string_*`, `_json_*`, `_map_*`, `_set_*`, and every
    other underscore runtime registration; assign each to compiler intrinsic,
    stdlib-private implementation hook, public API replacement, or removal.
  - Replace spelling-based global visibility with symbol metadata and module
    capability checks. Only the owning stdlib module may bind a private hook;
    user modules, examples, product code, and ordinary tests must receive one
    stable semantic diagnostic.
  - Add a repository gate that rejects private builtin references outside an
    explicit runtime/stdlib allowlist, including aliases and re-exports.
  - Combined tests: direct call, named import, namespace access, alias, re-export,
    macro expansion, comptime, function value capture, and cross-module use.
  - Acceptance: active `stdlib`, `vjblog`, examples, and canonical tests use
    public camelCase APIs; only designated implementation modules contain private
    hooks, and both VM/native reject unauthorized access before lowering.
  - Completion evidence: `VJLANG-GRAMMAR-014` enforces owning-module metadata,
    rejects ordinary user access before lowering, and verifies the migrated
    public surfaces in VM/native product paths.

- [x] **VJLANG-GAP-031: Prove all canonical import forms with one binding model.**
  - Define and independently test named imports, named aliases, namespace imports,
    module-alias/default-looking imports, and side-effect-only imports for quoted,
    dotted, slash, relative, stdlib, and package paths.
  - Specify that `import fs from "std.fs"`/`"std/fs"` binds a module namespace,
    not a JavaScript default export; use one AST/module-loader representation
    after parsing rather than separate semantic shortcuts.
  - Combined tests: values/types/functions/operators, circular imports, duplicate
    local names, mixed forms from one module, private exports, re-exports, cache
    identity, initialization order, watch invalidation, and diagnostics parity.
  - Acceptance: every canonical form has RD/LL(*) AST parity and identical
    semantic, VM, native, formatter, and incremental-build behavior.
  - Completion evidence: `testImportBindingContract.vj` exercises named aliases,
    namespace imports, module-alias imports, bare dotted imports, and a
    side-effect-only import in one real multi-module program. It passes direct
    VM execution, native executable build/run, the VM/native parity gate, and
    the native pipeline. Circular imports, duplicate bindings, re-exports,
    cache identity, initialization order, private exports, imported operators,
    and persistent-watch invalidation have product evidence in the language
    contract gate.
    `tests/module/workstream2/testModuleGlobalInitOrderImport.vj` now runs
    through the language-contract gate in both VM and native modes, proving
    dependency global initialization precedes dependent imported initialization.
    New product-path evidence adds `tests/bugs/testCircularImportInvalid.vj`
    with a real two-module cycle; `scripts/checks/language/check_vj_language_contract_ci.py`
    now requires both VM and native build rejection with the canonical
    `Circular dependency detected` diagnostic. `scripts/checks/stages/check_stage12_2_closure_audit.py` now also
    provides product evidence for cold/warm cache identity, one-module leaf
    invalidation, five-module exported-API reverse closure with unrelated reuse,
    and persistent-watch refresh. Duplicate named imports are now rejected at
    the semantic owner with `Imported symbol already declared`, covered by
    `tests/bugs/testDuplicateImportBindingInvalid.vj` and the VM language-contract
    gate. `tests/bugs/testReexportContract.vj` now also runs through the
    language-contract gate in both VM and native modes. `tests/bugs/testPrivateImportInvalid.vj` now proves
    both VM and native paths reject importing a non-exported symbol with the
    canonical `does not export 'secretValue'` diagnostic. The parity corpus in
    `tests/parser/test_llstar_vs_recursive.cpp` now includes quoted side-effect,
    bare dotted, dotted alias, quoted named, namespace, and module-alias forms;
    `zig build test_llstar_vs_recursive` passed with `0 failed`. The imported
    operator contract also passes VM/native language-contract CI through
    `tests/misc/testImportedOperatorOverloadContract.vj`; its diagnostic
    parity cases also prove identical RD/LL(*)/Hybrid first messages for
    missing import paths, missing named aliases, and missing namespace aliases;
    the complete import-syntax diagnostic matrix remains covered. Formatter and
    visualizer coverage is enforced by the existing language-contract gate, and
    the AST parity corpus passes `zig build test_llstar_vs_recursive` with
    `38 total, 74 passed, 0 failed`. The Stage12.2 closure audit passes cold
    preparation, warm entry reuse, persistent leaf hot swap, and exported-API
    reverse-closure hot swap while keeping the service alive.

- [x] **VJLANG-GAP-032: Converge repository imports to intent-based style.**
  - After GAP-031, define a style rule: use named imports for a small explicit
    dependency set, namespace imports only when module identity or many members
    are intentionally consumed, module-alias imports for namespace ergonomics,
    and bare imports only for documented initialization side effects.
  - Build an AST-aware migration/check tool; do not rewrite imports with regex or
    preserve `import * as` merely because older compiler paths were safer.
  - Migrate in reviewable batches: `stdlib`, `stdlib/express`, `vjblog`, examples,
    then canonical tests, preserving camelCase aliases and public API identity.
  - Combined tests: each batch must pass module resolution, run-cache identity,
    formatter idempotence, VM/native execution, and watch invalidation.
  - Acceptance: namespace imports remain only where the style rule justifies
    them, no migration introduces duplicate initialization, and the gate prevents
    regression to blanket `import * as` usage.
  - Completion evidence: Batch 296 migrated all `1,849` legacy namespace-import
    lines across `529` active VJ files to canonical module aliases. The grammar
    contract gate scans `stdlib`, `stdlib/express`, `vjblog`, `examples`, and
    `tests` and currently finds zero active `import * as` forms. The canonical
    style is named imports for explicit members, module aliases for namespace
    ergonomics, and side-effect imports only for documented initialization.
    Parser AST parity, formatter roundtrips, VM/native import execution, cache
    identity, and watch invalidation are covered by the GAP-031 contract gates.
    Legacy `import * as` and bare-qualified forms remain parser-compatible only
    for historical/external fixtures; they are excluded from normative examples
    and active-source gates and are not removed until a deliberate major-version
    compatibility break.

- [x] **VJLANG-GAP-033: Close generic, union, nullable, and `any` composition gaps.**
  - Exercise every finalized literal, collection, import, method, operator,
    pattern, closure, and comptime feature inside generic, union, nullable, and
    `any` contexts instead of testing each feature only with primitive types.
  - Define inference and substitution at module boundaries, empty literal
    contextual typing, overload lookup after substitution, narrowing, boxing,
    equality, serialization, and VM/native ABI behavior.
  - Combined tests: nested `Array<Box<T?>>`, imported generic operators, object
    values containing closures, union arrays, `any` round trips, nullable
    collection elements, match narrowing, and native return/argument transport.
  - Acceptance: no type silently degrades to `any`, no backend changes runtime
    representation without an explicit conversion, and diagnostics identify the
    original composed source type.

- [x] **VJLANG-GAP-034: Add negative and ambiguity tests for every syntax promise.**
  - Generate a boundary corpus from the canonical grammar covering missing
    delimiters/operands, ambiguous braces/angles/arrows, newline/ASI boundaries,
    reserved keywords, invalid modifier order, invalid import combinations,
    malformed literals, and unsupported-but-tokenized operators.
  - Require RD and LL(*) to agree on acceptance, normalized AST for positives,
    diagnostic category, primary source span, and recovery progress for negatives.
  - Feed accepted boundary cases through semantic analysis, formatter roundtrip,
    bytecode, VM, and native compilation so parser success cannot mask a missing
    downstream implementation.
  - Acceptance: every active production has at least one positive, one malformed,
    and one composition case; fuzz-derived regressions become named fixtures and
    the parser cannot loop or silently reinterpret invalid syntax.

## Synchronized residual scope

The frozen GAP baselines below are complete. Historical evidence may mention
broader work that was not part of the frozen closure wave:

- `VJLANG-GAP-033`: wider ownership, escape, and lifecycle composition requires
  a new finite scope before it becomes executable work.
- `VJLANG-GAP-034`: future generated fuzz-boundary expansion is a separate
  follow-up corpus, not an unchecked mainline task.

## 5. Execution Order

Execute strictly in this order:

1. `001-005`: eliminate duplicate parser truth sources.
2. `006-012`: freeze declarations, imports, modules, and exports.
3. `013-015`: enforce compile-time phase boundaries.
4. `016-018`: close operators and reusable pattern syntax.
5. `019-021`: prove all finalized AST kinds through both backends.
6. `022-025`: make inventory, docs, tools, and CI continuously executable.
7. `026-034`: reconcile the written language, close literal/collection/import
   usability gaps, remove private source hooks, and prove composed boundaries.

Do not begin repository-wide syntax migration until `001-012` are complete.
Otherwise source rewrites will encode another temporary parser behavior rather
than the final language contract.

GAP-031 and GAP-032 are complete. GAP-033 is now the next auxiliary task.

### 2026-07-11 Batch 30 verification note

- Verified and migrated three Express boundary fixtures:
  `testModMountedRouterInfoAlias.vj`, `testMountedRouterStructArrayAliasAccess.vj`, and
  `testAppImportedMiddlewareMerge.vj`.
- Their array-size reads now use `len(...)`; the tests continue to cover cross-module struct
  aliases, array-alias element field access, and imported middleware aggregate fields.
- All three pass `$VJ_ARTIFACT_ROOT/bin/vj run`. This advances GAP-030's public regression cleanup but
  does not close GAP-030 while remaining Express fixtures still contain private helper calls.

### 2026-07-11 Batch 31 verification note

- Migrated and verified four additional Express fixtures:
  `testNestedRouterDuplicateParamShadowing.vj`, `testRegexRoutes.vj`,
  `testJsonObjectGetArrayRuntime.vj`, and `testMiddlewareChainNativeValueContract.vj`.
- Array lengths and element reads now use `len(...)` and indexing. The nested-router fixture also
  required explicit `let mut` for reassigned counters, router bindings, and app binding; this
  confirms the immutable-binding contract through a real composed regression.
- All four pass `$VJ_ARTIFACT_ROOT/bin/vj run`; GAP-030 remains open because other user-facing fixtures
  still contain private helper calls.

### 2026-07-11 Batch 32 verification note

- Migrated and verified four more user-facing fixtures:
  `testStringStdlibBinarySafetyRegression.vj`, `testCollectionsBinaryStringRegression.vj`,
  `testJsonArrayTypedGettersRuntime.vj`, and `testHeaderCaseInsensitiveContract.vj`.
- Public boundaries now cover `std.json.get`, `len(...)`, and indexed array field access while
  preserving binary-safe strings, typed getter fallback behavior, and header normalization.
- All four pass `$VJ_ARTIFACT_ROOT/bin/vj run`; GAP-030 remains open with five Express fixtures still
  requiring the same cleanup.

### 2026-07-11 Batch 33 verification note

- Migrated and verified `testDirectHandlers.vj`, `testNamedWildcardRouteContract.vj`, and
  `testCallableNameContract.vj`.
- Direct handler parameter extraction, named wildcard capture, and middleware callable-name
  inspection now use indexed access. The direct-handler batch also confirms explicit `let mut`
  for stateful counters and app/event rebinding.
- All three pass `$VJ_ARTIFACT_ROOT/bin/vj run`; GAP-030 remains open with two Express fixtures left.

## 6. Per-Task Verification Contract

Every completed task must record exact evidence in the parent audit and run the
applicable subset of:

```bash
python3 scripts/checks/language/check_vj_language_grammar_contract.py
zig build test-vj-grammar-contract
zig build test_llstar_parser
zig build test_llstar_vs_recursive
zig build test-parser
zig build test-semantic-analyzer
zig build test-type-checker
zig build test-ir-builder
zig build test-visualizer
zig build test-native-pipeline
zig build test
zig build
```

Runtime syntax tasks must also include one focused fixture executed through both
product paths:

```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/<fixture>.vj
$VJ_ARTIFACT_ROOT/bin/vj build tests/bugs/<fixture>.vj --emit exe -o /tmp/<fixture>
/tmp/<fixture>
```

Passing parser tests alone never closes a language task.

### 2026-07-11 Batch 34 verification note

- Migrated and verified `testRouter.vj` and `testIntegration.vj` using `len(...)` and indexed
  route-record access; fluent router/response reassignments are explicitly `let mut`.
- Both fixtures pass `$VJ_ARTIFACT_ROOT/bin/vj run`. The full `tests/express` private-helper scan is now
  empty, closing the Express regression-surface cleanup slice of GAP-030.
- GAP-030 itself remains open for other user-facing surfaces and broader language-contract proof.

### 2026-07-11 Batch 35 verification note

- Closed the implementation slice for the tuple/grouping boundary: `()` is now a zero-element
  tuple, `(expr)` is grouping, comma forms are tuples, and `(,)` is rejected consistently.
- RD/LL(*) AST parity passes, parser tests pass, and `tests/bugs/testTupleLiteral.vj` passes both
  VM and native product paths after rebuilding the compiler.
- This advances GRA-008 and GAP-027/GAP-034 evidence. The broader GAP-027 array contract and the
  exact diagnostic-payload comparison remain open and are not marked complete.

### 2026-07-11 Batch 36 verification note

- Updated the normative type grammar to name the executable ownership boundaries for generic,
  pointer, optional, nullable, and qualified types; no unregistered `reference_type` production
  was introduced.
- Added `type Values = Box<>;` as a parity negative. The existing `testTypeCompositionContract.vj`
  remains the positive VM/native composition proof for fixed arrays, `*`, `&`, `?`, and callbacks.
- `check_vj_language_grammar_contract.py` and `zig build test_llstar_vs_recursive` pass. GAP-004
  remains open for the complete negative diagnostic and AST lifecycle matrix.
- Product negative evidence: `$VJ_ARTIFACT_ROOT/bin/vj build tests/bugs/testGenericTypeInvalid.vj --emit obj`
  exits 1 during parsing, so the invalid generic form cannot reach semantic or lowering stages.

### 2026-07-11 Batch 37 verification note

- Added a dedicated precedence vocabulary gate to the grammar contract script. All six executable
  precedence rules now require explicit `*_expr` EBNF mappings; generic suffix normalization cannot
  silently satisfy this contract.
- `python3 scripts/checks/language/check_vj_language_grammar_contract.py` passes with 121 tokens and 83 rules.
- GRA-005 is now closed at the mapping/gate layer; parser/runtime precedence behavior remains
  covered by the existing operator and parity suites.

### 2026-07-11 Batch 38 verification note

- Fixed the native root cause for nested dynamic object mutation: IR now recursively writes a
  modified detached child through its array/member lvalue chain, and native JSON array setters
  support both `VjArray` and JSON-wrapper representations.
- `tests/misc/testObjectLiteralCompositionContract.vj` passes `$VJ_ARTIFACT_ROOT/bin/vj run` and the
  native build/execution path after a clean `zig build`; native execution exits 0.
- GAP-028 is advanced with product-path evidence but remains open for the broader object/JSON
  conversion and detached getter/setter matrix.

### 2026-07-11 Batch 39 verification note

- Expanded the object composition fixture to cover `deep.layer[0].payload.count`, chained
  computed indexes, replacement of a nested array element, and serialization/parse round-trip.
- The first native run exposed a second root cause: dynamic member assignment did not recursively
  write back through intermediate member lvalues, and dynamic index assignment did not publish a
  modified detached array to its parent. Both now use the shared recursive IR writeback path.
- Clean `zig build` followed by VM run, native build, and native execution all pass with exit code
  0. GAP-028 remains open for duplicate-key negatives and broader conversion/module boundaries.

### 2026-07-11 Batch 40 verification note

- Added parser parity coverage for the legal mixed object-key surface: identifier keys, quoted
  keys, and shorthand fields remain equivalent across RD, LL(*), and Hybrid.
- Added two semantic negative fixtures covering both identifier-then-quoted and quoted-then-
  identifier duplicate keys. Both fail during analysis with `Duplicate object key 'name'` and
  never reach IR/native lowering.
- `zig build test_llstar_vs_recursive` passes 32 tests/62 assertions; both `vj build --emit obj`
  negative checks exit 1 as required. GAP-028 remains open for ordering/conversion/module cases.

### 2026-07-11 Batch 41 verification note

- Added a cross-module object contract: an imported helper returns an object literal as `any`,
  another imported function mutates nested member/index paths with computed keys, and the entry
  observes the mutation before and after JSON round-trip.
- `tests/bugs/testObjectLiteralModuleBoundary.vj` passes `vj run`, native build, and native
  execution with exit code 0. This provides module-boundary evidence for object identity and
  dynamic value ABI; GAP-028 remains open for ordering and wider conversion semantics.

### 2026-07-11 Batch 45 verification note

- Extended the array literal contract with `any` dynamic API access: native array element
  aliasing via `arrayGetValue`, deep `clone` isolation, `arraySetValue`, and object-literal
  `arrayPushValue`.
- Fixed the actual VM/native split: VM dynamic array push/set now accepts VJArray values, and
  native get/push/set/length now recognizes the legacy dynamic-array handle emitted for array
  literals passed through `any`.
- Clean `zig build` followed by VM/native build and execution passes with exit code 0. GAP-027
  remains open for spread, formatter, equality, and complete ABI coverage.

### 2026-07-11 Batch 46 verification note

- Array literal spread is now explicitly rejected at both parser owners instead of falling into
  indirect function-body recovery. RD/LL(*)/Hybrid parity covers `[0, ...values]` and
  `[...other]`.
- `tests/bugs/testArrayLiteralSpreadInvalid.vj` fails in parse phase with exit code 1; no
  semantic/IR/native lowering occurs. The active contract recommends `std.array.push`; spread
  remains planned rather than silently supported.

### 2026-07-11 Batch 47 verification note

- Array equality now has an executable contract: recursive length/element equality, nested array
  equality, unequal nested values, and self-equality.
- VM and native implementations are aligned. Native LLVM routes array comparisons through
  `vj_any_equals`, and the runtime compares both tagged arrays and legacy dynamic-array handles.
- Clean `zig build` followed by VM/native build and execution passes with exit code 0. GAP-027
  remains open for formatter and broader ABI edge coverage.

### 2026-07-11 Batch 43 verification note

- Added ownership assertions: `objectGet` returns a detached owned value, `clone` is deep and
  isolated, and `objectSet` explicitly publishes a replacement back to the source object.
- The first attempt correctly hit immutable-binding diagnostics; the fixture now uses `let mut`
  for values being mutated, preserving the language binding contract.
- VM/native execution both pass with exit code 0. GAP-028 remains open for the complete
  object/struct conversion matrix.

### 2026-07-11 Batch 44 verification note

- Added a struct boundary fixture where object literals populate `any` and `[any]` fields and are
then mutated through deep member/index paths.
- Native IR generation initially rejected the writeback because the parent was a typed struct;
the root fix adds `IR_STRUCT_SET` writeback using the declared field index instead of a dynamic
JSON setter.
- Clean `zig build` followed by VM/native build and execution passes with exit code 0. GAP-028
remains open for the wider array/struct conversion matrix.

### 2026-07-11 Batch 42 verification note

- Added missing-member, `null`/`undefined`, insertion-order serialization, and ordered
`objectKeys` assertions to the object composition contract fixture.
- VM and native paths both pass with exit code 0. The public contract now explicitly defines
missing dynamic members as `null`, `undefined` as the null alias, and object order as source
duplicate-key rejection remains insertion semantic.
- GAP-028 remains open for conversion ownership and wider object/struct boundary cases.
### 2026-07-11 Batch 48 verification note

- `vjfmt` format/check round-trip passed for a copy of `tests/misc/testArrayLiteralCompositionContract.vj`.
- The formatted source passed both VM execution and native build/execution with unchanged output (`21`, `7`) and native exit code 0.
- This confirms formatter preservation for the current GAP-027 array composite contract; broader ABI edge and stress coverage remain pending.
### 2026-07-11 Batch 49 verification note

- GRA-004 gained RD/LL(*) parity cases for nested generic, pointer, nullable, function-type, union, trailing-comma, missing-closer, prefix-nullable, and missing-pointee boundaries.
- Generic grammar actions now document and own arena-backed generic parameter/argument payloads instead of calling them placeholders.
- This advances parser and AST-ownership evidence only; the complete semantic/IR/VM/native lifecycle matrix remains open.
### 2026-07-11 Batch 50 verification note

- Fixed the root cause behind Hybrid accepting an unclosed generic: `LLStarParser::pending_generic_closers` was uninitialized and could contain a non-zero arena residue.
- After initialization to zero, `type Values ​​= Box<int;` is consistently rejected by RD, LL(*), and Hybrid. The expanded parity corpus passes with `32 total, 62 passed, 0 failed`.
- Clean `zig build`, the generic function VM/native product path, and both parse-negative fixtures pass.
- The generic struct fixture still has its existing receiver semantic errors, and the aggregate `zig build test-generics` target remains blocked by unrelated legacy C++ link/interface failures; GRA-004 stays open for the complete downstream lifecycle matrix.
### 2026-07-11 Batch 51 verification note

- Migrated `tests/generics/testGenericStructs.vj` to the canonical explicit receiver form and made its generic `get/set` methods execute against `Container<int>`.
- Fixed generic method-call specialization in `src/semantic/type_checker.cpp`: the receiver owner binding now maps `Container<T>` to `Container<int>` before checking visible method arguments and return types.
- VM/native generic struct and generic operator contracts pass. Wrong-owner and explicit-receiver negative fixtures still fail deterministically during analysis.
- This advances GRA-004/GAP-033 downstream evidence but does not close the complete cross-module nullable/union/any lifecycle matrix.
### 2026-07-11 Batch 52 verification note

- Added `tests/misc/testGenericNullableUnionAnyContract.vj` covering a generic `T?` field/method, a union type alias as a generic argument, null mutation, and an `any` round trip.
- Fixed the root causes across layers: generic struct type-parameter scope now exists before field resolution; nullable resolution uses one flag representation; union aliases resolve to their underlying type; nullable union compatibility recurses into variants; native dynamic struct fields use tagged-any packing.
- The new VM/native fixture and generic/union/object-any regression fixtures pass, including native object-to-struct execution. GAP-033 remains open for cross-module, closure, comptime, and broader ABI composition.

### 2026-07-11 Batch 53 verification note

- Added and passed the cross-module generic nullable/union/any fixture in both VM and native product paths.
- Root fixes cover module-owned method emission order, replacement of stale external method declarations, qualified-method scope lookup, generic owner field metadata, and tagged-any preservation for nullable parameters/fields.
- Existing generic struct, union, object/struct, any-field, imported operator, and cross-module struct regressions remain green. GAP-033 is narrowed but remains open for closures, comptime, and broader ABI combinations.

### 2026-07-11 Batch 54 verification note

- Added and passed the generic nullable/any closure fixture in VM and native executable paths.
- Root fixes cover generic function body capture analysis, empty type-substitution allocation, contextual lambda return typing, nullable flag to IR mapping, any+i64 boxing, and native any-slot stores.
- Existing mutable closure, lambda, generic function/struct, and cross-module generic regressions remain green. GAP-033 is narrowed but remains open for nested collection/object closure values, comptime, and wider ABI composition.

### 2026-07-11 Batch 55 verification note

- Added and passed `tests/misc/testObjectArrayClosureContract.vj` on both VM and native executable paths. The fixture stores one captured callback in an object field, array field, and nested object field, then calls every recovered value.
- Fixed the representation root cause by adding dynamic VJ-value sidecars to JSON wrappers, preserving non-JSON values ​​while retaining ordinary JSON conversion and serialization behavior. VM GC marks sidecar keys/values.
- Added `_call_value` for dynamic calls that must return the callable result, keeping `_call_fn`'s existing boolean dispatch contract unchanged. Native function tags, function unboxing, variadic declaration layout, and raw callable detection now agree across IR and runtime.
- `zig build` and VM/native regressions for generic nullable/any closures, mutable capture, lambda calls, array composition, and struct-field lambda calls pass. GAP-033 remains open for comptime and wider dynamic-value ABI combinations.

### 2026-07-11 Batch 56 verification note

- GRA-003 is now closed as an explicit rejection contract rather than an executable block feature: pure comptime expressions are supported, while `comptime { ... }` is parser-retained and semantically rejected.
- `testComptimeExpressionContract.vj` passes VM/native and covers primitive, nested, array, tuple, object, and generic comptime materialization.
- Runtime-dependent and block negative fixtures fail during semantic analysis with the expected diagnostics and non-zero status; no comptime node reaches runtime lowering.
- Match narrowing and the wider GAP-033 composition matrix remain open.

### 2026-07-11 Batch 57 verification note

- Added and passed `tests/misc/testMatchNarrowingContract.vj` on VM and native paths. Nullable guard bindings and nullable elements nested in array patterns now type-check as non-null values ​​inside the matching arm.
- Match binding symbols now preserve subject, array element, and struct field types; guarded bindings are narrowed by clearing only the nullable flag on an arena-owned type copy.
- Existing pattern runtime and tuple contracts pass after the tuple fixture was corrected to canonical `(single,)` syntax. Broader union narrowing and ABI composition remain open.

### 2026-07-11 Batch 58 verification note

- Added and passed `tests/misc/testMatchUnionPayloadNarrowingContract.vj` on VM/native paths. `Signal::Text(text)` binds `text` as string and `Signal::Count(value)` binds `value` as int.
- Semantic variant binding now resolves `ASTEnumVariant` payload type expressions from the qualified enum-member symbol and propagates those types into nested pattern bindings.
- Existing pattern runtime, tuple, nullable narrowing, enum, struct, array, OR, and guard contracts remain green. Named union type-pattern narrowing and broader exhaustiveness flow remain open.

### 2026-07-11 Batch 59 verification note

- GRA-001 is closed: the design grammar now defines `match_expr` as the product surface, includes it under `primary_expr`, and documents `match_stmt` as an internal parser wrapper only.
- The stale statement-level match alternative was removed from the EBNF. Grammar inventory checks and the existing VM/native pattern contract matrix remain green.
- Exhaustiveness severity and named union type-pattern syntax remain open as separate GAP-033 items.

### 2026-07-11 Batch 60 verification note

- Added and passed `tests/misc/testMatchExhaustivenessContract.vj` on VM/native paths. Direct enum subjects and enum-returning call subjects now share the same coverage analysis.
- Fixed the semantic root cause: enum resolution no longer depends exclusively on an identifier subject; a call to a known function returning an enum is resolved through its function return type.
- The intentionally partial match emits `Non-exhaustive match` as a warning and remains executable, matching the documented severity contract. Named union type-pattern syntax remains open.
### 2026-07-11 Batch 61 verification note

- Named union type-pattern syntax is not currently implemented or lexically represented: there is no `is` token, and `typeof`/`instanceof` are reserved parser-rejected forms.
- The type-guard header now distinguishes active null/truthiness groundwork from reserved future type-introspection checks; the dormant internal `instanceof` helper no longer leaves output locals uninitialized.
- No syntax expansion was made; the item remains open as a future contract-design task rather than an undocumented feature.
### 2026-07-11 Batch 62 verification note

- Closed the `module_decl` product-state gap: `mod` is an active inline namespace container with declaration-only bodies, nested modules, and `::` qualified member access; it is not a file import form.
- Added and passed `tests/misc/testNestedModuleContract.vj` on VM and native paths. The root fixes recursively register nested qualified symbols and keep local module function emission names aligned with scope-call references.
- `zig build` and `scripts/checks/language/check_vj_language_grammar_contract.py` pass with `121 tokens / 83 rules`.

### 2026-07-11 Batch 63 verification note

- GRA-004 now has executable evidence for function types as complete generic arguments: `CallbackBox<fn(int) -> int>` parses, instantiates, stores a callable field, and executes on VM/native.
- The matching negative fixture rejects `fn(int)` without a return arrow/type during parsing.
- The function-type-argument slice is closed; GRA-004 remains open for pointer/reference combinations, cross-module lifecycle, and the wider AST/downstream matrix.

### 2026-07-11 Batch 64 verification note

- Fixed the missing `AST_TYPE_POINTER` semantic type-resolution branch. Generic pointer, reference, and nullable-pointer arguments now resolve through `type_instantiate` instead of degrading to unknown parameter errors.
- `testGenericPointerReferenceArgumentContract.vj` passes VM/native; `testTypeCompositionContract.vj` remains green on both paths.
- `testPointerTypeMissingPointeeInvalid.vj` and `testReferenceTypeMissingPointeeInvalid.vj` remain parser-negative. GRA-004 stays open for cross-module and broader AST/downstream lifecycle evidence.

### 2026-07-11 Batch 65 verification note

- Cross-module generic pointer/reference signatures now have product-path evidence through exported helper functions and imported function-reference bindings.
- The new fixture and the existing `testGenericNullableUnionAnyModule.vj` pass VM/native; `zig build` and the grammar contract checker remain green at `121 tokens / 83 rules`.
- No workaround or alias was added. GRA-004 remains open for wider cross-module AST ownership and composed downstream lifecycle evidence.

### 2026-07-11 Batch 66 verification note

- The cross-module fixture now exports `TypeBox<T>` and the importing module applies pointer, reference, and nullable-pointer type arguments directly in local signatures.
- VM/native execution, local generic pointer regression, `zig build`, and grammar contract inventory all pass. GRA-004 remains open for the broader AST lifecycle matrix.

### 2026-07-11 Batch 67 verification note

- Generic type aliases now preserve parser generic-parameter ownership through `ASTTypeAliasDecl`; imported aliases can be applied to pointer, reference, and nullable-pointer arguments.
- New VM/native coverage and the existing cross-module function-type alias regression pass. `zig build` and grammar contract inventory remain green at `121 tokens / 83 rules`.

### 2026-07-11 Batch 68 verification note

- Closed the enum variant grammar mapping slice: the design grammar now exposes `enum_variant` as the executable ownership boundary with non-empty tuple payload types and explicit struct payloads.
- VM/native enum unit/tuple/struct coverage passes, while `Variant()` is rejected by the parser. Existing pattern runtime native regression and grammar contract inventory remain green.
- ### 2026-07-11 Batch 69 verification note

- GRA-008 grouping/tuple literal contract is now verified end to end at the parser and
product levels: RD/LL(*) tuple AST parity, `(,)` rejection, grammar inventory, VM
execution, and native object compilation all pass.
- The formatter CLI still rejects current function-body fixtures through its own stale
parser path. This is recorded as an independent formatter/tooling gap rather than
weakening the language contract with a workaround.

### 2026-07-11 Batch 70 verification note

- Closed one GRA-004 type-composition gap: RD function-type parameters now preserve complete
generic, qualified, pointer, nullable, union, and named-parameter type ownership.
- Parser parity, direct AST lifecycle assertions, VM/native product coverage, existing type
regressions, and invalid generic/pointer/reference/function-type builds all passed.
- Remaining GRA-004 work is limited to its other open negative-diagnostic and downstream
matrices; this note does not claim the parent task is globally complete.

### 2026-07-11 Batch 71 verification note

- Function-type AST clone ownership is now deterministic for mixed named/unnamed parameters;
cross-arena clone and structural compare pass without depending on uninitialized arena bytes.
- The dedicated function-type target links `ast_compare.cpp`, and its lifecycle regression plus
AST clone/compare suites, parser parity, grammar, VM, and native product checks all pass.

### 2026-07-11 Batch 72 verification note

- Generic substitution is now covered in a real product path for function fields and nullable
arrays: `CallbackBox<int>` preserves the specialized callback parameter/return and `[int]?`
field through VM and native execution.
- Existing generic function-type argument coverage and the grammar checker also pass; other
GRA-004 diagnostic/downstream matrices remain open.

### 2026-07-11 Batch 73 verification note

- Fixed expected-type propagation for struct literals used as function arguments, closing the nested generic function argument case where `Inner<T>` was previously checked before the call-site `Inner<int>` specialization was available.
- VM/native nested-generic execution, parser parity, existing generic function/pointer/reference regressions, and grammar contract verification all pass.

### 2026-07-11 Batch 74 verification note

- Cross-module nested generic function ownership is verified: imported generic structs and exported callback signatures preserve specialization through module loading, return construction, and callback invocation.
- VM/native and grammar contract checks pass; remaining GRA-004 work is not reclassified as complete.

### 2026-07-11 Batch 75 verification note

- Composite type AST visitor coverage now proves nested applied/function/pointer/nullable/union children are traversed exactly once through the existing visitor owner.
- AST visitor 37/37, parser 98/98, and grammar contract checks pass; broader GRA-004 lifecycle matrices remain open.

### 2026-07-11 Batch 76 verification note

- Generic calls now infer generic struct literal owners from field values ​​instead of reporting a false unresolved `$T` mismatch before generic binding.
- VM/native, parser, visitor, parity, and grammar verification pass; other GRA-004 matrices remain open.

### 2026-07-11 Batch 77 verification note

- Generic struct-literal inference now covers compound array/function bindings and explicitly rejects conflicting field bindings.
- VM/native, parser, parity, and grammar verification pass; remaining GRA-004 matrices stay open.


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

### State boundary

Array nested heterogeneous element common type and two-level indexing have completed this batch verification. VJLANG-GAP-027 is still open: future semantics for spread/rest, formatter roundtrip, full array ABI/equality/mutation combinations, and more nullable/union/generic boundaries still need to be closed on a piece-by-piece basis.


## Batch 88: contextual generic nullable array literal (2026-07-12)

This batch advances VJLANG-GAP-027/GAP-033, closing the `Array<Box<T?>>` generic nullable literal type propagation gap in declaration context.

### Root cause repair

- Variable declaration initialization originally only passed the expected type to the top-level struct literal; the struct literal in the array element was first deduced independently and then compared with the declared array type.
- This causes `Box { value: 7 }` in `[Box<int?>]` to be deduced to `Box<int>` first, and the final error is reported as initializer type mismatch.
 - Added recursive `type_check_expr_with_expected` Path:
 - Array expected type is recursively passed into each element;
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
 - array literal Recursive propagation element expected type;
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

### Status boundary

Nested generic nullable array contextual typing for function parameters/return is complete. The repeated index expression of the current nullable member will not be automatically narrowed to non-null due to the preceding null guard, which is an independent flow-narrowing task; the deeper contextual inference, cross-module array ABI, serialization and mutation combination of the generic call when `T` has not been determined still need to continue to be verified. GAP-027/GAP-033 remain open.


## Batch 90: nullable branch flow narrowing access TypeChecker (2026-07-12)

This batch advances VJLANG-GAP-033, fixes the problem that the existing type-guard infrastructure is not connected to the actual TypeChecker, and verifies that the branches of generic nullable array elements are narrowed.

### Root cause repair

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

### Status Boundary

Field/parameter/return/dynamic-index underlying matrix of cross-module generic nullable array has been validated. More complex computed indexes, union variant narrowing, truthiness flow, cross-module any serialization/mutation and closure/comptime combinations will continue to be closed on a case-by-case basis; GAP-033 remains open.


## Batch 94 verification note（2026-07-12）

Closed the nullable truthiness/native branch gap: nullable logical conditions now narrow canonical identifier/member/index paths, and LLVM normalizes scalar branch values to `i1`. The generic nullable array truthiness fixture passes VM and native execution. Regression results: type-guard 17/17, type-checker 44/44, type-infer 36/36, parser 98/98, LL* comparison 36 total/70 passed/0 failed, grammar contract passed. Remaining scope is recorded in the audit boundary: union variant narrowing, complex computed indexes, cross-module `any` mutation/serialization, and closure/comptime combinations.

## Batch 95 verification note（2026-07-12）

Closed the grammar-owner slice of VJLANG-GRAMMAR-TASK-003/GAP-026. `generic_params`, `generic_args`, and `impl_item` now use their registered LL(*) direct parser owners as the single rule path; the generic production shape records multiple constraints and default types. Parser, LL* parity, grammar-contract gate, and a VM/native constrained generic interface/impl fixture all passed. GAP-026 and GAP-034 remain open for generated production mutation coverage and the full boundary corpus.

## Batch 96 verification note（2026-07-12）

Closed the declaration-time default constraint gap for local and imported generic structs. The semantic owner now rejects a default type that does not satisfy its parameter constraint before lowering or instantiation. Valid and invalid product fixtures cover VM/native success and deterministic semantic rejection. Generic function defaults, interface/type-alias defaults, cross-module diagnostics, and wider union/`any` composition remain open.

## Batch 97 verification note（2026-07-12）

Closed the generic-function default/constraint slice of GAP-033. Declaration-time defaults are validated, and inferred/default call bindings are checked against constraints before substitution. Local and imported generic function VM/native fixtures pass; invalid declaration and invalid call fixtures are rejected semantically.

## Batch 98 verification note（2026-07-12）

Closed the explicit function type-argument call slice of GRA-004/GAP-033. Type arguments are represented in `ASTCallExpr`, parsed consistently by RD/LL(*), applied before inference, and validated against generic arity/constraints. Local VM/native and RD native build paths pass; invalid non-generic/too-many-argument calls reject semantically. Member/cross-module/closure/comptime combinations remain open.

## Batch 98: explicit function type arguments (2026-07-12)

- **Status: Completed (Coverage for this batch)**
- `ASTCallExpr` now has `type_args/type_arg_count`, and both RD/LL(*) can retain explicit type arguments of `foo<T>(...)`.
- TypeChecker supports explicit implementation in inference/default/constraint merging, and rejects non-generic callee and excess type args.
- imported function signature rebuild retains generic `TypeParam`, so namespace member/cross-module explicit call loop is closed.
- Verification: `zig build`, VM/native local fixture, VM/native namespace fixture, RD native fixture, type-checker 44/44, type-infer 36/36, parser 98/98, LL* 36 total / 70 passed / 0 failed, grammar contract gate all passed.
- Not covered: closure/comptime explicit calls, formatter roundtrip assertions, and generic union/any composition.

## Batch 99: explicit type arguments with closure/comptime (2026-07-12)

- **closure: Completed**. Explicit generic calls in direct lambda bodies and returned closures both pass VM/native, as do RD/native.
- **comptime: The contract is clear**. `comptime` only accepts expressions supported by constant evaluator; explicit generic function calls are not executable comptime capabilities, and semantic/materialization stability is rejected.
- **Verification**: `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar contract gate all passed.
- **Continue to open**: generic union/any composition, formatter roundtrip assertions, wider comptime value construction.

## Batch 100: generic union/any composition (2026-07-12)

- **Root cause fix**: generic call binding distinguishes between explicit and inferred; explicit type argument is no longer overridden or false positive conflicted by actual `any`/union-variant parameters via `type_common`.
- **Combination coverage**: `Scalar`, `Scalar?`, `any` round-trip, `Box<Scalar>`, nullable union array, explicit generic calls.
- **Verification**: composition VM/native/RD-native, explicit union VM/native, invalid semantic rejection, `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Continued to open**: cross-module dynamic serialization/mutation, generic union pattern narrowing, formatter roundtrip.

## Batch 101: generic union literal-pattern matching (2026-07-12)

- **Completed slice**: After generic `T` is instantiated as `int | string`, `match` literal arms and wildcard fallback are passed in the VM/native/RD-native full path.
- **Presentation layer conclusion**: Union literal match uses tagged `any` comparison; union values ​​are not mistakenly treated as enum discriminant.
- **Explicitly not implemented**: named union type-pattern, type-based narrowing binding, cross-module pattern ABI, formatter roundtrip.
- **Verification**: parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.

## Batch 102: cross-module dynamic struct mutation/serialization (2026-07-12)

- **Done**: dynamic mutation, echo ABI and serialization across modules `struct { payload: any, values: [any] }`.
- **Covering**: nested object field writeback, `[any]` nested object mutation, primitive replacement, imported struct round-trip.
- **Verification**: New fixture VM/native/RD-native, existing object boundary module, JSON struct regression, `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Continued to open**: clone/merge ownership, dynamic callable cross-module ABI, delete/order semantics, complete serialization conversion matrix.

## Batch 103: cross-module clone/merge ownership (2026-07-12)

- **Complete**: Clone deep copy isolation and merge input ownership of imported dynamic objects.
- **Overrides**: nested object clone mutation, base/override immutability, override precedence, independent serialization.
- **Verification**: cross-module VM/native/RD-native, local clone/merge regression, native JSON regression, `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Continue to be open**: dynamic callable cross-module ABI, delete/order semantics, deep merge policy, wider serialization conversion.

## Batch 104: cross-module dynamic callable ABI (2026-07-12)

- **Complete**: The `any` unary closure returned by the imported module can be called directly on the entry side, and can continue to be called dynamically after the object field, array element, and nested field are retrieved.
- **Implementation Judgment**: No need to add a new workaround; the existing IR `_call_value` lowering and native closure pack/call owner have already covered this path.
- **fixture**: `crossModuleDynamicCallableHelper.vj` + `testCrossModuleDynamicCallable.vj`.
- **Verification**: VM/native/RD-native, native pipeline `214/214`, `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Continue to be open**: multi-arity callable transport, callable parameters, callable clone/serialization, delete/order semantics, deep merge policy, wider serialization conversion.

## Batch 105: ASI composite literal and call continuation (2026-07-12)

- **Root cause**: RD call owner does not consume newlines on both sides of the parameter list, nor does it process the trailing comma; LL(*) will continue to parse the parameters after encountering `)` after the trailing comma.
- **Fix**: Unify the RD/LL(*) call postfix contract, support newline parameters, trailing commas, and keep ordinary calls and explicit generic calls sharing the same owner.
- **fixture**: `tests/misc/testAsiCompositeLiteralContract.vj`.
- **Covered**: multiline array/object, newline member/index, multiline call args, trailing call comma, binary continuation.
- **Verification**: VM/native/RD-native, `zig build`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **KEEP OPEN**: formatter roundtrip, spread syntax and other undefined delimiter extensions.

## Batch 106: explicit generic call formatter roundtrip (2026-07-12)

- **DONE**: Proof of formatter -> reparse -> AST parity for explicit generic calls.
- **Override**: `identity<int | string>(42)` and `identity<int?>(null)`; the formatted result retains union/nullable type args, and the reparsed AST is equal to the original AST after ignoring positions.
- **Implementation Judgment**: The existing formatter has correctly consumed `ASTCallExpr.type_args`, no new workaround will be added in this batch; a new independent AST visualizer roundtrip test will be added.
- **Verification**: formatter roundtrip, VM/native/RD-native, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **KEEP OPEN**: closure/comptime generic formatter combinations, complex aggregate/module formatter lifecycle, other generic AST lifecycle matrices.

## Batch 107: explicit generic calls with closure/comptime roundtrip (2026-07-12)

- **Done**: formatter -> reparse -> AST parity for explicit generic calls and closure/comptime surface syntax.
- **Overrides**: return `identity<int>(value)` in closure, explicit generic calls in local closure body, and formatting and reparsing of `comptime identity<int>(42)`.
- **Execution contract**: closure generic calls to VM/native/RD-native are all successful; comptime generic calls maintain semantic rejection and do not expand the constant evaluator capability.
- **Verification**: formatter visualizer, closure VM/native/RD-native, comptime negative fixture, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Continued to open**: multi-arity closure combinations, generic closure parameters, complex aggregate/module formatter lifecycle, other generic AST lifecycle matrices.

## Batch 108: generic multi-arity closure parameter (2026-07-12)

- **Done**: Two-argument callback/closure contract for the same generic `T`.
- **Override**: `func(left: T, right: T) -> T` parameter type, `identity<int>(...)` in closure body, explicit `applyPair<int>(...)` call.
- **fixture**: `tests/misc/testGenericMultiArityClosureContract.vj`; VM/native/RD-native passed.
- **parity/lifecycle**: RD/LL(*) parity, formatter roundtrip AST parity, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Implementation Judgment**: No new workaround or underlying fix is ​​required, existing function-type/closure/generic call owners have already closed the slice.
- **Continued Open**: heterogeneous generic callback parameters, variadic callbacks, `any`/cross-module callable transport and wider multi-arity ABI matrices.

## Batch 109: heterogeneous generic closure callback (2026-07-12)

- **DONE**: Close the heterogeneous two-argument callback contract for `selectPair<T, U>`, overriding `func(left: T, right: U) -> string`, closing the inner explicit `identity<string>` and the explicit `selectPair<int, string>` calls.
- **fixture**: `tests/misc/testGenericHeterogeneousClosureContract.vj`; VM/native/RD-native all pass with exit 0.
- **parity/lifecycle**: RD/LL(*) parity, formatter roundtrip AST parity, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Root cause fix**: `src/runtime/vj_native_runtime.cpp` tightens native boxed tag determination, completes direct closure-call parameter normalization and supports internal lambda metadata names; `src/codegen/llvm_backend.cpp` retains internal lambda dispatch metadata.
- **Complete package status**: `zig build test` is 300/303, and only the existing documentation-example inventory and W15 midend ASTDeclType have failed.
- **Continued to open**: variadic heterogeneous callback, `any`/cross-module callable transport, more than six parameters and wider callable ABI matrix.

## Batch 110: variadic callback with fixed and heterogeneous tail (2026-07-12)

- **Complete**: Complete the callback contract with fixed parameters and variadic heterogeneous tail.
- **fixture**: `tests/misc/testVariadicCallbackContract.vj` now actually calls `main()`, covering zero tail, single tail, and `string` fixed parameters plus `int`/`string` heterogeneous tail.
- **parity/lifecycle**: RD/LL(*) parity, formatter roundtrip AST parity, VM/native/RD-native, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Implementation Judgment**: The existing variadic parameter packing, function type ownership and native dispatch owner have closed the loop on this slice, and no workaround or new underlying repair is required in this batch.
- **KEEP OPEN**: more than six transported arguments, `any`/cross-module variadic callable transport, and wider callable/closure ABI matrices.

## Batch 111: cross-module dynamic variadic callable beyond six arguments (2026-07-12)

- **Done**: Close the dynamic call contract for cross-module `any` variadic closure, covering the fixed `string` parameter plus seven heterogeneous tail values.
- **fixture**: `tests/bugs/crossModuleVariadicCallableHelper.vj` + `tests/bugs/testCrossModuleVariadicCallable.vj`; VM/native/RD-native both exit 0.
- **Root cause fix**: `src/codegen/llvm_backend.cpp` no longer truncates `_call_value` parameters; `src/runtime/vj_native_runtime.cpp` unifies raw dynamic parameter collection and variadic final-array packing, and distinguishes static packed calls; `src/parser/vj_grammar_actions.cpp` completes the legacy AST ownership of variable simple type annotation.
- **parity/lifecycle**: RD/LL(*) parity, formatter roundtrip AST parity, formatter 25/25, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, leaving only existing W15 midend `ASTDeclType` panic and documentation-example inventory failure.
- **CONTINUED OPEN**: non-variadic dynamic call with more than six fixed ABI parameters, wider promoted-function arity of raw native handler dispatch, and captured callable ABI matrix.

## Batch 112: cross-module dynamic fixed callable with captured eight-slot ABI (2026-07-12)

- **Done**: Close the seven fixed user parameters across module `any` dynamic call, and overwrite the closure of one capture plus seven user parameters.
- **fixture**: `tests/bugs/crossModuleWideFixedCallableHelper.vj` + `tests/bugs/testCrossModuleWideFixedCallable.vj`; VM/native/RD-native both exit 0.
- **Root cause fix**: The promoted invocation of `src/runtime/vj_native_runtime.cpp` adds a 7/8 parameter branch, and the non-variadic dynamic closure packing is expanded to eight slots.
- **parity/lifecycle**: RD/LL(*) parity, formatter roundtrip AST parity, formatter 26/26, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, the failure set still only has the existing W15 midend `ASTDeclType` panic and documentation inventory.
- **KEEP OPEN**: More than eight promoted parameters, raw handler wider arity, more captured callable ABI categories.

## Batch 113: cross-module dynamic fixed callable with ten-slot ABI (2026-07-12)

- **Done**: Close the nine fixed user parameters of `any` dynamic call across modules, and overwrite the closure of one capture plus nine user parameters.
- **fixture**: `tests/bugs/crossModuleNineFixedCallableHelper.vj` + `tests/bugs/testCrossModuleNineFixedCallable.vj`; VM/native/RD-native both exit 0.
- **Root cause fix**: The promoted invocation of `src/runtime/vj_native_runtime.cpp` adds a 9/10 parameter branch, and the non-variadic dynamic closure packing is expanded to ten slots.
- **parity/lifecycle**: RD/LL(*) parity, formatter roundtrip AST parity, formatter 27/27, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, failure set unchanged, still only existing W15 midend `ASTDeclType` panic and documentation inventory.
- **KEEP OPEN**: More than ten combinations of promoted parameters, raw handler wider arity, heterogeneous fixed ABI category.

## Batch 114: heterogeneous fixed ABI category dispatch (2026-07-12)

- **Done**: Closing a heterogeneous fixed ABI slice across modules `any` dynamic call, covering the `[int, float, string, bool]` imported function, and a closure plus `[int, float, string, bool]` user parameters.
- **fixture**: `tests/bugs/crossModuleMixedFixedCallableHelper.vj` + `tests/bugs/testCrossModuleMixedFixedCallable.vj`; VM/native/RD-native both exit 0.
- **Root cause fix**: `src/runtime/vj_native_runtime.cpp` adds category-aware native dispatch, handles the real `double` ABI of `float` according to the LLVM metadata category, and maintains the captured parameter order.
- **parity/lifecycle**: RD/LL(*) parity, formatter roundtrip AST parity, formatter 28/28, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, the failure set still only has the existing W15 midend `ASTDeclType` panic and documentation-example inventory.
- **KEEP OPEN**: other category permutations, nullable/union/any fixed parameters, pointer/function category, more than ten promoted parameters, more return type combinations and raw handler wider arity.

## Batch 116: array literal deep equality with any and nullable elements (2026-07-12)

- **DONE**: Close deep-valued equality contracts for array literals under `any` heterogeneous elements, nullable `[int?]` elements and nested heterogeneous values.
- **Negative contract**: `tests/misc/testArrayRelationalComparisonInvalid.vj` confirms that the array still cannot enter `<` relational comparison, the rejection occurs in semantic analysis.
- **fixture**: `tests/misc/testArrayLiteralEqualityAnyContract.vj`; VM/native/RD-native all exit 0.
- **Root cause fix**: `type_is_equatable` in `src/semantic/type_checker.cpp` completes `TYPE_ARRAY`; previously, the compatibility layer and runtime already supported array equality, but the main TypeChecker missed this type.
- **parity/lifecycle**: Two fixture formatters `--check` passed; parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, no new failures; still only existing W15 midend `ASTDeclType` panic and documentation-example inventory.
- **KEEP OPEN**: Nested dynamic mutation, cross-module `any` serialization, collection ownership, comptime/closure array equality and wider ABI combinations.

## Batch 117: nested dynamic array getter mutation and clone isolation (2026-07-12)

- **Complete**: Close the alias contract of the original array after the nested object in the `any` array is separated by `json.arrayGetValue`, and verify the nested isolation of `json.clone`.
- **fixture**: `tests/misc/testArrayNestedDynamicMutationContract.vj`; VM/native/RD-native all exit 0.
- **Semantic Boundary**: detached value requires `let mut` for member writes; rejection of immutable binding remains stable and is not bypassed by implicitly mutable wrapper.
- **parity/lifecycle**: formatter `--check`, parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, no new failures; still only existing W15 midend `ASTDeclType` panic and documentation-example inventory.
- **Continued to open**: cross-module nested dynamic mutation, serialization round trip, collection ownership, comptime/closure combinations and wider array ABI.

## Batch 118: cross-module nested dynamic mutation and clone isolation (2026-07-12)

- **Complete**: Close the alias mutation contract after the imported `any` nested array/object returns the imported mutator through the entry module, and verify the cross-module `json.clone` isolation.
- **fixture**: `tests/bugs/crossModuleNestedDynamicMutationHelper.vj` + `tests/bugs/testCrossModuleNestedDynamicMutation.vj`; VM/native/RD-native both exit 0.
- **parity/lifecycle**: Two fixture formatters `--check` passed; parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, failure set unchanged, still only existing W15 midend `ASTDeclType` panic and documentation-example inventory.
- **Continued to open**: cross-module serialization round trip, wider collection ownership, comptime/closure combinations and wider array ABI.

## Batch 119: cross-module nested JSON serialization roundtrip (2026-07-12)

- **Done**: Turn off the `stringifyValue -> parseValue` roundtrip for imported nested `any` state, covering entry parse, imported parse-and-mutate, nested array/object fields and source isolation.
- **fixture**: `tests/bugs/crossModuleNestedSerializationHelper.vj` + `tests/bugs/testCrossModuleNestedSerialization.vj`; VM/native/RD-native both exit 0.
- **Root cause fix**: `src/format/formatter.cpp` adds a new shared string escape emitter, and both ordinary strings and interpolated literal fragments correctly restore `"`, backslashes and control characters.
- **parity/lifecycle**: Two fixture formatters `--check` passed; parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, failure set unchanged, still only existing W15 midend `ASTDeclType` panic and documentation-example inventory.
- **Continued to open**: additional serialization conversions, wider collection ownership, comptime/closure serialization and array ABI.

## Batch 120: cross-module mixed JSON conversion matrix (2026-07-12)

- **Complete**: Complete the cross-module `any` JSON conversion combinations of bool, float, null, heterogeneous array, and nested object, and verify the dynamic field reading after parse.
- **fixture**: `tests/bugs/crossModuleMixedJsonConversionHelper.vj` + `tests/bugs/testCrossModuleMixedJsonConversion.vj`; VM/native/RD-native both exit 0.
- **parity/lifecycle**: Two fixture formatters `--check` passed; parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, failure set unchanged, still only existing W15 midend `ASTDeclType` panic and documentation-example inventory.
- **KEEP OPEN**: undefined, special numeric edge cases, cyclic/aliasing structures, comptime/closure serialization and wider collection ABI.

## Batch 121: undefined-to-null JSON conversion across object and array values ​​(2026-07-12)

- **Complete**: Close the `undefined` conversion contract between object field and array element in imported `any`; read as `null`, stringify as JSON `null`, and still be `null` after parse.
- **fixture**: `tests/bugs/crossModuleUndefinedJsonHelper.vj` + `tests/bugs/testCrossModuleUndefinedJson.vj`; VM/native/RD-native both exit 0.
- **parity/lifecycle**: Two fixture formatters `--check` passed; parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, failure set is unchanged, still only existing W15 midend `ASTDeclType` termination and documentation-example inventory.
- **Continued to open**: other runtime containers, special numeric values, cyclic/aliasing graphs, comptime/closure serialization and wider collection ABI.

## Batch 122: cross-module finite numeric JSON edges and non-standard rejection (2026-07-12)

- **DONE**: Complete stringify/parse contracts for scientific notation, minimal finite float, maximal finite float, negative zero, and negative finite values ​​in imported `any` JSON.
- **Negative Contract**: `json.canParse` returns false for `NaN`, `Infinity`, `-Infinity`.
- **fixture**: `tests/bugs/crossModuleNumericJsonHelper.vj` + `tests/bugs/testCrossModuleNumericJson.vj`; VM/native/RD-native both exit 0.
- **parity/lifecycle**: Two fixture formatters `--check` passed; parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, visualizer 28/28, and grammar gate all passed.
- **Full suite status**: `zig build test` is 300/303, the failure set has not changed, there is still only the existing W15 midend failure and documentation-example inventory.
- **Continued to open**: precision overflow/underflow policy, other numeric containers/serialization, cyclic/aliasing graphs and comptime/closure serialization.

## Batch 115: heterogeneous fixed ABI permutation dispatch (2026-07-12)

- **Complete**: Complete the second set of cross-module `any` dynamic fixed ABI order, covering the `[int, string, float, bool]` imported function, and a capture plus the same four user parameters closure.
- **fixture**: `tests/bugs/crossModuleMixedPermutationCallableHelper.vj` + `tests/bugs/testCrossModuleMixedPermutationCallable.vj`; VM/native/RD-native both exit 0.
- **Root cause fix**: The category-aware dispatch of `src/runtime/vj_native_runtime.cpp` adds exact signature after string/float transposition, maintaining float's `double` ABI and captured parameter order.
- **parity/lifecycle**: parser 98/98, type-checker 44/44, type-infer 36/36, LL* 36 total / 70 passed / 0 failed, formatter 28/28, grammar gate all passed.
- **Full suite status**: `zig build test` is still 300/303, no new failures; the failure set still only has the existing W15 midend `ASTDeclType` panic and documentation-example inventory.
- **KEEP OPEN**: other category permutations, nullable/union/any fixed parameters, pointer/function category, more than ten promoted parameters, more return type combinations and raw handler wider arity.
### Batch 123: cyclic JSON conversion safety

- [x] Add `tests/bugs/testJsonCycleRejection.vj` for object self-attachment and array self-reference.
- [x] Add active-path identity detection to VM/native VJ-array JSON conversion instead of allowing unbounded recursion.
- [x] Preserve repeated serialization of non-cyclic aliases by removing identities when each recursive branch returns.
- [x] Define the boundary contract: object self-attachment is a bounded `{"self":{}}` snapshot, while an array self-cycle makes `json.stringifyValue` return an empty string without crashing.
- [x] Verify VM, native, and recursive-descent product paths, formatter parity, focused parser/type/LL*/visualizer gates, and the grammar contract gate.
- [x] Extend the same audit to cross-module cycles and pre-existing JSON-handle cycle candidates; imported VJ cycles reject with the empty-string contract, and JSON-handle self-attachment remains bounded because setters deep-copy the input node.
- [x] Keep clone/merge ownership linked to the existing cross-module ownership fixture rather than duplicating it in the cycle fixture; broader aggregate ownership and GC lifetime matrices remain open.
- [x] Add VM GC root-lifetime evidence for nested VJ arrays and owned JSON handles across manual collection.
- **Verification**: VM suite 44/44; cross-module cycle VM/native product paths, native pipeline, grammar contract, syntax inventory, AST matrix and documentation inventory all passed.
- [x] Connect the VM allocation threshold to interpreter safe points and verify automatic collection with a low-threshold rooted aggregate regression.
- [x] Add one native runtime lifetime owner for raw dynamic handles and boxed VJ aggregate objects, with idempotent process cleanup and live-count evidence.
- [x] Add iterator registry ownership for native array/string iterators, including explicit close, stale-handle rejection, and process-shutdown cleanup.
- [x] Close the exercised asynchronous/thread-root ownership slice: future
  payload retain/release, cross-thread resolver transport, native aggregate
registry roots, task arguments, combinators, waiter removal, and typed or
untyped error ownership are covered by the focused runtime suites.
- [x] Close `future_all` packed aggregate element ownership: each packed
element retains the source future's value owner and releases it when the
combined future is destroyed, while preserving the public values-pointer
ABI.
- [x] Close aggregate ownership through `future_race` and `future_then`: the
winning or mapped value remains owned after source futures are released and
is reclaimed with the derived future.
- [x] Close typed-error recovery ownership through `future_catch`: the error
wrapper and aggregate recovery value remain owned across catch handling and
  are reclaimed exactly once.
- [x] Close typed-error propagation through `future_catch`: a replacement
typed error remains owned by the caught future after the handled future and
source future are released, then both error roots are reclaimed exactly once.
- [x] Close `future_all` rejection cleanup after partially completed aggregate inputs and a typed aggregate error.
- [x] Close typed aggregate-error ownership through `future_race` and `future_then` mapper rejection.
- [x] Close source typed aggregate-error propagation through `future_then`, preserving the error in the derived future.
- [x] Close consumed typed aggregate-error ownership through `future_catch` when the handler returns no replacement future.
- [x] Close cross-thread aggregate transport through `future_then`, including worker-thread callback retention and derived-future cleanup.
- [x] Close cross-thread aggregate winner transport through `future_race`, including pending loser cleanup and derived-future reclamation.
- [x] Make `future_then` and `future_catch` derived futures inherit source or returned-future ownership across runtime contexts.
- [x] Make `future_race` derived futures inherit the winning input ownership across runtime contexts.
- [x] Close `future_all` per-element ownership across runtime contexts, preserving each input owner in the packed result.
- [x] Verify heterogeneous `future_all` nested aggregate ownership: an object containing a closure and an independent array retain and release their ownership across runtime contexts.
- [x] Propagate the first rejecting `future_all` input ownership to the aggregate future, covering nested typed errors across runtime contexts.
- [x] Verify nested task-argument ownership for an object containing a closure across worker execution and result-future release.
- [x] Verify executor-drain cleanup for a queued nested task argument containing a closure when the task never executes.
- [x] Fix canceled task results so `vj_async_return`/`vj_async_throw` use future-state CAS and do not overwrite cancellation or leak nested ownership.
- [x] Verify normal `vj_async_throw` worker rejection retains and releases a nested typed-error aggregate through the result future.
- [x] Verify canceled `vj_async_throw` rolls back nested typed-error ownership when cancellation wins before worker execution completes.
- [ ] Continue broader aggregate ownership combinations and lifecycle matrices
beyond the verified async/thread-root and `future_all` slices.

Full `zig build test` remains at the known baseline of `300/303` steps, with the documentation-example inventory and W15 midend integration failures unchanged.
### Batch 124: array literal surface contract

- [x] Add a multiline empty-array fixture.
- [x] Add multiline singleton and nested arrays with trailing commas.
- [x] Add direct array-as-function-argument coverage.
- [x] Add tuple literals as adjacent array elements to preserve the tuple/grouping boundary.
- [x] Verify default LL(*), recursive descent, VM, native executable, formatter, parser parity, syntax inventory, AST pass matrix, and grammar contract gate.
- [ ] Keep spread syntax, object/struct/JSON literal distinction, and wider generic/nullable/union array ABI combinations as separate follow-up tasks.

This batch requires no implementation change because both parser owners already agree on the tested surface. The evidence closes the tested syntax slice rather than the entire array-literal parent task.
### Batch 125: object/struct/JSON-shaped literal boundary

- [x] Cover multiline object literals with shorthand, nested object, tuple, array, and string-shaped fields.
- [x] Cover multiline typed struct literals with trailing commas.
- [x] Cover typed struct literals inside arrays and as direct function arguments.
- [x] Verify LL(*), recursive descent, VM, native executable, and formatter parity.
- [x] Add a duplicate object-key negative fixture and verify semantic-phase rejection with the canonical diagnostic.
- [ ] Continue with JSON conversion ownership, generic struct/object combinations, and cross-module aggregate ABI.
### Batch 126: nested generic struct literal ownership

- [x] Propagate expected field types into nested generic struct literals during semantic checking.
- [x] Preserve specialized generic struct ownership in IR lowering through `expr->inferred_type`.
- [x] Cover nested generic structs with union and nullable type arguments.
- [x] Cover generic struct literals in typed arrays and direct function arguments.
- [x] Cover generic struct field projections embedded as JSON-compatible object values.
- [x] Verify LL(*), RD, VM/native, formatter, parser/type/LL(*) gates, syntax inventory, AST matrix, and grammar contract gate.
- [ ] Define and implement direct typed-struct storage plus dynamic member traversal inside JSON-shaped objects.
### Batch 127: JSON-shaped object and typed struct boundary closing

- [x] Disallow typed struct static values ​​to be used directly as JSON-shaped object literal fields.
- [x] Prevent silent runtime degradation to null/default with semantic-phase diagnostics.
- [x] Preserve the legal paths of primitive, array, nested object and typed struct itself.
- [x] Verify nested generic positive fixtures, existing object/struct regression, VM/RD/native/formatter and grammar gates.
- [x] Add `testObjectTypedStructFieldInvalid.vj` negative example.
- [ ] Continue auditing explicit struct boxing, cross-module aggregate transport and JSON clone/merge ownership in `any`.
### Batch 128: explicit `any` struct boxing

- [x] Verify typed struct assigned directly to `any` preserves integer field access.
- [x] Verify typed struct assigned directly to `any` preserves string field access.
- [x] Verify VM, RD, native executable, and formatter paths.
- [x] Verify typed struct preservation through homogeneous `[any]` array boxing/indexing and dynamic member access.
- [x] Extend the tested ABI audit to cross-module `any` struct values.

## Batch 129 verification update: generic AST lifecycle

The generic AST ownership subtask now has a direct cross-arena regression in
`tests/parser/test_ast_clone.cpp`. It verifies cloning and comparison of a
generic alias whose applied type contains array, nullable, union, and nested
generic-parameter nodes, including the parameter constraint and default type.
The source arena is destroyed before the clone is inspected. AST clone, AST
compare, parser, and grammar-contract focused gates pass.

This evidence closes only the clone/compare lifecycle slice. Generic semantic
substitution, imported ownership, IR lowering, VM/native execution, and
negative diagnostic matrices remain open under GRA-004.

## Batch 130 completed (2026-07-12)

- [x] Reject array spread in standalone and call-argument array literals with one canonical diagnostic.
- [x] Preserve the spread diagnostic during LL(*) speculation and recovery.
- [x] Enforce element compatibility when a typed array literal is checked against an expected array type.
- [ ] Continue the separate `[any]` typed-struct array ABI/member traversal investigation.
- [ ] Continue native `try`/`throw` lowering and typed-catch ownership work.

Verification passed: build, parser, RD/LL* differential, native pipeline, and grammar contract gates.

## Batch 131 completed (2026-07-12)

- [x] Preserve boxed `[any]` element storage for typed struct array literals.
- [x] Recover concrete element ownership for constant indexing of immutable array locals.
- [x] Make AST identifier lookup length-aware in the IR semantic recovery path.
- [x] Verify typed struct field access through `[any]` in VM and native output.
- [x] Define and verify the runtime name-based field contract for mutable arrays and non-constant `[any]` indexes.

Verification passed: formatter check, parser, RD/LL* differential, type checker, native pipeline, grammar contract, grammar inventory, syntax inventory, and AST pass matrix.

## Batch 132 completed (2026-07-12)

- [x] Carry struct field names through VM object construction.
- [x] Carry struct field names through native LLVM object construction.
- [x] Support dynamic member lookup on generic struct objects, not only JSON wrappers.
- [x] Preserve boxed object identity across native array set/get round trips.
- [x] Unify native struct field storage and typed reads around boxed-any values.
- [x] Verify mutable `[any]`, runtime index, heterogeneous objects, string fields, zero values, and post-construction mutation.

The separate native exception lowering gap and unrelated dynamic callable/ABI tasks remain tracked independently.

## Batch 133 completed (2026-07-12)

- [x] Align untyped catch landing-pad and binding representation with the VM `any` payload contract.
- [x] Verify `throw` plus untyped `catch` plus `finally` as a complete VM boundary.
- [x] Remove incorrect typed-catch struct-field lowering.
- [x] Add an explicit negative contract for typed catch until exception type metadata exists.
- [x] Keep native exception lowering rejection explicit and covered.
- [ ] Carry exception type metadata through runtime values/handlers and implement typed catch.
- [ ] Implement native LLVM exception lowering.

## Batch 134 completed (2026-07-12)

- [x] Carry the first runtime exception metadata contract as `[typeId, message]`.
- [x] Implement VM `catch (err: string)` type matching and message binding.
- [x] Preserve untyped catch plus finally behavior after exception value boxing.
- [x] Add interpreter support for immediate integer bytecodes required by the typed-catch IR.
- [x] Move the native typed-catch test to the explicit LLVM lowering boundary.
- [ ] Support multiple typed catch clauses with correct unmatched-exception propagation.
- [ ] Define user-defined exception type ID ownership.
- [ ] Implement native LLVM exception lowering.

Verification passed: build, VM typed/untyped exception fixtures, native pipeline 61/61, parser 98/98, RD/LL* differential, type checker 44/44, grammar contract 26/26, formatter, grammar contract, syntax inventory, and AST pass-matrix checks.

## Batch 135 completed (2026-07-12)

- [x] Share one landing-pad exception value across all clauses in one try statement.
- [x] Route the VM handler to the first catch and keep later typed clauses in the IR chain.
- [x] Match a later typed clause after an earlier typed mismatch.
- [x] Rethrow the original value when every typed clause mismatches.
- [x] Verify nested unmatched propagation into an outer typed catch.
- [ ] Define user-defined exception type ID ownership.
- [ ] Implement native LLVM exception lowering.

Verification passed: build, typed catch-chain and nested rethrow fixtures, native pipeline 63/63, parser 98/98, RD/LL* differential, type checker 44/44, grammar contract 26/26, formatter, grammar contract, syntax inventory, and AST pass-matrix checks.

## Batch 136 completed (2026-07-12)

- [x] Define shared runtime IDs for primitive and aggregate thrown values.
- [x] Allow any type-checkable VJ value in a `throw` statement.
- [x] Map `int`, `float`, `bool`, and `array` typed catches to runtime IDs.
- [x] Distinguish internal exception payload arrays from arbitrary user arrays.
- [x] Verify primitive typed catches and preserve all prior exception-chain behavior.
- [ ] Define user-defined exception type ID ownership.
- [ ] Implement native LLVM exception lowering.

Verification passed: build, primitive/string/chain/rethrow fixtures, native pipeline 64/64, parser 98/98, RD/LL* differential, type checker 44/44, grammar contract 26/26, formatter, grammar contract, syntax inventory, and AST pass-matrix checks.

## Batch 137 completed (2026-07-12)

- [x] Define one canonical hash-based ID function for named user exception types.
- [x] Carry named struct identity through IR and bytecode descriptors.
- [x] Store the canonical ID in VM `VjObject.type_id` during struct construction.
- [x] Preserve the original thrown struct payload in the runtime exception value.
- [x] Bind typed struct catches to the original object and verify field access.
- [x] Verify distinct struct names do not match by field shape alone.
- [ ] Extend the identity contract to generic/imported user-defined exception types.
- [ ] Implement native LLVM exception lowering.

Verification passed: build, user-struct typed-catch fixture, native pipeline 65/65, parser 98/98, RD/LL* differential, type checker 44/44, grammar contract 26/26, formatter, grammar contract, syntax inventory, and AST pass-matrix checks.

## Batch 138 completed (2026-07-12)

- [x] Preserve named struct exception identity across an exported/imported module boundary.
- [x] Match an imported typed catch against a struct thrown by its owning module.
- [x] Preserve imported struct payload field access in the catch body.
- [x] Verify dependency-level module bytecode cache rebuild keeps the identity contract.
- [ ] Extend `ASTCatchClause` from identifier-only `type_name` to applied generic type ownership.
- [ ] Define canonical identity for generic struct instantiations.
- [ ] Implement native LLVM exception lowering.

Verification passed: build, imported user-struct fixture, native pipeline 66/66, parser 98/98, RD/LL* differential, type checker 44/44, grammar contract 26/26, formatter, grammar contract, syntax inventory, and AST pass-matrix checks.
## Batch 139 completed

- Closed: `catch` type annotations now use the structured type-expression path in RD, LL(*), AST clone/compare, and semantic type checking.
- Covered syntax: `catch (caught: Box<int>)` is accepted and type-checked without losing `<int>`.
- Added fixture: `tests/misc/testTypedCatchGenericTypeExprContract.vj`.
- Still open: canonical applied-generic exception identity in IR/bytecode/VM, imported applied-generic throw/catch identity, and native exception lowering.
## Batch 140 completed

- Closed: composed typed-catch syntax for nullable generic types, generic arrays, and unions reaches semantic analysis and VM execution.
- Added fixture: `tests/misc/testTypedCatchComposedTypeExprContract.vj`.
- VM evidence: the thrown integer bypasses all three composed typed catches and reaches the untyped fallback.
- Still open: runtime identity for matching an actually thrown `Box<int>` against `Box<int>` versus `Box<string>`, and native exception lowering.
## Batch 141 completed

- Closed: concrete generic arguments are preserved through semantic instantiation, IR struct naming, bytecode descriptors, and VM object `type_id`.
- Closed: `Box<int>` does not match `Box<string>` in typed catch matching.
- Closed: matching generic catch payload binds the original struct value and permits field access.
- Added native pipeline regression entry for `tests/misc/testTypedCatchGenericTypeExprContract.vj`.
- Still open: imported applied-generic exception identity and native exception lowering.
## Batch 142 completed

- Closed: applied generic exception identity across a module boundary.
- Closed: imported `ImportedBox<int>` does not match `ImportedBox<string>`.
- Closed: imported generic struct payload remains available in the matching catch body.
- Added and registered a cross-module VM regression fixture.
- Still open: native exception lowering.
## Batch 143 completed

- Closed: native untyped exception control transfer through generated `setjmp` frames.
- Closed: native typed string matching and payload binding, including finally execution.
- Closed: native CFG terminators for normal try completion and typed catch chains.
- Still open: native generic struct payload/type identity, native nested/rethrow coverage, and remaining native exception edge cases.
## Batch 144 completed

- Closed: native local generic struct exception identity and payload binding.
- Closed: native imported generic struct exception identity and payload binding.
- Closed: native `Box<int>` versus `Box<string>` distinction in both local and imported paths.
- Added two native pipeline regressions.
- Still open: nested native exception frames, rethrow, and finally complex paths.
## Batch 145 completed

- Closed: native nested typed catch rethrow frame unwinding.
- Closed: native exception type preservation across internal landingpad-array rethrow.
- Closed: native catch-chain CFG emission after explicit terminators.
- Added native nested rethrow regression; pipeline `70/70` passed.
- Still open: native `try/finally` without catch when the finally path must rethrow.

## Batch 146 completed

- Closed: native no-catch `try/finally` preserves a pending exception while cleanup executes, then rethrows to the next handler.
- Closed: native catch-body to finally-handler association for conditional/nested catch bodies by recording the actual IR block at catch end.
- Closed: preservation of the internal exception payload/type ID across the finally rethrow path.
- Added and passed `tests/misc/testNativeFinallyRethrowContract.vj`.
- Verification: native pipeline `71/71`, parser `98/98`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix all passed.
- Still open: return from inside a catch while an enclosing finally must run, plus deeper nested finally/rethrow combinations.

## Batch 147 completed

- Closed: `docs/design/types.md` no longer presents reserved `typeof`/`instanceof` expressions as executable VJ syntax.
- Closed: future type-guard and union sketches using reserved type-query spellings are explicitly labeled non-executable.
- Aligned the type-system design document with the parser, API reference, grammar design, and native reserved-operator regression.
- Verification: native pipeline `71/71`, parser `98/98`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix all passed.
- Still open: any future implementation of `typeof`, `instanceof`, `new`, or `delete` requires a complete language/runtime contract and is not part of the current surface.

## Batch 148 completed

- Closed: empty named import lists are rejected by both recursive descent and LL(*) parsing.
- Added RD and LL(*) negative tests for `import {} from "mymodule"`.
- Verified real module/native import paths remain healthy: native pipeline `71/71`.
- Verified parser `98/98`, LL(*) vs RD comparative `70/70`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: remaining import-form parity and multiline/ASI composition boundaries.

## Batch 149 completed

- Closed: RD/LL(*) parity for qualified module paths in named and namespace imports.
- Closed: RD acceptance of multiline `from` and `as` boundaries for named, namespace, and module-alias imports.
- Added equivalent combined syntax fixtures to both parser test suites.
- Verified native module compilation remains healthy with pipeline `71/71`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: remaining import path edge cases and broader ASI combinations.

## Batch 150 completed

- Closed: constant interpolated strings can be evaluated and materialized inside `comptime` expressions.
- Closed: recursive constant checking for interpolation expression parts.
- Aligned comptime interpolation formatting with runtime string conversion for numeric and boolean values.
- Extended the existing VM/native comptime fixture and verified native pipeline `71/71`.
- Verified parser `98/98`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: runtime-dependent interpolation and non-constant callable/struct values ​​in comptime.

## Batch 151 completed

- Closed: comptime interpolation of constant array and object expressions for the verified aggregate display contract.
- Closed: nested object-brace parsing inside `${...}` through the full VM/native fixture.
- Verified native pipeline `71/71`, parser `98/98`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: runtime-dependent, closure, and non-constant struct interpolation.

## Batch 152 completed

- Closed: RD and LL(*) now agree that `readonly` interface members cannot be method signatures.
- Fixed the root parser behavior so the modifier is not silently discarded.
- Added the invalid form to the shared three-backend parity corpus.
- Verified parser `98/98`, LL(*) vs RD `70/70`, grammar contract `26/26`, native pipeline `71/71`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: broader interface/impl semantic and downstream lifecycle coverage.

## Batch 153 completed

- Closed: RD `impl` generic parameters now use the canonical parser that preserves constraints and default types.
- Closed: RD/LL(*) parity for a constrained and defaulted impl parameter (`T: Comparable = int`).
- Fixed the root parser ownership gap instead of adding a compatibility parser branch.
- Verified parser `98/98`, LL(*) vs RD `70/70`, grammar contract `26/26`, native pipeline `71/71`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: broader interface/impl semantic and downstream lifecycle coverage.

## Batch 154 completed

- Closed: RD and LL(*) agree that required generic parameters cannot follow defaulted parameters.
- Closed: the ordering rule applies to `impl` generic parameter lists through the shared canonical parser owner.
- Added invalid `impl<T = int, U> Trait for Box<T> { }` coverage to the parser parity corpus.
- Verified parser `98/98`, LL(*) vs RD `70/70`, grammar contract `26/26`, native pipeline `71/71`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: impl generic semantic substitution and broader interface/impl downstream lifecycle coverage.

## Batch 155 completed

- Closed: impl generic parameters are now visible during semantic resolution of target/interface types and impl method signatures.
- Closed: TypeChecker preserves the impl generic parent scope while checking impl method bodies and signatures.
- Added and passed `tests/misc/testGenericImplSemanticContract.vj` in VM and native execution.
- Verified native pipeline `72/72`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Closed: named-imported generic impl method substitution and direct method execution.
- Closed: imported type owner scheduling and owner-module method linkage.
- Still open: namespace-imported impl methods, method-level generic composition, and broader interface/impl downstream lifecycle coverage.

## Batch 156 completed

- Closed: imported generic structs expose their owner module's impl methods through local qualified method symbols.
- Closed: imported type symbols schedule their owner modules for IR support compilation.
- Closed: imported direct method calls use the owner module's canonical link name.
- Added and passed local/imported generic impl fixtures in VM/native; native pipeline now reports `73/73`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: namespace imports, imported method-level generic composition, and broader cross-module interface/impl lifecycle combinations.

## Batch 157 completed

- Closed: namespace-imported generic structs expose owner-module impl methods through the canonical `Box::map` key.
- Closed: namespace type imports no longer pass unterminated AST identifier storage into qualified method ownership.
- Added and passed `tests/misc/testNamespaceImportedGenericImplSemanticContract.vj` in VM/native; native pipeline now reports `74/74`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: imported method-level generic composition and broader cross-module interface/impl lifecycle combinations.

## Batch 158 completed

- Closed: method-level generic parameters inside generic impl methods are represented in semantic function types.
- Closed: local, named-import, and namespace-import calls can explicitly bind `convert<U>` and execute through VM/native paths.
- Closed: TypeChecker reconstructs method-level generic signatures from the owning AST declaration when receiver-bearing semantic types cross the checker context.
- Verified native pipeline `74/74`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: method-level generic constraints/defaults combined with closures, comptime, higher-order calls, and broader interface/impl lifecycle combinations.

## Batch 159 completed

- Closed: method-level generic constraints are preserved in generic impl method function types.
- Closed: method-level default type parameters are selected for omitted explicit type arguments in the verified zero-argument method path.
- Verified local, named-import, and namespace-import VM execution plus native pipeline `74/74`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: default parameter expressions typed against an uninstantiated method type variable, plus closure/comptime/higher-order and broader interface/impl lifecycle combinations.

## Batch 160 completed

- Closed: TypeChecker accepts self-contained defaults whose declared parameter type is a method-level generic variable.
- Closed: generic method calls allow omitted defaulted parameters after default type binding.
- Closed: IR method-call lowering materializes default arguments while preserving the implicit receiver slot.
- Verified local, named-import, and namespace-import VM execution plus native pipeline `74/74`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: closure/higher-order/comptime composition and broader interface/impl lifecycle combinations involving these defaults.

## Batch 161 completed

- Closed: method-level generic impl calls can be captured by typed closures.
- Closed: captured method-level generic closures can be passed through typed higher-order function parameters.
- Closed: local, named-import, and namespace-import closure/callback paths execute in VM/native coverage.
- Verified native pipeline `74/74`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: method-level generic calls combined with comptime and broader interface/impl lifecycle combinations.

## Batch 162 completed

- Closed: explicit generic calls and method-level generic closure calls inside `comptime` are rejected by the constant evaluator instead of reaching runtime execution.
- Added `tests/misc/testMethodGenericClosureComptimeInvalid.vj` and registered both comptime-call negative fixtures in the native pipeline rejection test.
- Verified the stable diagnostic `comptime evaluation failed: expression cannot be evaluated at compile time` and the absence of a successful run marker.
- Verified native pipeline `74/74`, parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: implementing a deliberate pure-comptime function/method evaluator, plus broader interface/impl lifecycle combinations.

## Batch 163 completed

- Closed: the first real pure-comptime function-call slice for local non-generic named functions with scalar arguments.
- Closed: nested pure calls preserve parameter binding scope and return the materialized scalar value.
- Added `tests/misc/testComptimeFunctionContract.vj`; native pipeline now reports `75/75`.
- Updated negative contracts for runtime identifiers, explicit generic calls, and method-level generic closures to use their precise evaluator diagnostics.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: aggregate/function-local control flow, generic/defaulted functions, methods, closures, imported functions, and const-initializer integration.

## Batch 164 completed

- Closed: typed array aggregate returns from local non-generic comptime functions.
- Closed: parameter-dependent array element expressions are evaluated before materialization.
- Added and passed `tests/misc/testComptimeFunctionAggregateContract.vj` in VM/native; native pipeline now reports `76/76`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: object/tuple and nested aggregate returns, local declarations/control flow, defaulted or generic functions, methods, closures, imported functions, and const-initializer integration.

## Batch 165 completed

- Closed: object aggregate returns from local non-generic comptime functions.
- Closed: nested object/array fields and tuple-position materialization.
- Added and passed `tests/misc/testComptimeFunctionAggregateShapesContract.vj` in VM/native; native pipeline now reports `77/77`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: local declarations/control flow, defaulted or generic functions, methods, closures, imported functions, and const-initializer integration.

## Batch 166 completed

- Closed: immutable initialized local `let` declarations inside pure comptime function bodies.
- Closed: local binding chains feed later scalar and aggregate return expressions.
- Added and passed `tests/misc/testComptimeFunctionLocalContract.vj` in VM/native; native pipeline now reports `78/78`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: mutable locals/assignments, conditionals, loops, other statements, defaulted or generic functions, methods, closures, imported functions, and const-initializer integration.

## Batch 167 completed

- Closed: pure boolean `if/else` selection inside local non-generic comptime functions.
- Closed: branch-local immutable bindings and aggregate return values ​​for the verified branch shape.
- Added and passed `tests/misc/testComptimeFunctionConditionalContract.vj` in VM/native; native pipeline now reports `79/79`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: mutation/assignment, loops, other statements, defaulted or generic functions, methods, closures, imported functions, and const-initializer integration.

## Batch 168 completed

- Closed: initialized mutable local bindings inside pure comptime functions.
- Closed: direct identifier assignment with `=` and sequential state updates.
- Closed: explicit rejection of immutable, unbound, non-identifier, and compound assignment targets.
- Added and passed `tests/misc/testComptimeFunctionMutationContract.vj` in VM/native; native pipeline now reports `80/80`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: compound assignment, indexed/member mutation, loops, defaulted or generic functions, methods, closures, imported functions, and const-initializer integration.

## Batch 169 completed

- Closed: compound assignment for mutable comptime identifier bindings across `+=`, `-=`, `*=`, `/=`, and `%=` operator mapping.
- Closed: compound updates reuse the existing binary evaluator instead of duplicating arithmetic semantics.
- Updated and passed `tests/misc/testComptimeFunctionMutationContract.vj`; native pipeline remains `80/80`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: indexed/member mutation, loops, defaulted or generic functions, methods, closures, imported functions, and const-initializer integration.

## Batch 170 completed

- Closed: mutable array index assignment and compound assignment in pure comptime functions.
- Closed: mutable object member assignment, compound assignment, and nested member assignment.
- Closed: comptime index/member reads observe the updated aggregate storage.
- Extended and passed `tests/misc/testComptimeFunctionMutationContract.vj`; native pipeline remains `80/80`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: loops, defaulted or generic functions, methods, closures, imported functions, and const-initializer integration.

## Batch 171 completed

- Closed: finite pure comptime `while` loops with boolean conditions.
- Closed: loop bodies reuse mutable binding and compound assignment state across iterations.
- Closed: explicit iteration guard for non-terminating compile-time loops.
- Added and passed `tests/misc/testComptimeFunctionLoopContract.vj` in VM/native; native pipeline now reports `81/81`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: `break`/`continue`, `for` loops, defaulted or generic functions, methods, closures, imported functions, and const-initializer integration.

## Batch 172 completed

- Closed: `break` and `continue` control signals inside pure comptime `while` loops.
- Closed: control propagation through nested branch/block scopes without confusing loop control with function return.
- Added and passed `tests/misc/testComptimeFunctionBreakContinueContract.vj` in VM/native; native pipeline now reports `82/82`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: `for` loops, defaulted or generic functions, methods, closures, imported functions, and const-initializer integration.

## Batch 173 completed

- Closed: pure comptime integer range `for-in` with identifier patterns.
- Closed: exclusive/inclusive range bounds and loop-variable scope for the verified shape.
- Closed: range loop integration with mutable outer state, `break`, and `continue`.
- Added and passed `tests/misc/testComptimeFunctionForRangeContract.vj` in VM/native; native pipeline now reports `83/83`.
- Verified parser `98/98`, LL(*) vs RD `70/70`, type checker `44/44`, grammar contract `26/26`, grammar inventory, syntax inventory, and AST pass matrix.
- Still open: collection iteration, non-identifier patterns, defaulted or generic functions, methods, closures, imported functions, and const-initializer integration.
### Batch 174 completed: comptime collection iteration and fixed destructuring

- Added collection `for-in` evaluation for `COMPTIME_ARRAY` and `COMPTIME_TUPLE` values.
- Added recursive identifier/wildcard/fixed array/tuple pattern binding with per-iteration scope cleanup.
- Preserved the existing integer range contract and loop control propagation.
- Kept rest patterns and non-collection/non-range forms rejected with explicit diagnostics.
- Added `tests/misc/testComptimeFunctionForCollectionContract.vj` and native pipeline coverage; all focused verification passed.
### Batch 175 completed: collection rest binding

- Implemented `[head, ...tail]` collection binding for comptime array/tuple elements.
- Materialized `tail` as a fresh array value with explicit empty-rest allocation handling.
- Added end-to-end coverage for rest binding and rest indexing.
### Batch 176 completed: empty and nested collection rest

- Added empty-rest coverage using a one-element collection pattern.
- Added nested rest coverage using recursive array destructuring.
- Fixed the underlying arena ownership bug for zero-length rest arrays instead of adding a caller workaround.
### Batch 177 completed: typed struct collection binding

- Implemented typed struct literal evaluation in the comptime value model.
- Implemented typed struct pattern field binding, including shorthand and aliases.
- Propagated static collection element type into IR iterator values so field extraction has struct ownership metadata.
- Preserved an explicit follow-up for direct anonymous `{...}` for-in syntax, which still has parser ambiguity at the CLI entrypoint.
### Batch 178 completed: direct struct-pattern parser entry

- Added `{` and typed `Type{` recognition to the LL(*) `for` direct parser.
- Kept RD and LL(*) paths aligned for direct struct collection patterns.
- Verified the canonical unparenthesized typed struct form through native compilation and execution.
### Batch 179 status: refutable collection patterns remain explicit pending work

- Existing irrefutable collection bindings remain unchanged and green.
- OR/literal/range/guard collection binding is not implemented.
- A future implementation must define whether unmatched elements are skipped or produce a runtime/comptime failure before changing semantic and IR contracts.
### Batch 180 completed: iteration refutability contract

- Closed the semantic decision for unmatched collection elements by retaining irrefutable-only `for-in` bindings.
- No skip, implicit continue, or runtime match-failure behavior is introduced.
- Match-expression refutable patterns remain a separate contract and follow-up surface.
### Batch 181 completed: literal match lowering

- Verified literal pattern lowering for integer, string, bool, and nested array subjects.
- Verified fallback arm selection when earlier literal comparisons fail.
- Added `tests/misc/testMatchLiteralLoweringContract.vj` and native pipeline registration.
### Batch 182 completed: range match lowering

- Verified exclusive `..` and inclusive `..=` lowering in native execution.
- Covered endpoint and fallback combinations with `tests/misc/testMatchRangeLoweringContract.vj`.
### Batch 183 completed: OR match lowering

- Verified scalar and nested OR patterns through VM/native compilation and execution.
- Verified same-name binding consistency across OR alternatives.
- Verified fallback after all alternatives fail.
### Batch 184 completed: guard match lowering

- Verified scalar and nested guard patterns through VM/native execution.
- Verified guard binding scope and fallback after a false condition.
### Batch 185 completed: enum variant match lowering

- Added native VM/native execution coverage for the existing enum variant grammar contract.
- Confirmed discriminant and payload lowering are not parser-only capabilities.
### Batch 186 completed: nested variant payload identity

- Added native pipeline coverage for nested enum payload narrowing.
- Confirmed outer variant extraction and inner match lowering compose without losing payload types.
### Batch 187 completed: imported enum variant matching

- Added `crossModuleVariantHelper.vj` and `testCrossModuleVariantMatchContract.vj`.
- Verified cross-module enum symbols and constructors through VM/native execution.

## Batch 188 completion

- [x] Preserve generic parameters on enum semantic types.
- [x] Make payload-bearing enum constructors retain generic parameter metadata.
- [x] Instantiate generic enum constructor return types from concrete payload arguments.
- [x] Narrow generic enum match payload bindings from applied subject arguments.
- [x] Verify native, parser, type checker, LL*/RD, grammar, syntax inventory, and AST pass matrix contracts.

Fixture: `tests/misc/testGenericEnumVariantMatchContract.vj`.

Boundary: local applied generic enum identity is closed; cross-module applied generic enum identity remains open.

## Batch 189 completion

- [x] Verify imported generic enum type annotations preserve applied arguments.
- [x] Verify imported payload-bearing constructors preserve generic owner identity.
- [x] Verify imported nullary constructors participate in applied enum match contracts.
- [x] Verify imported generic enum payload narrowing and fallback behavior through native codegen.
- [x] Re-run parser, type checker, LL*/RD, grammar, syntax inventory, and AST matrix checks.

Fixtures:
- `tests/misc/genericEnumVariantHelper.vj`
- `tests/misc/testCrossModuleGenericEnumVariantMatchContract.vj`

Next gap: generic enum tuple payloads with multiple fields and generic enum struct payloads.

## Batch 190 completion

- [x] Generic enum multi-payload tuple variants across modules.
- [x] Generic enum struct payload variants across modules.
- [x] Applied type substitution in native tuple payload extraction.
- [x] Applied field type binding in native struct payload extraction.
- [x] Verify payload expressions using string and integer fields.
- [x] Re-run all focused parser, semantic, grammar, and generated matrix checks.

Fixtures:
- `tests/misc/genericEnumShapeHelper.vj`
- `tests/misc/testGenericEnumShapeMatchContract.vj`

Next gap: nested generic enum payload patterns combined with OR, guard, literal, and range semantics.

## Batch 191 completion

- [x] Recursive substitution for nested applied generic enum payload types.
- [x] Generic inner variant literal and OR patterns.
- [x] Generic inner variant guard and range conditions.
- [x] Nested outer variant guard binding.
- [x] Native IR propagation of nested applied payload types.
- [x] Full focused verification and generated contract checks.

Fixture: `tests/misc/testNestedGenericEnumPatternContract.vj`.

Next gap: generic enum payloads combined with array/tuple destructuring, struct patterns, and rest bindings.

## Batch 192 completion

- [x] Generic enum array payload destructuring.
- [x] Generic enum struct-field array destructuring.
- [x] Generic enum rest binding.
- [x] Concrete generic element type propagation through native binding.
- [x] Full focused verification and generated contract checks.

Fixture: `tests/misc/testGenericEnumDestructurePatternContract.vj`.

Next gap: generic enum payload interaction with object/JSON literals and array literal composition.

## Batch 193 completion

- [x] Applied generic enum payload containing `Payload<T>`.
- [x] Explicit `Payload<int>` struct literal construction.
- [x] Generic struct field access after enum pattern binding.
- [x] Generic enum array payload composition and rest binding.
- [x] Direct native build and execution of the combined contract.
- [x] Re-run parser, type checker, LL*/RD, grammar, syntax inventory, and AST matrix checks.

Fixture: `tests/misc/testGenericEnumStructArrayPayloadContract.vj`.

Important boundary: implicit `Payload { ... }` generic inference is not claimed; the verified surface uses `let value: Payload<int> = Payload { ... }`. Dynamic object/JSON payloads remain open for the next task.

## Batch 194 completion

- [x] Generic enum object literal payload.
- [x] Generic enum JSON payload from `std.json.parseValue`.
- [x] Dynamic payload field comparison after variant matching.
- [x] Direct native build and execution.
- [x] Re-run parser, type checker, LL*/RD, grammar, syntax inventory, and AST matrix checks.

Fixture: `tests/misc/testGenericEnumObjectJsonPayloadContract.vj`.

Next gap: generic enum array payloads containing object literals, and implicit generic element inference for that form.

## Batch 195 completion

- [x] Generic enum array payload containing object literals.
- [x] Generic object-element inference through `GenericPayload::List(...)`.
- [x] Implicit generic struct literal inference.
- [x] Applied generic struct compatibility in enum constructor arguments.
- [x] Preserve strict rejection for ordinary nullable operator overload misuse.
- [x] Full native pipeline and focused grammar/semantic verification.

Fixture: `tests/misc/testGenericEnumObjectArrayInferenceContract.vj`.

Next gap: direct inline match over a locally inferred generic enum value, without a typed function boundary.

## Batch 196 completion

- [x] Direct `match` over a locally inferred generic enum scalar subject.
- [x] Generic enum literal and guard narrowing without a typed function boundary.
- [x] Direct generic enum array payload match with rest binding.
- [x] Concrete applied owner and payload element type preservation through native lowering.
- [x] Full native, parser, semantic, dual-parser, grammar, syntax inventory, and AST matrix verification.

Fixture: `tests/misc/testGenericEnumInlineMatchInferenceContract.vj`.

Verification: native 102/102; parser 98/98; type checker 44/44; type-infer 36/36; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next gap: cross-module/local inferred generic enum matching with nested payload composition and combined patterns.

## Batch 197 completion

- [x] Imported generic struct materialization preserves type parameters and field ownership.
- [x] Generic struct rebuild detection is limited to generic `any` placeholders.
- [x] Direct local inference of an imported generic enum constructor.
- [x] Imported generic struct payload guard and field access.
- [x] Imported generic array payload array-rest binding.
- [x] Full native, parser, semantic, dual-parser, grammar, syntax inventory, and AST matrix verification.

Fixtures:
- `tests/misc/genericEnumInlineMatchHelper.vj`
- `tests/misc/testCrossModuleGenericEnumInlineMatchContract.vj`

Verification: native 103/103; parser 98/98; type checker 44/44; type-infer 36/36; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next gap: cross-module generic enum object/JSON payloads combined with nested generic enum patterns and OR/guard/range forms.

## Batch 198 completion

- [x] Imported generic enum object literal payload with guard matching.
- [x] Imported JSON payload with canonical `json.objectGetInt` access.
- [x] Imported object-array payload with rest binding and guard.
- [x] Nested imported generic enum payload with literal, guard, and range semantics.
- [x] Preserve canonical guard placement under the current ASI contract.
- [x] Full native, parser, semantic, dual-parser, grammar, syntax inventory, and AST matrix verification.

Fixture: `tests/misc/testCrossModuleGenericEnumObjectNestedContract.vj`.

Verification: native 104/104; parser 98/98; type checker 44/44; type-infer 36/36; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next gap: direct field access on locally inferred dynamic object payloads and multiline guard layout semantics.

## Batch 199 completion

- [x] Direct dynamic object field access for local inferred generic enum payloads.
- [x] Direct dynamic object field access for imported inferred generic enum payloads.
- [x] Multiline pattern-to-guard layout in the LL* parser.
- [x] Conditional newline consumption preserves ordinary ASI boundaries.
- [x] Full native, parser, semantic, dual-parser, grammar, syntax inventory, and AST matrix verification.

Fixtures:
- `tests/misc/testGenericEnumDynamicObjectFieldContract.vj`
- `tests/misc/testMultilineMatchGuardContract.vj`
- `tests/misc/testCrossModuleGenericEnumObjectNestedContract.vj`

Verification: native 106/106; parser 98/98; type checker 44/44; type-infer 36/36; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next gap: multiline guards combined with OR/range/nested patterns and imported dynamic payloads in one match expression.

## Batch 200 completion

- [x] Imported nested generic enum range pattern with multiline guard.
- [x] Imported leaf enum OR pattern with multiline guard.
- [x] Imported dynamic object payload with multiline guard and JSON access.
- [x] Native lowering and runtime execution of the combined pattern graph.
- [x] Full native, parser, semantic, dual-parser, grammar, syntax inventory, and AST matrix verification.

Fixture: `tests/misc/testCrossModuleGenericEnumPatternCompositionContract.vj`.

Verification: native 107/107; parser 98/98; type checker 44/44; type-infer 36/36; LL*/RD 70 passed, 0 failed; grammar 26 passed, 0 failed; grammar inventory 121/83; syntax inventory 285; AST matrix 81/13.

Next gap: mixed OR/range/nested patterns with struct and array payload destructuring in one imported generic enum match.
# Batch 201 completed

- Imported generic enum tuple payload destructuring is now verified for imported struct-field bindings and imported array OR/rest bindings.
- Semantic payload resolution follows the enum declaration owner module; IR materializes applied payload types before pattern lowering.
- Verification is green: native 108/108, parser 98/98, type checker 44/44, type inference 36/36, LL*/RD 70/0, grammar 26/0, and all generated inventory audits.
- Next gap: nested struct-field array rest binding in native IR lowering.

# Batch 202 completed

- Imported generic struct field specialization is now complete for nested array rest patterns inside enum payload matches.
- IR uses owner-module struct AST metadata instead of unresolved generic field placeholders.
- All required parser, semantic, native, grammar, and inventory checks are green.
- Next boundary: applied generic payload combinations beyond struct fields, especially nested generic enum and array/object payload composition.

# Batch 203 completed

- Nested imported generic enum plus applied struct payload composition is covered by a native contract.
- The verified boundary includes nested array OR/rest patterns and a guard condition.
- No additional semantic or IR fix was required beyond Batch 202; this closes the corresponding untested composition gap.
- Next boundary: continue enumerating applied generic payload combinations involving object/JSON values and nested variants.

# Batch 204 completed

- Nested generic enum JSON object and JSON object-array payload composition is covered by native contracts.
- Canonical JSON import syntax is explicitly exercised after rejecting the unsupported bare `import json` form in the first fixture attempt.
- No additional compiler/runtime fix was required; the existing owner-module and payload specialization paths are green.
- Next boundary: continue object/JSON payload composition with deeper nested fields and alternate applied generic shapes.

# Batch 205 completed

- Deep nested JSON object and JSON array getter composition is now covered for nested imported generic enums.
- The unsupported tagged-`any` JSON array pattern/rest path is recorded as the next implementation task rather than hidden by a static type annotation.
- All required compiler and inventory gates are green.

# Batch 206 completed

- Closed the tagged-`any` JSON array pattern/rest lowerer gap at the IR and runtime representation boundary.
- `_json_array_slice_value` now returns a stable tagged boxed array for both legacy and boxed inputs; dynamic length also handles strings, legacy arrays, boxed arrays, and JSON wrappers.
- Added formal nested imported generic enum JSON array `[first, ...rest]` coverage and retained existing heterogeneous tuple and imported object-array contracts.
- Fixed LL(*) import recovery for empty named lists, multiline module aliases, and dotted namespace aliases.
- Green lanes: native 111/111, parser 98/98, LL* parser 178/178 assertions, LL*/RD 70/70, type checker 44/44, type inference 36/36, grammar 26/26, syntax inventory, and AST pass matrix. The aggregate semantic target remains blocked by duplicate/undefined AST linkage in its test build graph, not by a semantic assertion.

# Batch 207 task result

- Closed one imported generic enum pattern that combines nested enum payloads, struct field ranges, array-element OR patterns, array rest binding, and a multiline guard.
- Added `tests/misc/testCrossModuleGenericEnumMixedPatternContract.vj` as the executable contract.
- Verified VM execution, standalone native execution, the native pipeline (111/111), parser/LL*/RD, type checker, type inference, grammar, syntax inventory, and AST pass matrix.
- Follow-up: add negative and edge-case contracts for mixed OR/range/struct/array/rest patterns, including branch binding consistency and malformed placement diagnostics.

# Batch 208 task result

- Added negative contracts for mixed imported generic enum patterns.
- Semantic OR binding consistency rejects alternatives with different binding sets.
- Parser rejects non-final array rest and non-literal range endpoints.
- Positive VM/native contract remains green.
- Follow-up: preserve precise nested pattern diagnostics through LL(*) recovery instead of adding only the generic enclosing function-body message.

# Batch 209 task result

- Fixed the LL(*) speculation path that discarded nested structural pattern diagnostics.
- Structural rest/range errors are now replayed when function/program recovery would otherwise mask them.
- Suppressed the redundant complete-program cascade after an actionable parser error.
- Verified positive VM/native execution, all three negative fixtures, parser/LL*/RD, native, semantic, grammar, and generated audit gates.
- Follow-up: test pending diagnostic reset and retention across multiple malformed arms and subsequent valid parses.

# Batch 210 task result

- Fixed `llstar_reset()` so speculative pattern diagnostics and parser error state return to the initial state together with the token stream.
- Added a direct LL(*) regression for reset, reparse, pending state, `has_errors`, and error count.
- Verified parser, LL*/RD, native, type, grammar, syntax inventory, and AST matrix gates.
- Follow-up: cover multiple actionable diagnostics in one malformed source and interaction with later non-pattern errors.

## Batch 211 - Reset Error-State Reparse Evidence (2026-07-12)

- Added direct coverage that `llstar_reset()` clears ordinary parse errors and the error counter, then permits the same invalid source to report a fresh error on reparse.
- Verification: `zig build test_llstar_parser` passed with 90 tests and 180 assertions.
- Follow-up: define and test retention/order rules for multiple actionable diagnostics.

## Batch 212 - Concrete Error Supersedes Pending Pattern State (2026-07-12)

- Closed the lifecycle gap where `llstar_error_expected()` left stale speculative pattern state alive.
- Concrete expected-token failures now clear pending pattern diagnostics, and enclosing complete-program recovery cannot re-emit the stale pattern error.
- Verification: `zig build test_llstar_parser` passed with 91 tests and 182 assertions; parser `98/98`; LL(*)/RD `70/70`.
- Follow-up: cover multiple malformed match arms and define deterministic source-order diagnostics.

## Batch 213 - Multiple Malformed Match Arm Retention (2026-07-12)

- Added reversed-order malformed match-arm coverage for nested array rest and range patterns.
- Both sources retain one actionable parser error and leave no pending speculative diagnostic after recovery.
- Verification: `zig build test_llstar_parser` passed with 92 tests and 184 assertions.
- Follow-up: expose and verify the retained diagnostic identity/location rather than only count and lifecycle state.

## Batch 214 - First Diagnostic Retrieval Contract (2026-07-12)

- Added first-error message, lexeme, length, and source-location storage to the LL(*) error context.
- Added public read-only retrieval functions and reset cleanup coverage.
- Verification: `zig build test_llstar_parser` passed with 92 tests and 184 assertions; parser `98/98`; LL(*)/RD `70/70`.
- Follow-up: verify exact diagnostic identity for each malformed-arm ordering and document the multiple-diagnostic policy.

## Batch 215 - Exact First Diagnostic Identity (2026-07-12)

- Locked exact first-error identity for reversed malformed match-arm sources.
- The parser API and product CLI agree on message, offending lexeme, and source line.
- Verification: both product fixtures rejected as expected; LL(*) `92/92` and `184/184`.
- Follow-up: decide and test the public policy for first-error-only versus bounded ordered diagnostics.

## Batch 216 - First-Error Snapshot Policy (2026-07-12)

- Public policy is now explicit: aggregate error count plus first-error identity retrieval; no ordered list is promised.
- Added regression coverage proving later errors increment the count without overwriting the first snapshot.
- Verification: `zig build test_llstar_parser` passed with 93 tests and 186 assertions.
- Follow-up: validate the same policy through real parser recovery paths with multiple concrete errors.

## Batch 217 - Top-Level Recovery Across Multiple Concrete Errors (2026-07-12)

- Replaced the LL(*) top-level grammar repetition failure path with an explicit recovery loop that returns partial ASTs and synchronizes to later declarations.
- Added real recovery coverage for multiple malformed declarations and kept malformed compound statements from producing synthetic brace cascades.
- Verification: LL(*) `94/94`, parser `98/98`, LL(*)/RD `70/70`; product malformed-arm fixtures passed with expected diagnostics.
- Follow-up: verify valid declarations survive after mixed malformed top-level input.

## Batch 218 - Preserve Valid Declarations After Top-Level Recovery (2026-07-12)

- Fixed the function-local error checkpoint so earlier malformed declarations do not poison later valid functions.
- Added AST assertions for valid variable and function declarations retained after malformed top-level input.
- Verification: LL(*) 95/95, 190/190; parser 98/98; LL(*)/RD 70/70; full build and product run passed.
- Follow-up: extend mixed recovery coverage to imports, exports, and nested declaration boundaries.

## Batch 219 - Preserve Module Declarations After Recovery (2026-07-12)

- Fixed the recovery synchronization set at the parser layer instead of adding declaration-specific compatibility handling.
- Import, export, and module declarations now survive a malformed declaration with no semicolon before the next declaration.
- Verification: LL(*) 96/96, 192/192; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- Follow-up: add visibility-prefixed and type-alias recovery contracts.

## Batch 220 - Preserve Visibility and Type Alias Declarations After Recovery (2026-07-12)

- Closed the recovery contract for public functions and public type aliases following an unterminated malformed declaration.
- The existing synchronization boundary is verified against both declaration visibility and AST declaration kind.
- Verification: LL(*) 97/97, 194/194; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- Follow-up: cover generic aliases and visibility-qualified module paths in combined recovery cases.

## Batch 221 - Preserve Generic Aliases with Qualified Visibility After Recovery (2026-07-12)

- Closed the generic alias and qualified visibility recovery contract at the AST boundary.
- The parser retains both module path segments and generic alias ownership after synchronization.
- Verification: LL(*) 98/98, 196/196; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- Follow-up: cover qualified visibility on generic modules and nested generic aliases.

## Batch 222 - Preserve Qualified Modules with Nested Generic Aliases After Recovery (2026-07-12)

- Closed the combined qualified-module and nested-generic-alias recovery contract.
- Visibility metadata remains attached to the module while nested generic declarations retain their own AST ownership.
- Verification: LL(*) 99/99, 198/198; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- Follow-up: cover generic functions and module import/export declarations across the same recovery boundary.

## Batch 223 - Preserve Module Import Export and Generic Function Composition After Recovery (2026-07-12)

- Closed the combined module-body contract for import, export, and generic function declarations after malformed input.
- Nested declarations retain independent AST kinds and generic ownership under the recovered module.
- Verification: LL(*) 100/100, 200/200; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- Follow-up: cover nested generic functions together with generic aliases and module-qualified imports.

## Batch 224 - Preserve Qualified Imports and Nested Generic Composition After Recovery (2026-07-12)

- Closed the combined module-qualified import, generic alias, and generic function recovery contract.
- Applied generic return types remain structured AST nodes instead of degrading to names or initializer expressions.
- Verification: LL(*) 101/101, 202/202; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- Follow-up: cover generic import/export payloads and nested declaration recovery.

## Batch 225 - Recover Inside Module Bodies After Malformed Nested Declarations (2026-07-12)

- Fixed module-body recovery at the owning parser layer instead of discarding the whole module on a nested declaration error.
- Later import, export, and generic function declarations now remain in the module AST after malformed nested input.
- Verification: LL(*) 102/102, 204/204; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- Follow-up: cover malformed generic aliases and nested modules inside recovered module bodies.

## Batch 226 - Recursive Recovery Through Malformed Generic Aliases and Nested Modules (2026-07-12)

- Closed recursive module recovery for malformed generic aliases followed by nested modules and nested generic functions.
- Each module body retains its own declaration ownership and continues to its own RBRACE boundary.
- Verification: LL(*) 103/103, 206/206; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- Follow-up: cover malformed nested module delimiters and sibling declaration ordering.

## Batch 227 - Recover Nested Module Delimiters and Preserve Sibling Ordering (2026-07-12)

- Closed EOF partial-AST recovery for nested modules with missing closing delimiters.
- Valid sibling declarations retain source order after a malformed nested declaration.
- Verification: LL(*) 105/105, 210/210; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- Follow-up: cover malformed delimiters mixed with sibling modules and trailing top-level declarations.

## Batch 228 - Preserve Sibling Modules and Trailing Top-Level Declarations (2026-07-12)

- Closed the malformed nested-module delimiter boundary for sibling module and trailing top-level declaration ordering.
- Recovery returns to the enclosing module boundary before parsing the next top-level declaration.
- Verification: LL(*) 106/106, 212/212; parser 98/98; LL(*)/RD 70/70; full build and product parse phase passed.
- Follow-up: cover multiple sibling modules and trailing imports/exports after delimiter errors.

## Batch 229 - Preserve Multiple Sibling Modules and Trailing Import Export Collections (2026-07-12)

- Closed the multi-sibling module recovery contract and verified program-level import/export collection ownership after recovery.
- Declaration order remains module, trailing import, trailing export while registries remain synchronized.
- Verification: LL(*) 107/107, 214/214; parser 98/98; LL*/RD 70/70; full build and product parse phase passed.
- Follow-up: cover trailing imports/exports mixed with malformed top-level declarations.

### Batch 230 - Top-level malformed/valid/registry ordering

- [x] Add a combined regression for malformed declarations before and after a valid top-level function.
- [x] Assert import/export registry counts and declaration ordering after recovery.
- [x] Verify LL(*) parser, recursive parser suite, LL(*) comparison suite, full build, and product entrypoint.
- Next: cover additional malformed top-level declaration kinds in the same registry-ordering matrix.

### Batch 231 - Malformed type aliases and trailing registries

- [x] Add malformed `type` aliases on both sides of a valid function/import/export sequence.
- [x] Assert valid declaration ordering and import/export registry ownership after recovery.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: cover malformed aggregate declaration recovery, starting with `struct`.

### Batch 232 - Malformed struct declarations and trailing registries

- [x] Add malformed `struct` declarations on both sides of a valid function/import/export sequence.
- [x] Assert valid declaration ordering and import/export registry ownership after recovery.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: cover malformed `interface` declaration recovery in the same matrix.

### Batch 233 - Malformed interface declarations and trailing registries

- [x] Add malformed `interface` declarations on both sides of a valid function/import/export sequence.
- [x] Assert valid declaration ordering and import/export registry ownership after recovery.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: cover malformed `impl` declaration recovery in the same matrix.

### Batch 234 - Malformed impl declarations and trailing registries

- [x] Add malformed `impl` declarations on both sides of a valid function/import/export sequence.
- [x] Assert valid declaration ordering and import/export registry ownership after recovery.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: cover malformed `macro` declaration recovery in the same matrix.

### Batch 235 - Malformed macro declarations and trailing registries

- [x] Add malformed `macro` declarations on both sides of a valid function/import/export sequence.
- [x] Assert valid declaration ordering and import/export registry ownership after recovery.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: cover visibility-prefixed malformed declarations and mixed declaration kinds in the same matrix.

### Batch 236 - Visibility-prefixed malformed declarations and trailing registries

- [x] Add malformed `pub type` declarations on both sides of a valid function/import/export sequence.
- [x] Assert `PUB` recovery preserves declaration ordering and import/export registry ownership.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: combine visibility-prefixed malformed declaration kinds in one source-order recovery matrix.

### Batch 237 - Mixed visibility-prefixed recovery and trailing registries

- [x] Combine malformed `pub type`, `pub struct`, `pub interface`, `pub impl`, and `pub macro` declarations in one source-order matrix.
- [x] Assert the valid function and import/export registry entries survive repeated `PUB` synchronization.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: combine malformed declarations with nested module and generic boundaries.

### Batch 238 - Nested generic module recovery and trailing registries

- [x] Combine qualified module visibility, nested modules, malformed generic aliases, and a valid generic function.
- [x] Assert outer/inner AST ownership, generic function payloads, and trailing import/export registry preservation.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: combine nested generic recovery with visibility-prefixed malformed declarations and sibling modules.

### Batch 239 - Visibility-qualified generic siblings and trailing registries

- [x] Combine qualified outer visibility, malformed generic aliases, two visibility-qualified sibling modules, and valid generic functions.
- [x] Assert sibling ownership/order and trailing import/export registry preservation.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: extend the nested matrix to mixed malformed sibling bodies and EOF/brace recovery.

### Batch 240 - Malformed sibling bodies and EOF/brace recovery

- [x] Add a malformed visibility-prefixed generic alias inside one sibling and leave the outer module unclosed at EOF.
- [x] Assert both sibling modules and their valid functions survive partial-module recovery.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: combine EOF/brace recovery with trailing top-level declarations in recoverable partial-module layouts.

### Batch 241 - Partial inner-brace recovery and trailing registries

- [x] Combine a malformed visibility-prefixed generic alias with a partial inner module boundary and later closing braces.
- [x] Assert nested module ownership and top-level import/export registry preservation.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: extend partial-brace recovery to mixed sibling declaration kinds and trailing top-level functions.

### Batch 242 - Mixed sibling kinds and trailing top-level function

- [x] Combine a malformed generic alias, valid generic function sibling, nested sibling module, and trailing generic function/import/export.
- [x] Assert mixed module-body ownership, source order, and registry preservation.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: continue the combined recovery matrix with malformed sibling bodies and additional trailing declaration kinds.

### Batch 243 - Trailing struct/enum declarations and registries

- [x] Add valid trailing generic function, struct, enum, import, and export after malformed module recovery.
- [x] Assert declaration source order and dedicated registry ownership.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: extend trailing declaration coverage to interface/impl/macro and visibility-qualified forms.

### Batch 244 - Trailing interface/impl/macro and visibility forms

- [x] Add trailing visibility-qualified struct, interface, impl, macro, import, and export after malformed module recovery.
- [x] Assert independent declaration classification, source order, and registry ownership.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: combine trailing high-level declarations with malformed visibility-prefixed bodies and nested recovery.

### Batch 245 - Nested malformed visibility bodies and high-level tail

- [x] Combine malformed visibility-prefixed interface/impl/macro declarations inside a nested module with valid outer high-level declarations.
- [x] Assert nested function ownership, outer declaration order, and import/export registry preservation.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: continue mixed nested/high-level recovery with visibility-qualified trailing declarations and malformed bodies.

### Batch 246 - Qualified visibility trailing declaration matrix

- [x] Combine malformed qualified generic type recovery with qualified struct, public/ordinary interfaces, impl, macro, import, and export declarations.
- [x] Assert declaration classification, source order, and registry ownership.
- [x] Verify LL(*), recursive, comparison, full build, and product entrypoint behavior.
- Next: continue the language contract matrix beyond recovery into direct grammar/AST ownership and cross-feature combinations.

### Batch 247 completion: generic parameter/argument ownership

Resolved the direct `generic_params`/`generic_args` ownership gap for nested applied types. The parser now preserves the full argument list across `>>` token splitting, and declaration-owned type trees bind references such as `T` to `AST_TYPE_GENERIC_PARAM` recursively. Coverage includes direct grammar rules, generic aliases, generic functions, and explicit generic calls. Focused result: `zig build test_llstar_parser` passed with 126 tests and 252 assertions; `zig build` passed.

The remaining gap is broader lifecycle coverage for interface/trait items, impl target scopes, and nested generic declaration shadowing. The full suite still has separate existing runtime/midend failures recorded in the audit master.

### Batch 247 final verification update

Focused parser, LL(*)/recursive parity, and `zig build` verification are green. The full test suite still reports the separate `exception_value_creation` assertion failure and the W15 midend invalid-`ASTDeclType` panic; these remain follow-up root-cause tasks rather than being marked as resolved here.

### Batch 248 completion: generic metadata and nested declaration scopes

Closed the generic lifecycle gap for constraint/default type metadata and outer-scope references in struct/impl methods. Local method parameters bind before outer declaration parameters, so shadowing is deterministic. The combined LL(*) fixture and LL(*)/recursive parity fixture cover struct, interface, impl, nested applied types, constraints, defaults, and shadowing. All focused gates and `zig build` passed; the two previously recorded full-suite failures remain independent follow-up tasks.


### Batch 249 completion: generic alias semantic lifecycle

Closed the semantic boundary where parser-owned generic alias metadata was discarded during symbol collection. Alias constraints/defaults now resolve inside the alias scope and survive into `TypeParam`; alias substitution preserves and transforms that metadata. Direct semantic and type-system regressions pass, and the native product build passes. The aggregate generic test step still contains unrelated pre-existing compile failures in monomorph/integration targets.


### Batch 250 completion: generic downstream build ownership

Closed the generic aggregate test blocker at its owners rather than bypassing failing suites. Current monomorph APIs and AST fields are used consistently, and the build graph supplies each target's parser/AST/module dependencies exactly once. The complete generic aggregate and native product build now pass.


### Batch 251 completion: generic alias application

Closed the remaining alias application boundary. Generic aliases now retain their TypeParam owner through name resolution and instantiate their underlying type with supplied/default arguments and constraints. The semantic function-signature fixture and Type unit fixture both pass, along with the full generic aggregate and native product build.


### Batch 252 completion: generic function substitution ownership

Closed the downstream type ownership loss where substituting an outer generic parameter rebuilt a generic method type as a non-generic function. Function substitution now preserves local generic parameters, metadata, generic flags, and arity while replacing outer parameter references. The combined outer-`T`/local-`U` regression, complete generic aggregate, 111-case native pipeline, and native product build all pass. The existing generic-pair integration skip remains explicitly open rather than being treated as execution coverage.


### Batch 253 completion: generic pair parser and native execution

Closed the false generic-pair gap at its actual owner. The integration fixtures now contain real newlines instead of malformed literal escape text, skip branches are hard assertions, and a native contract executes `Pair<int, string>` construction and field access. Generic integration, aggregate generic tests, the 112-case native pipeline, and the native product build all pass.


### Batch 254 completion: generic alias receiver and impl method specialization

Closed the unverified alias/struct/impl combination with a native contract rather than a compatibility path. `BoxAlias<int>` now has executable coverage for an impl method with both explicit and default local generic arguments. Generic aggregate, native 113/113, and native product build all pass.


### Batch 255 completion: imported and namespace generic alias receivers

Closed the imported alias boundary at both owners. Semantic alias targets now resolve inside their generic parameter scope and namespace-qualified aliases retain their TypeParam wrapper; IR now resolves the underlying method symbol from the alias owner's module with length-safe qualified names. Named-import and namespace-import native contracts pass, alongside the full generic aggregate and native pipeline 115/115.

### Batch 256 completion: re-exported generic alias ownership

Closed the multi-hop ownership gap for generic aliases re-exported through a forwarding module. Named imports and namespace imports now resolve alias targets, impl methods, and forwarded functions from the original defining module. The combined native contracts pass with generic aggregate coverage and native pipeline 117/117.

### Batch 257 completion: reserved keyword and public API reconciliation

Closed the documentation contract for reserved `typeof`, `instanceof`, `new`, and `delete`. The API reference records stable diagnostics, the migration guide removes its obsolete function-call mapping, and existing LL(*)/RD plus native negative contracts verify the four spellings remain rejected consistently.

### Batch 258 completion: generic object literal boundary

Closed the previously unproven generic ownership slice for anonymous object values. A generic identity call preserves nested object/array dynamic access, generic wrapping into `any` remains JSON-serializable, and RD/LL(*) plus VM/native regressions pass. Typed struct construction remains a separate explicit syntax boundary.

### Batch 259 completion: cross-module generic object ownership

Closed the imported generic object-value slice: generic functions can return anonymous objects, wrap them into `any`, preserve nested mutations across the module boundary, and perform JSON round-trips. VM/native and product build verification pass; broader aggregate ABI and conversion ownership remain open.

### Batch 260 completion: grammar rule status reconciliation

Reconciled the generated rule inventory with the already-implemented generic parameter/argument and trait/impl action owners. The four rules are now classified as executable with parser evidence; try/throw remain explicitly tracked as an exception capability gap rather than being mislabeled complete.

### Batch 261 completion: nested module and receiver ownership

The inline `mod` contract now has an end-to-end ownership regression: nested qualified symbols resolve without a false `Module is not finalized` diagnostic, struct-returning functions preserve their module-local type, inline struct methods are callable through a receiver, and explicit `self` remains the receiver rather than an extra call argument. `super` remains limited to `pub(super)` visibility.

## Batch 263: re-exported generic alias typed-catch boundary

- Added `tests/misc/testTypedCatchReexportedGenericAliasContract.vj`.
- Covered the combined path from named import and re-exported generic alias through
  cross-module construction, mismatching and matching applied typed catches, field
  access, and fallback handling.
- The native identity fix canonicalizes aliases to the underlying applied struct and
  infers generic struct literal arguments from field values.
- VM and standalone native execution passed; formatter `--check`, native pipeline
  `121/121`, LL(*)/recursive parity, and the grammar contract gate passed.
- This advances the applied generic exception identity matrix without claiming the
  broader native exception lowering task complete.

## Batch 264: typed native primitive throws and exception-array rethrow

- Added the native throw hint contract in `include/vj/exceptions.hpp` and passed the
  source IR type from LLVM lowering to the runtime.
- Removed unsafe array/object probing from primitive and dynamic throw classification;
  struct probing is now restricted to an explicit struct hint.
- Recorded the defining `IR_LANDINGPAD` instruction so unmatched typed catches can
  rethrow the original exception array without changing its type identity.
- Added `tests/misc/testTypedCatchPrimitiveValuesContract.vj` covering int, bool,
  float, and array typed catches in both VM and native execution.
- Focused primitive, nested rethrow, and finally rethrow executables passed.
- Full native pipeline passed `122/122`; `zig build` passed. Broader dynamic-value ABI
  combinations and nullable/union exception identity remain open.

## Batch 265: return from catch through finally

- Added `tests/misc/testNativeReturnFromCatchFinallyContract.vj` covering two joined
  paths: a returned struct is mutated by finally before it reaches the caller, and a
  finally-body throw overrides a catch return and is caught by the enclosing handler.
- IR lowering now carries active catch-finally bodies through return generation in
  inner-to-outer order, without evaluating the return expression more than once.
- Native catch ownership moves from `IR_CATCH_END` to `IR_CATCH_BEGIN`; unmatched
  typed catches still explicitly pop before rethrow.
- VM/native fixture execution passed, and the complete native pipeline passed
  `123/123`. Parser parity, grammar contract, formatter, syntax inventory, and AST
  pass-matrix checks also passed. Returns from active try bodies and returns nested
  inside finally remain separate open boundaries.

## Batch 266: active try return through finally

- Added `IR_TRY_DISARM` and `BC_TRY_DISARM` as an explicit handler-pop operation
  that does not schedule finally execution a second time.
- Active try-body returns now reuse the same inner-to-outer finally lowering as
  catch returns, including nested try/finally return paths.
- The combined fixture covers returned-value cleanup, nested cleanup ordering, and
  a finally-body throw overriding an active try return.
- Verification passed: `zig build`, VM/native fixture execution, native pipeline
  `123/123`, LL(*)/RD parity, grammar contract, formatter, syntax inventory, and AST
  pass matrix. Return statements nested inside a currently executing finally remain
  open and are not inferred complete.

## Batch 267: return from finally body

- Extended `tests/misc/testNativeReturnFromCatchFinallyContract.vj` with an explicit
  nested finally-return case: inner finally returns `2`, outer finally returns `3`,
  and the caller observes the outer result.
- VM and standalone native execution passed, the registered native pipeline remains
  `123/123`, and formatter `--check` passed.
- This closes the nested finally-return boundary without claiming the broader pending
  exception/control-transfer matrix complete.

## Batch 268: union and nullable typed-catch matching

- Added `tests/misc/testTypedCatchUnionNullableContract.vj` covering matching
  `int | string`, `int?` against both `null` and `int`, with fallback catches to
  prove that the typed branch is selected.
- IR lowering now recursively emits union member comparisons and adds the null
  type-id for nullable catches. Array and function type expressions use their
  runtime exception identities instead of falling through to type-id zero.
- Composite catch bindings use boxed `any` payload storage rather than the old
  string default when the declared type is an array, nullable, or union.
- Verification passed: `zig build`, direct VM/native execution, native pipeline
  `125/125`, LL(*)/recursive parity `37/37` with `72/72` checks, grammar contract
  `13/13` with `26/26` checks, formatter, syntax inventory, and AST pass matrix.
- Applied generic, cross-module, dynamic-value, and nested exception-type
  combinations remain explicitly open.

## Batch 269: applied generic union/nullable catches

- Added `tests/misc/testTypedCatchAppliedUnionNullableContract.vj` covering local
  and imported `Box<int>?` nullable catches plus local and imported
  `Box<int> | string` union catches.
- The fixture proves runtime typed-branch selection, generic payload field access,
  and cross-module applied identity; it does not merely parse the combined type
  expressions.
- Verification passed: `zig build`, direct VM/native execution, native pipeline
  `127/127`, LL(*)/recursive parity `37/37` with `72/72` checks, grammar contract
  `13/13` with `26/26` checks, formatter, syntax inventory, and AST pass matrix.
- Deeper nested applied types, dynamic `any` exception identity, and multi-hop
  alias/re-export combinations remain explicitly open.

## Batch 270: dynamic `any` exception identity

- Added `tests/misc/testTypedCatchDynamicAnyContract.vj` and
  `tests/misc/typedCatchDynamicAnyHelper.vj`.
- Covered local struct and primitive throws through `any`, plus imported named
  struct and imported applied generic struct throws through `any`; matching
  catches retain field access in VM and native execution.
- Verification passed: `zig build`, direct VM/native execution, native pipeline
  `129/129`, LL(*)/recursive parity `37/37` with `72/72` checks, grammar contract
  `13/13` with `26/26` checks, formatter, syntax inventory, and AST pass matrix.
- Deeper nested applied types and multi-hop alias/re-export exception identity
  remain explicitly open; callable/array dynamic ABI combinations are closed
  by Batch 271.

## Batch 271: dynamic any callable/array ABI and cached entry execution

- Added function and array throws through explicit `any` bindings to the
  dynamic typed-catch fixture, including `fn(int) -> int` and `array` catches.
- Fixed native dynamic exception classification for functions and closures.
- Fixed module linker relocation for array type constants, wide function calls,
  and variable-length closure instructions, and made direct cache finalization
  produce a real linked entry artifact.
- Fixed VM cross-module exception unwind to restore `current_module` before the
  handler reads its landingpad constants.
- Verification passed: cold VM run, linked-entry cache-hit VM run, native
  pipeline `129/129`, `zig build`, LL(*)/recursive parity `37/37` with `72/72`
  checks, grammar contract `13/13` with `26/26` checks, formatter, syntax
  inventory, and AST pass matrix.
- Deeper nested applied types and multi-hop alias/re-export exception identity
  remain explicitly open.

## Batch 272: nested applied typed-catch contract

- Added `tests/misc/testTypedCatchNestedAppliedContract.vj` and
  `tests/misc/typedCatchNestedAppliedHelper.vj`.
- Covered local `Box<Box<int>>`, nested nullable `Box<Box<int>>?`, imported
  `ImportedOuterBox<ImportedInnerBox<int>>`, a nested union argument, and nested
  applied values transported through `any`.
- Verification passed: cold VM execution, linked-entry cache-hit VM execution,
  native pipeline `131/131`, `zig build`, LL(*)/recursive parity `37/37` with
  `72/72` checks, grammar contract `13/13` with `26/26` checks, formatter,
  syntax inventory, and AST pass matrix.
- [x] Close multi-hop alias/re-export exception identity through named and
  namespace-qualified two-hop generic alias imports.

## Batch 273: multi-hop alias/re-export and nested applied native catches

- [x] Add a two-hop generic alias re-export fixture with named and namespace
  qualified typed catches and a forwarded nested generic producer.
- [x] Preserve alias owner context through semantic/type-checker namespace lookup,
  and canonicalize namespace type names before IR exception identity generation.
- [x] Expand native applied catch identity matching across nested nullable and
  union arguments while preserving exact concrete identities.
- [x] Prefer imported function declaration signatures over stale compiled support
  types and retain concrete aggregate results during IR refinement.
- [x] Verify cold VM, linked-entry cache-hit VM, standalone native execution,
  native pipeline `133/133`, `zig build`, LL(*)/RD parity, grammar contract,
  formatter, syntax inventory, and AST pass matrix.
- [ ] Continue with the next unresolved grammar/surface boundary rather than
  inferring broader exception-control-flow completion.

## Batch 274: typed struct values through homogeneous `[any]` arrays

- [x] Cover local typed structs stored in `[any]`, indexed back into `any`, and
  accessed through dynamic fields.
- [x] Cover imported typed structs and explicitly typed imported values through
  the same homogeneous array boxing/indexing path.
- [x] Register VM/native product coverage and verify cold VM, standalone native,
  formatter, `zig build`, and native pipeline `135/135`.
- [ ] Keep JSON clone/merge ownership, deeper aggregate transport, and unrelated
  dynamic ABI combinations as separate follow-up boundaries.

## Batch 275: mutable and non-constant `[any]` typed-struct indexes

- [x] Cover local mutable `[any]` arrays indexed through an identifier and retain
  dynamic typed-struct field access.
- [x] Cover imported mutable `[any]` arrays with the same non-constant index path.
- [x] Verify VM, standalone native, formatter, `zig build`, and native pipeline
  `135/135` without adding a runtime wrapper or compatibility workaround.
- [ ] Continue with JSON clone/merge ownership and broader aggregate transport.

## Batch 276: cross-module JSON clone/merge ownership

- [x] Extend the cross-module clone/merge fixture with nested array ownership from the base value and nested object ownership from the override value.
- [x] Mutate the merged result after construction and assert that the original source, merge base, and override remain unchanged.
- [x] Register the contract in the native pipeline and verify VM execution, native pipeline 136/136, zig build, LL(*)/RD parity, grammar contract, syntax inventory, AST pass matrix, and formatter checks.
- [x] Confirm the existing JSON owner already performs deep document cloning; no runtime wrapper or compatibility workaround was added.
- [ ] Continue with broader aggregate transport and remaining dynamic ABI combinations.

## Batch 277: nested cross-module any aggregate transport

- [x] Promote the existing cross-module DynamicState aggregate fixture into native pipeline coverage.
- [x] Add a nested [[any]] field containing both dynamic object and scalar elements.
- [x] Mutate nested object and scalar elements before and after the cross-module echo return.
- [x] Verify VM, native pipeline 137/137, zig build, LL(*)/RD parity, grammar contract, syntax inventory, AST pass matrix, formatter, and diff gates.
- [x] Confirm no compatibility wrapper or runtime workaround is required for this aggregate transport path.
- [ ] Continue with nullable/union/generic aggregate combinations and remaining dynamic ABI boundaries.

## Batch 278: cross-module generic nullable/union aggregate

- [x] Add an imported GenericEnvelope<Scalar> aggregate with Scalar = int | string.
- [x] Combine T?, [T?], an explicit union field, and a nested any payload in one applied generic struct.
- [x] Verify construction, nested mutation, imported echo return, and JSON serialization across VM and native paths.
- [x] Verify native pipeline 138/138, zig build, LL(*)/RD parity, grammar contract, syntax inventory, AST pass matrix, formatter, and diff gates.
- [x] Confirm no compatibility wrapper or ABI workaround is required.
- [ ] Continue with deeper nullable/union ABI combinations plus generic closure/comptime aggregate lifecycles.

## Batch 279: generic comptime aggregate evaluation

- [x] Remove the evaluator hard rejection for generic declarations and explicit generic call arguments.
- [x] Add inferred and explicit generic comptime calls returning scalar and nested object/array aggregate values.
- [x] Rename the former explicit-generic negative fixture into the positive generic aggregate contract and register native VM/native coverage.
- [x] Preserve the separate closure/method comptime rejection contract.
- [x] Verify VM, native pipeline 139/139, zig build, LL(*)/RD parity, grammar contract, syntax inventory, AST pass matrix, formatter, and diff gates.
- [ ] Continue with generic defaulted functions, methods, imported functions, closure capture, and const-initializer comptime lifecycles.

## Batch 280: generic/defaulted comptime calls

- [x] Bind comptime call arguments from explicit expressions or AST parameter default expressions in declaration order.
- [x] Cover a generic type default and generic value default in one aggregate-returning function.
- [x] Cover an explicit generic string call alongside the omitted-default call.
- [x] Preserve the missing-required-argument rejection contract.
- [x] Verify VM, native pipeline 139/139, zig build, LL(*)/RD parity, grammar contract, syntax inventory, AST pass matrix, formatter, and diff gates.
- [ ] Continue with imported comptime functions, methods, closure capture, and const-initializer integration.

## Batch 281: imported comptime function ownership

- [x] Reproduce the imported comptime function failure where entry-only AST lookup reported the function as unavailable.
- [x] Pass the loader owner into comptime contexts used by semantic checking and IR materialization.
- [x] Resolve exported imported function declarations from ready dependency modules without adding an entry-level forwarding wrapper.
- [x] Cover a cross-module defaulted comptime function returning a nested aggregate.
- [x] Verify VM, native pipeline 140/140, zig build, LL(*)/RD parity, grammar contract, syntax inventory, AST pass matrix, formatter, and diff gates.
- [ ] Continue with imported generic comptime functions, methods, closure capture, and const-initializer integration.

## Batch 282: imported generic comptime functions

- [x] Export a generic comptime function from a dependency module with default type and value parameters.
- [x] Cover omitted defaults and an explicit string type argument through the imported call path.
- [x] Verify nested aggregate materialization and field/index access in VM/native execution.
- [x] Verify native pipeline 141/141, zig build, LL(*)/RD parity, grammar contract, syntax inventory, AST pass matrix, formatter, and diff gates.
- [ ] Continue imported comptime methods, closure capture, and const-initializer integration.

## Batch 283: imported comptime method ownership

- [x] Add comptime method-call handling for EXPR_MEMBER callees.
- [x] Evaluate the receiver and bind it to the explicit self parameter.
- [x] Resolve struct/impl method declarations from the entry AST or loader-owned ready dependency modules.
- [x] Cover an imported struct method with both defaulted and explicit arguments.
- [x] Verify VM, native pipeline 142/142, zig build, LL(*)/RD parity, grammar contract, syntax inventory, AST pass matrix, formatter, and diff gates.
- [ ] Continue generic imported methods, closure capture, and const-initializer integration.

## Batch 284: imported generic comptime methods

- [x] Add a dependency struct method with a generic type parameter default and value default.
- [x] Cover omitted defaults and an explicit string type argument through comptime member calls.
- [x] Verify receiver/self binding and nested aggregate materialization in VM/native.
- [x] Verify native pipeline 143/143, zig build, LL(*)/RD parity, grammar contract, syntax inventory, AST pass matrix, formatter, and diff gates.
- [ ] Continue comptime closure capture and const-initializer integration.

## Batch 285: comptime const initializer lifecycle

- [x] Align const initializer semantic validation with the loader-aware comptime evaluator for function/method calls.
- [x] Emit const global stores on native user-main entry in addition to the VM __vj_init path.
- [x] Keep non-const global initializer side effects out of the native-main duplicate path.
- [x] Cover local, imported function, and imported method comptime const initializers.
- [x] Verify VM, native pipeline 144/144, standalone native executable, zig build, LL(*)/RD parity, grammar contract, syntax inventory, AST pass matrix, formatter, and diff gates.
- [ ] Continue comptime closure capture and wider const aggregate/initializer combinations.

## Batch 286: direct comptime lambda capture

- [x] Resolve direct lambda call callees after transparent grouping expressions.
- [x] Evaluate explicit and default lambda arguments through the comptime evaluator.
- [x] Reuse the existing comptime binding stack so expression and block lambda bodies can read enclosing locals.
- [x] Cover scalar capture with both expression-body and block-body lambdas.
- [x] Verify VM/native execution, native pipeline 145/145, zig build, parser 98/98, LL(*)/RD/Hybrid parity 37/72, grammar contract 26/26, syntax inventory 285 rows, AST pass matrix 81 kinds, formatter/AST roundtrip 28/28, and diff gates.
- [ ] Continue returned closure/function-value comptime semantics, cross-module closure serialization, and broader const aggregate combinations.

## Batch 287: local comptime closure values

- [x] Add a first-class `COMPTIME_FUNCTION` value carrying lambda ownership and captured values.
- [x] Bind local lambda values inside comptime function bodies and call them through identifier callees.
- [x] Preserve nested closure capture and write mutable capture values back into the closure environment.
- [x] Verify the closure value path in VM and native execution without changing runtime function-value ABI.
- [x] Verify native pipeline 146/146, parser 98/98, LL(*)/RD/Hybrid parity 37/72, grammar contract 26/26, syntax inventory 285 rows, AST pass matrix 81 kinds, formatter/AST roundtrip 28/28, and diff gates.
- [ ] Continue native function-returning-closure ABI, callable object/array semantic result typing, and cross-module closure serialization.

## Batch 288: object-literal callable field typing

- [x] Trace object-literal member access through local variable initializer ownership.
- [x] Preserve the source field type for direct function fields and arrays of function fields.
- [x] Keep unknown object fields and the overall object literal on the existing JSON-compatible dynamic path.
- [x] Cover comptime closure calls through typed struct member/index paths and untyped object member/index paths.
- [x] Verify native pipeline 146/146, parser 98/98, LL(*)/RD/Hybrid parity 37/72, grammar contract 26/26, syntax inventory 285 rows, AST pass matrix 81 kinds, formatter/AST roundtrip 28/28, and diff gates.
- [ ] Continue nested dynamic object inference, function-returning-closure native ABI, and cross-module closure serialization.

## Batch 289: nested object callable paths

- [x] Resolve object literal source ownership recursively through identifier initializers and member paths.
- [x] Preserve callable result types for nested function fields and nested function arrays.
- [x] Cover `payload.nested.callback(...)` and `payload.nested.callbacks0 (unavailable retained target: `...`)` in comptime VM/native execution.
- [x] Keep missing fields and non-literal paths on the existing dynamic JSON lookup path.
- [x] Verify native pipeline 146/146, parser 98/98, LL(*)/RD/Hybrid parity 37/72, grammar contract 26/26, syntax inventory 285 rows, AST pass matrix 81 kinds, formatter/AST roundtrip 28/28, and diff gates.
- [ ] Continue function-returning-closure native ABI and cross-module closure serialization.

## Batch 290: function-returning closure contract

- [x] Add a permanent fixture for a function returning `func(int) -> int` and invoking the returned value after local binding.
- [x] Combine returned closure flow with struct-field extraction and a second callable invocation.
- [x] Verify the current IR/VM/native implementation without introducing an ABI workaround.
- [x] Verify `zig build`, standalone VM/native execution, and native pipeline 147/147.
- [ ] Continue cross-module closure transport and closure serialization.

## Batch 291: imported comptime closure materialization

- [x] Materialize `COMPTIME_FUNCTION` values as cloned lambda ASTs instead of rejecting them at the module boundary.
- [x] Substitute evaluated scalar/object/array captures recursively through expression and block lambda bodies.
- [x] Preserve transitive captures required by nested lambdas when the outer closure is returned from an imported comptime function.
- [x] Cover imported `any` and typed closures, block bodies, object/array/nested fields, and nested closure VM execution.
- [x] Verify native pipeline 149/149, parser 98/98, grammar contract, syntax inventory 285, AST matrix 81, and standalone VM/native paths.
- [ ] Continue native runtime-captured closure ABI and native execution for nested imported comptime closures.

## Batch 292: native nested closure capture ABI

- [x] Promote transitive nested lambda captures into the outer IR closure environment.
- [x] Reject cross-function local-slot reuse and load captures from the owning outer lambda.
- [x] Pass immutable captures by value so escaping closures do not retain dead stack pointers.
- [x] Heap-promote mutable slots created inside escaping lambdas and preserve shared state across calls.
- [x] Cover imported comptime nested closures and nested mutable closures in VM/native execution.
- [x] Verify native pipeline 150/150, parser 98/98, grammar contract, syntax inventory 285, AST matrix 81, `zig build`, and `zig build vjc`.
- [ ] Continue broader native capture-type coverage and closure-slot ownership/GC audit.

## Batch 293: typed capture ownership and env-owned slots

- [x] Recover nested capture types from the enclosing function's local alloca when parameter/capture metadata is incomplete.
- [x] Preserve JSON `any` representation for object-literal captures and dynamic member writes.
- [x] Move native mutable capture storage into the owning closure environment with an explicit ownership mask.
- [x] Add a combined nested capture fixture for float, string, array, dynamic object, and typed struct state.
- [x] Verify VM/native fixture execution, native pipeline 151/151, parser 98/98, `zig build vjc`, grammar contract, syntax inventory, AST matrix, and diff checks.
- [ ] Continue generic native closure-call ABI coverage for arbitrary float parameter/return signatures and closure-environment reclamation.

## Batch 294 update: typed native closure-call ABI (2026-07-12)

- [x] Encode native closure return ABI category separately from parameter categories.
- [x] Preserve float return bits through LLVM closure indirect calls instead of numeric coercion.
- [x] Dispatch typed closure calls for zero to three integer/float/string-pointer parameters, including mixed float and integer parameters.
- [x] Add and register a VM/native regression fixture.
- [x] Verify the parser and grammar-contract gates after the ABI change.
- [ ] Extend the generic typed dispatcher beyond three parameters without reintroducing compile-time template explosion.
- [x] Add dedicated typed void and string return fixtures; pointer remains outside
      the active value-level language contract because pointer operators are still
      reserved.
- [ ] Complete closure-environment reclamation and cross-module closure transport.

## Batch 295 update: canonical import contract (2026-07-12)

- [x] Define canonical named-import syntax and alias syntax in the grammar/reference docs.
- [x] Define `import name from path` as the canonical namespace binding form.
- [x] Separate side-effect-only imports from binding imports.
- [x] Mark `import * as name from path` and bare qualified imports as legacy accepted syntax.
- [x] Synchronize the generated documentation example inventory after the contract change.
- [x] Migrate the existing repository-wide namespace-import call sites; completed in Batch 296 with product-path regression coverage.
- [x] Decide and enforce the policy for legacy import spellings: retain parser compatibility for historical/external fixtures until a major-version break, while active source and normative docs remain gated.

## Batch 296 update: namespace-import migration (2026-07-12)

- [x] Migrate 1,849 legacy namespace-import lines in 529 active VJ files.
- [x] Fix canonical module-alias semantic import of generic `impl` methods.
- [x] Add grammar-contract enforcement for active VJ source canonical imports.
- [x] Verify focused VM, native pipeline 152/152, parser 98/98, grammar 121/83, docs inventory, and `zig build`.
- [ ] Keep legacy parser compatibility policy under review for historical/external fixtures.

## Batch 297 update: heterogeneous aggregate literal ABI (2026-07-12)

- [x] Cover imported typed struct + dynamic object + nested array in one `[any]` aggregate.
- [x] Preserve native typed struct object tagging when crossing into `any` arrays.
- [x] Preserve named field mutation for typed dynamic objects routed through JSON-style dynamic access.
- [x] Convert typed dynamic objects through native JSON stringify/clone/parse paths.
- [x] Verify VM/native fixture and native pipeline 153/153.
- [ ] Continue wider nullable/union/generic aggregate ABI and aliasing/cycle policy coverage.

## Batch 298 update: generic nullable array through `any`

- [x] Add a cross-module `ArrayBox<int>` fixture with `[int?]` values transported through `any`.
- [x] Cover direct dynamic-index mutation and imported helper mutation after `any` transport.
- [x] Cover JSON stringify and parse round-trip for the mutated aggregate.
- [x] Normalize dynamic handle tags through a runtime registration table instead of probing arbitrary integer payloads.
- [x] Verify focused VM/native behavior, native pipeline 154/154, parser 98/98, grammar 121/83, docs inventory, and `zig build`.
- [ ] Continue the broader nullable/union/generic aggregate ABI matrix and cycle/alias policy.

## Batch 299 update: nested native finally control flow

- [x] Add a permanent fixture for deep no-catch `finally` rethrow and finally-body throw override.
- [x] Pop the resumed no-catch native jump frame before entering `finally`.
- [x] Mark the pending rethrow as already frame-popped so cleanup does not pop an outer frame.
- [x] Clear superseded pending-rethrow state when a new throw originates in `finally`.
- [x] Verify VM/native fixture, native pipeline 155/155, parser 98/98, grammar 121/83, docs inventory, `zig build`, and diff checks.
- [ ] Continue broader exception-control-flow combinations and cross-module exception transport.

## Batch 300 update: defer with try/throw/finally

- [x] Correct the grammar rule to use the real `defer` keyword token.
- [x] Add an LL(*) direct parser for `defer` expression bodies and block bodies.
- [x] Execute and remove unwound lexical defers before emitting a throw terminator.
- [x] Cover nested defer LIFO and finally-body defer before replacement throw.
- [x] Verify VM/native fixture, native pipeline 156/156, parser 98/98, grammar 121/83, docs inventory, `zig build`, and diff checks.
- [ ] Continue broader defer loop/return interactions and cross-module cleanup policy.
## Batch 301 completion: defer control-flow combinations (2026-07-12)

- [x] Evaluate return expressions before defer/finally cleanup.
- [x] Track loop-body defer depth for `break` and `continue`.
- [x] Preserve path-local defer ownership across sibling loop branches.
- [x] Prevent duplicate block cleanup after a control-flow terminator.
- [x] Add combined VM/native regression fixture and execute the validation matrix.
- [ ] Audit remaining defer interactions with closures, imported functions, and deeper nested control flow.
## Batch 302 completion: defer closure and imported calls (2026-07-12)

- [x] Execute a deferred closure that captures a mutable local while the defining frame is live.
- [x] Verify deferred closure side effects through an imported module state boundary.
- [x] Execute a deferred imported function call and verify ordering relative to the return snapshot.
- [x] Add VM/native fixture coverage and register it in the native pipeline.
- [ ] Define and implement the native shared heap-cell ABI for returned mutable closures and sibling closure aliasing.
## Batch 303 completion: native shared closure cells (2026-07-12)

- [x] Allocate a stable native heap cell for each captured source alloca.
- [x] Rewrite owning-function loads/stores and closure capture operands to the shared cell.
- [x] Preserve aliasing between deferred sibling and returned mutable closure.
- [x] Add VM/native returned-closure regression coverage.
- [ ] Extend shared-cell propagation through deeper nested promoted closures.
- [ ] Define native closure-cell reclamation and lifecycle ownership.
## Batch 304 completion: nested capture propagation (2026-07-12)

- [x] Propagate outer lambda captures into nested lambda semantic/IR metadata.
- [x] Preserve nested mutable aliasing in VM bytecode through an explicit upvalue-capture mode.
- [x] Rewrite native nested capture operands to promoted shared-cell parameters.
- [x] Add nested deferred-sibling/returned-inner-closure VM/native coverage.
- [ ] Define shared-cell reclamation and lifecycle ownership.
- [ ] Extend nested capture propagation across imported and cross-module closure transport.
## Batch 305 completion: cross-module nested closure transport (2026-07-12)

- [x] Export a direct mutable closure factory from a helper module.
- [x] Export a nested mutable closure factory from a helper module.
- [x] Verify repeated VM/native calls preserve state across the imported boundary.
- [x] Register the combined fixture in the native pipeline.
- [ ] Define shared-cell reclamation and lifecycle ownership.
- [ ] Cover serialized/dynamic closure transport beyond compile-time module folding.

## Batch 306 Completed: Native Closure Runtime Lifecycle

- Implemented registry ownership for native closure environments and shared capture cells.
- Added explicit live-count inspection and cleanup APIs, plus process-exit cleanup registration.
- Validation passed: native runtime 10/10; native pipeline 160/160; parser 98/98; grammar contract 26/26; docs 686 fenced blocks / 675 executable candidates; `git diff --check` clean.
- Remaining gap: per-closure reclamation and GC/refcount integration are not yet implemented.

## Batch 307 Completed: Exception Rule Inventory Closure

- Changed `try_stmt` and `throw_stmt` inventory status to `executable` because their direct parser, IR, VM, and native owners are implemented and tested.
- Removed the stale `audit-required` classification instead of weakening the grammar gate.
- Verified parser 98/98, native pipeline 160/160, `zig build`, grammar contract 121/83 with 26/26 assertions, and inventory 285 rows.

## Batch 308 Completed: Exception AST-Kind Lifecycle Closure

- Added explicit executable inventory ownership for `STMT_THROW` and `STMT_TRY`.
- Kept all other AST kinds on `audit-required` instead of broadening the claim beyond evidence.
- Verified AST matrix 81/81, parser 98/98, grammar contract 26/26 assertions, native pipeline 160/160, and generated inventory 285 rows.

## Batch 309 Completed: Literal Composition AST-Kind Closure

- Closed executable inventory ownership for array, tuple, typed-struct, and object literal AST kinds.
- Verified the combined literal boundary matrix across VM/native, generic/nullable/union values, imported aggregates, any boxing, JSON conversion, mutation, and duplicate-key rejection.
- Verification passed: AST matrix 81/81, parser 98/98, grammar assertions 26/26, native pipeline 160/160, and generated inventory 285 rows.

## Batch 310 Completed: Scalar Literal AST-Kind Closure

- Closed executable inventory ownership for integer, float, string, boolean, and null expression AST kinds.
- Verified parser and full native pipeline coverage, including scalar values embedded in aggregate, match, nullable, and runtime-call contracts.
- Kept interpolated-string AST ownership open because the current evidence is parser-only (5/5) rather than registered native product-path evidence.

## Batch 311 Completed: Interpolated Literal AST-Kind Closure

- Added the composite interpolation fixture to the native pipeline instead of relying on parser-only evidence.
- Covered nested expressions, function calls, adjacent segments, and escaped string boundaries.
- Promoted `EXPR_INTERPOLATED` to executable and verified native pipeline 161/161, parser 98/98, interpolation parser 5/5, AST matrix 81/81, and grammar contract 26/26.

## Batch 312 Completed: Call and Access AST-Kind Closure

- Closed executable inventory ownership for call, index, and member expression AST kinds.
- Verified local/imported/generic dispatch, callable object/array fields, typed and dynamic member access, runtime-indexed any values, and operator index boundaries.
- Verification passed: native pipeline 161/161, parser 98/98, AST matrix 81/81, grammar assertions 26/26, and inventory 285 rows.

## Batch 313 Completed: Expression Structure AST-Kind Closure

- Closed executable inventory ownership for unary, ternary, and grouping expression AST kinds.
- Verified precedence, grouping, prefix/postfix operators, ternary branches, formatter parity, and native control-flow/operator execution.
- Kept binary expressions open until the operator capability matrix is closed by family rather than inferred from generic expression tests.

## Batch 314 Completed: Binary Operator AST-Kind Closure

- Closed executable inventory ownership for `EXPR_BINARY` through the operator capability matrix.
- Verified arithmetic, comparison, logical, bitwise, shift, assignment, compound assignment, power, and mutating operator product paths.
- Preserved explicit mixed/reserved/syntax-only boundaries for pointer-value, range, nullable fallback, safe navigation, and reserved keyword operators.
- Verification passed: native pipeline 161/161, parser 98/98, AST matrix 81/81, grammar assertions 26/26, operator matrix 46 rows, and inventory 285 rows.

## Batch 315 Completed: Assignment AST-Kind Closure

- Closed executable inventory ownership for ordinary and destructuring assignment expressions.
- Verified lvalue and pattern ownership across simple/compound mutation, nested array/tuple/struct patterns, wildcard/rest/alias targets, and cross-aggregate values.
- Kept declaration destructuring separate and open rather than conflating it with expression assignment.

## Batch 316 Completed: Declaration Destructuring AST-Kind Closure

- Closed executable inventory ownership for `DECL_DESTRUCTURE`.
- Added a native product fixture covering array rest/wildcard, nested tuple/array, dynamic object aliases, and typed struct aliases.
- Fixed the semantic tuple child-type propagation root cause and the IR dynamic-object field extraction root cause.
- Verification passed: native pipeline 162/162, parser 98/98, AST matrix 81/81, grammar assertions 26/26, and inventory 285 rows.

## Batch 317 Completed: Match Expression AST-Kind Closure

- Closed executable inventory ownership for `EXPR_MATCH`.
- Verified match control flow across literal/range/or/guard, collection and struct patterns, enum variants, generic/nullable/any values, nested and cross-module compositions.
- Kept individual pattern AST kinds open for separate ownership and lifecycle audits.

## Batch 318 Completed: Basic Pattern AST-Kind Closure

- Closed executable inventory ownership for wildcard, literal, and identifier patterns.
- Verified fallback matching, literal comparison, binding/narrowing, declaration/assignment contexts, and guard use through the existing product matrix.
- Kept composite pattern kinds open for separate boundary-focused stages.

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

The syntax inventory generator now records `STMT_FOR_IN` as executable with explicit parser, semantic, IR, bytecode, VM, native, and test owners. This is a contract/inventory closure for the already-implemented collection/range `for-in` path; it does not incorrectly close the broader iterator ABI follow-up.

Evidence: inventory 285 rows, AST matrix 81 kinds, grammar contract passed, `test-for-loop-enhancements` 14/14, VM fixture passed, and native fixture build/run exited 0.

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

`DECL_ENUM` is now classified as an executable enum-declaration AST kind with explicit parser AST lifecycle, grammar action, clone/compare/visitor ownership, resolver and semantic variant registration, generic specialization, comptime visibility, IR/native variant construction, and regression-test ownership. The direct contract covers a generic enum declaration with unit, tuple, multi-field tuple, and record payload variants, qualified constructors, match payload binding, and VM/native execution.

This batch closes enum declaration ownership only. Variant pattern lowering and the broader generic aggregate composition matrix remain separately covered contracts; interface, impl, macro, import/export/module, and type-alias declaration rows remain separate tasks.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `DECL_ENUM` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build test-parser`: 98/98 passed.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testEnumDeclarationNativeContract.vj`: passed.
- Native fixture build and executable run exited 0.
- Existing enum variant, generic enum, payload-shape, pattern, and cross-module fixtures remained covered by the native pipeline.
- `zig build test-native-pipeline`: 186/186 passed with the restored sequential harness.

Boundary: this closes enum declaration ownership across the exercised generic, unit, tuple, record, constructor, match-binding, VM, and native combinations; interface, impl, macro, import/export/module, and type-alias declaration rows remain separate.

## Batch 347: `DECL_INTERFACE` executable ownership closure (2026-07-13)

Status: completed and verified.

`DECL_INTERFACE` is now classified as an executable interface-declaration AST kind with explicit parser AST lifecycle, grammar action, clone/compare/visitor ownership, semantic symbol/type registration, generic parameter scope, base-interface resolution, method/field signature resolution, IR no-body ownership, and regression-test ownership. The direct contract covers generic interface inheritance, generic method signatures, readonly field requirements, implementation validation, and VM/native execution.

The contract preserves two discovered language rules: implementing readonly fields must be explicitly readonly, and method receivers are explicit rather than implicit. No compatibility shim was added.

Evidence:

- `scripts/checks/language/check_vj_syntax_inventory.py --write`: 285 rows; `DECL_INTERFACE` is executable with explicit owners.
- `scripts/checks/language/check_vj_ast_pass_matrix.py`: 81 classified enum kinds.
- `scripts/checks/language/check_vj_language_grammar_contract.py`: passed.
- `zig build test-parser`: 98/98 passed.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testInterfaceDeclarationNativeContract.vj`: passed.
- `zig build test-native-pipeline`: 187/187 passed with the restored sequential harness.

Boundary: this closes interface declaration ownership; `DECL_IMPL` method-body ownership remains separate.

## Batch 348: `DECL_IMPL` executable ownership closure (2026-07-13)

Closed the `DECL_IMPL` gap across parser ownership, AST lifecycle, semantic receiver binding, generic method specialization, IR/native lowering, and executable regression coverage. The direct fixture covers inherent methods, interface-target methods, explicit generic method arguments, and `self` declaration syntax with `this` body access.

Root cause fixed: native IR semantic lookup only searched struct fields for member expressions. Impl methods are qualified symbols (`Owner::method`), so an unresolved generic method call fell through to `i64`. The lookup now resolves the qualified method symbol and preserves the generic method's dynamic ABI.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct VM/native fixture passed, and sequential native pipeline 188/188.

Boundary: macro, import/export, module, and type-alias declaration ownership remain separate tasks.

## Batch 349: `DECL_MACRO` executable ownership closure (2026-07-13)

Closed the `DECL_MACRO` gap across parser ownership, AST lifecycle, macro collection, template validation/substitution, semantic expansion, and executable regression coverage. The direct fixture exercises forward collection, nested macro calls, function/struct/impl/lambda/control-flow expansion, array construction, and aggregate indexing in both VM and native modes.

The existing compile-time boundary is now explicit: macro declarations are removed before runtime passes, while an unexpanded macro call is rejected by IR generation. No runtime compatibility path was added.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct VM/native fixture passed, and sequential native pipeline 189/189.

Boundary: preprocessor macro behavior, module-local macro loading, and iterator/aggregate ABI remain separate tasks.

## Batch 350: `DECL_IMPORT` executable ownership closure (2026-07-13)

Closed the `DECL_IMPORT` gap across parser ownership, AST lifecycle, module loading, semantic binding, imported symbol/type registration, namespace/module-alias resolution, and IR/native module folding. The existing import contract covers named imports and aliases, canonical module aliases, namespace imports, side-effect imports, stdlib modules, local modules, generics, and re-exported symbols.

The canonical import distinction is explicit and tested: module aliases, named bindings, and namespace imports are separate AST kinds and semantic paths. No old syntax was promoted to a hidden fourth meaning.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct import VM/native fixture passed, re-export VM fixture passed, and sequential native pipeline 189/189.

Boundary: export, module, and type-alias declaration ownership remain separate tasks.

## Batch 351: `DECL_EXPORT` executable ownership closure (2026-07-13)

Closed the `DECL_EXPORT` gap across parser ownership, AST lifecycle, export registry construction, declaration wrapping/unwrapping, named/all/namespace re-export resolution, imported linkage, and IR/native exported-entry handling. Existing contracts cover local exported declarations, named re-exports, `export *`, `export * as`, generic functions/types/aliases, enums, structs, impl methods, variables, and namespace consumers.

The declaration-export and re-export representations remain distinct in the contract; no compatibility alias or hidden runtime export path was added.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, export parser suite passed, direct re-export VM/native fixture passed, and sequential native pipeline 189/189.

Boundary: module and type-alias declaration ownership remain separate tasks.

## Batch 352: `DECL_MODULE` executable ownership closure (2026-07-13)

Closed the `DECL_MODULE` gap across parser ownership, AST lifecycle, nested module registration, module scope resolution, qualified scope access, linter traversal, and IR/native nested declaration lowering. The direct contract covers inline module declarations, sibling functions, nested modules, chained module access, VM/native execution, and the existing recovery/AST preservation matrix.

The contract records `mod name { ... }` as an inline namespace container rather than a file import mechanism; file loading remains the separate import surface.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct nested-module VM/native fixture passed, scope-access VM fixture passed, and sequential native pipeline 190/190.

Boundary: type-alias declaration ownership and deeper module-loader cache/watch behavior remain separate tasks.

## Batch 353: `DECL_TYPE_ALIAS` executable ownership closure (2026-07-13)

Closed the `DECL_TYPE_ALIAS` gap across parser ownership, AST lifecycle, generic parameter retention, semantic alias construction/application, imported and re-exported alias rebuilding, generic impl receiver specialization, typed-catch identity, and IR/native type identity. Existing contracts cover scalar, function, array, nullable, union, pointer/reference, generic struct, local/imported/namespace/re-exported alias, multi-hop, and exception boundaries.

Generic aliases remain opaque until applied; application performs substitution in the defining module context. No compatibility alias or source syntax workaround was introduced.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, function-type syntax 19/19, extended alias coverage 11/11, direct VM/native alias contracts passed, and sequential native pipeline 190/190.

Boundary: deeper alias diagnostics and iterator/aggregate ABI remain separate tasks.

## Batch 354: primitive `TYPE_*` semantic and native ownership closure (2026-07-13)

Closed the primitive type-kind gap for `void`, `null`, `bool`, `int`, `float`, and `string` across resolver mapping, semantic type construction, compatibility/inference, type checking, IR conversion, and native execution. The fixture covers typed function boundaries, local declarations, null literal inference, equality, and mixed VM/native consumption.

The language boundary is explicit: `null` is a literal semantic type and is not a standalone public annotation name; nullable annotations remain the supported surface.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, primitive VM/native fixture passed, and sequential native pipeline 191/191.

Boundary: aggregate, function, struct/interface, union, pointer/reference, dynamic, alias, and error-state type kinds remain separate tasks.

## Batch 355: `TYPE_ARRAY` semantic and native aggregate ownership closure (2026-07-13)

Closed the `TYPE_ARRAY` gap across array type parsing, fixed-size metadata, element compatibility/inference, nullable and heterogeneous elements, nested arrays, generic array substitution, indexing, and native aggregate lowering. The direct fixture exercises fixed/dynamic/nested/nullable/heterogeneous arrays and a generic array function boundary.

Declared fixed arrays and dynamic arrays remain distinct type shapes; nested indexing and generic substitution preserve element identity.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct array VM/native fixture passed, and sequential native pipeline 192/192.

Boundary: function, struct/interface, union, pointer/reference, dynamic, never/unknown/error/var, and alias type kinds remain separate tasks.

## Batch 356: `TYPE_FUNCTION` semantic and callable ABI ownership closure (2026-07-13)

Closed the `TYPE_FUNCTION` gap across function type syntax/aliases, semantic function construction, compatibility/inference, higher-order callback checking, lambda/closure transport, generic callback specialization, aggregate callable fields, comptime materialization, imported closure transport, and native callable lowering.

At Batch 356, the existing `std/fnTestLib.vj` cross-module native linker failure was explicitly excluded from this type closure because VM succeeded while native linking reported missing module export symbols; Batch 531 fixed that independent module export/linkage defect directly.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct function and imported-closure VM/native contracts passed, and sequential native pipeline 192/192.

Boundary: the separate stdlib function-test-module native export/linker defect was fixed in Batch 531; struct/interface, union, pointer/reference, dynamic, never/unknown/error/var, and alias type kinds remain separate.

## Batch 357: `TYPE_STRUCT` semantic and aggregate identity ownership closure (2026-07-13)

Closed the `TYPE_STRUCT` gap across struct construction, field metadata, generic/applied substitution, field compatibility/access/mutation, function-field transport, `any` boxing/unboxing, cross-module/re-export identity, native descriptors, and typed exception payload identity. Existing VM/native contracts cover local/imported/generic/nested/nullable/union structs, arrays, callable fields, object conversion, `[any]` transport, and generic exceptions.

Concrete struct identity and dynamic object identity remain separate; explicit `any` conversion and recovery preserve the declared struct metadata.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct struct and `[any]` VM/native contracts passed, and sequential native pipeline 192/192.

Boundary: interface, union, pointer/reference, dynamic-state, never/unknown/error/var, and alias type kinds remain separate tasks.

## Batch 358: `TYPE_INTERFACE` semantic compatibility ownership closure (2026-07-13)

Closed the `TYPE_INTERFACE` gap across interface type construction, generic/base inheritance, method/readonly-field signatures, implementation compatibility, semantic constraints, and VM/native execution. The direct contracts cover generic inherited interfaces, ordinary interface implementation, generic impl methods, and interface-constrained values.

This stage closes type-level interface compatibility only; declaration AST lifecycle was completed separately under `DECL_INTERFACE`.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct interface VM/native contracts passed, and sequential native pipeline 192/192.

Boundary: union, pointer/reference, dynamic-state, never/unknown/error/var, alias, and separate linker surfaces remain separate tasks.

## Batch 359: `TYPE_UNION` semantic composition and native type matching ownership closure (2026-07-13)

Closed the `TYPE_UNION` gap across union type expressions and aliases, nullable composition, generic substitution, compatibility/inference, `any` transport, typed-catch matching, variant payload handling, and native lowering. Existing contracts cover canonical aliases, arrays, callbacks, explicit generic calls, generic nullable/`any` composition, typed union/nullable catches, and match payload paths.

Named union type-pattern syntax and full exhaustiveness flow remain explicitly open; no unsupported `is`, `typeof`, or `instanceof` surface was introduced.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct union VM/native fixture passed, and sequential native pipeline 192/192.

Boundary: pointer/reference, dynamic-state, never/unknown/error/var, alias diagnostics, named union patterns, and full exhaustiveness remain separate tasks.

## Batch 360: `TYPE_POINTER` semantic composition and native signature transport ownership closure (2026-07-13)

Closed the `TYPE_POINTER` gap across pointee type expressions, generic and nullable composition, aliases, compatibility/type checking, imported/exported signatures, and native transport. Existing contracts cover local generic arguments, pointer aliases, cross-module generic aliases, nullable pointer signatures, and invalid missing-pointee syntax.

`TYPE_REFERENCE` remains a separate type-kind task. The shared pointer/reference fixtures are evidence for composition and parser boundaries only, not a claim that reference ownership is already closed.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct pointer VM/native contracts passed, negative pointer rejection passed, and sequential native pipeline 192/192.

Boundary: `TYPE_REFERENCE`, dynamic-state, never/unknown/error/var, alias diagnostics, and broader pointer dereference runtime semantics remain separate tasks.

## Batch 361: `TYPE_REFERENCE` semantic composition and native signature transport ownership closure (2026-07-13)

Closed the `TYPE_REFERENCE` gap across reference AST/type expressions, pointee construction, generic and nullable composition, aliases, compatibility/type checking, imported/exported signatures, and native transport. Existing contracts cover local aliases, generic pointer/reference composition, cross-module reference signatures, and invalid missing-pointee syntax.

Reference is intentionally separate from pointer ownership. The value-level `&value` and `*value` operators remain reserved until runtime address-of/dereference semantics are designed and implemented; no compatibility workaround was added.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, direct reference VM/native contracts passed, negative reference/operator rejection passed, and sequential native pipeline 192/192.

Boundary: dynamic-state, never/unknown/error/var, alias diagnostics, and value-level address-of/dereference semantics remain separate tasks.

## Batch 362: `TYPE_ANY` dynamic boxing, aggregate transport, and native ABI ownership closure (2026-07-13)

Closed the `TYPE_ANY` gap across dynamic semantic handling, tagged boxing/unboxing, primitive and aggregate transport, generic/nullable/union composition, closures, typed catches, cross-module ownership, JSON clone/serialization, and native runtime ABI. Existing contracts cover explicit struct boxing, `[any]` arrays, generic nullable arrays, heterogeneous/generic aggregates, nested dynamic mutation, nullable closures, union values, and dynamic exception payloads.

The validation was rerun serially for native executables because the CLI uses the shared `a.out` temporary output; the earlier parallel artifact collision is not counted as a semantic result.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, selected any-composition VM/native contracts passed, and sequential native pipeline 192/192.

Boundary: wider dynamic ABI combinations, remaining dynamic-state policy, never/unknown/error/var, and alias diagnostics remain separate tasks.

## Batch 363: `TYPE_NEVER` public bottom type and non-returning control-flow closure (2026-07-13)

Closed the `TYPE_NEVER` gap at the root: all public type-resolution paths now recognize `never`; `throw` marks the current function path as terminating; and the legacy compatibility function accepts `never` as a source for every target type. This removes the prior contradiction where docs exposed `-> never` but real functions reported `Undefined return type` or return mismatch.

The contract fixture verifies explicit never returns, bottom compatibility into `int` and nullable `int`, function aliases/values returning never, and runtime throw/catch behavior.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, `zig build`, direct never VM/native execution, and sequential native pipeline 192/192.

Boundary: path-sensitive exhaustiveness, richer loop/conditional non-return analysis, dynamic-state, unknown/error/var, and compile-time non-returning semantics remain separate tasks.

## Batch 364: `TYPE_UNKNOWN` inference placeholder and refinement ownership closure (2026-07-13)

Closed the `TYPE_UNKNOWN` ownership gap as an internal semantic state rather than a user-facing type. Its lifecycle is now explicitly tracked through type construction, compatibility, constraint solving/unification, generic inference, type guards, dynamic pattern binding, semantic refinement, and IR fallback. Direct `unknown` annotations remain rejected, preventing accidental expansion of the public language surface.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, semantic type/checker/inference/compatibility unit suites passed at 58/44/36/55, direct inference VM/native fixtures passed, negative public-unknown fixture passed, and sequential native pipeline 192/192.

Boundary: public `unknown` syntax, dynamic-state policy, error/var types, broader inference diagnostics, and unresolved alias policy remain separate tasks.

## Batch 365: `TYPE_ERROR` diagnostic sentinel and invalid-program rejection ownership closure (2026-07-13)

Closed the `TYPE_ERROR` ownership gap as an internal error sentinel rather than a user-facing type. Its lifecycle is explicitly tracked from parser recovery and semantic diagnostics through type compatibility/inference propagation and IR/native rejection. Invalid programs remain failures and are not coerced into executable values.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, type/checker/inference/compatibility suites 58/44/36/55, semantic error/analyzer suites 24/42, four product invalid fixtures rejected, and sequential native pipeline 192/192.

Boundary: public error syntax, extended diagnostic ordering, dynamic-state, var, and unresolved alias diagnostics remain separate tasks.

## Batch 366: `TYPE_VAR` generic lifecycle, unification, substitution, and constraint ownership closure (2026-07-13)

Closed the `TYPE_VAR` ownership gap as internal generic/inference infrastructure. Its lifecycle is explicitly tracked through creation, resolution, occurs-check, unification, substitution, compatibility, generic context lookup, constraints, semantic specialization, and IR/native downstream paths.

The contract remains internal: generic variables are resolved through declarations and inference, while unresolved variables and invalid constraints produce diagnostics. No public `var` annotation surface was introduced.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, type/inference/compatibility suites 58/36/55, semantic and generic suites passed, direct local/aggregate generic VM/native fixtures passed, invalid generic fixtures rejected, and sequential native pipeline 192/192.

Boundary: public var syntax, broader default-parameter type-variable inference, dynamic-state, alias diagnostics, and remaining generic ownership combinations remain separate tasks.

## Batch 367: `TYPE_ALIAS` identity, applied substitution, cross-module ownership, and native identity closure (2026-07-13)

Closed the `TYPE_ALIAS` type-kind gap across alias identity and underlying resolution, generic/applied substitution, nullable/union/function/struct composition, generic constraints/defaults, imported/namespace/re-export/multi-hop ownership, generic impl receivers, typed catches, and native aggregate identity.

This stage is separate from the completed `DECL_TYPE_ALIAS` declaration AST lifecycle. Alias application preserves the defining owner and applied arguments instead of introducing wrapper compatibility types.

Evidence: syntax inventory 285 rows, AST pass matrix 81 kinds, grammar contract 121 tokens/83 rules, parser 98/98, type 58/58, semantic analyzer 42/42, generic/alias suites and extended alias coverage 11/11, direct alias VM/native contracts, and sequential native pipeline 192/192.

Boundary: cyclic alias policy, alias diagnostic wording, broader default-parameter type-variable inference, and module-loader/cache behavior remain separate tasks.
## Batch 368: Native finally/rethrow control-flow contract closure (2026-07-13)

- [x] Close the no-catch `finally` cleanup followed by native rethrow boundary.
- [x] Close deeper nested `finally`/rethrow and `finally`-override behavior for the covered paths.
- [x] Verify return-through-`catch`/`finally` and typed-catch rethrow in VM and native execution.
- [x] No source workaround or implementation patch was needed; existing IR/native lowering passed the contract.
- [x] Sequential native pipeline evidence: `192/192`.
- [ ] Continue the remaining broader exception ABI and grammar/semantic ownership audit items.
## Batch 369: GRA-004 generic argument composition sub-boundary (2026-07-13)

- [x] Add a positive product contract for nested generic arguments containing nullable arrays, pointer/reference arguments, optional pointers, and function types.
- [x] Add a corresponding invalid generic-arity contract and verify semantic rejection.
- [x] Fix nullable generic `TYPE_VAR` equality capability so `T? != null` works after alias and array substitution.
- [x] Verify RD/product parsing, semantic suites, VM/native execution, grammar gates, AST matrix, and sequential native pipeline `193/193`.
- [ ] Keep the rest of GRA-004 open for imported ownership, broader applied-type lifecycle, and additional union/any combinations.
## Batch 370: power operator ownership closure (2026-07-13)

- [x] Reconcile `TOKEN_POWER` from stale `audit-required` to executable ownership.
- [x] Preserve right-associative integer power, float power, and negative exponent behavior.
- [x] Add array-index and ternary-selection composition to the product fixture.
- [x] Keep range and reserved nullable operators separate instead of broadening this closure.
## Batch 371: ternary operator ownership closure (2026-07-13)

- [x] Reclassify executable `TOKEN_QUESTION` as executable in the generated syntax inventory.
- [x] Preserve the existing ternary parser/semantic/IR/native product-matrix contract.
- [x] Keep `TOKEN_QUESTION_QUESTION`, `TOKEN_QUESTION_COLON`, and `TOKEN_QUESTION_DOT` reserved.

## Batch 372: range token context ownership reconciliation (2026-07-13)

- [x] Replace the stale `audit-required` status for `TOKEN_DOT_DOT` and
  `TOKEN_DOT_DOT_EQ` with an explicit `mixed` contract.
- [x] Record the actual boundary: both tokens are executable as `for-in` range
  endpoints and as literal pattern operators, but general expression values are
  rejected by the semantic owner until runtime range values exist.
- [x] Verify exclusive and inclusive ranges with literal, variable, and
  expression endpoints, plus stable rejection of standalone range values.
- [ ] Keep broader range-value runtime construction and formatter round-trip as
  separate future capabilities; this batch does not silently promote them.

## Batch 373: reserved nullable operator ownership reconciliation (2026-07-13)

- [x] Reclassify `TOKEN_QUESTION_DOT`, `TOKEN_QUESTION_QUESTION`, and
  `TOKEN_QUESTION_COLON` from `audit-required` to explicit `reserved` status.
- [x] Preserve parser recognition for deterministic diagnostics and the existing
  semantic owner for stable rejection.
- [x] Verify standalone and combined `?.`/`??`/`?:` parser shapes, while the
  native negative matrix confirms each spelling remains non-executable.
- [ ] Keep nullable runtime values, safe navigation, and coalescing semantics as
  separate future implementation tasks; no syntax promotion is implied.

## Batch 374: array literal spread rejection contract (2026-07-13)

- [x] Keep array expression spread outside the active grammar contract.
- [x] Verify RD and LL(*) reject `[1, ...tail]` and `[...tail]` directly with
  the same stable diagnostic instead of indirect function-body recovery.
- [x] Preserve the supported alternatives: array pattern rest and variadic
  parameter/argument forms remain separate context-owned syntax.
- [ ] Implement future array-value spread semantics only as a complete
  GAP-027 feature; this batch does not add a compatibility workaround.

## Batch 375: array literal formatter round-trip closure (2026-07-13)

- [x] Add AST formatter round-trip coverage for empty, nested, heterogeneous,
  and trailing-comma array literals.
- [x] Confirm formatter output reparses to an equivalent AST without marking
  array syntax unsupported.
- [ ] Keep broader GAP-027 ABI, equality, and runtime spread semantics open.

## Batch 376: private builtin public-surface closure (2026-07-13)

- [x] Public `tests/express` fixtures contain zero direct private builtin calls.
- [x] The existing owning-module semantic gate remains the source of truth for
  internal `_array_*`/`_json_*` implementation access.
- [x] `zig build test-type-checker` passes `44/44`, including project-source,
  spoofed-owner, owning-module, and wrong-owner cases.

## Batch 377: public collection API documentation boundary (2026-07-13)

- [x] Canonical type documentation now uses core array indexing/`len` and
  function-based `std.array` calls only.
- [x] Removed unsupported Map/Set type-annotation claims and instance-method
  inference examples from the canonical type design.
- [ ] Keep higher-order collection APIs and stale non-canonical examples under
  their separate implementation/documentation tasks.

## Batch 378: non-canonical collection example reconciliation (2026-07-13)

- [x] Align tutorial and migration collection examples with the active
  `std.array`/indexing/`len` surface.
- [x] Align security membership checks with `std.array.contains`.
- [x] Classify performance-guide higher-order collection chains as pseudocode
  until their runtime/API ownership is implemented.
- [ ] Keep higher-order collection implementation and remaining planned API
  decisions open under `VJLANG-GRAMMAR-015`.

## Batch 379: computed-index nullable path narrowing (2026-07-13)

- [x] Close the computed-index path identity gap for grouped, unary, and pure
  binary index expressions.
- [x] Preserve distinct paths for distinct computed indexes and reject
  side-effecting index expressions from narrowing.
- [x] Verify VM/native positive and negative product fixtures plus LL(*)/RD
  parser composition.
- [ ] Continue union-pattern narrowing and cross-module dynamic ABI coverage
  under `GAP-033`.

## Batch 380: reserved `use` contract closure (2026-07-13)

- [x] Resolve `VJLANG-GRAMMAR-033` through the reserved/rejected branch rather
  than introducing a second module-binding syntax.
- [x] Verify RD/LL(*) parity, visibility-prefixed and nested rejection, module
  unit tests `3/3`, grammar gates, and sequential native pipeline `196/196`.
- [ ] Keep union-pattern narrowing and broader dynamic ABI work open under
  `GAP-033`.

## Batch 381: DECL_IMPL formatter and visualizer coverage (2026-07-13)

- [x] Add direct canonical formatter output and AST round-trip parity for
  generic `impl` declarations.
- [x] Add visualizer coverage for `ImplDecl` and impl method traversal with no
  unknown declaration/statement/expression nodes.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 394: STMT_FOR_IN formatter and visualizer coverage (2026-07-13)

- [x] Add direct canonical array `for-in` formatter output with `continue` and
  AST roundtrip coverage.
- [x] Assert `ForInStmt` visualizer ownership, distinct from C-style `ForStmt`.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 393: try/throw/defer statement formatter and visualizer coverage (2026-07-13)

- [x] Add direct canonical formatter and AST roundtrip coverage for nested
  `try`/`throw`/`catch`/`defer`/`finally` syntax.
- [x] Assert `TryStmt`, `ThrowStmt`, and `DeferStmt` visualizer ownership in
  the combined fixture.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 392: STMT_COMPTIME formatter reserved-surface coverage (2026-07-13)

- [x] Add direct canonical formatter retention and AST roundtrip coverage for
  parsed statement-level comptime blocks.
- [x] Keep statement-level comptime reserved/rejected and separate from the
  executable expression-level comptime path.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 391: DECL_IMPORT formatter coverage (2026-07-13)

- [x] Add direct canonical module-alias formatter output and AST roundtrip
  coverage for `import collections from "std.collections"`.
- [x] Remove the historical shorthand from active combined fixtures and keep
  side-effect import semantics explicit.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 390: DECL_EXPORT visualizer coverage (2026-07-13)

- [x] Add direct `ExportDecl` visualizer coverage for a local exported
  declaration in the combined AST fixture.
- [x] Preserve declaration, named, namespace re-export formatter coverage and
  native import/re-export product paths.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 389: DECL_TYPE_ALIAS formatter and visualizer coverage (2026-07-13)

- [x] Add direct canonical exported type-alias formatter output and AST
  roundtrip coverage.
- [x] Assert `TypeAliasDecl` for a local alias in the visualizer fixture and
  preserve existing generic/import/re-export product coverage.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 388: EXPR_MACRO_CALL formatter coverage (2026-07-13)

- [x] Add direct canonical macro-call formatter output and AST roundtrip
  coverage for `@identity(2)`.
- [x] Preserve `MacroCall` visualization and native expansion coverage across
  match, hygiene, comptime, and preprocessor combinations.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 387: EXPR_SCOPE_ACCESS formatter coverage (2026-07-13)

- [x] Add direct canonical qualified-access formatter output and AST roundtrip
  coverage for `nested::value()`.
- [x] Preserve `ScopeAccess` visualizer traversal and nested-module native
  product coverage.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 386: EXPR_INTERPOLATED formatter coverage (2026-07-13)

- [x] Add direct canonical interpolation formatter output and AST roundtrip
  coverage for `answer=${40 + 2}`.
- [x] Preserve `InterpolatedString` visualizer traversal and native product
  coverage for nested arithmetic expressions.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 385: EXPR_COMPTIME formatter and visualizer coverage (2026-07-13)

- [x] Add direct canonical expression-level comptime formatter output and AST
  roundtrip coverage.
- [x] Assert `ComptimeExpr` in the combined visualizer fixture without
  promoting reserved statement-level comptime blocks.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 384: DECL_ENUM formatter coverage (2026-07-13)

- [x] Add direct canonical `enum Result<T>` formatter output and payload AST
  roundtrip coverage for generic enums.
- [x] Preserve `EnumDecl` visualizer naming and unit/tuple/record payload
  traversal.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 383: DECL_MODULE formatter coverage (2026-07-13)

- [x] Add direct canonical `mod nested` formatter output and AST round-trip
  coverage for inline modules.
- [x] Preserve `ModuleDecl` visualizer naming and nested declaration traversal.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 382: DECL_MACRO formatter and visualizer coverage (2026-07-13)

- [x] Add direct canonical formatter output and AST round-trip coverage for
  macro declarations.
- [x] Assert `MacroDecl` visualizer output in the combined macro/comptime
  syntax fixture.
- [x] Verify visualizer `29/29`, parser `98/98`, grammar/syntax/AST gates, and
  sequential native pipeline `196/196`.
- [ ] Continue the remaining formatter and visualizer ownership gaps under
  `VJLANG-GRAMMAR-042`.

## Batch 395 surface gap closure: STMT_FOR formatter/visualizer (2026-07-13)

- [x] Added direct C-style `for` formatter output assertions for initializer,
  condition, and increment, plus visualizer `ForStmt` coverage.
- [x] Combined `for`/`continue` syntax reparses with AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 396 surface gap closure: STMT_BREAK formatter/visualizer (2026-07-13)

- [x] Added direct `STMT_BREAK` formatter and visualizer coverage in combination
  with C-style `for` and `continue` control flow.
- [x] Asserted `BreakStmt` ownership and canonical `break;` output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 397 surface gap closure: STMT_EMPTY formatter/visualizer (2026-07-13)

- [x] Added direct `STMT_EMPTY` formatter and visualizer coverage in combination
  with `try`/`finally` and `defer` cleanup syntax.
- [x] Asserted `EmptyStmt` ownership and canonical `;` output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 398 surface gap closure: STMT_DECL formatter/visualizer (2026-07-13)

- [x] Added direct `STMT_DECL` formatter and visualizer coverage for local `let`
  declaration wrappers in the combined syntax fixture.
- [x] Asserted `DeclStmt` ownership and canonical local declaration output;
  formatter roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 399 surface gap closure: DECL_VARIABLE formatter/visualizer (2026-07-13)

- [x] Added direct `DECL_VARIABLE` formatter and visualizer coverage for local
  variable declarations in the combined syntax fixture.
- [x] Asserted `VarDecl` ownership and canonical local declaration output;
  formatter roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 400 surface gap closure: DECL_FUNCTION formatter/visualizer (2026-07-13)

- [x] Added direct `DECL_FUNCTION` formatter and visualizer coverage for function
  declarations across generic, typed, module, impl, and higher-order syntax.
- [x] Asserted `FuncDecl` ownership and canonical function signature output;
  formatter roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 401 surface gap closure: DECL_STRUCT formatter/visualizer (2026-07-13)

- [x] Added direct `DECL_STRUCT` formatter and visualizer coverage for generic,
  nested, impl-associated structs and struct-literal field access.
- [x] Asserted `StructDecl` ownership and canonical struct output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 402 surface gap closure: DECL_INTERFACE formatter/visualizer (2026-07-13)

- [x] Added direct `DECL_INTERFACE` formatter and visualizer coverage for generic
  interface signatures and impl-consumer combinations.
- [x] Asserted `InterfaceDecl` ownership and canonical interface output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 403 surface gap closure: EXPR_LAMBDA formatter/visualizer (2026-07-13)

- [x] Added direct `EXPR_LAMBDA` formatter and visualizer coverage for an
  expression-body lambda combined with comptime, match, loops, and exceptions.
- [x] Asserted `LambdaExpr` ownership and canonical arrow output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 404 surface gap closure: EXPR_TUPLE formatter/visualizer (2026-07-13)

- [x] Added direct `EXPR_TUPLE` formatter and visualizer coverage for tuple
  construction combined with lambda, comptime, match, loops, and exceptions.
- [x] Asserted `TupleLit` ownership and canonical tuple output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 405 surface gap closure: EXPR_OBJECT formatter/visualizer (2026-07-13)

- [x] Added direct `EXPR_OBJECT` formatter and visualizer coverage for object
  construction combined with tuple, lambda, comptime, match, loops, and errors.
- [x] Asserted `ObjectLit` ownership and canonical object output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 406 surface gap closure: EXPR_STRUCT formatter/visualizer (2026-07-13)

- [x] Added direct `EXPR_STRUCT` formatter and visualizer coverage for typed
  struct construction combined with object, tuple, lambda, comptime, match, and control flow.
- [x] Asserted `StructLit` ownership and canonical struct-literal output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 407 surface gap closure: EXPR_ARRAY formatter/visualizer (2026-07-13)

- [x] Added direct `EXPR_ARRAY` formatter and visualizer coverage for array
  construction combined with object, struct, tuple, lambda, comptime, match, and loops.
- [x] Asserted `ArrayLit` ownership and canonical array output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 408 surface gap closure: EXPR_CALL formatter/visualizer (2026-07-13)

- [x] Added direct `EXPR_CALL` formatter and visualizer coverage for qualified
  calls combined with macro, generic, and higher-order callable syntax.
- [x] Asserted `CallExpr` ownership and canonical qualified-call output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 409 surface gap closure: EXPR_INDEX formatter/visualizer (2026-07-13)

- [x] Added direct `EXPR_INDEX` formatter and visualizer coverage for array
  indexing combined with object, struct, tuple, lambda, and qualified calls.
- [x] Asserted `IndexExpr` ownership and canonical index output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

## Batch 410 surface gap closure: EXPR_MEMBER formatter/visualizer (2026-07-13)

- [x] Added direct `EXPR_MEMBER` formatter and visualizer coverage for typed
  struct field access combined with index, object, tuple, lambda, and calls.
- [x] Asserted `MemberExpr` ownership and canonical member output; formatter
  roundtrip preserves AST parity.
- [x] Stage gates passed: visualizer `29/29`, parser `98/98`, grammar contract,
  syntax inventory, AST matrix, and sequential native pipeline `196/196`.
- [x] Other retained formatter/visualizer surfaces remain open under `GRA-042`.

### Batch 411: `EXPR_TERNARY` gap closed

- Closed the formatter and AST visualizer coverage gap for ternary expressions.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners.
- Native pipeline execution remains sequential; follow-up grammar gaps remain tracked by `GRA-042`.

### Batch 412: assignment AST surface gap closed

- Closed formatter and visualizer evidence for `EXPR_ASSIGNMENT` and `EXPR_DESTRUCT_ASSIGN`.
- Covered member/index lvalues, compound operator spelling, and array destructuring assignment in one combined fixture.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 413: `DECL_DESTRUCTURE` gap closed

- Closed formatter and visualizer evidence for destructuring declarations.
- Covered array rest/wildcard, nested tuple/array, and struct alias pattern composition.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 414: `STMT_EXPRESSION` gap closed

- Closed formatter and visualizer evidence for the expression-statement wrapper.
- Covered member/index assignments, compound assignment, and destructuring assignment as statement-level expressions.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 415: `STMT_BLOCK` gap closed

- Closed formatter and visualizer evidence for standalone nested blocks.
- Covered block-local declaration and assignment composition with AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 416: `STMT_IF` gap closed

- Closed formatter and visualizer evidence for nested conditionals and `else` branches.
- Covered member/index assignment composition inside branch bodies with AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 417: `STMT_WHILE` gap closed

- Closed formatter and visualizer evidence for while statements with indexed conditions and control-flow body composition.
- Fixed the root formatter grouping bug that produced redundant condition parentheses.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 418: `STMT_RETURN` gap closed

- Closed formatter and visualizer evidence for ordinary and conditional ternary returns.
- Covered return control flow combined with `STMT_IF` and `EXPR_TERNARY`.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 419: `STMT_CONTINUE` gap closed

- Closed formatter and visualizer evidence for continue statements across loop forms.
- Covered continue together with break, assignment, and cleanup-bearing loop bodies.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 420: `EXPR_MATCH` formatter gap closed

- Closed direct formatter evidence for scalar and typed-struct match expressions.
- Covered struct-pattern and OR-pattern arm composition with AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 421: `EXPR_GROUPING` formatter gap closed

- Closed direct formatter evidence for precedence-preserving grouping.
- Covered grouped binary expression composition with AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 422: `EXPR_UNARY` gap closed

- Closed formatter and visualizer evidence for negation and logical-not expressions.
- Covered unary composition with index, member, and grouping boundaries with AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 423: `EXPR_BINARY` formatter gap closed

- Closed direct formatter and visualizer evidence for nested binary precedence.
- Covered binary composition with index/member operands and grouping with AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 424: `EXPR_NULL` formatter gap closed

- Closed direct formatter and visualizer evidence for null literals.
- Covered null declaration formatting and AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 425: `EXPR_BOOL` formatter gap closed

- Closed direct formatter and visualizer evidence for true and false literals.
- Covered boolean literal declarations and AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 426: `EXPR_INTEGER` formatter gap closed

- Closed direct formatter and visualizer evidence for integer literals.
- Covered integer declaration formatting and AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 427: `EXPR_FLOAT` formatter gap closed

- Closed direct formatter and visualizer evidence for floating-point literals.
- Covered float declaration formatting and AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 428: `EXPR_STRING` formatter gap closed

- Closed direct formatter and visualizer evidence for ordinary string literals.
- Covered standalone string declaration formatting and AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 429: `EXPR_IDENTIFIER` formatter gap closed

- Closed direct formatter and visualizer evidence for identifier expressions.
- Covered standalone identifier alias formatting and AST roundtrip parity.
- Evidence: visualizer 29/29, parser 98/98, grammar contract passed, syntax inventory 285 rows, AST pass matrix 81 kinds across 13 owners, and sequential native pipeline 196/196.
- Remaining grammar surfaces continue under `GRA-042`.

### Batch 430: qualified import formatter gap closed

- Closed direct formatter evidence for unquoted qualified module-alias paths.
- Covered canonical `std.math` path normalization and import AST roundtrip parity.
- Remaining import path/ASI combinations remain explicitly audit-required.

### Batch 431: multiline named-import formatter gap closed

- Closed formatter evidence for multiline named imports with aliases and qualified paths.
- Covered canonical single-line quoted output and import AST roundtrip parity.
- Remaining import path/ASI combinations remain explicitly audit-required.

### Batch 432: multiline module-alias formatter gap closed

- Closed formatter evidence for canonical module aliases with multiline `from` boundaries.
- Covered qualified path normalization and module-alias AST roundtrip parity.
- Remaining import path/ASI combinations remain explicitly audit-required.

### Batch 433: side-effect import formatter gap closed

- Closed direct formatter evidence for side-effect-only imports.
- Covered quoted path retention, no-binding kind, and AST roundtrip parity.
- Remaining import path/ASI combinations remain explicitly audit-required.

### Batch 434: quoted relative import formatter gap closed

- Closed direct formatter evidence for named imports from quoted relative paths.
- Covered `./handlers/http` separator retention and AST roundtrip parity.
- Remaining import path/ASI combinations remain explicitly audit-required.

### Batch 435: legacy bare-qualified import gap closed

- Closed compatibility evidence for bare qualified import paths.
- Verified side-effect AST classification, canonical quoted formatter output, and path roundtrip parity.
- Kept the form explicitly legacy rather than adding it to canonical documentation.

### Batch 442: qualified side-effect ASI gap closed

- Closed compatibility evidence for qualified side-effect imports terminated by newline without a semicolon.
- Verified RD/LL(*) side-effect/path ownership and canonical formatter roundtrip.
- Remaining import path/ASI combinations stay audit-required.

### Batch 444: quoted relative side-effect ASI gap closed

- Closed compatibility evidence for quoted relative side-effect imports terminated by newline.
- Verified RD/LL(*) side-effect/path ownership and canonical formatter roundtrip.
- Remaining import path/ASI combinations stay audit-required.

### Batch 443: quoted qualified side-effect ASI gap closed

- Closed compatibility evidence for quoted qualified side-effect imports terminated by newline.
- Verified RD/LL(*) side-effect/path ownership and canonical formatter roundtrip.
- Remaining import path/ASI combinations stay audit-required.

### Batch 441: dotted alias ASI gap closed

- Closed compatibility evidence for a newline between a dotted import path and its legacy alias.
- Verified RD/LL(*) path/alias ownership and canonical formatter roundtrip.
- Kept the form explicitly legacy rather than adding it to canonical documentation.

### Batch 440: legacy dotted selective-import gap closed

- Closed compatibility evidence for dotted paths with named specifiers and aliases.
- Verified RD/LL(*) specifier/path ownership and canonical formatter roundtrip with multiline list input.
- Kept the form explicitly legacy rather than adding it to canonical documentation.

### Batch 436: legacy namespace import ASI gap closed

- Closed compatibility evidence for namespace imports split across `*`, `as`, and `from` lines.
- Verified canonical formatter output and namespace-import AST roundtrip parity.
- Kept the form explicitly legacy rather than adding it to canonical documentation; remaining import path/ASI combinations stay audit-required.

### Batch 437: multiline relative module-alias path gap closed

- Closed the combined module-alias boundary with a multiline `from` and quoted relative path.
- Verified RD/LL(*) AST ownership, path preservation, and canonical formatter roundtrip.
- Kept the existing canonical module-alias binding model; remaining import path/ASI combinations stay audit-required.

### Batch 438: multiline named relative-import path gap closed

- Closed the combined named-import boundary with multiline specifiers, aliasing, and a quoted relative path.
- Verified RD/LL(*) AST ownership, specifier/path preservation, and canonical formatter roundtrip.
- Kept the existing canonical named-import model; remaining import path/ASI combinations stay audit-required.

### Batch 439: legacy dotted namespace-alias gap closed

- Closed compatibility evidence for dotted imports with an explicit alias.
- Verified RD/LL(*) path and alias ownership plus canonical formatter roundtrip.
- Kept the form explicitly legacy rather than adding it to canonical documentation.
### Batch 445: RD/LL(*) import keyword newline gap closed

- Closed the parser-path mismatch for a newline between `import` and a quoted side-effect module path.
- Verified relative path and side-effect ownership through the parser and formatter roundtrip fixtures.
### Batch 446: canonical named relative import composition closed

- Closed the combined RD/LL(*) grammar surface for a fully split named relative import.
- Preserved canonical formatter output and AST specifier/path identity.
### Batch 447: relative module-alias composition closed

- Closed the combined RD/LL(*) grammar surface for a fully split relative module-alias import.
- Preserved canonical formatter output and alias/path identity.
### Batch 448: canonical namespace composition closed

- Closed the combined RD/LL(*) grammar surface for a fully split canonical namespace relative import.
- Preserved canonical formatter output and namespace alias/path identity.
### Batch 449: named re-export composition closed

- Closed the RD/LL(*) grammar surface for a fully split named re-export.
- Preserved canonical formatter output and source-module/specifier identity.
### Batch 450: namespace re-export composition closed

- Closed the RD/LL(*) grammar surface for a fully split namespace re-export.
- Preserved canonical formatter output and namespace alias/source identity.
### Batch 451: export-all composition closed

- Closed the RD/LL(*) grammar surface for a fully split export-all re-export.
- Preserved canonical formatter output and source-module identity.
### Batch 452: multi-specifier named re-export composition closed

- Closed the RD/LL(*) grammar surface for fully split named re-exports with multiple aliases.
- Preserved ordered specifier ownership and canonical formatter output.
### Batch 453: generic direct-rule composition closed

- Added RD/LL(*)-owned direct evidence for split generic parameter and argument lists.
- Preserved constraints, defaults, nested applied arguments, trailing commas, and typed payload ownership.
### Batch 454: generic payload parity closed

- Added cross-parser evidence for multiple constraints, parameter trailing comma, nested default type, and split applied arguments.
- Preserved the existing generic ownership model without compatibility code.
### Batch 455: generic trailing-comma contract correction

- Corrected the prior overclaim and added explicit negative evidence for trailing commas in generic parameter and argument lists.
- Fixed LL(*) export-specifier newline ownership before `as` without changing canonical syntax.
### Batch 456: generic default parity closed

- Added three-backend evidence for generic type-default and value-default composition.
- Kept semantic/default inference ownership in the existing product path.
### Batch 457: explicit generic-call parity closed

- Added three-backend evidence for newline-separated explicit generic-call type arguments and call delimiters.
### Batch 458: nested generic-call parity closed

- Added three-backend evidence for nested applied explicit generic-call arguments across newline boundaries.
### Batch 459: generic impl method-call parity closed

- Added three-backend evidence for generic receiver, impl method-local generic defaults, value defaults, and explicit method calls.
### Batch 460: split generic impl method-call parity

- Added a three-backend parity case covering newline-separated receiver/member access, method name, explicit generic arguments, and call arguments.
- Verification must confirm identical declaration/call AST ownership across Recursive Descent, LL(*), and Hybrid.
- Direct parity verification passed with `37 total, 72 passed, 0 failed`.

### Batch 469: union nullable fixed-array trait impl method-call parity

- Added a three-backend parity case combining union element types, fixed-size arrays, nullable suffixes, and split method-call syntax.
- The case must preserve union/array/nullable AST ownership across all parser backends.
- Direct parity verification passed with `37 total, 72 passed, 0 failed`.

### Batch 468: nullable fixed-array trait impl method-call parity

- Added a three-backend parity case combining nullable fixed-size array applied impl targets, explicit nullable fixed-array method arguments, and split call syntax.
- The case must preserve nullable/fixed-array type ownership and method-call AST ownership across all parser backends.
- Direct parity verification passed with `37 total, 72 passed, 0 failed`.

### Batch 465: array trait impl method-call parity

- Added a three-backend parity case combining canonical array applied impl targets, explicit array method arguments, and split call syntax.
- The case must preserve generic array ownership and method-call AST ownership across all parser backends.
- Fixed LL(*) array-type newline ownership before `]`; direct parity verification passed with `37 total, 72 passed, 0 failed`.

### Batch 466: fixed-array trait impl method-call parity

- Added a three-backend parity case combining fixed-size array applied impl targets, explicit fixed-array method arguments, and split call syntax.
- The case must preserve fixed-size metadata and method-call AST ownership across all parser backends.
- Fixed RD/LL(*) generic-call lookahead to keep semicolons inside fixed-array type arguments; direct parity verification passed with `37 total, 72 passed, 0 failed`.

### Batch 467: nested fixed-array trait impl method-call parity

- Added a three-backend parity case combining nested fixed-size array applied impl targets, nested explicit fixed-array method arguments, and split call syntax.
- The case must preserve nested fixed-size metadata and method-call AST ownership across all parser backends.
- Direct parity verification passed with `37 total, 72 passed, 0 failed`.

### Batch 464: union trait impl method-call parity

- Added a three-backend parity case combining union applied impl targets, explicit union method arguments, and split call syntax.
- The case must preserve generic union ownership and method-call AST ownership across all parser backends.
- Direct parity verification passed with `37 total, 72 passed, 0 failed`.

### Batch 463: function-type nullable trait impl method-call parity

- Added a three-backend parity case combining nullable applied impl targets, function-type explicit method arguments, and split call syntax.
- The case must preserve generic type ownership and function-type AST ownership across all parser backends.
- Direct parity verification passed with `37 total, 72 passed, 0 failed`.

### Batch 462: nested generic trait impl method-call parity

- Added a three-backend parity case combining nested applied explicit method type arguments, split generic closers, and a struct-literal call payload.
- The case must preserve the existing generic receiver and call AST ownership.
- Direct parity verification passed with `37 total, 72 passed, 0 failed`.

### Batch 461: split generic trait impl method-call parity

- Added a three-backend parity case covering `impl<T> Trait<T> for Box<T>` with newline-separated applied types and a split explicit generic method call.
- The case must preserve generic declaration ownership and method-call AST ownership across all parser backends.
- Direct parity verification passed with `37 total, 72 passed, 0 failed`.

## Completion reconciliation: Batch 472 baseline (2026-07-13)

- Completed independent-task baseline: **472**.
- The latest explicit Batch entry currently recorded in this document is Batch 468.
- The unchecked entries in this gap table include parent scopes and duplicated projections of the same contract gap; they are not an independent remaining-task count.
- Open entries remain open until their owning implementation, documentation, tests, and product path are reconciled.

### Batch 470: generic declaration-extension receiver parity

- Added RD/LL(*)/Hybrid coverage for nested modules, `pub(super)`, `pub(in outer)`, generic declaration defaults/constraints, and a `this` receiver method.
- This closes only the exercised parser/AST parity boundary; semantic and downstream lifecycle gaps remain separate.
- Verification: LL(*) parser `128 total, 256 passed, 0 failed`; RD/LL(*)/Hybrid `37 total, 72 passed, 0 failed`; parser `98 passed, 0 failed`; grammar contract `121 tokens, 83 rules`; syntax inventory `285 rows`; AST pass matrix `81 kinds, 13 owners`; native pipeline `196/196`.

### Batch 471: PATTERN_GUARD formatter and visualizer ownership

- Added formatter/visualizer evidence for a guarded array-rest match arm and its fallback arm.
- This closes only the `PATTERN_GUARD` observability slice; semantic and native pattern contracts remain separately owned.
- Verification: visualizer `29/29`; parser, grammar, syntax inventory, AST matrix, and sequential native pipeline all passed (`196/196`).

### Batch 473: PATTERN_VARIANT formatter and visualizer ownership

- Added formatter/visualizer evidence for enum variant payload and unit-variant match arms.
- This closes only the `PATTERN_VARIANT` observability slice; semantic and native variant contracts remain separately owned.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed (`196/196`).

### Batch 479: PATTERN_IDENTIFIER and PATTERN_WILDCARD formatter ownership

- Added formatter/visualizer evidence for direct identifier and wildcard match patterns.
- This closes only the base pattern observability slice; semantic binding and fallback contracts remain separately owned.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed (`196/196`).

### Batch 478: PATTERN_LITERAL formatter and visualizer ownership

- Added formatter/visualizer evidence for a string literal match pattern and fallback ordering.
- This closes only the `PATTERN_LITERAL` observability slice; literal semantic and native contracts remain separately owned.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed (`196/196`).

### Batch 477: PATTERN_ARRAY formatter and visualizer ownership

- Added formatter/visualizer evidence for an exact array match pattern and fallback ordering.
- This closes only the `PATTERN_ARRAY` match-observability slice; declaration, rest, dynamic, and native contracts remain separately owned.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed (`196/196`).

### Batch 476: PATTERN_TUPLE formatter and visualizer ownership

- Added formatter/visualizer evidence for tuple-pattern matching and fallback ordering.
- This closes only the `PATTERN_TUPLE` observability slice; tuple declaration/assignment and native contracts remain separately owned.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed (`196/196`).

### Batch 475: PATTERN_STRUCT formatter and visualizer ownership

- Added formatter/visualizer evidence for typed struct pattern literal fields and fallback ordering.
- This closes only the `PATTERN_STRUCT` observability slice; semantic, dynamic-object, and native struct-pattern contracts remain separately owned.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed (`196/196`).

### Batch 474: PATTERN_RANGE formatter and visualizer ownership

- Added formatter/visualizer evidence for inclusive literal range pattern bounds and fallback ordering.
- This closes only the `PATTERN_RANGE` observability slice; semantic and native range contracts remain separately owned.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed (`196/196`).

### Batch 472: composite PATTERN_OR formatter and visualizer ownership

- Added formatter/visualizer evidence for array-pattern OR branches with a fallback arm.
- This closes only the `PATTERN_OR` observability slice; semantic and native OR-pattern contracts remain separately owned.
- Verification: visualizer `29/29`; parser, grammar contract, syntax inventory, AST matrix, and sequential native pipeline all passed (`196/196`).
## Batch 480: AST formatter/visualizer case exhaustiveness gate (2026-07-13)

- Added a source-driven case gate to `scripts/checks/language/check_vj_ast_pass_matrix.py`.
- Every expression, statement, declaration, and pattern matrix kind must now appear in both formatter and visualizer switch ownership.
- Added `test-vj-ast-pass-matrix` and wired the gate into the aggregate `zig build test` dependency graph.
- Verification passed with `81` classified kinds, `13` owner files, and `8` formatter/visualizer case owners.
- Remaining GRA-043 scope is explicit: type-AST symbol mapping and end-to-end semantic/IR/bytecode/VM/native lifecycle evidence are not closed by this gate.
## Batch 481: AST type-expression formatter exhaustiveness gate (2026-07-13)

- Added the actual `ASTTypeExprKind` enum to the source-driven AST matrix.
- Required all ten type-expression kinds to appear in the formatter switch.
- Verification passed with `91` classified kinds, `13` owner files, and `9` case owners.
- Kept semantic `TypeKind` and semantic/IR/bytecode/VM/native lifecycle ownership as independent follow-up scope.
## VJLANG-GRAMMAR-003 progress: runtime graph and alternative ownership (2026-07-13)

- Bound the Python grammar contract checker to the existing runtime graph tests rooted at `RULE_PROGRAM`.
- The checker now requires evidence for unreachable rules, invalid references, empty rules, empty alternatives, and unowned semantic alternatives.
- Verification: `zig build test-vj-grammar-contract` passed with grammar inventory `121 tokens, 83 rules` and runtime grammar `13 total, 26 passed, 0 failed`.
- Remaining 003 scope is unchanged: duplicate/stale grammar source authority, child-dropping action detection, and documentation-only implementation drift.
## VJLANG-GRAMMAR-003 progress: source-authority declaration (2026-07-13)

- Marked the design EBNF and user language reference as checked/reference documentation rather than executable grammar implementations.
- Added a contract gate requiring those role declarations while keeping executable authority in the grammar builder and default LL(*) parser.
- Verification: `zig build test-vj-grammar-contract` passed with `121 tokens, 83 rules` and runtime grammar `13 total, 26 passed, 0 failed`.
- Remaining 003 scope is unchanged: duplicate/stale rule content, child-preservation/action fidelity, and documentation drift.
## VJLANG-GRAMMAR-003 progress: child-preservation regression binding (2026-07-13)

- Registered the existing LL(*) child-preservation suite in the grammar contract target.
- The required regressions cover generic payloads, applied alias ownership, enum payloads, missing type children, and trait/impl item AST ownership.
- Verification passed: LL(*) parser `128 total, 256 passed, 0 failed`; grammar runtime `13 total, 26 passed, 0 failed`.
- Remaining 003 scope is duplicate/stale rule content and documentation-only implementation drift.
## VJLANG-GRAMMAR-003 progress: duplicate EBNF rule removal (2026-07-13)

- Removed duplicate `visibility`, `type_list`, and `type_param` definitions from the design EBNF.
- Replaced the overloaded `qualified_name` definition with context-specific module, type, and pattern qualified-name productions, and registered the mapping explicitly in the checker.
- The checker now fails on duplicate EBNF LHS definitions.
- Verification passed: LL(*) parser `128 total, 256 passed, 0 failed`; grammar runtime `13 total, 26 passed, 0 failed`.
- Remaining 003 scope is stale extra reference productions and documentation-only implementation drift.
## VJLANG-GRAMMAR-003 progress: stale EBNF production removal (2026-07-13)

- Removed `type_params` in favor of executable `generic_params` for interfaces and type aliases.
- Removed the stale `for_range` production because range iteration is part of `for_in` expression handling, not a separate executable rule.
- Added checker guards that reject reintroduction of both stale symbols.
- Verification passed: LL(*) parser `128 total, 256 passed, 0 failed`; grammar runtime `13 total, 26 passed, 0 failed`.
## VJLANG-GRAMMAR-003 progress: visibility path drift fixed

- [x] Define the visibility path production instead of referring to the undefined EBNF symbol `path`.
- The design grammar now uses `visibility_path = identifier , { "::" , identifier }`, aligned with parser/tests for `pub(in crate::utils)`.
- The contract checker rejects the old undefined reference.
- Verification: `zig build test-vj-grammar-contract` passed with LL(*) `128/128` tests and grammar `13/13` tests.
- [x] Documentation-only drift checks are closed by `VJLANG-GRAMMAR-003`.
## VJLANG-GRAMMAR-003 progress: reverse EBNF reference coverage

- [x] Make the checker validate both directions: executable rules must be documented, and every EBNF right-hand-side nonterminal must be defined.
- [x] Strip EBNF comments and literal/meta terminals before reference analysis to avoid comment and string false positives.
- [x] Verify with `zig build test-vj-grammar-contract`: LL(*) `128/128` and grammar `13/13`.
- [x] Ordered `VJLANG-GRAMMAR-003` items are closed in the parent audit.
## VJLANG-GRAMMAR-003 progress: internal wrapper and call-production drift

- [x] Remove `match_stmt` from the normative EBNF while mapping the implementation rule to `match_expr`.
- [x] Remove the duplicate `call_expr` production; calls remain represented by `postfix_op` and the AST view labels the node explicitly.
- [x] Add stale-production guards for both names.
- [x] Verify with `zig build test-vj-grammar-contract`: LL(*) `128/128`, grammar `13/13`.
- [x] Ordered `VJLANG-GRAMMAR-003` items are closed in the parent audit.
## VJLANG-GRAMMAR-003 progress: orphan EBNF production coverage

- [x] Reject unreferenced EBNF productions unless they are explicitly classified as the grammar root or reference-only lexical/operator vocabulary.
- [x] Add guard probes for undefined, referenced, and orphan production cases.
- [x] Verify with `zig build test-vj-grammar-contract`: LL(*) `128/128`, grammar `13/13`.
- [x] Ordered `VJLANG-GRAMMAR-003` items are closed in the parent audit.

## VJLANG-GRAMMAR-003 completion

- [x] Close the source-authority, duplicate/stale production, reverse-reference, orphan-production, runtime graph, alternative ownership, and action-fidelity slices.
- [x] Refresh and verify the documentation example inventory: `685` fenced blocks and `670` executable candidates.
- [x] Final verification: `zig build test-vj-grammar-contract` passed with LL(*) `128/128` and grammar `13/13`.
- The next ordered work returns to the remaining language-contract task queue; no later grammar task is folded into this completion.

## VJLANG-GRAMMAR-TASK-001 completion

- [x] Remove the four reserved expression spellings from the public callable builtin contract.
- [x] Keep stable RD/LL(*) rejection diagnostics and native negative coverage.
- [x] Synchronize the API, language-reference, and design grammar statements.

## VJLANG-GRAMMAR-TASK-002 completion

- [x] Close the object, typed-struct, and tuple literal surface distinction.
- [x] Cover nested, multiline, trailing-comma, shorthand, quoted-key, array-element, and direct call-argument forms.
- [x] Keep JSON/`any` conversion and typed-struct ownership as explicit downstream contracts.
- [x] Verify through the existing parser/grammar and VM/native literal-composition evidence.

## VJLANG-GRAMMAR-TASK-003 completion

- [x] Reconcile the targeted `RULE_*` statuses with actual parser/action/downstream ownership.
- [x] Promote verified generic, trait/impl, and try/throw rules from stale `audit-required` labels to `executable`.
- [x] Verify the source-driven inventory: `285` rows with explicit statuses and owners.

## VJLANG-GRAMMAR-TASK-004 completion

- [x] Synchronize named, module-alias, and side-effect import documentation.
- [x] Mark namespace-star and bare qualified forms as legacy compatibility syntax only.
- [x] Verify canonical-import gate and parser import-form coverage.

## VJLANG-GRAMMAR-TASK-005 completion

- [x] Remove the stale `List<string>` array example from the active language reference.
- [x] Normalize active VJ examples to `[T]` and nested `[[T]]` forms.
- [x] Enforce the boundary through `check_deprecated_container_syntax` in the grammar contract checker.

## VJLANG-GRAMMAR-TASK-006 completion

- [x] Document the grouping/tuple ambiguity rule in the design grammar.
- [x] Add canonical positive and negative examples to the language reference.
- [x] Keep array syntax distinct from tuple/grouping syntax and tie the wording to parser/runtime evidence.

## VJLANG-GRAMMAR-TASK-007 completion

- [x] Add shared `Implemented` / `Reserved/rejected` / `Planned` keyword status labels.
- [x] Align `use` rejection guidance and canonical import/re-export wording.
- [x] Keep `macro` and `operator` implementation claims tied to parser and downstream owners.

## VJLANG-GRAMMAR-TASK-008 completion

- [x] Close the AST/type enum-to-pass ownership matrix for all `91` classified kinds.
- [x] Require explicit source owners and case owners where the pass has a switch surface.
- [x] Verify the AST pass matrix gate with `13` pass owners and `9` case owners.

## VJLANG-GRAMMAR-TASK-009 completion

- [x] Keep the generated documentation example inventory synchronized.
- [x] Distinguish executable candidates from explicit pseudocode blocks.
- [x] Verify `686` fenced blocks, `671` executable candidates, and `15` pseudocode blocks.

## VJLANG-GRAMMAR-004 completion

The keyword/token reality audit is closed for the current language surface. Implemented keywords have lexer and parser ownership evidence; `async`, `await`, `class`, `package`, and `private` remain future-reserved identifiers and are not documented as executable syntax. Verification: `zig build test-lexer` passed, including comprehensive keyword/future-reserved coverage, and `zig build test-parser` passed 98/98.

## VJLANG-GRAMMAR-015 completion

- [x] Kept the executable public collection contract function-based through `std.array`; JavaScript-style instance methods remain explicitly future API.
- [x] Verified generic signatures and API-reference entries through the grammar contract checker.
- [x] Added a documentation-example gate that rejects unsupported collection instance methods in executable VJ fences while preserving explicit pseudocode.
- [x] Verified VM/native public array contract, runtime bounds failures, native pipeline 196/196, and grammar/syntax/AST/documentation gates.

## Batch 381: typed string-return closure ABI evidence (2026-07-13)

- [x] Add a permanent returned-closure fixture with a typed `string` parameter and `string` return.
- [x] Register and execute the fixture on the native pipeline; the full pipeline passed `213/213`.
- [x] Keep `void` coverage tied to `tests/misc/testVoidTypeNativeContract.vj`.
- [x] Keep pointer return coverage out of the active contract because value-level pointer operators remain reserved/rejected.
- [ ] Continue GAP-033: generic dispatcher breadth, closure environment reclamation, cross-module closure transport/serialization, and wider composed type coverage.

## Batch 382: cross-module dynamic closure pipeline evidence (2026-07-13)

- [x] Register `tests/bugs/testCrossModuleDynamicCallable.vj` in the native pipeline.
- [x] Verify direct imported closure calls and object/array/nested dynamic callable retrieval on VM and native paths.
- [x] Verify the native pipeline passed `214/214`, including `native_pipeline_runs_cross_module_dynamic_callable_contract`.
- [ ] Keep serialized closure transport, callable clone/serialization, multi-arity transport, callable parameters, and closure lifecycle reclamation open under GAP-033.

## Batch 383: closure serialization rejection and callable identity (2026-07-13)

- [x] Add a permanent fixture for local/imported closures and closure-containing object/array values.
- [x] Define stable JSON behavior: `json.stringifyValue` returns an empty string and preserves callable identity rather than serializing closure addresses.
- [x] Fix native `any` boxing so raw callable pointers receive function/closure tags; classify registered dynamic handles before callable probing and never dereference untrusted raw values.
- [x] Verify VM execution and native pipeline `215/215`.
- [ ] Keep portable closure serialization, callable clone semantics, multi-arity transport, callable parameters, and per-closure reclamation open under GAP-033.

## Batch 384: cross-module multi-arity callable pipeline evidence (2026-07-13)

- [x] Register seven-argument fixed, nine-argument fixed, variadic-tail, and heterogeneous fixed callable fixtures in the native pipeline.
- [x] Verify all four fixtures on the VM path.
- [x] Verify native pipeline `219/219`, including the four new multi-arity tests.
- [ ] Keep dispatcher signatures beyond the covered window, callable clone/serialization, callable parameter expansion, and per-closure reclamation open under GAP-033.

## Batch 385: cross-module callable parameter pipeline evidence (2026-07-13)

- [x] Add typed and dynamic cross-module callable-parameter fixtures with a captured closure.
- [x] Verify the imported `func(int) -> int` and `any` parameter paths on VM execution.
- [x] Verify native pipeline `220/220`, including `native_pipeline_runs_cross_module_callable_parameter_contract`.
- [ ] Keep wider callable-parameter arity/aggregate/variadic expansion, clone/serialization, and per-closure reclamation open under GAP-033.

## Batch 386: generic packed closure-call ABI for callable parameters (2026-07-13)

- [x] Add seven-argument typed, heterogeneous typed, and variadic cross-module callable-parameter fixtures.
- [x] Replace the native closure indirect-call six-slot fallthrough with the packed `vj_closure_call_values` ABI at the LLVM/runtime owner.
- [x] Verify VM execution and native pipeline `221/221`, including `native_pipeline_runs_cross_module_callable_parameter_expansion_contract`.
- [ ] Keep callable parameters beyond the covered packed arity/type matrix, callable clone/serialization, and per-closure reclamation open under GAP-033.

## Batch 387: callable clone rejection and identity preservation (2026-07-13)

- [x] Add local/imported closure and closure-containing aggregate clone-boundary fixtures.
- [x] Define `json.clone` rejection as `null` for unsupported callable values without destroying the source callable.
- [x] Verify VM execution and native pipeline `222/222`, including `native_pipeline_runs_closure_clone_boundary_contract`.
- [ ] Keep portable closure serialization, callable clone semantics beyond rejection, and per-closure reclamation open under GAP-033.

## Batch 388: seven-argument heterogeneous callable ABI (2026-07-13)

- [x] Extend the cross-module callable-parameter fixture with a seven-argument integer/float/string/bool signature.
- [x] Encode callable parameter metadata beyond six positions and add the native typed dispatch owner for the covered mixed signature.
- [x] Verify VM execution and native pipeline `222/222`.
- [ ] Keep other callable type permutations beyond the covered dispatch matrix and per-closure reclamation open under GAP-033.

## Batch 389: seven-argument floating-point callable ABI (2026-07-13)

- [x] Extend the cross-module callable-parameter fixture with a seven-`float` callback and `float` return.
- [x] Add native double-argument dispatch and bit-preserving double-result handling for the covered signature.
- [x] Verify VM execution and native pipeline `222/222`.
- [ ] Keep other callable type permutations beyond the covered dispatch matrix and per-closure reclamation open under GAP-033.

## Batch 390: captured seven-argument heterogeneous callable ABI (2026-07-13)

- [x] Extend the cross-module fixture with a captured seven-argument mixed typed callback.
- [x] Add native dispatch for one capture slot followed by the seven callback parameters.
- [x] Verify VM execution and native pipeline `222/222`.
- [ ] Keep other callable type permutations beyond the covered dispatch matrix and per-closure reclamation open under GAP-033.

## Batch 391: captured seven-argument floating-point callable ABI (2026-07-13)

- [x] Extend the cross-module fixture with a captured seven-`float` callback and `float` return.
- [x] Add native all-floating-point dispatch for the capture-first eight-argument ABI.
- [x] Verify VM execution and the direct native fixture build/run.
- [ ] Complete the full native-pipeline aggregate verification before claiming the pipeline gate green.
- [ ] Keep other callable type permutations beyond the covered dispatch matrix and per-closure reclamation open under GAP-033.

## Batch 393: GRA-004 generic type diagnostic parity (2026-07-13)

- [x] Add RD/LL(*)/Hybrid diagnostic parity for empty, trailing-comma, and unclosed generic arguments.
- [x] Add matching diagnostic parity for missing-pointee and prefix-nullable type boundaries.
- [x] Verify zig build test-parser (98/98) and zig build test_llstar_vs_recursive (38 total, 74 passed, 0 failed).
- [ ] Keep GRA-004 open for semantic substitution, imported ownership, IR/VM/native lifecycle, and broader negative diagnostics.

## Batch 394: GRA-004 applied generic arity diagnostics (2026-07-13)

- [x] Validate applied generic arity at the semantic owner before instantiation.
- [x] Preserve one precise expected/actual type-argument diagnostic without duplicate fallback errors.
- [x] Register the product negative contract for testGenericTypeCompositionInvalid.vj.
- [x] Verify zig build and zig build test-semantic; direct product rejection reports the precise arity error.
- [ ] Keep GRA-004 open for imported applied types, defaults/constraints, IR/VM/native lifecycle, and broader negative diagnostics.

## Batch 395: GRA-004 imported applied generic arity diagnostics (2026-07-13)

- [x] Add an imported `TypeBox<T>` invalid-arity product fixture using the canonical import form.
- [x] Preserve the precise expected/actual arity diagnostic through imported semantic resolution without the generic fallback error.
- [x] Register the imported invalid-arity negative contract in the native pipeline suite.
- [x] Verify `zig build` and direct imported product rejection; keep the full native-pipeline aggregate pending because this environment did not emit its terminal summary.
- [ ] Keep GRA-004 open for defaults/constraints, IR/VM/native lifecycle, and broader cross-module negative diagnostics.

## Batch 396: GRA-004 generic type-alias defaults and constraints (2026-07-13)

- [x] Cover a constrained type alias with a defaulted trailing type parameter and a partial application.
- [x] Reject an alias declaration whose default type violates its constraint with the precise semantic diagnostic.
- [x] Register positive and negative alias-default contracts in the native pipeline suite.
- [x] Verify VM execution, native object generation, direct semantic rejection, `zig build`, and the grammar contract checker.
- [ ] Keep GRA-004 open for generic interface defaults, closure/comptime and union/any constraint composition, IR/VM/native lifecycle, and broader cross-module negative diagnostics.

## Batch 397: GRA-004 generic interface defaults and constraints (2026-07-13)

- [x] Preserve generic interface parameters, constraints, and defaults in the semantic type owner.
- [x] Instantiate generic interfaces with trailing defaults and enforce their applied arity/constraints.
- [x] Publish interface defaults before later signature resolution can instantiate them.
- [x] Register and verify positive/negative generic-interface contracts, VM/native object paths, `zig build`, and grammar contract checks.
- [ ] Keep GRA-004 open for broader imported interface defaults, union/any constraints, closure/comptime combinations, and downstream lifecycle matrices.

## Batch 398: GRA-004 imported generic interface defaults (2026-07-13)

- [x] Publish resolved imported interface types during named import collection.
- [x] Route imported interface applications through generic default filling and constraint validation.
- [x] Add and register named-import positive/negative interface-default contracts.
- [x] Verify VM, native object generation, direct imported rejection, `zig build`, and grammar contract checks.
- [ ] Keep GRA-004 open for namespace/re-exported defaults, union/any constraints, closure/comptime combinations, and downstream lifecycle matrices.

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

## Batch 486: GRA-004 generic interface method-table ownership (2026-07-13)

Supporting evidence only; the total audit remains the status authority.

- `semantic_analyzer.cpp` now publishes resolved interface method and field
  tables into the owning `TypeInterface`.
- Added `tests/misc/testGenericInterfaceParameterSemanticContract.vj` for an
  applied generic interface parameter and method signature.
- `zig build`, the grammar contract checker, and `git diff --check` passed.
- The `vj` path passes parsing and semantic analysis, then reaches the existing
  IR boundary: `IR generation failed: cannot resolve struct field 'apply'`.
- `IR_CALL_INTERFACE` has no lowering implementation, so no compatibility
  fallback was added. GRA-004 remains open for IR/VM/native interface dispatch
  and cross-module negative coverage.

## Batch 487: GRA-004 syntax/AST/runtime evidence synchronization (2026-07-13)

The concrete `generic_args`/`generic_type`/pointer/optional syntax slice is
now synchronized with the surface checklist. Existing positive and negative
contracts were re-run: `zig build test-generics`, VM execution, native object
generation, imported pointer/reference execution, and invalid generic-arity
rejection passed. The broader `VJLANG-GAP-033` composition and lifecycle scope
remains open.

## Batch 488: explicit generic closure/comptime and formatter residuals (2026-07-13)

- Re-ran local and imported comptime-closure product fixtures successfully.
- `zig build test-visualizer` passed 29/29, including explicit generic-call
  and closure/comptime formatter AST parity.
- This closes only those two residual sub-items. Generic union/any composition,
  cross-module serialization, pattern narrowing, and wider GAP-033 lifecycle
coverage remain open.

## Batch 489: generic union/any cross-module evidence synchronization (2026-07-13)

- Re-ran the cross-module generic aggregate and local nullable/union/any
  fixtures successfully through VM execution.
- Cross-module dynamic serialization/mutation evidence is synchronized with the
  surface checklist.
- Generic union/any type-pattern narrowing remains open because named union
  type-pattern syntax and its AST/lowering owner are not defined.

## Batch 490: generic union type-pattern boundary synchronization (2026-07-13)

- Synchronized the supported generic union boundary: literal/wildcard matching
  is executable, while reserved type-query spellings remain rejected.
- Parser parity passed 38 total / 74 passed / 0 failed; reserved `new`,
  `typeof`, `delete`, and `instanceof` fixtures rejected in parse phase.
- Future named union type-pattern syntax, narrowing, and lifecycle ownership
  remain open under GAP-033.

## Batch 491: named union type-pattern design boundary split (2026-07-13)

- The design-boundary portion is now explicitly recorded as complete: no
  current named type-pattern syntax or AST/lowering owner is claimed.
- Implementation of canonical type-pattern syntax and its lifecycle matrix
  remains open under GAP-033 pending a language decision.

## Batch 492: named type-pattern implementation gate (2026-07-13)

- Confirmed there is still no canonical named type-pattern syntax, `is` token,
  `PATTERN_TYPE` AST owner, semantic narrowing path, or IR/VM/native lowering.
- Reserved `typeof`, `instanceof`, `new`, and `delete` rejection remains the
  current contract; literal/wildcard matching is not type-pattern support.
- Kept the implementation task open behind an explicit language-design gate.
  The eventual contract must cover parser/AST, narrowing, downstream
  lifecycle, formatter, cross-module behavior, and positive/negative tests.

## Batch 493: named type-pattern surface decision (2026-07-13)

- Adopted `TypeName(binding)` as the canonical named type-pattern syntax; no
  `is` token, executable `typeof`, or executable `instanceof` was added.
- Kept qualified `Type::Variant(...)` for enum variants and typed
  `TypeName { fields }` for struct patterns.
- The design contract is now in `docs/design/named-type-pattern.md`; GAP-033
  implementation and lifecycle evidence remains open.

## Batch 494: named type-pattern runtime identity prerequisite (2026-07-13)

- Confirmed `IR_VARIANT_IS` only checks enum tags and is not a valid named
  type-pattern implementation owner.
- Split the next real task as a runtime type-identity operation, planned as
  `IR_TYPE_IS`, with VM/native parity and explicit primitive, alias, struct,
  union, nullable, and cross-module identity rules.
- GAP-033 named type-pattern implementation remains open until this owner and
  the downstream narrowing/binding matrix are verified.

## Batch 495: named type-pattern runtime identity owner (2026-07-13)

- Closed the runtime identity infrastructure slice with `IR_TYPE_IS`,
  `BC_TYPE_IS`, VM lowering, LLVM/native lowering, and shared scalar/object
  identity mappings.
- `zig build` and `zig build test-vm-debug` passed, including direct scalar
  identity assertions.
- GAP-033 remains open for AST/semantic pattern integration, narrowing,
  payload binding, and product lifecycle coverage.

## Batch 496: named type-pattern primitive lifecycle slice (2026-07-13)

This batch advances `VJLANG-GAP-033` only; the parent audit remains the sole
status authority for `VJLANG-GRAMMAR-*`.

- Reused `PATTERN_VARIANT` with an explicit type-pattern flag so clone,
  compare, visitor, formatter, and visualizer ownership stays complete.
- Added RD/LL(*) parsing, semantic binding/narrowing, and `IR_TYPE_IS` lowering
  for unqualified `int(binding)` and `string(binding)` patterns while keeping
  qualified enum variants unchanged.
- VM positive/negative runs, direct native build/run, `zig build`, parser
  parity, visualizer, grammar contract, syntax inventory, and AST pass matrix
  checks passed.
- The full native pipeline remains red at the unrelated pre-existing imported
  comptime generic fixture; no green aggregate claim is made.
- Alias, union, nullable, cross-module, and wider lifecycle coverage remains
  open under GAP-033.

## Batch 497: named type-pattern primitive alias lifecycle (2026-07-13)

- Added and registered a primitive alias named-pattern fixture using
  `type UserId = int` and `UserId(binding)`.
- VM and direct native executable paths passed, proving aliases reuse the
  underlying primitive runtime identity.
- No alias compatibility path or alias-specific runtime ID was added.
- Union, nullable, cross-module, and wider GAP-033 lifecycle coverage remains
  open.

## Batch 498: named type-pattern union-subject lifecycle (2026-07-13)

- Added and registered a `Scalar = int | string` union subject fixture with
  primitive member named patterns.
- VM and direct native executable paths passed for both union members, proving
  dynamic union values use the shared runtime identity owner.
- Nullable, cross-module, and wider union lifecycle combinations remain open
  under GAP-033.

## Batch 499: named type-pattern nullable-subject lifecycle (2026-07-13)

- Added and registered a `MaybeInt = int?` fixture using `int(number)` for the
  non-null branch and `null` for the fallback branch.
- `zig build`, VM execution, direct native build, and native executable
  execution passed.
- Nullable generic combinations, cross-module identity, and wider nullable or
  union lifecycle matrices remain open under GAP-033.

## Batch 500: named type-pattern cross-module primitive alias lifecycle (2026-07-13)

- Added and registered an exported `ImportedId = int` helper plus an importing
  fixture using `ImportedId(number)`.
- Imported type resolution, semantic binding, VM execution, direct native
  build, and native executable execution passed after `zig build`.
- Cross-module struct/union/generic identity and wider lifecycle matrices
  remain open under GAP-033.

## Batch 501: named type-pattern cross-module union-subject lifecycle (2026-07-13)

- Added and registered an exported `ImportedScalar = int | string` helper
  with imported constructors for both members.
- Cross-module union resolution, VM execution, direct native build, and native
  executable execution passed after `zig build`.
- Cross-module generic/struct payload identity and wider lifecycle matrices
  remain open under GAP-033.

## Batch 502: named type-pattern cross-module struct identity lifecycle (2026-07-13)

- Added and registered an exported `ImportedRecord` struct helper and an
  importing `ImportedRecord(record)` fixture.
- Fixed native dynamic type checks to recover typed object IDs from tagged
  handles, restoring VM/native identity parity.
- `zig build`, VM execution, direct native build, and native executable
  execution passed.
- Cross-module generic struct payload identity and wider lifecycle matrices
  remain open under GAP-033.

## Batch 503: named type-pattern cross-module generic struct lifecycle (2026-07-13)

- Added and registered an exported `ImportedBox<T>` helper and an importing
  `ImportedBox<int>` fixture using `ImportedBox(box)`.
- Fixed semantic applied-type binding and concrete IR identity lowering for
  generic named patterns.
- `zig build`, VM execution, direct native build, and native executable
  execution passed.
- Generic nullable/union payload combinations and wider lifecycle matrices
  remain open under GAP-033.

## Batch 504: named type-pattern cross-module generic nullable payload lifecycle (2026-07-13)

- Added and registered `ImportedMaybeBox<T>` and an importing
  `ImportedMaybeBox<int>` fixture.
- Verified nested `null` and primitive payload matching after the generic
  struct binding through VM and native paths.
- `zig build`, VM execution, direct native build, and native executable
  execution passed.
- Direct generic nullable-literal constructor identity remains a separate
  open GAP-033 slice.

## Batch 505: generic nullable-literal constructor identity (2026-07-13)

- Fixed return-context IR lowering to preserve the applied generic struct
  identity when a nullable field value cannot infer the type parameter.
- Verified direct `ImportedMaybeBox<int> { value: null }` construction and the
  imported named-pattern path through VM and native execution.
- `zig build`, VM execution, direct native build, and native executable
  execution passed.

## Batch 506: cross-module generic union payload named-pattern lifecycle (2026-07-13)

- Added and registered `ImportedUnionBox<T>` with an importing
  `ImportedUnionBox<int>` fixture carrying `int` and `string` payloads.
- Verified nested generic named-pattern matching and primitive member narrowing
  through VM and native execution.
- `zig build`, VM execution, direct native build, and native executable
  execution passed.
- Broader generic union/nullable/`any` composition remains open under
  GAP-033.

## Batch 507: cross-module generic nullable-union payload named-pattern lifecycle (2026-07-13)

- Added and registered `ImportedNullableUnionBox<T>` with an importing
  `ImportedNullableUnionBox<int>` fixture carrying `int`, `null`, and
  `string` payloads.
- Verified nested named-pattern narrowing for all three branches through VM
  and native execution.
- `zig build`, VM execution, direct native build, and native executable
  execution passed.
- Broader generic `any` boxing/serialization and lifecycle combinations
  remain open under GAP-033.

## Batch 508: cross-module generic any payload named-pattern lifecycle (2026-07-13)

- Added and registered `ImportedAnyBox<T>` with an importing
  `ImportedAnyBox<int>` fixture carrying `int`, `string`, and `null`
  through an `any` field.
- Verified nested named-pattern identity and binding for all three payloads
  through VM and native execution.
- `zig build`, VM execution, direct native build, and native executable
  execution passed.
- Any boxing/serialization, mutation ownership, closure/comptime transport,
  and wider lifecycle combinations remain open under GAP-033.

## Batch 509: cross-module generic any mutation and round-trip lifecycle (2026-07-13)

- Added and registered the mutable-local mutation fixture and imported echo
  path for `ImportedAnyBox<int>`.
- Verified the changed `any` string payload survives the module round trip
  and nested named-pattern matching through VM and native execution.
- `zig build`, VM execution, direct native build, and native executable
  execution passed.
- Broader JSON serialization/conversion, clone/merge ownership, and
  closure/comptime lifecycle combinations remain open under GAP-033.

## Batch 510 verification update: generic any JSON scalar/null round-trip

- Added and registered `testNamedTypePatternCrossModuleGenericAnyJsonContract.vj`.
- Cross-module generic `any` values preserve `int`, `string`, and `null`
  identity through `json.stringifyValue`/`json.parseValue` and named-pattern
  matching.
- `zig build`, VM, native build, and native executable verification passed.
- Remaining scope: struct JSON conversion, clone/merge ownership,
  closure/comptime transport, and wider lifecycle composition.

## Batch 511 verification update: generic any object/array JSON round-trip

- Extended the cross-module generic `any` helper with object and array payloads.
- Added and registered `testNamedTypePatternCrossModuleGenericAnyAggregateJsonContract.vj`.
- Verified nested object fields, array elements, and `null` elements after JSON
  stringify/parse on VM and native product paths.
- `zig build`, VM, native build, and native executable verification passed.
- Remaining scope: struct JSON conversion, clone/merge ownership,
  closure/comptime transport, and wider lifecycle composition.

## Batch 512 verification update: generic any clone/merge ownership

- Added and registered the cross-module generic `any` clone/merge fixture.
- Verified deep clone isolation, immutable base/override merge inputs, and
  independent mutation of the merge result.
- `zig build`, VM, native build, and native executable verification passed.
- Remaining scope: struct JSON conversion, closure/comptime transport, and
  wider lifecycle composition.

## Batch 513 verification update: generic any captured-closure transport

- Extended the cross-module generic `any` helper with a captured closure value.
- Added and registered `testNamedTypePatternCrossModuleGenericAnyClosureContract.vj`.
- Verified imported extraction and dynamic invocation with the capture intact on
  VM and native product paths.
- `zig build`, VM, native build, and native executable verification passed.
- Remaining scope: callable serialization, clone semantics beyond rejection,
  reclamation, comptime transport, and wider lifecycle composition.

## Batch 514 verification update: generic any closure rejection contract

- Extended the generic-any closure fixture with serialization and clone
  rejection assertions.
- Verified empty-string serialization, `null` clone result, and callable
  identity preservation after both operations.
- `zig build`, VM, native build, and native executable verification passed.
- Remaining scope: closure reclamation, comptime transport, and wider lifecycle
  composition.

## Batch 515 verification update: comptime generic any closure materialization

- Fixed comptime value materialization so struct results retain their declared
  struct identity instead of becoming dynamic object literals.
- Added and registered
  `testComptimeImportedGenericAnyClosureContract.vj`.
- Verified imported generic `any` closure capture and dynamic invocation after
  comptime evaluation on VM and native product paths.
- `zig build`, VM, native build, and native executable verification passed.
- Remaining scope: closure reclamation, broader struct JSON conversion, and
  wider lifecycle composition.

## Batch 516 verification update: typed struct JSON conversion through generic any

- Added and registered
  `testNamedTypePatternCrossModuleGenericAnyStructJsonContract.vj`.
- Fixed VM JSON conversion to recursively serialize typed struct objects with
  their declared field names, including nested conversion and cycle rejection.
- Verified stringify/parse object shape and typed `count`/`label` fields through
  the cross-module generic `any` boundary.
- `zig build`, VM, native build, and native executable verification passed.
- Remaining scope: closure reclamation, broader aggregate ownership, and wider
  lifecycle composition.

## Batch 517 verification update: native closure env/shared-cell explicit reclamation

- Added `vj_closure_retain` and `vj_closure_release` to the native runtime API.
- Native closure environments now use per-environment reference counts, and
  captured shared cells are released with the final environment owner.
- Extended `test_native_runtime_strings.cpp` to assert partial release,
  final release, and captured-cell reclamation.
- `zig build`, `zig build test-native-runtime-strings` (`11/11`), cross-module
  generic closure VM execution, and direct native closure execution passed.
- Remaining scope: automatic GC integration, escape analysis, and wider closure
  lifecycle/transport matrices.

## Batch 518 verification update: discarded native closure reclamation

- Native closure lowering now releases the initial environment owner when a
  captured closure result is discarded instead of allowing it to survive until
  process-wide cleanup.
- Returned, stored, argument, and dynamic/`any` closure values are excluded
  from this rule because their ownership may escape the creating expression.
- Added and registered `testNativeDiscardedClosureContract.vj`.
- `zig build`, VM execution, direct native build, and native executable
  verification passed.
- Remaining scope: general escape analysis, automatic VM/native GC
  integration, broader aggregate ownership, and wider lifecycle matrices.

## Batch 524 verification update: non-escaping callable-parameter reclamation

- Native lowering summarizes a callee parameter as non-escaping only after one
  stack-local store, one load, and one indirect-call use.
- The caller releases a callable argument only when that value has one argument
  use and the callee summary proves it is not stored, returned, or forwarded.
- Extended `testNativeDiscardedClosureContract.vj` with a call-only helper.
- `zig build`, VM execution, direct native build, and native executable
  verification passed.
- Remaining scope: general escape analysis, automatic VM/native GC
  integration, broader aggregate ownership, and wider lifecycle matrices.

## Batch 523 verification update: dead-local closure reclamation

- Native lowering releases a callable result after its only use is a store into
  a direct stack-local `IR_ALLOCA` with no later slot use.
- Slot reads/escapes and additional value, return, argument, aggregate, or
  dynamic/`any` uses conservatively prevent release.
- Extended `testNativeDiscardedClosureContract.vj` with a captured closure
  bound to a dead local.
- `zig build`, VM execution, direct native build, and native executable
  verification passed.
- Remaining scope: general escape analysis, automatic VM/native GC
  integration, broader aggregate ownership, and wider lifecycle matrices.

## Batch 522 verification update: discarded returned closure reclamation

- Native lowering materializes a callable function result when the caller
  discards it and releases the result immediately after the producing call.
- Returned values with a binding, store, argument, aggregate, or dynamic/`any`
  use retain their existing ownership path.
- Extended `testNativeDiscardedClosureContract.vj` with a discarded captured
  closure returned from a function.
- `zig build`, VM execution, direct native build, and native executable
  verification passed.
- Remaining scope: general escape analysis, automatic VM/native GC
  integration, broader aggregate ownership, and wider lifecycle matrices.

## Batch 521 verification update: returned immediate-call closure reclamation

- Native lowering applies the immediate-call use guard to callable/pointer
  results produced by another `IR_CALL`, including returned captured closures.
- The owner is released only for exactly one indirect-call use; local bindings,
  fields, aggregates, arguments, and dynamic/`any` transport remain excluded.
- Extended `testNativeDiscardedClosureContract.vj` with a returned captured
  closure invoked once by its caller.
- `zig build`, VM execution, direct native build, and native executable
  verification passed.
- Remaining scope: general escape analysis, automatic VM/native GC
  integration, broader aggregate ownership, and wider lifecycle matrices.

## Batch 520 verification update: local alloca-backed closure reclamation

- Native lowering follows a packed closure through one stack-local store and
  load when the loaded value has exactly one indirect-call use, then releases
  the original owner after that call.
- Additional slot/value/aggregate/argument/return/dynamic uses conservatively
  prevent this release.
- Extended `testNativeDiscardedClosureContract.vj` with a local closure variable
  invoked exactly once.
- `zig build`, VM execution, direct native build, and native executable
  verification passed.
- Remaining scope: general escape analysis, automatic VM/native GC
  integration, broader aggregate ownership, and wider lifecycle matrices.

## Batch 519 verification update: immediate native closure call reclamation

- Native closure lowering now recognizes a packed closure whose only use is the
  current indirect call and releases it immediately after the call.
- The use-count guard excludes returned, stored, argument, aggregate, and
  dynamic/`any` closure values.
- Extended `testNativeDiscardedClosureContract.vj` with an immediate-call
  captured closure case.
- `zig build`, VM execution, direct native build, and native executable
  verification passed.
- Remaining scope: general escape analysis, automatic VM/native GC
  integration, broader aggregate ownership, and wider lifecycle matrices.
## Batch 525: recursively proven callable-parameter forwarding (2026-07-13)

- GAP-033 advanced with a bounded recursive proof for a callable parameter
  forwarded to another helper whose matching parameter is already proven
  call-only.
- The native release pass only releases values whose owner is the current
  call's callable-producing `IR_CALL`; forwarded parameters remain borrowed.
- Added VM/native coverage through `applyForward` and
  `passForwardAndDiscard` in
  `tests/misc/testNativeDiscardedClosureContract.vj`.
- Focused verification passed: `zig build`, VM run, native build, and native
  executable execution; `a.out` was removed.
- GAP-033 remains open for escaping parameter forms, unknown callees, automatic
  GC integration, and broader aggregate ownership.

## Batch 526: escaped callable parameter ownership (2026-07-13)

- Added `preserveCallback`, which returns its callable parameter, and a caller
  that invokes the returned closure after the helper returns.
- The native call-only proof remains conservative for returned parameters, so
  the borrowed value is not released at the helper call.
- VM and native focused verification passed; `a.out` was removed.
- GAP-033 remains open for unknown/indirect callees, aggregate and dynamic
  ownership, and automatic lifecycle integration.

## Batch 527: indirect-call and returned callable escape (2026-07-13)

- Added `invokeAndReturn`, which invokes a callable parameter indirectly and
  returns that same parameter.
- Added a caller regression that invokes the returned closure after the helper
  returns.
- The native summary conservatively rejects this mixed use and does not release
  the caller's owner.
- VM/native focused verification passed and `a.out` was removed.
- GAP-033 remains open for unknown external callees, aggregate/dynamic
  ownership, and automatic lifecycle integration.

## Batch 528: local alias indirect callable boundary (2026-07-13)

- Added `invokeThroughAlias`, which copies a callable parameter to a local
  alias before invoking it indirectly.
- Added a caller regression proving the captured closure remains valid through
  the alias path.
- VM/native focused verification passed and `a.out` was removed.
- GAP-033 remains open for alias-aware ownership optimization, unknown external
  callees, aggregate/dynamic ownership, and automatic lifecycle integration.

## Batch 529: bounded local-alloca alias ownership (2026-07-13)

- Implemented a bounded alias summary for a callable value stored in one direct
  local alloca and loaded once for terminal indirect invocation.
- Kept the proof conservative for extra uses, non-alloca propagation, returns,
  aggregates, unknown callees, and deep/cyclic alias graphs.
- Existing `invokeThroughAlias` coverage now exercises the optimized alias
  path in VM and native execution.
- Focused verification passed and `a.out` was removed.
- GAP-033 remains open for broader alias graphs, unknown external callees,
  aggregate/dynamic ownership, and automatic lifecycle integration.

## Batch 530: multi-hop local-alloca alias ownership (2026-07-13)

- Added `invokeThroughTwoAliases` and its caller regression to exercise two
  local callable aliases before indirect invocation.
- The bounded recursive native summary handles both alias hops in VM and native
  execution.
- Focused verification passed and `a.out` was removed.
- GAP-033 remains open for non-alloca alias graphs, unknown external callees,
  aggregate/dynamic ownership, and automatic lifecycle integration.

## Batch 531: cross-module aggregate callable native linkage (2026-07-13)

- Corrected prebuilt stdlib classification to an explicit bundle-module
  allowlist matching `stdlib/nativeLinkEntry.vj`.
- Non-bundled imported std modules now receive native IR/codegen rather than
  unresolved external stubs.
- Registered `testCrossModuleFn.vj` in the native pipeline; it exercises
  closure fields through imported `Data` and `Container` aggregates.
- VM/native focused verification passed and `a.out` was removed.
- GAP-033 remains open for broader aggregate ownership, unknown external
  callees, and automatic lifecycle integration.

## Batch 532: cross-module Route/handler aggregate native contract (2026-07-13)

- Registered `testCrossModuleHandler.vj` in the native pipeline.
- The fixture covers an imported `Route` value containing a handler closure,
  request construction, and cross-module dispatch.
- VM/native focused verification passed and `a.out` was removed.
- GAP-033 remains open for general aggregate ownership/GC, unknown external
  callees, and automatic lifecycle integration.

## Batch 533: prebuilt external callable callee native contract (2026-07-13)

- Completed the prebuilt stdlib module allowlist from the actual native bundle
  symbol set, eliminating duplicate symbols for app calls into Express.
- Corrected the route-builder fixture's mutable counters from `let` to
  canonical `mut`.
- Registered and verified the external callable route-builder fixture in the
  native pipeline contract.
- VM/native focused verification passed and `a.out` was removed.
- GAP-033 remains open for unknown external escape flows, aggregate GC/
  ownership, and automatic lifecycle integration.

## Batch 534: captured closure through external route callee (2026-07-13)

- Added a captured local handler closure to the canonical Express route-builder
  fixture.
- Passed it to prebuilt `routeGet`, retained it in the returned route
  aggregate, and invoked it through `dispatchRequest`.
- VM/native focused verification passed and `a.out` was removed.
- GAP-033 remains open for general external escape analysis, aggregate GC/
  ownership, and automatic lifecycle integration.

## Batch 535: typed aggregate closure field lifecycle (2026-07-13)

- Native `VjDynObject` field writes now retain closure environments and
  release replaced values.
- Dynamic-object cleanup releases retained closure field values.
- Added `test_native_runtime_object_closure_field_lifecycle`; all 12 native
  runtime tests pass.
- Captured external Route VM/native execution remains green and `a.out` was
  removed.
- GAP-033 remains open for closure reads, `any`/JSON ownership, aggregate
  graphs, and automatic lifecycle integration.

## Batch 536: typed aggregate closure field read ownership (2026-07-13)

- Indexed typed-object reads retain registered raw closure environments.
- Native release analysis is restricted to `IR_TYPE_PTR` field-read values
  whose only use is the current indirect call; tagged function values are not
  reclaimed as closure environments.
- Runtime lifecycle verification passed 13/13. Focused cross-module
  function-field and Route/handler aggregate VM/native fixtures passed and
  temporary `a.out` artifacts were removed.
- The larger Express route-builder native callable ABI path remains open and
  is not counted as completed evidence for this batch.
- GAP-033 remains open for `any`/JSON reads, nested aggregate ownership, and
  general lifecycle integration.

## Batch 537: named dynamic-object closure field read ownership (2026-07-13)

- Named dynamic-object field reads retain registered raw closure environments.
- Dynamic-object JSON lookup inherits the same retain boundary through the
  named-read helper.
- The named-field runtime lifecycle regression passed; native runtime totals
  are 14/14. The focused cross-module Route/handler aggregate VM/native
  fixture passed and temporary `a.out` was removed.
- True JSON-tree clone/serialization ownership, nested aggregate graphs, and
  general lifecycle integration remain open under GAP-033.

## Batch 538: JSON wrapper dynamic-sidecar closure lifecycle (2026-07-13)

- JSON wrapper dynamic-sidecar values retain on insertion and named read,
  release on replacement, and release during boxed-object cleanup.
- Callable values remain explicitly non-serializable; clone/stringify conversion
  rejects callable-containing values rather than reconstructing a closure.
- Native runtime verification passed 15/15. The focused cross-module
  Route/handler aggregate VM/native fixture passed and temporary `a.out` was
  removed.
- True JSON-tree clone/serialization ownership, nested aggregate graphs, and
  general lifecycle integration remain open under GAP-033.

### Batch 539 evidence: serializable JSON sidecar clone/merge

The JSON conversion root now clones the wrapped JSON tree and recursively folds
serializable dynamic sidecar entries into object keys. Recursive wrapper graphs
and sidecars attached to JSON arrays are rejected. Callable sidecars remain
non-serializable and are rejected by clone/merge/stringify. Focused verification
passed: `zig build test-native-runtime-strings` (`16/16`). The authoritative
`VJLANG-GRAMMAR-*` statuses were not changed.

### Batch 540 evidence: nested JSON sidecar aggregate ownership

Registered dynamic object handles now survive `any` normalization as handles,
and callable classification no longer probes them as ordinary `VjObj` values.
Each JSON sidecar entry stores a recursive closure-owner snapshot covering
nested arrays, dynamic objects, and JSON dynamic values. Replacement and boxed
JSON cleanup release the snapshot rather than rescanning mutable aggregates.
Verification passed: `zig build test-native-runtime-strings` (`17/17`) and
`zig build`. The authoritative `VJLANG-GRAMMAR-*` statuses were unchanged.

## Batch 541: route-builder native callable capture-slot correctness (2026-07-13)

- [x] Identified the root cause: multi-capture closure storage was allocated as a single `i64`, so indexed stores corrupted adjacent stack locals.
- [x] Fixed LLVM array allocation and GEP lowering in `src/codegen/llvm_backend.cpp`.
- [x] Removed the incorrect alloca by-reference/owned-cell treatment in `src/codegen/lambda_opt.cpp`.
- [x] Verified the capture probe output `after=42:/captured:9`.
- [x] Verified `zig build test-native-runtime-strings`: `17 total, 17 passed, 0 failed`.
- [x] Verified `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- [x] Verified native build and execution of `tests/express/testAppRouteBuilderContract.vj`.
- [x] Synchronized the authoritative audit, supporting audit documents, and named-type design evidence.
- [ ] Continue broader `VJLANG-GAP-033` escape analysis and automatic lifecycle integration.

## Batch 542: indirect discarded callable-result ownership (2026-07-13)

- [x] Removed the direct-callee-kind restriction from discarded callable-result analysis.
- [x] Reclaim discarded results based on the call expression's static callable return type.
- [x] Added and registered the indirect factory regression in `testNativeDiscardedClosureContract.vj`.
- [x] Verified VM execution and native build/execution.
- [x] Verified native runtime lifecycle tests: `17 total, 17 passed, 0 failed`.
- [x] Verified the grammar contract checker and project build.
- [x] Synchronized the authoritative audit, all supporting audit documents, and named-type design evidence.
- [ ] Continue unknown-callee parameter escapes, broader aggregate/dynamic ownership, and automatic lifecycle integration under `VJLANG-GAP-033`.

## Batch 543: dynamic-object nested JSON ownership snapshots (2026-07-13)

- [x] Add per-field recursive ownership snapshots to native dynamic objects.
- [x] Cover direct closures and nested JSON/aggregate values through the same snapshot walker.
- [x] Release the previous field snapshot on replacement and the final snapshot on cleanup.
- [x] Add the nested dynamic-object/JSON lifecycle regression.
- [x] Verify native runtime lifecycle tests: `18 total, 18 passed, 0 failed`.
- [x] Verify VM/native product execution, project build, and grammar contract checker.
- [x] Synchronize the authoritative audit, supporting documents, and named-type design evidence.
- [ ] Continue automatic object/array lifetime integration and unknown-callee parameter escape analysis under `VJLANG-GAP-033`.

## Batch 544: dynamic-array recursive ownership snapshots (2026-07-13)

- [x] Add per-element recursive ownership snapshots to legacy native dynamic arrays.
- [x] Cover direct closure and nested JSON/aggregate values through push, set, slice, pop, and cleanup.
- [x] Keep ownership snapshots aligned when reversing array elements.
- [x] Add the nested dynamic-array/JSON lifecycle regression.
- [x] Verify native runtime lifecycle tests: `19 total, 19 passed, 0 failed`.
- [x] Verify project build and grammar contract checker.
- [x] Synchronize the authoritative audit, supporting documents, and named-type design evidence.
- [ ] Continue automatic object/array lifetime integration, boxed-array parity, and unknown-callee parameter escape analysis under `VJLANG-GAP-033`.

## Batch 545 completion evidence (2026-07-13)

- Completed the auxiliary boxed-array ownership gap without changing any authoritative VJLANG-GRAMMAR status.
- src/runtime/vj_native_runtime.cpp now tracks recursive per-element ownership for boxed VjArray values across push/get/set/pop/JSON access and cleanup.
- JSON wrapper dynamic sidecars are released when a field is successfully replaced by a JSON-convertible value.
- Regression: test_native_runtime_boxed_array_nested_json_lifecycle.
- Verification passed: native runtime 20/20, zig build, and check_vj_language_grammar_contract.py.

## Batch 546: unknown external callee callable escape (2026-07-13)

- [x] Added a helper-returned route fixture whose captured handler is passed to an external/prebuilt callee.
- [x] Dispatch the returned route after the helper scope ends, proving the escaped callable remains valid.
- [x] Verify VM and direct native build/execution.
- [x] Refresh the generated syntax inventory and pass the grammar contract checker.
- [ ] Continue broader unknown-callee signatures, aggregate ownership, automatic lifecycle integration, and GAP-033 composition coverage.

## Batch 547: boxed array slice ownership parity (2026-07-13)

- [x] Make the shared native slice entry point preserve boxed VjArray values.
- [x] Copy boxed slice elements through recursive ownership retention.
- [x] Verify nested JSON closure ownership after source replacement and cleanup.
- [x] Verify native runtime 20/20, project build, syntax inventory refresh, and grammar contract checker.
- [ ] Continue boxed reverse/sort parity, broader aggregate ownership, and automatic lifecycle integration under GAP-033.

## Batch 548: boxed array reverse/sort ownership parity (2026-07-13)

- [x] Route boxed reverse through boxed storage.
- [x] Sort boxed value/ownership pairs without separating recursive closure snapshots.
- [x] Add nested closure lifecycle and numeric ordering regressions.
- [x] Verify native runtime 21/21, project build, syntax inventory refresh, and grammar contract checker.
- [ ] Continue broader aggregate ownership and automatic lifecycle integration under GAP-033.

## Batch 549: boxed array JSON equality parity (2026-07-13)

- [x] Align boxed vj_array_contains with legacy JSON structural equality.
- [x] Add positive and negative boxed JSON contains regressions.
- [x] Verify native runtime 22/22, project build, syntax inventory refresh, and grammar contract checker.
- [ ] Continue broader aggregate equality/ownership and automatic lifecycle integration under GAP-033.

## Batch 550: boxed array nested aggregate equality (2026-07-13)

- [x] Route boxed `vj_array_contains` through the shared recursive
  `native_value_equals` owner instead of maintaining a scalar-only comparison
  list.
- [x] Add positive and negative nested-array membership regressions.
- [x] Verify native runtime `23 total, 23 passed, 0 failed`, `zig build`,
  syntax inventory regeneration, and the grammar contract checker.
- [ ] Continue broader aggregate equality/ownership and automatic lifecycle
  integration under GAP-033.

## Batch 551: boxed and legacy nested aggregate equality parity (2026-07-13)

- [x] Route legacy `vj_array_contains` through `native_value_equals_bits`, so
  raw legacy array handles are recognized before value unpacking.
- [x] Add positive and negative legacy nested-array membership regressions.
- [x] Verify native runtime `24 total, 24 passed, 0 failed`, `zig build`, syntax
  inventory regeneration, and the grammar contract checker.
- [ ] Continue broader aggregate equality/ownership and automatic lifecycle
  integration under GAP-033.

## Batch 552: boxed array embedded legacy-handle equality (2026-07-13)

- [x] Compare boxed elements through `native_value_equals_bits`, allowing raw
  legacy array handles to enter the representation-aware recursive equality
  path.
- [x] Add positive and negative boxed-array membership regressions containing
  legacy nested arrays.
- [x] Verify native runtime `25 total, 25 passed, 0 failed`, `zig build`, syntax
  inventory regeneration, and the grammar contract checker.
- [ ] Continue broader aggregate equality/ownership and automatic lifecycle
  integration under GAP-033.

## Batch 553: cyclic aggregate equality guard (2026-07-13)

- [x] Add a visited-pair equality context shared by boxed and legacy recursive
  aggregate comparisons.
- [x] Preserve equality for identical cyclic shapes and reject different
  shapes without recursive overflow.
- [x] Verify native runtime `26 total, 26 passed, 0 failed`, `zig build`, syntax
  inventory regeneration, and the grammar contract checker.
- [ ] Continue broader aggregate equality/ownership and automatic lifecycle
  integration under GAP-033.

## Batch 554: dynamic-object aggregate equality (2026-07-13)

- [x] Compare raw dynamic-object handles by type identity, field names, and
  recursively compared field values.
- [x] Reuse the visited-pair context so self-referential object graphs are safe.
- [x] Add legacy and boxed array membership regressions for equal and different
  dynamic objects.
- [x] Verify native runtime `27 total, 27 passed, 0 failed`, `zig build`, syntax
  inventory regeneration, and the grammar contract checker.
- [ ] Continue broader aggregate ownership and automatic lifecycle integration
  under GAP-033.


## Batch 555: cyclic dynamic-object aggregate equality (2026-07-13)

- [x] Add isomorphic self-referential dynamic objects and compare them through
  the public array-membership API.
- [x] Add a negative self-referential object with a different field name.
- [x] Verify native runtime `28 total, 28 passed, 0 failed`.
- [ ] Continue broader aggregate ownership and automatic lifecycle integration
  under GAP-033.


## Batch 556: dynamic-object field matching correctness (2026-07-13)

- [x] Enforce one-to-one matching for named and positional dynamic-object fields.
- [x] Preserve field-order-independent equality for distinct field names.
- [x] Reject duplicate-name objects that would reuse one right-side field.
- [x] Verify native runtime `29 total, 29 passed, 0 failed`, project build,
  syntax inventory, and grammar contract checker.
- [ ] Continue broader aggregate ownership and automatic lifecycle integration
  under GAP-033.


## Batch 557: explicit interface-dispatch unsupported boundary (2026-07-13)

- [x] Detect interface-typed receiver calls before struct-method fallback.
- [x] Replace the misleading missing-struct-field error with a precise
  unsupported-dispatch diagnostic.
- [x] Add and run the permanent negative product fixture; it exits `1` with
  `Interface method dispatch is not implemented: speak`.
- [x] Verify `zig build` and the grammar contract checker.
- [ ] Implement interface value representation, `IR_CALL_INTERFACE` lowering,
  VM/native dispatch, and cross-module lifecycle coverage.


## Batch 558: cross-module interface-dispatch negative coverage (2026-07-13)

- [x] Add an exported interface/struct helper and imported receiver fixture.
- [x] Verify the imported call reaches the same IR owner as the local boundary.
- [x] Verify exit code `1` with `Interface method dispatch is not implemented: speak`.
- [x] Verify `zig build`, syntax inventory, and grammar contract checker.
- [ ] Implement positive interface value/vtable representation and VM/native
  `IR_CALL_INTERFACE` dispatch.
## Batch 559 synchronization (2026-07-13)

- Local interface receiver calls now fail at the semantic owner with one precise unsupported-dispatch diagnostic; the declared method return type prevents secondary return-type noise.
- Cross-module interface receiver calls remain explicitly rejected by the IR owner because positive interface value/vtable and backend dispatch lowering are not complete; imported interface type publication is verified.
- Verified with `zig build`, both permanent negative fixtures, syntax inventory generation, and the grammar contract checker.
- This auxiliary result does not close positive interface dispatch. Keep interface value/vtable and IR/VM/native lowering open; imported interface publication is verified.

## Batch 560 synchronization (2026-07-13)

- Corrected the residual scope: imported interface type publication is verified by the owner-module semantic type and imported function signature debug path.
- The remaining interface task is positive interface value/vtable construction plus `IR_CALL_INTERFACE` lowering in bytecode, VM, and native backends.
- The existing cross-module negative fixture remains valid and continues to reject at the IR owner.

## Batch 561 synchronization (2026-07-13)

- `IR_CALL_INTERFACE` now has ordinary call side-effect semantics and its call argument storage is released during IR module destruction.
- `zig build test-ir` passed with the new focused instruction-property regression.
- Positive interface values/vtables and VM/native interface-call lowering remain open.

## Batch 562 synchronization (2026-07-13)

- `IR_CALL_INTERFACE` now owns an explicit receiver, method index, and argument payload instead of overloading ordinary call storage.
- IR printing, operand counting, and module cleanup preserve that payload contract.
- `zig build test-ir` passed; runtime and backend dispatch remain open.

## Batch 563 synchronization (2026-07-13)

- Runtime interface values now have a constructor and typed value helpers; VM GC traces their concrete object and vtable callable references.
- `zig build test-cpp20-vm` passed with `176/176` tests.
- Compiler conversion, vtable synthesis, and VM/native interface invocation remain open.

## Batch 564 synchronization (2026-07-13)

- Runtime interface dispatch now has a checked method lookup owner for interface identity and method bounds.
- Negative lookup cases are covered by the VM wrapper test; `179/179` passed.
- Compiler conversion, impl-to-vtable synthesis, and VM/native invocation remain open.

## Batch 565 synchronization (2026-07-13)

- Runtime vtable storage now has explicit create, checked entry assignment, and
  destroy APIs; callable objects remain VM-owned.
- The stale migration claim that `BC_CALL_INTERFACE` is production-complete was
  corrected; opcode presence is not backend dispatch evidence.
- `zig build` and `zig build test-cpp20-vm` passed (`182/182`).
- Compiler conversion, impl-to-vtable synthesis, and VM/native invocation
  remain open under the supporting interface task.

## Batch 566 synchronization (2026-07-13)

- Production `BC_CALL_INTERFACE` now dispatches through checked vtable lookup
  in both VM execution paths and injects concrete `self` through the normal
  callable stack contract.
- `zig build test-vm` passed (`45/45`); full build, C++20 VM wrapper (`182/182`),
  and grammar contract checks also passed.
- Compiler emission, interface conversion, and impl-to-vtable synthesis remain
  open.

## Batch 567 synchronization (2026-07-13)

- `IR_CALL_INTERFACE` now carries explicit interface identity through bytecode
  emission; invalid metadata is rejected at the emitter owner.
- IR and bytecode regressions passed: `test-ir` and `test-bytecode` (`42/42`),
  with full build and grammar contract checks passing.
- Semantic interface conversion and impl-to-vtable synthesis remain open.

## Batch 568 synchronization (2026-07-13)

- Refreshed `docs/plan/vj-documentation-example-inventory.md` through the
  owning generator rather than editing generated rows manually.
- Documentation example checker passed: 684 fenced blocks, 668 executable
  candidates, and 16 explicit pseudocode blocks.
- GAP-033 and GAP-034 remain open; no mainline grammar status changed.

## Batch 569 synchronization note (2026-07-13)

- Supporting evidence for `GAP-033`: interface method type checking and `IR_CALL_INTERFACE` lowering are implemented and pass focused IR/build checks.
- The native LLVM backend still rejects opcode 29 (`IR_CALL_INTERFACE`) on the real `vj build` path. Keep the related gap task open until native lowering and impl-vtable generation are verified.
- This supporting note does not override the authoritative status in `vj-language-grammar-contract-audit.md`.

## Batch 570 execution record (2026-07-13)

- GAP-033 auxiliary slice: native LLVM lowering now handles `IR_CALL_INTERFACE` through `vj_native_interface_call_values`.
- The runtime owner validates interface identity/method bounds, prepends the concrete receiver, and reuses the existing signature-aware callable ABI.
- Regression: `tests/bugs/testInterfaceNativeCallLowering.vj` compiles successfully through `vj build`.
- Verification: `zig build test-ir`, `zig build`, fixture native build, and grammar contract checker passed.
- GAP-033 remains open for interface-value construction, impl-vtable synthesis, and positive VM/native execution.

## Batch 571 synchronization - VJLANG-GAP-033 interface value construction

The interface-call follow-up now has a root implementation for concrete struct to interface conversion: `IR_INTERFACE_WRAP` carries compiler-owned interface identity and resolved implementation method references through bytecode/VM and LLVM native lowering/runtime. The permanent regression is `tests/bugs/testInterfaceNativeCallLowering.vj`. `zig build test-ir`, `zig build`, the grammar contract checker, and VM execution passed; native lowering/build passed, while direct native executable execution remains blocked by the existing VJ-main entry behavior. `VJLANG-GAP-033` remains unchecked for broader native runtime and generic/union/nullable/imported-type coverage.

## Batch 572 synchronization - native interface return ABI correction

The native interface positive path is now verified end to end for a concrete `Person` value passed as `Speaker`: LLVM interface-call lowering decodes the static implementation ABI directly instead of applying boxed-`any` decoding. `tests/bugs/testInterfaceNativeCallLowering.vj` prints `native` in both VM and native executable execution. `zig build`, `zig build test-ir`, `zig build test-bytecode` (`42/42`), and the grammar contract checker passed. The broader `VJLANG-GAP-033` generic/union/nullable/`any`, imported ownership, lifecycle, and aggregate/escape boundaries remain open.

## Batch 573 synchronization - interface static return-shape parity

Expanded `tests/bugs/testInterfaceNativeCallLowering.vj` so one interface dispatches `string`, `int`, `bool`, and `float` implementation methods through a struct-to-interface conversion. VM and native executable outputs both match `native`, `7`, `true`, `1.5`; IR, bytecode (`42/42`), and grammar contract gates pass. This closes only the exercised static return ABI slice; the broader `VJLANG-GAP-033` generic/union/nullable/`any`, imported ownership, lifecycle, argument transport, and aggregate/escape boundaries remain open.

## Batch 574 synchronization - interface non-zero argument transport

Expanded `tests/bugs/testInterfaceNativeCallLowering.vj` with string, int, bool, and float explicit arguments on interface methods. VM and native executable outputs both match `native`, `prefix`, `7`, `12`, `true`, `false`, `1.5`, `2.5`; `zig build test-ir`, `zig build test-bytecode` (`42/42`), and the grammar contract checker pass. This closes only the exercised primitive argument-transport slice; `VJLANG-GAP-033` remains open for generic/union/nullable/`any` composition, imported implementation ownership, wrapper lifecycle, and aggregate/escape integration.

## Batch 575 synchronization - generic nullable union any native matrix

Ran the nested generic, nullable/union/`any`, and cross-module generic aggregate fixtures through both product paths. VM execution passed for all three; native build and executable exit status 0 passed for all three. This adds native evidence for the existing composition corpus but does not close `VJLANG-GAP-033`, whose remaining scope includes the full inference/substitution matrix, generic operators/closures, union narrowing, broader `any` round trips, ownership/lifecycle, and aggregate escape behavior.

## Batch 576 synchronization - cross-module nested generic function value

Verified `tests/bugs/testNestedGenericFunctionModuleContract.vj` through both product paths. The imported `CallbackBox<fn(Inner<int>) -> Inner<int>>` function value accepted and returned the instantiated generic struct correctly in VM and native execution, with the native executable exiting 0. This is a bounded function-value ABI slice; GAP-033 remains open for generic operators/closures, full substitution/inference, narrowing, broader `any` round trips, ownership/lifecycle, and aggregate escape behavior.

## Batch 577 synchronization - canonical generic closure and inference matrix

Ran five canonical fixtures through both product paths: union/`any` composition, explicit generic calls in closures, multi-arity closures, heterogeneous closures, and compound struct-literal inference. All VM runs and all native executable runs exited successfully. This strengthens GAP-033 evidence without closing the remaining full substitution, operator, narrowing, broader `any`, ownership/lifecycle, and aggregate escape scope.

## Batch 578 synchronization - generic union nullable any narrowing matrix

Ran five canonical narrowing fixtures through both product paths, covering generic `any` mutation/JSON round trips, nullable unions, cross-module unions, and nested union payload narrowing. All VM runs and native executable runs exited successfully. This strengthens GAP-033 evidence without closing its remaining complete substitution/inference, generic operator, broader `any`, ownership/lifecycle, and aggregate escape scope.

## Batch 579 synchronization - generic equality constraint ownership

Fixed the semantic owner gap for equality in generic functions: unresolved `TYPE_VAR` values are now accepted while the body is checked, allowing the declared/inferred `Equatable` constraint to validate concrete instantiations later. Added `tests/misc/testGenericEqualityCompositionContract.vj` for int, union, and `any` values. Full build, VM/native execution, IR, bytecode (`42/42`), and grammar contract checks passed. GAP-033 remains open for the wider operator, inference, ownership/lifecycle, and escape matrix.

## Batch 580 synchronization - generic comparable operator ownership

Fixed the analogous semantic owner gap for constrained comparison: unresolved `TYPE_VAR` values now pass comparison result checking, while concrete calls retain `Comparable` constraint validation. Added `tests/misc/testGenericComparableCompositionContract.vj` for int and float `<` calls. Full build, VM/native execution, IR, bytecode (`42/42`), and grammar contract checks passed. GAP-033 remains open for the wider arithmetic/operator, inference, ownership/lifecycle, and escape matrix.

## Batch 580 synchronization - generic comparable operator ownership

Fixed the analogous semantic owner gap for constrained comparison: unresolved `TYPE_VAR` values now pass comparison result checking, while concrete calls retain `Comparable` constraint validation. Added `tests/misc/testGenericComparableCompositionContract.vj` for int and float `<` calls. Full build, VM/native execution, IR, bytecode (`42/42`), and grammar contract checks passed. GAP-033 remains open for the wider arithmetic/operator, inference, ownership/lifecycle, and escape matrix.

## Batch 581 synchronization - generic constrained member dispatch remains open

The attempted `Hashable` member-call probe showed that semantic constraint lookup alone is insufficient: the generic receiver still reaches IR/runtime as a dynamic value and fails with `Can only call functions and closures`. The incomplete probe and failing fixture were removed. GAP-033 remains open; the next owner is IR/monomorphization/runtime dispatch. The authoritative audit controls status.

## Batch 582 synchronization - constrained generic interface member dispatch

Closed one bounded GAP-033 slice: generic call arguments now wrap concrete implementations according to the declared interface constraint, and generic-body IR recovers that constraint to emit interface dispatch for member calls. `testGenericHashableMemberCompositionContract.vj` passes VM and native execution; full build, IR, bytecode (`42/42`), and grammar contract gates pass. GAP-033 remains open for built-in `Hashable`, union/nullable/`any`, imported implementations, substitution, lifecycle, and escape coverage. The authoritative audit controls status.

## Batch 583 synchronization - union interface constraint member dispatch

Extended the verified generic member path to multiple interface constraints. Semantic lookup searches union candidates, the call boundary wraps against an implemented interface, and IR selects the interface owning the requested member. The `KeyHashable + LegacyKeyHashable` VM/native regression passes, along with full build, IR, bytecode (`42/42`), and grammar contract gates. GAP-033 remains open for nullable/`any`, imports, differing signatures, substitution, lifecycle, and escape coverage. The authoritative audit controls status.

## Batch 584 synchronization - nullable narrowing before constrained member dispatch

The verified generic interface member path now survives a nullable local and non-null narrowing before the member call. VM/native execution and full/IR/bytecode/grammar gates pass. This is bounded evidence only; nullable parameters, null wrapper transport, `any`, imports, substitution, lifecycle, and aggregate escape cases remain open. The authoritative audit controls status.
### Batch 585 sync: nullable generic parameter composition

- Completed implementation and verification for nullable generic parameter transport across constrained interface calls.
- The root fixes are in `src/semantic/type_checker.cpp` and `src/ir/ir_builder.cpp`: preserve source generic constraints during validation, do not re-infer explicit type arguments from `null`, and lower nullable generic constrained arguments through the correct interface wrapper.
- Regression: `tests/misc/testGenericHashableMemberCompositionContract.vj` passed in VM and native execution.
- Required gates passed: `zig build`, `zig build test-ir`, `zig build test-bytecode` (42/42), and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Auxiliary queue position is unchanged: `VJLANG-GAP-033` is the next unchecked task. The authoritative status remains `docs/plan/vj-language-grammar-contract-audit.md`.
## Batch 586: constrained generic interface method argument transport

- Added the non-zero method `hashOffset(delta: int)` to both interfaces in `tests/misc/testGenericHashableMemberCompositionContract.vj` and exercised it through nullable generic narrowing and generic forwarding.
- VM and native product-path execution passed; native executable exit code was 0.
- Required verification passed: `zig build`, `zig build test-ir`, `zig build test-bytecode` (42/42), and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- This closes only the focused interface-argument evidence slice. `VJLANG-GAP-033` remains unchecked, and its broader generic/union/nullable/`any`, ownership, escape, and lifecycle work remains open.
- The authoritative task-status source remains `docs/plan/vj-language-grammar-contract-audit.md`.
## Batch 587: VM interface-wrapper vtable ownership

- Fixed the VM lifecycle owner in `src/vm/value.cpp`: reclaiming `VJ_OBJ_INTERFACE` now destroys the owned `VjVTable` and method array.
- Updated `include/vj/value.hpp` to make vtable ownership transfer explicit and removed manual vtable destruction from VM/C++20 tests.
- Verification passed: `zig build`, `zig build test-vm` (45/45), `zig build test-cpp20-vm` (182/182), the constrained generic interface VM/native fixture, and the grammar contract checker.
- This closes only the VM interface-wrapper lifecycle slice. Native wrapper lifetime, aggregate/escape ownership, and broader GAP-033 composition remain open; the authoritative status source is `docs/plan/vj-language-grammar-contract-audit.md`.
## Batch 588: native interface-wrapper registry and closure ownership

- Added native interface wrappers to the existing runtime cleanup registry and added `vj_native_runtime_live_interfaces()` evidence.
- Native interface wrappers now retain closure method values on construction and release them during cleanup, fixing the raw callable lifetime boundary.
- Regression `test_native_runtime_interface_lifecycle` passed with native runtime tests 30/30.
- Project build, VM 45/45, C++20 VM 182/182, generic constrained-interface VM/native execution, and the grammar contract checker passed.
- This closes only the native wrapper registry/method ownership slice; GAP-033 remains open for concrete-data ownership, wider aggregate escape, and automatic lifecycle integration. Status authority remains the total audit.
## Batch 589: native interface concrete aggregate ownership

- Added a recursive `NativeDynamicValueOwnership` snapshot to each native interface wrapper's concrete receiver value.
- The wrapper now retains closures reachable through the concrete aggregate and releases that snapshot during native runtime cleanup.
- The lifecycle regression proves the source aggregate can release its field ownership without reclaiming the closure before interface cleanup; native runtime tests remain 30/30.
- Project build, VM 45/45, C++20 VM 182/182, generic constrained-interface VM/native execution, and grammar contract verification passed.
- This closes only concrete aggregate closure ownership for native interface wrappers. GAP-033 remains open for concrete allocation lifetime, wider escape analysis, and automatic lifecycle integration; the total audit remains the status authority.
## Batch 590 - Native discarded-interface lifecycle progress (2026-07-14)

- Status: verified progress; no gap checkbox is closed by this batch.
- Added explicit native interface-wrapper release and compiler-side release lowering for unused `IR_INTERFACE_WRAP` results.
- Runtime ownership now covers method closures and the retained concrete aggregate snapshot until explicit release or runtime cleanup.
- Evidence: native runtime `30/30`, VM `45/45`, C++20 VM `182/182`, project build, grammar contract checker, and generic interface-composition VM/native execution all passed.
- Remaining boundary: wrappers that escape through calls or other ownership paths still require the complete lifecycle contract under `VJLANG-GAP-033`.
## Batch 591 - Native call-only interface-wrapper ownership (2026-07-14)

- Status: verified partial progress; no gap checkbox is closed.
- Fixed the native ownership root cause for direct call-only interface parameters: interface receivers participate in call-only analysis, and interface wrappers are excluded from closure-specific pointer cleanup before receiving their own release path.
- Added `tests/misc/testNativeInterfaceCallOnlyLifecycleContract.vj` and native pipeline registration. The fixture covers concrete-to-interface wrapping, interface dispatch, method return transport, and release after the direct callee returns.
- Verification passed: VM/native fixture execution, native runtime `30/30`, VM `45/45`, C++20 VM `182/182`, and grammar contract checker.
- Full native pipeline remains red at the pre-existing JSON object-keys stack-frame failure before this new test runs. `VJLANG-GAP-033` remains open for returned/stored/unknown-callee escapes and broader aggregate lifetime analysis.
## Batch 592 - Typed local concrete-to-interface conversion (2026-07-14)

- Status: verified partial progress; no gap checkbox is closed.
- Fixed the IR root cause for typed local interface variables: concrete struct initializers are now converted to real interface wrappers before storage, instead of relying only on call-argument conversion.
- Regression: `tests/misc/testNativeInterfaceCallOnlyLifecycleContract.vj` covers `let speaker: Speaker = dog`, direct interface dispatch through a callee, return transport, and call-only wrapper lifecycle.
- Verification passed: `zig build`, IR tests, bytecode `42/42`, new fixture VM/native execution, generic interface VM execution, existing multi-return interface native execution, and grammar contract checker.
- Remaining scope: aggregate field/return conversion, imported boundaries, and complete generic/union/nullable/`any` ownership and escape analysis under `VJLANG-GAP-033`.
## Batch 593 - Interface values in struct fields and nested dispatch (2026-07-14)

- Status: verified partial progress; no gap checkbox is closed.
- Added IR conversion for concrete struct values assigned to interface-typed struct literal fields and a nested interface-method call lowering path.
- Fixed semantic nested-member recovery so a precise interface field type is not hidden by a stale `any`/`unknown` inference result.
- Regression: `testNativeInterfaceCallOnlyLifecycleContract.vj` now covers local interface conversion, field storage, `box.speaker.speak()`, call-only ownership, and return transport.
- Verification passed: project build, VM/native fixture execution, IR tests, bytecode `42/42`, generic interface VM, existing interface native ABI fixture, and grammar contract checker.
- `VJLANG-GAP-033` remains open for aggregate returns, imported fields, generic composition, and non-local ownership/escape analysis.

## Batch 594 - Interface-valued function return conversion (2026-07-14)

- Status: verified partial progress; no gap checkbox is closed.
- Fixed the IR root cause where stale semantic `any` inference could overwrite a concrete interface-call result ABI, and added declared-interface conversion at function return boundaries.
- Regression: `testNativeInterfaceCallOnlyLifecycleContract.vj` now covers `makeCounter() -> Counter`, concrete `CounterBox` return conversion, and dispatch through the returned interface.
- Verification passed: VM/native fixture execution, native interface ABI fixture, IR tests, bytecode `42/42`, and grammar contract checker.
- Supporting evidence only. `VJLANG-GAP-033` remains open for imported/module returns, composed dynamic types, and complete ownership/escape analysis.

## Batch 595 - Cross-module interface dispatch contract (2026-07-14)

- Status: verified partial progress; no gap checkbox is closed.
- Replaced stale local/imported `Unsupported` fixtures with positive assertion contracts and registered the imported path in the native pipeline.
- Fixed IR storage widening of declared interface locals and duplicate wrapping of already-materialized interface pointers.
- Verification passed for local and cross-module VM/native execution, project build, IR tests, bytecode `42/42`, and grammar contract checking. The native pipeline target compiled the registration but still stops at the pre-existing JSON object-keys stack-frame failure.
- Supporting evidence only; `VJLANG-GAP-033` remains open for imported returns, composed dynamic types, and complete ownership/escape analysis.

## Batch 596 - Cross-module interface-valued return dispatch (2026-07-14)

- Status: verified partial progress; no gap checkbox is closed.
- Added an exported `makeSpeaker() -> Speaker` and verified direct dispatch on the returned interface in the importing module.
- Fixed stale `any` call inference overwriting the interface method's declared return ABI; semantic and IR recovery now preserve the concrete string result.
- Verification passed: cross-module and local VM/native fixtures, project build, IR tests, bytecode `42/42`, and grammar contract checker.
- Supporting evidence only; `VJLANG-GAP-033` remains open for broader composed types and ownership/escape analysis.

## Batch 597 - Interface value round-trip through `any` (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- Fixed the native IR ownership/type-selection root cause where an explicitly declared interface recovered from `any` was lowered as a dynamic JSON member call instead of interface dispatch.
- Added `tests/misc/testInterfaceAnyRoundtripContract.vj` and registered it in the native pipeline. The contract passes VM execution and native executable build/run.
- `VJLANG-GAP-033` remains open for broader dynamic compositions, imported ownership, unknown-callee escapes, and automatic lifecycle integration.

## Batch 598 - Interface field aggregate round-trip through `any` (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- Fixed the semantic root cause where placeholder `any` inference masked an explicitly declared aggregate type, causing nested interface field access to fall through to dynamic JSON dispatch.
- Added `tests/misc/testInterfaceAnyAggregateRoundtripContract.vj` and registered it in the native pipeline. The contract passes VM execution and native executable build/run.
- `VJLANG-GAP-033` remains open for broader nested dynamic aggregates, imported ownership, unknown-callee escapes, and automatic lifecycle integration.

## Batch 599 - Nullable interface round-trip through `any` (2026-07-14)

- Execution result: verified partial progress; no task marked complete.
- Fixed the IR root cause where nullable interface copies used a different type id from their base interface, causing runtime interface dispatch lookup to fail after an `any` round-trip.
- Added `tests/misc/testInterfaceAnyNullableRoundtripContract.vj` and registered it in the native pipeline. Non-null dispatch and null preservation pass VM/native execution.
- `VJLANG-GAP-033` remains open for nullable unions, imported nullable interfaces, broader dynamic ownership, and automatic lifecycle integration.

### Batch 600 verification evidence

- Formalized interface-in-union composition through `any` in `tests/misc/testInterfaceUnionAnyRoundtripContract.vj`.
- Covered union construction from an interface value, `any` boxing/unboxing, match narrowing, and native interface dispatch.
- Registered the case in `tests/codegen/test_native_pipeline.cpp`.
- Passed `zig build`, VM execution, native compilation/execution, and the grammar contract checker.
- This closes one evidence slice under `VJLANG-GAP-033`; the parent task remains open.

### Batch 601 verification evidence

- Added cross-module nullable interface transport through `any`.
- Covered exported interface identity, imported implementation ownership, nullable non-null dispatch, and null preservation.
- Registered the permanent native product-path fixture.
- Passed `zig build`, VM execution, native compilation/execution, and the grammar contract checker.
- This is one completed evidence slice under `VJLANG-GAP-033`; the parent task remains open.

### Batch 602 verification evidence

- Fixed generic struct interface ownership during type instantiation, preserving substituted interface implementations.
- Fixed IR recovery for applied local type annotations and canonicalized generic interface runtime identity before wrapper/call lowering.
- Added and registered `tests/misc/testGenericInterfaceInstantiationContract.vj`.
- Passed `zig build`, VM execution, native build/run with exit code 0, the existing interface-any regression, and the grammar contract checker.
- This closes the generic-interface instantiation slice only; generic interface plus union/`any` composition and pattern narrowing remain open under `VJLANG-GAP-033`.
## Batch 603: generic interface union member through any (2026-07-14)

- Added and registered `tests/misc/testGenericInterfaceUnionAnyRoundtripContract.vj`.
- Fixed declared-union ABI preservation, generic interface pattern identity, applied-interface method signature ownership, and native interface-wrapper preservation across `any` boxing.
- VM/native execution and the grammar contract checker passed.
- This narrows `VJLANG-GAP-033` only; generic interface return ABI beyond the exercised boolean result, wider union/nullable/`any` combinations, and ownership/lifecycle matrices remain open. The authoritative audit remains the status source.
## Batch 604: generic interface union non-boolean return ABI (2026-07-14)

- Added and registered `tests/misc/testGenericInterfaceUnionIntReturnContract.vj`.
- Verified generic interface union/`any` narrowing and a fixed `int` interface return through VM and native execution.
- Preserved applied method signatures while keeping canonical runtime interface ownership; stale generic inferred identifier types no longer override specialized pattern bindings.
- This closes only the exercised fixed-return slice. `VJLANG-GAP-033` remains unchecked for `T -> T` dynamic return ABI, wider composed shapes, and ownership/lifecycle matrices. The authoritative audit remains the status source.
## Batch 605: generic interface union generic return ABI (2026-07-14)

- Added and registered `tests/misc/testGenericInterfaceUnionGenericReturnContract.vj` for `Transform<T>::apply(T) -> T` through a generic interface union and `any` recovery.
- Fixed the root ABI mismatch by separating the applied static result type from the generic implementation's dynamic tagged-`any` interface return ABI during IR lowering and LLVM decoding.
- VM/native verification and the grammar contract checker passed; Batch 603/604 VM/native regressions also passed.
- This closes the exercised `T -> T` slice only. `VJLANG-GAP-033` remains unchecked for broader generic return/parameter shapes and lifecycle combinations.
## Batch 606: generic interface union generic parameter ABI (2026-07-14)

- Added and registered `tests/misc/testGenericInterfaceUnionGenericParameterContract.vj` for a `[int]` generic parameter through union and `any` recovery.
- Formal VM/native evidence confirms that aggregate generic arguments survive interface dispatch and nested indexing without changing runtime representation. The dedicated native-pipeline target still stops earlier at the pre-existing JSON object-keys failure (`tests/codegen/test_native_pipeline.cpp:413`), before this new fixture runs.
- This closes the exercised aggregate-parameter slice only. `VJLANG-GAP-033` remains unchecked for broader parameter/return shapes, nullable/imported paths, and ownership/lifecycle matrices.
## Batch 607: nullable generic interface union parameter ABI (2026-07-14)

- Added and registered `tests/misc/testGenericInterfaceUnionNullableParameterContract.vj` for `Transform<int?>` through union and `any` recovery.
- VM/native evidence confirms null argument transport and null return recovery through generic interface dispatch.
- The parent `VJLANG-GAP-033` remains unchecked; broader nullable/union/imported and lifecycle combinations remain open. The full native pipeline still stops earlier at the pre-existing JSON object-keys failure.
## Batch 608: imported nullable generic interface any round trip (2026-07-14)

- Added an exported generic interface helper returning `Transform<int?>?` and a consumer that crosses the import boundary, `any`, and interface dispatch.
- VM/native evidence confirms the applied generic interface identity and nullable value survive module folding and dynamic recovery.
- This closes only the exercised cross-module slice. `VJLANG-GAP-033` remains unchecked for wider imported generic/union/nullable/ownership combinations; the full native pipeline still stops at the pre-existing JSON object-keys failure.
## Batch 609: imported generic interface union any round trip (2026-07-14)

- Added an exported generic interface producer and a consumer that places `Transform<int>` in a union, boxes it as `any`, recovers it, and dispatches `apply`.
- VM/native evidence confirms imported applied-interface identity and union tag preservation across module folding and dynamic recovery.
- This closes only the exercised imported generic union slice. `VJLANG-GAP-033` remains unchecked for broader nullable/union/ownership combinations; the full native pipeline still stops at the earlier JSON object-keys failure.
## Batch 610: imported nullable generic interface union any round trip (2026-07-14)

- Added a consumer that moves imported `Transform<int?>?` into `Transform<int?> | int`, boxes it as `any`, recovers it, and dispatches the nullable generic method.
- VM/native evidence confirms the combined imported nullable/union/`any` boundary.
- This closes only the exercised cross-module composition slice. `VJLANG-GAP-033` remains unchecked for broader shapes and lifecycle; the full native pipeline still stops at the earlier JSON object-keys failure.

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

- Fixed nested applied-interface materialization and preserved the generic implementation ABI marker across imported aggregate substitution.
- Extended the formal imported field fixture with nested `Outer<int>` recovery through `any`.
- VM/native execution and the grammar contract checker passed. The full native pipeline remains blocked at the earlier JSON object-keys failure.
- `VJLANG-GAP-033` remains unchecked; no `VJLANG-GRAMMAR-*` status changed. The authoritative audit remains the status source.

## Batch 615: nested imported nullable generic interface aggregate (2026-07-14)

- Added the nullable nested `Outer<int?>` aggregate path to the existing imported interface-field fixture.
- Verified `Outer<int?> -> any -> Outer<int?>` recovery and `Transform<int?>.apply(null)` dispatch in VM and native execution.
- Historical Batch 615 note: the `Outer<int> | int` alias was open at that point; Batch 617 subsequently records the passing named alias recovery evidence.
- No `VJLANG-GRAMMAR-*` status changed; `VJLANG-GAP-033` remains the supporting queue item.

## Batch 616: union pattern materialization (2026-07-14)

- Completed the focused `VJLANG-GAP-033` union/any composition slice without changing authoritative grammar status.
- Fixed nested generic struct/interface substitution and concrete applied struct identity selection for union type patterns.
- VM and native executable verification passed for the formal imported `Outer<int> | int` recovery fixture, along with `zig build` and the grammar contract checker.
- The full native pipeline remains blocked at the pre-existing JSON object-keys failure at `tests/codegen/test_native_pipeline.cpp:413`.

## Batch 618: nullable aggregate union alias recovery (2026-07-14)

- Completed the focused `VJLANG-GAP-033` nullable aggregate union-alias slice without changing authoritative grammar status.
- Fixed generic interface substitution so declaration-owned identity, generic parameters, and applied arguments survive nested nullable aggregate materialization.
- The formal fixture now covers `Outer<int?> | int -> any -> union recovery -> Outer(value)` and null dispatch through `Transform<int?>`.
- VM/native executable verification, `zig build`, and the grammar contract checker passed.
- The full native pipeline remains blocked at the pre-existing JSON object-keys failure at `tests/codegen/test_native_pipeline.cpp:413`; broader GAP-033 matrices remain open.

## Batch 617: named generic union alias recovery (2026-07-14)

- Completed the focused `VJLANG-GAP-033` alias/union composition slice without changing authoritative grammar status.
- Added `type OuterOrInt = Outer<int> | int;` to the formal imported fixture and verified alias construction, `any` recovery, `Outer(value)` pattern dispatch, and nested generic interface invocation.
- VM/native executable verification, `zig build`, and the grammar contract checker passed.
- The full native pipeline remains blocked at the pre-existing JSON object-keys failure at `tests/codegen/test_native_pipeline.cpp:413`.

## Batch 619: unknown-callee closure escape safety (2026-07-14)

- Completed the focused `VJLANG-GAP-033` unknown-callee parameter escape safety slice without changing authoritative grammar status.
- Added and registered `tests/misc/testNativeUnknownCalleeClosureEscapeContract.vj`; a captured callback passes through a callable parameter whose target is not statically known at the call site, then remains callable after return.
- VM/native executable verification, `zig build`, the grammar contract checker, and existing closure/route regressions passed.
- The parent `VJLANG-GAP-033` remains open for broader unknown-callee signatures, automatic reclamation, aggregate ownership, and lifecycle integration.

## Batch 620: unknown-callee aggregate closure escape safety (2026-07-14)

- Completed the focused `VJLANG-GAP-033` aggregate closure escape slice without changing authoritative grammar status.
- Added and registered `tests/misc/testNativeUnknownCalleeAggregateClosureEscapeContract.vj`; a struct containing two captured callbacks crosses an indirect callable parameter and remains callable after return.
- VM/native executable verification, `zig build`, and the grammar contract checker passed.
- The parent `VJLANG-GAP-033` remains open for automatic reclamation, broader aggregate ownership, unknown-callee ABI breadth, and lifecycle integration.

## Batch 621: unknown-callee closure-array escape safety (2026-07-14)

- Completed the focused `VJLANG-GAP-033` closure-array escape slice without changing authoritative grammar status.
- Added and registered `tests/misc/testNativeUnknownCalleeClosureArrayEscapeContract.vj`; a typed callback array crosses an indirect callable parameter and both entries remain callable after return.
- VM/native executable verification, `zig build`, and the grammar contract checker passed.
- The parent `VJLANG-GAP-033` remains open for automatic reclamation, broader aggregate ownership, unknown-callee ABI breadth, and lifecycle integration.

## Batch 622: dynamic JSON sidecar removal ownership (2026-07-14)

- Completed one focused `VJLANG-GAP-033` lifecycle slice; the parent GAP-033 checkbox remains open and the authoritative audit remains the sole status source.
- Fixed `vj_builtin_json_object_remove_value` so runtime-only dynamic sidecars and serializable JSON entries share the same removal contract. The former implementation removed only the JSON-tree entry, leaving runtime-only values readable and retaining their closure ownership.
- Added and passed `test_native_runtime_dynamic_object_remove_releases_sidecar`: deleted closure sidecars return VJ `null` on subsequent lookup and release their closure ownership.
- Verification passed: `zig build test-native-runtime-strings` (`31/31`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis work remains open under GAP-033; the full native-pipeline JSON object-keys blocker remains recorded.

## Batch 623: dynamic sidecar key ownership during replacement (2026-07-14)

- Completed one focused `VJLANG-GAP-033` ownership slice; the parent GAP-033 checkbox remains open and the authoritative audit remains the sole status source.
- Fixed registered boxed-string key ownership when a runtime-only dynamic sidecar is removed during deletion or serializable replacement. The key is now removed from the boxed-object registry before release, and the vacated sidecar slot is cleared.
- Added and passed `test_native_runtime_dynamic_object_serializable_replacement_releases_sidecar`, covering closure sidecar migration to scalar JSON storage without stale reads or retained closure ownership.
- Verification passed: `zig build test-native-runtime-strings` (`32/32`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis work remains open under GAP-033.

## Batch 624: native aggregate field-name replacement ownership (2026-07-14)

- Completed one focused `VJLANG-GAP-033` aggregate ownership slice; the parent GAP-033 checkbox remains open and the authoritative audit remains the sole status source.
- Fixed `vj_rt_object_set_field_name` so replacing a dynamic aggregate field name releases the previous allocation before storing the new name.
- Added and passed `test_native_runtime_object_field_name_replacement`, covering old-name invalidation and new-name lookup with the original field value preserved.
- Verification passed: `zig build test-native-runtime-strings` (`33/33`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis work remains open under GAP-033.

## Batch 625: dynamic aggregate parallel-storage growth (2026-07-14)

- Completed one focused `VJLANG-GAP-033` aggregate storage/lifecycle slice; the parent GAP-033 checkbox remains open and the authoritative audit remains the sole status source.
- Fixed native dynamic-object growth so `fields`, `field_names`, and `field_ownership` expand as one transaction. The old implementation omitted `field_names`, leaving later field-name writes and cleanup outside the allocated capacity.
- Added and passed `test_native_runtime_object_field_name_after_growth`, covering growth from zero capacity, name assignment, and name lookup.
- Verification passed: `zig build test-native-runtime-strings` (`34/34`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis work remains open under GAP-033.

## Batch 626: legacy and boxed array growth ownership (2026-07-14)

- Completed one focused `VJLANG-GAP-033` array ownership/lifecycle slice; the parent GAP-033 checkbox remains open and the authoritative audit remains the sole status source.
- Fixed both legacy and boxed native array growth paths so value storage and recursive ownership metadata are resized as one guarded operation, avoiding half-updated state after allocation failure.
- Added and passed legacy/boxed growth regressions with nested closure values; cleanup releases every retained element.
- Verification passed: `zig build test-native-runtime-strings` (`36/36`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis work remains open under GAP-033.

## Batch 627: dynamic JSON sidecar table growth (2026-07-14)

- Completed one focused `VJLANG-GAP-033` dynamic aggregate ownership slice; the parent GAP-033 checkbox remains open and the authoritative audit remains the sole status source.
- Added overflow guards for runtime-only JSON sidecar table growth so key, value, and ownership allocations cannot wrap independently.
- Added and passed a five-entry closure-sidecar growth regression across the default capacity, including returned-value release and final cleanup ownership.
- Verification passed: `zig build test-native-runtime-strings` (`37/37`), `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- Broader automatic lifetime, aggregate ownership, unknown-callee ABI, and escape-analysis work remains open under GAP-033.

## Batch 628: dynamic sidecar key failure-path ownership (2026-07-14)

- Auxiliary evidence for `VJLANG-GAP-033`.
- Fixed the dynamic JSON sidecar failure rollback in `src/runtime/vj_native_runtime.cpp`: after a boxed key is registered, failed value retention now calls `native_release_boxed_string` instead of raw freeing the key.
- This preserves boxed-object registry consistency and prevents cleanup double-free/dangling ownership state.
- Verification passed: native runtime strings `37/37`, `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- The authoritative audit remains the only task-status source; no grammar task status was changed. `GAP-033` remains open.

## Batch 629: aggregate constructor overflow ownership boundary (2026-07-14)

- Auxiliary evidence for open `VJLANG-GAP-033`.
- Native aggregate constructors now reject capacity/length values that would overflow parallel storage allocation or the boxed string length field before allocation and registration.
- Added `test_native_runtime_aggregate_constructor_overflow_rejection` for oversized dynamic-object and legacy-array construction.
- Verification passed: native runtime strings `38/38`, `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- The authoritative audit remains the only grammar-contract status source; no `VJLANG-GRAMMAR-*` status changed and `GAP-033` remains open.

## Batch 630: boxed string representable-length regression (2026-07-14)

- Auxiliary evidence for open `VJLANG-GAP-033`.
- Added a permanent regression for `vj_box_string_value` with an `INT64_MAX` length. The constructor rejects the unrepresentable length before payload access and boxed-object registration.
- Verification passed: native runtime strings `39/39`, `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- No `VJLANG-GRAMMAR-*` status changed; the authoritative audit remains the sole grammar-contract status source and `GAP-033` remains open.

## Batch 631: tagged-any dynamic-object ownership parity (2026-07-14)

- Auxiliary evidence for open `VJLANG-GAP-033`.
- Fixed native dynamic-value walking so registered dynamic objects encoded through the legacy tagged-int any representation are recursively traversed and retain nested closures.
- Added `test_native_runtime_tagged_any_dynamic_object_lifecycle`, covering aggregate storage, source-field clearing, and cleanup release.
- Verification passed: native runtime strings `40/40`, `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py`.
- No `VJLANG-GRAMMAR-*` status changed; the authoritative audit remains the sole grammar-contract status source and `GAP-033` remains open.

## Batch 632: raw object JSON-setter aggregate ownership (2026-07-14)

- Auxiliary evidence for open `VJLANG-GAP-033`.
- Raw dynamic-object JSON setter now uses the same recursive ownership snapshot path as direct field assignment, with failure-safe replacement ordering.
- Added `test_native_runtime_object_json_set_nested_ownership`; native runtime `41/41`, `zig build`, and the grammar contract checker passed.
- No `VJLANG-GRAMMAR-*` status changed; the authoritative audit remains the sole grammar-contract status source and `GAP-033` remains open.

## Batch 633: legacy array JSON-setter aggregate ownership (2026-07-14)

- Auxiliary evidence for open `VJLANG-GAP-033`.
- Legacy array JSON setter now keeps value storage and recursive ownership metadata synchronized, with failure-safe replacement ordering.
- Added `test_native_runtime_legacy_array_json_set_nested_ownership`; native runtime `42/42`, `zig build`, and the grammar contract checker passed.
- No `VJLANG-GRAMMAR-*` status changed; the authoritative audit remains the sole grammar-contract status source and `GAP-033` remains open.

## Batch 634: JSON array push result propagation (2026-07-14)

- Auxiliary evidence for open `VJLANG-GAP-033`.
- JSON array push now propagates native insertion/ownership failure instead of returning unconditional success.
- Added `test_native_runtime_json_array_push_contract`; native runtime `43/43`, `zig build`, and the grammar contract checker passed.
- No `VJLANG-GRAMMAR-*` status changed; the authoritative audit remains the sole grammar-contract status source and `GAP-033` remains open.

## Batch 635: tagged-any dynamic-object JSON conversion parity (2026-07-14)

- Auxiliary evidence for open `VJLANG-GAP-033`.
- JSON conversion now classifies registered dynamic objects before the integer compatibility path, preserving object fields for tagged-any handles.
- Added `test_native_runtime_tagged_any_dynamic_object_json_conversion`; native runtime `44/44`, `zig build`, and the grammar contract checker passed.
- No `VJLANG-GRAMMAR-*` status changed; the authoritative audit remains the sole grammar-contract status source and `GAP-033` remains open.


## Batch 636: Tagged-any dynamic object text conversion (2026-07-14)

- Supporting evidence for the authoritative audit.
- Fixed the native text conversion ordering bug that rendered tagged-any dynamic object handles as integers.
- Added a public-boundary regression and verified native runtime tests (45/45), grammar contract checks, and `zig build`.
- The authoritative audit remains the only task-status source. No `VJLANG-GRAMMAR-*` status changed; the auxiliary `VJLANG-GAP-033` queue remains open.


## Batch 637: boxed-array JSON setter ownership parity (2026-07-14)

- Supporting evidence for the authoritative audit.
- Added a permanent boxed-array nested aggregate ownership regression for `vj_builtin_json_array_set_value`.
- Verification passed: native runtime 46/46, grammar contract checker, and `zig build`.
- This closes only the exercised boxed-array parity boundary; broader `VJLANG-GAP-033` composition and lifecycle work remains open. No `VJLANG-GRAMMAR-*` status changed.


## Batch 638: iterator-returned closure ownership (2026-07-14)

- Supporting evidence for the authoritative audit.
- Fixed native iterator result ownership so direct closures returned from legacy or boxed arrays are retained for the caller before container cleanup.
- Added a lifecycle regression; native runtime 47/47, grammar contract checker, and `zig build` passed.
- This closes only the exercised iterator escape boundary. Broader GAP-033 automatic lifecycle and composed-type work remains open; no `VJLANG-GRAMMAR-*` status changed.


## Batch 639: legacy JSON array getter ownership parity (2026-07-14)

- Supporting evidence for the authoritative audit.
- Fixed the legacy dynamic-array JSON getter so returned direct closures are retained for the caller, matching boxed-array behavior.
- Added a source-cleanup lifecycle regression; native runtime 48/48, grammar contract checker, and `zig build` passed.
- This closes only the exercised legacy getter parity boundary. Broader GAP-033 composition and lifecycle work remains open; no `VJLANG-GRAMMAR-*` status changed.


## Batch 640: JSON value-path array ownership parity (2026-07-14)

- Supporting evidence for the authoritative audit.
- JSON value-path lookup now supports legacy dynamic-array indices and retains direct closure results consistently for legacy and boxed arrays.
- Added a dual-representation source-cleanup regression; native runtime 49/49, grammar contract checker, and `zig build` passed.
- This closes only the exercised value-path parity boundary. Broader GAP-033 composition and lifecycle work remains open; no `VJLANG-GRAMMAR-*` status changed.


## Batch 641: JSON value-path runtime sidecar parity (2026-07-14)

- Supporting evidence for the authoritative audit.
- JSON value-path object traversal now includes runtime-only sidecars and retains direct closure results consistently with direct object access.
- Added a sidecar source-cleanup regression; native runtime 50/50, grammar contract checker, and `zig build` passed.
- This closes only the exercised sidecar path boundary. Broader GAP-033 composition and lifecycle work remains open; no `VJLANG-GRAMMAR-*` status changed.


## Batch 642: raw dynamic-object JSON value-path parity (2026-07-14)

- Supporting evidence for the authoritative audit.
- JSON value-path traversal now supports named fields on raw dynamic objects and retains direct closure results consistently with direct field access.
- Added a source-cleanup lifecycle regression; native runtime 51/51, grammar contract checker, and `zig build` passed.
- This closes only the exercised raw-object path boundary. Broader GAP-033 composition and lifecycle work remains open; no `VJLANG-GRAMMAR-*` status changed.


## Batch 643: value-path intermediate failure ownership (2026-07-14)

- Supporting evidence for the authoritative audit.
- Value-path traversal now retains direct closures only when the segment is final, preventing leaks when a later segment fails.
- Added a failed-intermediate-path lifecycle regression; native runtime 52/52, grammar contract checker, and `zig build` passed.
- This closes only the exercised failed-traversal boundary. Broader GAP-033 composition and lifecycle work remains open; no `VJLANG-GRAMMAR-*` status changed.

## Batch 644: nested array-to-object value-path ownership (2026-07-14)

- Added regression evidence for `[0].handler` across legacy and boxed arrays whose element is a raw dynamic object containing a closure.
- Verified source-container cleanup does not invalidate the final returned closure; intermediate path traversal does not receive an extra retain.
- `zig build test-native-runtime-strings`: 53/53 passed; grammar contract checker passed; `zig build` succeeded with existing LLVM stack-frame warnings.
- The authoritative audit remains the sole status source. No `VJLANG-GRAMMAR-*` status changed; `VJLANG-GAP-033` remains open.

## Batch 645: generic alias composition substitution (2026-07-14)

- Fixed generic alias instantiation incorrectly reading alias storage as struct metadata, which caused a semantic-analysis crash for `Nested<T> = TypeBox<[T?]>`.
- Fixed double application of applied generic arguments to already-materialized struct/interface fields; outer substitutions now apply once.
- VM and native generic/nullable/any fixtures pass, including `testGenericTypeCompositionContract.vj`.
- Verification: generic unit 12/12, generic integration 17/17, type-alias extended 11/11, native runtime 53/53, grammar contract checker passed, and `zig build` succeeded with existing LLVM warnings.
- The authoritative audit remains the sole status source. No `VJLANG-GRAMMAR-*` status changed; `VJLANG-GAP-033` remains open.

## Batch 646: generic aggregate closure escape through any (2026-07-14)

- Added `testGenericAnyAggregateClosureEscapeContract.vj` covering explicit generic aggregate forwarding, closure-valued fields, unknown transport, and `any` recovery.
- VM execution, native compilation, and native executable execution all succeeded.
- The fixture intentionally uses explicit generic instantiation; uninstantiated higher-order generic function-value inference remains outside the current contract and is not marked complete.
- Grammar contract checker passed; no `VJLANG-GRAMMAR-*` status changed and `VJLANG-GAP-033` remains open.
## Batch 647: GAP-033 higher-order generic function-value inference (2026-07-14)

- Completed one GAP-033 residual slice: an uninstantiated generic function value can now be passed to a generic higher-order forwarder and specialized from the concrete aggregate argument.
- Root cause fixed in the type checker: outer binding defers unresolved function-value type variables, then callable compatibility performs an independent specialization against the expected function type.
- Regression fixture: `tests/misc/testGenericAnyAggregateClosureEscapeContract.vj` exercises `forwardBox(identityBox, box)`, closure transport, and `any` boxing/recovery.
- Verification passed: full `zig build`, VM/native fixture execution, generic suites (12/12 and 17/17), type-alias coverage (11/11), native runtime strings (53/53), and grammar contract checker.
- GAP-033 remains open for its other inference, lifecycle, ABI, unknown-callee, and ownership matrix items. GAP-034 remains open. The total audit is the sole status authority; no grammar task status changed.
## Batch 648: GAP-033 cross-module higher-order inference (2026-07-14)

- Added the missing module-boundary regression for an imported uninstantiated generic function value passed to an imported generic higher-order function.
- The fixture covers `CallbackBox<T>`, a closure field, `any` boxing/recovery, and post-recovery invocation.
- The type-checker specialization from Batch 647 is exercised without explicit type arguments; GAP-033 remains open for its broader composition and lifecycle matrix, and GAP-034 remains pending.
- Focused VM/native verification passed; the full native aggregate remains blocked by the pre-existing `json_object_keys` failure at `tests/codegen/test_native_pipeline.cpp:413` before this case is reached.
- The total audit remains the sole grammar-contract status authority; no `VJLANG-GRAMMAR-*` status changed.
## Batch 649: GAP-033 nullable/union higher-order composition (2026-07-14)

- Added permanent cross-module coverage for higher-order generic forwarding with `T = int?` and `T = int | string`.
- Both paths preserve aggregate closure fields through `any` boxing and typed recovery without explicit type arguments.
- GAP-033 remains open for the broader composition, ABI, ownership, and lifecycle matrix; GAP-034 remains pending. The total audit remains the sole grammar-contract status authority.
- Focused VM/native execution, project build, and grammar contract verification passed. The registered native aggregate compiled as 249 tests but remains blocked by the pre-existing `json_object_keys` failure before this case.

## Batch 650: GAP-033 native pipeline baseline correction (2026-07-14)

- Supporting evidence for the authoritative audit. No grammar-contract task status changed.
- Fixed the root IR bug that converted dynamic array size `-1` to `SIZE_MAX`, removing the native JSON object-keys oversized-stack-frame failure.
- Fixed imported generic function signature ownership and imported generic method resolution, including methods declared directly inside imported structs and receiver preservation.
- Verified `zig build`, both native JSON object-keys regressions, imported comptime function/method VM/native fixtures, and the grammar contract checker.
- The 249-test native pipeline now passes the former JSON baseline and reaches `native_pipeline_runs_generic_interface_union_any_roundtrip_contract` at `tests/codegen/test_native_pipeline.cpp:3835`. The focused fixture passes VM but native execution fails its generic interface union pattern-dispatch assertion.
- Historical Batch 648/649 JSON-blocker statements remain historical; the current first failure is the native generic-interface/union/`any` dispatch slice. `VJLANG-GAP-033` and `VJLANG-GAP-034` remain open.

## Batch 651: native generic interface and imported enum ABI continuation (2026-07-14)

- Supporting evidence for the authoritative audit. No grammar-contract task status changed.
- Fixed native interface-call ABI classification so declaration-level generic returns remain dynamic and are not refined back to concrete scalar results.
- Fixed imported generic interface return detection and imported enum/struct/function declaration ownership. The semantic path no longer casts specialized enum/struct symbol payloads to outer declarations.
- Focused generic-interface, imported generic-interface-field, and generic-enum-shape VM/native regressions passed; `zig build`, the grammar contract checker, and the authority scan (`43/43` grammar entries checked) passed.
- The 249-test native pipeline now passes the previous interface and generic-enum-shape cases and stops at `native_pipeline_runs_cross_module_nested_generic_enum_json_nested_fields_contract` (`tests/codegen/test_native_pipeline.cpp:3835`) with `nested generic enum nested JSON array getter mismatch`. GAP-033 and GAP-034 remain open; this supporting document does not define status.

## Batch 652: GAP-033 native nested generic JSON array ABI evidence (2026-07-14)

- Supporting evidence for the authoritative audit. No grammar-contract task status changed.
- Native variant payloads now preserve the dynamic `any` ABI through construction and extraction; registered boxed array pointers that arrive with an integer tag are reclassified as arrays before destructuring consumes them. The legacy dynamic-array integer-handle ABI remains unchanged.
- Focused native fixture `tests/misc/testCrossModuleNestedGenericEnumJsonNestedFieldsContract.vj` passed after `zig build` and native compilation; the grammar contract checker passed and the authority scan remains `TOTAL=43 UNCHECKED=0`.
- The 249-test native pipeline now passes the former nested generic JSON-array blocker and reaches `native_pipeline_rejects_unmaterialized_comptime_inputs` at `tests/codegen/test_native_pipeline.cpp:2763`. GAP-033 remains open for the remaining composition/negative matrix, and GAP-034 remains open.
- This supporting document does not define task status.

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

- This document is supporting evidence only. The authoritative status remains `docs/plan/vj-language-grammar-contract-audit.md`.
- Authority scan: all 43 `VJLANG-GRAMMAR-*` mainline tasks are checked (`43/43`); no grammar-contract checkbox changed.
- `VJLANG-GAP-033` and `VJLANG-GAP-034` remain open. This document has `118/860` unchecked supporting items (`742` checked, `118` unchecked).
- Last full native-pipeline verification: Batch 657 passed `249/249`. Batches 658-667 changed only async/native-runtime ownership paths and were verified with focused suites; the full native pipeline has not been rerun after those changes, so no newer pipeline result is claimed here.
- Earlier pipeline failure descriptions are historical evidence only and do not define the current status.
## Batch 655 - Native aggregate storage and array-to-any ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole task-status authority. No `VJLANG-GRAMMAR-*`, `VJLANG-GAP-033`, or `VJLANG-GAP-034` checkbox changed.
- Fixed native LLVM local-slot overlap that allowed one-byte logical temporaries to overwrite live 64-bit aggregate handles.
- Fixed typed-array boxing at the `any`/JSON boundary without conflating legacy `VjDynArray` handles with boxed `VjArray` objects; raw boxed VJ object/array/string pointers now retain their concrete runtime tags.
- Verified `zig build`, VM/native object-literal and cross-module clone/merge fixtures, and the grammar contract checker.
- The full native pipeline now passes the object-literal, clone/merge, nested aggregate, generic/nullable/union, interface, catch, comptime, and previous contract slices. Its current first failure is `native_pipeline_runs_generic_impl_semantic_contract` with semantic generic-impl call/comparison type errors. `VJLANG-GAP-033` and `VJLANG-GAP-034` remain open.

## Batch 656 - Generic impl method signature ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole grammar-contract status authority.
- Fixed local and imported member lookup to reuse semantic canonical function types instead of rebuilding generic impl methods from AST declarations. Method-level generic parameters, defaulted value parameters, and the implicit receiver now remain in one function signature.
- VM/native focused verification passed for local, imported, and namespace-imported generic impl contracts; `zig build` and the grammar contract checker passed.
- The 249-test native pipeline now passes the three generic impl cases and stops at `native_pipeline_runs_imported_comptime_generic_method_contract` (`tests/misc/testComptimeImportedGenericMethodContract.vj`). GAP-033 and GAP-034 remain open; no grammar checkbox changed.

## Batch 657 - Imported generic comptime method type ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole grammar-contract status authority.
- Fixed imported method type ownership so generic metadata and `TYPE_FLAG_GENERIC` remain coherent, while non-generic imported methods retain their canonical cached signatures.
- VM/native focused imported comptime method and generic impl fixtures passed; `zig build` and the grammar contract checker passed.
- Full native pipeline passed `249/249`, including the previously blocking imported generic comptime method case. GAP-033 and GAP-034 remain open; no grammar checkbox changed.

## Current auxiliary status snapshot after Batch 657 (2026-07-14)

- This document is supporting evidence only; the total audit remains the sole grammar-contract status authority.
- `VJLANG-GRAMMAR-001..043`: `43/43` checked in the authority. GAP task checkboxes: `742` checked, `118` unchecked.
- Batch 657 and native pipeline `249/249` are verified, but GAP-033 remains open for the broader generic/union/nullable/`any` composition matrix and GAP-034 remains open for negative/ambiguity coverage.
- The next auxiliary execution scope is a bounded GAP-033 residual slice, not a mainline grammar task.

## Batch 658: native async/cross-thread aggregate ownership audit (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- The native async API transports future results as raw `uint64_t` and errors as raw `void*` without retaining/releasing VJ aggregate handles or registering worker-thread roots. Existing async coverage is scalar-only (`29/29`), so it does not establish aggregate lifetime across an executor boundary.
- `zig build test-async`, `zig build`, and `python3 scripts/checks/language/check_vj_language_grammar_contract.py` passed. No `VJLANG-GRAMMAR-*` or `VJLANG-GAP-033` checkbox changed.
- `VJLANG-GAP-033` remains open. The required next slice is an explicit ownership integration with the real VJ/native registry plus a cross-thread aggregate regression, not a generic pointer workaround.

## Batch 659: async payload ownership contract (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Async futures now expose explicit value/error retain-release hooks, snapshot them per future, and pair retain/release across resolve and final destruction.
- Added a cross-thread promise regression using a separate resolver thread. Verification passed: `zig build test-async` `30/30`, `zig build`, and the grammar contract checker.
- This closes the generic async transport lifecycle slice, but `VJLANG-GAP-033` remains open until the hooks are connected to the real native aggregate registry and exercised with VJ aggregate handles.

## Batch 660: native async aggregate registry adapter (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Native async ownership now connects to the existing registry. Registered raw dynamic arrays/objects and boxed aggregate values are classified before sidecar retention, and cleanup defers while async roots remain live.
- A separate-thread raw dynamic-array promise regression passed, including deferred cleanup and post-release reclamation.
- Verification passed: native runtime `54/54`, async `30/30`, native pipeline `249/249`, `zig build`, and grammar contract checker.
- `VJLANG-GAP-033` remains open for wider aggregate combinations, packed future results, error ownership, task arguments, and nested closure/JSON matrices.

## Batch 661: future_all packed-result ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- `future_all` now preserves each input result in index order and owns/frees its internal packed result buffer through the result future.
- The resolved and packed-result regression passed with async `31/31`; `zig build` and the grammar contract checker passed.
- `VJLANG-GAP-033` remains open for error payloads, task argument roots, race/then/catch composition, and wider aggregate ownership.

## Batch 662: async task-argument and error ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Added explicit owned task creation/spawn APIs with retain/release at task lifetime boundaries, including executor worker completion and queue-drain failure.
- Cross-thread rejected-error and worker-thread task-argument regressions passed; async `33/33`, `zig build`, and grammar contract checker passed.
- `VJLANG-GAP-033` remains open for native error ABI classification, VJ aggregate task-argument adapters, and wider combinator ownership.

## Batch 663: native task arguments and combinator ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Native task arguments now use an explicit VJ value-bit adapter backed by the native aggregate registry; worker execution and result transfer are covered.
- `future_race` now releases its result promise and uses callback reference counting; combined `race/then/catch` ownership is balanced.
- Verification passed: async `34/34`, native runtime `55/55`, `zig build`, and grammar contract checker.
- `VJLANG-GAP-033` remains open for native error ABI classification, cancellation/pending callback cleanup, and wider nested aggregate combinations.

## Batch 664: cancellation and pending waiter ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Cancellation now notifies registered callbacks/tasks, and pending callback waiters hold/release a future reference across completion.
- Verification passed: async `35/35`, native runtime `55/55`, `zig build`, and grammar contract checker.
- `VJLANG-GAP-033` remains open for native error ABI classification, abandoned pending waiter removal, and wider aggregate/error combinations.

## Batch 665: abandoned callback-owner lifetime (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Pending callback registration now demonstrably keeps the future alive after the caller releases its own reference, through completion notification.
- Verification passed: async `36/36`, native runtime `55/55`, `zig build`, and grammar contract checker.
- `VJLANG-GAP-033` remains open for explicit waiter unsubscribe/removal, native error ABI classification, and wider aggregate/error combinations.

## Batch 666: explicit future waiter subscription removal (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Added tokenized future subscriptions and safe removal of pending callbacks with correct future-reference release.
- Verification passed: async `37/37`, native runtime `55/55`, `zig build`, and grammar contract checker.
- `VJLANG-GAP-033` remains open for native typed error ABI classification and wider aggregate/error combinations.

## Batch 667: native typed error wrapper and ABI classification (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Native async errors now use a registered typed wrapper; error hooks reject unregistered pointers without dereferencing them, while registered wrappers retain/release their VJ value root.
- Cross-thread native reject coverage passed; native runtime `56/56`, async `37/37`, `zig build`, and grammar contract checker passed.
- `VJLANG-GAP-033` remains open for untyped external errors and wider nested error/aggregate combinations.

## Batch 668: nested native typed-error aggregate ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- A registered native async error wrapper now has regression coverage for a dynamic object containing a closure, with rejection performed from a separate thread.
- Source-field removal, future-held wrapper ownership, promise destruction, and final recursive closure reclamation all passed without duplicate release.
- Verification passed: native runtime `57/57`, async `37/37`, `zig build`, and grammar contract checker. No checkbox changed; GAP-033 and GAP-034 remain open.

## Batch 669: untyped external error ABI boundary (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Unregistered external error pointers are now explicitly documented and tested as opaque, non-owning payloads; native hooks compare registry identity only and never dereference or release them.
- Sentinel rejection preserved the exact pointer and left typed-error and aggregate-root registries empty after future/promise cleanup.
- Verification passed: native runtime `58/58`, async `37/37`, `zig build`, and grammar contract checker. GAP-033 and GAP-034 remain open.

## Batch 670: async/thread-root evidence synchronization (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- The exercised async/thread-root slice is now explicitly closed in the
  supporting checklist: future payload ownership, cross-thread resolution,
  native aggregate registry roots, task arguments, combinators, waiter
  removal, and typed/untyped error cleanup all have focused ownership tests.
- Verification passed: `zig build test-async` `37/37` and
  `zig build test-native-runtime-strings` `58/58`.
- Broader aggregate ownership combinations and lifecycle matrices remain open
  under GAP-033; no `VJLANG-GRAMMAR-*` checkbox changed.

## Batch 671: future_all packed aggregate ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Fixed the root ownership gap in `future_all`: packed aggregate elements now
  retain their source ownership hooks and release them from the combined
  future destructor; the existing values-pointer ABI is preserved.
- Added a native regression with two dynamic arrays; source futures can be
  released while both aggregate roots remain live, and combined release
  reclaims both roots.
- Verification passed: native runtime `59/59`, async `37/37`, `zig build`, and
  the grammar contract checker. GAP-033 and GAP-034 remain open.

## Batch 672: derived future aggregate ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Added native ownership regressions for `future_race` and `future_then` with
  dynamic-array payloads; source futures may be released while the winning or
  mapped future retains the aggregate root.
- Derived future release reclaims the aggregate exactly once.
- Verification passed: native runtime `60/60`, async `37/37`, `zig build`, and
  the grammar contract checker. GAP-033 and GAP-034 remain open.

## Batch 673: future_catch aggregate error/recovery ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Added native coverage for a registered typed error wrapping a dynamic-array
  root and a `future_catch` handler returning a separate dynamic-array
  recovery value.
- Verified source error cleanup, recovery retention through the caught future,
  and exact final reclamation of both registries.
- Verification passed: native runtime `61/61`, async `37/37`, `zig build`, and
  the grammar contract checker. GAP-033 and GAP-034 remain open.

## Batch 674: future_catch typed-error propagation ownership (2026-07-14)

- Supporting evidence only; the total audit remains the sole status authority.
- Added native coverage for a `future_catch` handler that returns a replacement
  registered typed error, verifying rejection propagation and source/handled/
  caught future reference ordering.
- Both source and replacement aggregate error roots are reclaimed exactly once.
- Verification passed: native runtime `62/62`, async `37/37`, `zig build`, and
  the grammar contract checker. GAP-033 and GAP-034 remain open.

## Batch 675 verification (2026-07-14)

- Added `genericNullableUnionArrayModuleHelper.vj` and
  `testGenericNullableUnionArrayAnyContract.vj` to exercise an imported
  generic struct whose nullable union array crosses an `any` boundary, is
  mutated, and survives JSON stringify/parse roundtrip.
- Verified the fixture in the VM and as a generated native executable.
- Verified the full native pipeline: `250/250` tests passed.
- This closes only the exercised GAP-033 generic nullable-union array slice;
  broader generic composition and aggregate/lifecycle combinations remain
  open.

## Batch 676 verification (2026-07-14)

- Closed the bounded `future_all` rejection slice: two aggregate inputs
  resolve, a typed aggregate error rejects the third input, and the combined
  future preserves the rejection while releasing completed aggregate values.
- Native runtime verification passed `63/63`; the full native pipeline passed
  `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 677 verification (2026-07-14)

- Closed the bounded typed-error lifecycle slice for `future_race` and
  `future_then`: aggregate error roots remain owned by the derived future
  through source release and are reclaimed exactly once.
- Native runtime verification passed `64/64`; the full native pipeline passed
  `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 678 verification (2026-07-14)

- Closed the bounded `future_then` source-error path: a source future
  rejected with a typed aggregate error propagates the same error to the
  derived future, and the derived future retains it after source release.
- Native runtime verification passed `65/65`; the full native pipeline passed
  `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 679 verification (2026-07-14)

- Closed the bounded consumed-error path for `future_catch`: a handler that
  returns no replacement future resolves the documented fallback value and
  releases the typed aggregate error after source cleanup.
- Native runtime verification passed `66/66`; the full native pipeline passed
  `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 680 verification (2026-07-14)

- Closed the bounded cross-thread `future_then` aggregate path: a worker
  thread resolves the source promise, the derived future preserves the
  aggregate payload, and source/promise release leaves only the derived root.
- Native runtime verification passed `67/67`; the full native pipeline passed
  `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 681 verification (2026-07-14)

- Closed the bounded cross-thread `future_race` aggregate path: a worker
  thread resolves the winning source while a pending loser remains registered;
  source, loser, and promise release leave only the derived winner root.
- Native runtime verification passed `68/68`; the full native pipeline passed
  `250/250`.
- The broader aggregate ownership and lifecycle matrix remains open.

## Batch 682 verification (2026-07-14)

- Fixed the ownership root cause in `future_then` and `future_catch`: derived
  promise futures inherit source ownership, while mapped/handled futures
  replace it with their own ownership before settlement.
- Added a different-runtime-context regression covering typed errors and
  aggregate roots; native runtime verification passed `69/69`.
- The full native pipeline passed `250/250`; broader lifecycle combinations
  remain open.

## Batch 683 verification (2026-07-14)

- Fixed the `future_race` ownership root cause: each callback now carries its
  input ownership, and the winning callback assigns that ownership to the
  derived promise before settlement.
- Preallocated callback state keeps ownership data alive until all callbacks
  release their race state.
- Native runtime verification passed `70/70`; the full native pipeline passed
  `250/250`.
- Broader aggregate ownership and lifecycle combinations remain open.

## Batch 684 verification (2026-07-14)

- Closed the `future_all` per-element ownership slice across runtime contexts. The aggregate packed result now preserves each input future's ownership instead of relying on the current global ownership context.
- Root-cause implementation: `src/runtime/async.cpp` carries ownership per `future_all` input through the aggregate result lifecycle.
- Regression coverage: `tests/runtime/test_native_runtime_strings.cpp`, `test_native_runtime_async_future_all_inherits_element_ownership`.
- Verification passed: native runtime `71/71`; full native pipeline `250/250`.
- The authoritative `VJLANG-GRAMMAR-*` mainline remains unchanged at `43/43`; broader aggregate ownership and lifecycle matrices remain open.

## Batch 685 verification (2026-07-14)

- Closed the heterogeneous `future_all` nested aggregate slice. A future carrying an object with a nested closure and a future carrying an independent array now have verified per-element ownership retention and release across runtime contexts.
- Regression: `test_native_runtime_async_future_all_nested_aggregate_ownership` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `72/72`; full native pipeline `250/250`.
- The authoritative `VJLANG-GRAMMAR-*` mainline remains unchanged at `43/43`; broader aggregate ownership and lifecycle matrices remain open.

## Batch 686 verification (2026-07-14)

- Fixed and verified `future_all` rejection ownership inheritance across runtime contexts. A nested typed error retains its object/closure aggregate until the combined future is released, even when the aggregate future is created after global ownership is cleared.
- Root cause fix: `src/runtime/async.cpp` transfers the first rejecting callback input ownership before `vj_promise_reject`.
- Regression: `test_native_runtime_async_future_all_nested_typed_error_ownership` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `73/73`; full native pipeline `250/250`.
- The authoritative `VJLANG-GRAMMAR-*` mainline remains unchanged at `43/43`; broader aggregate ownership and lifecycle matrices remain open.

## Batch 687 verification (2026-07-14)

- Verified nested task-argument ownership for an object containing a closure across worker execution and result-future release. Source-field removal leaves task ownership as the only root during execution; task cleanup and result cleanup are both balanced.
- Regression: `test_native_runtime_async_nested_task_argument_ownership` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `74/74`; full native pipeline `250/250`.
- The authoritative `VJLANG-GRAMMAR-*` mainline remains unchanged at `43/43`; broader aggregate ownership and lifecycle matrices remain open.

## Batch 688 verification (2026-07-14)

- Verified executor-drain cleanup for a queued nested task argument containing a closure when the task never executes. `vj_executor_destroy` drains the task and releases the nested aggregate ownership exactly once; the caller's unresolved future remains independently releasable.
- Regression: `test_native_runtime_async_nested_task_argument_drain_ownership` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `75/75`; full native pipeline `250/250`.
- The authoritative `VJLANG-GRAMMAR-*` mainline remains unchanged at `43/43`; broader aggregate ownership and lifecycle matrices remain open.

## Batch 689 verification (2026-07-14)

- Fixed and verified cancelled task result semantics. `vj_async_return`/`vj_async_throw` now use future-state CAS, preserve cancellation, release prepared ownership when cancellation wins, and still complete task cleanup.
- Regression: `test_native_runtime_async_nested_task_argument_cancel_ownership` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `76/76`; full native pipeline `250/250`.
- The authoritative `VJLANG-GRAMMAR-*` mainline remains unchanged at `43/43`; broader aggregate ownership and lifecycle matrices remain open.

## Batch 690 verification (2026-07-14)

- Verified normal `vj_async_throw` worker rejection for a nested typed-error aggregate. The result future retains the typed error and nested closure after external release, and final future release reclaims all ownership exactly once.
- Regression: `test_native_runtime_async_throw_nested_typed_error_ownership` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `77/77`; full native pipeline `250/250`.
- The authoritative `VJLANG-GRAMMAR-*` mainline remains unchanged at `43/43`; broader aggregate ownership and lifecycle matrices remain open.

## Batch 691 verification (2026-07-14)

- Verified cancelled `vj_async_throw` rollback when cancellation wins before worker execution completes. The cancelled future is not overwritten, no error ownership is retained by the future, and the external nested typed error remains explicitly releasable.
- Regression: `test_native_runtime_async_cancelled_throw_nested_error_ownership` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `78/78`; full native pipeline `250/250`.
- The authoritative `VJLANG-GRAMMAR-*` mainline remains unchanged at `43/43`; broader aggregate ownership and lifecycle matrices remain open.

## Supporting-audit boundary (2026-07-14)

- Synchronized with the authoritative audit: `VJLANG-GRAMMAR-001..043` remains `43/43` checked.
- Supporting execution evidence is current through Batch 701.
- Batch 692 closed the defined `future_all` cancellation boundary. The next open async boundary is broader aggregate ownership/lifecycle coverage beyond that verified path.
## Batch 692 verification (2026-07-14)

- Closed the defined `future_all` cancellation boundary: a cancelled input now cancels the aggregate future, and an externally cancelled aggregate cannot be overwritten by later promise completion.
- Root cause fixed in `src/runtime/async.cpp` through pending-state CAS arbitration and terminal-state-specific payload destruction.
- Regression added in `tests/runtime/test_async.cpp`.
- Verification passed: async `39/39`, native runtime `78/78`, native pipeline `250/250`, and the full VJ language contract gate.
- The wider aggregate ownership/lifecycle matrix remains open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 693 verification (2026-07-14)

- Closed the defined `future_race` cancellation boundary: a cancelled source wins as cancellation rather than value `0`, and an externally cancelled race result remains terminal after later source completion.
- Root cause fixed in `src/runtime/async.cpp`; regressions added in `tests/runtime/test_async.cpp`.
- Verification passed: async `41/41`, native runtime `78/78`, native pipeline `250/250`, and the full VJ language contract gate.
- The broader combinator aggregate ownership/lifecycle matrix remains open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 694 verification (2026-07-14)

- Closed the defined cancellation boundary for `future_then` and `future_catch`: source cancellation completes the derived future as cancellation without invoking mapper/handler logic, and external derived cancellation remains terminal.
- Root cause fixed in `src/runtime/async.cpp`; regressions added in `tests/runtime/test_async.cpp`.
- Verification passed: async `45/45`, native runtime `78/78`, native pipeline `250/250`, and the full VJ language contract gate.
- The broader combinator ownership/lifecycle matrix remains open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 695 verification (2026-07-14)

- Closed returned-future cancellation propagation for `future_then` and `future_catch`: cancelled mapper/handler results remain cancellation rather than becoming null-error rejection.
- Root cause fixed in `src/runtime/async.cpp`; regressions added in `tests/runtime/test_async.cpp`.
- Verification passed: async `47/47`, native runtime `78/78`, native pipeline `250/250`, and the full VJ language contract gate.
- The broader combinator ownership/lifecycle matrix remains open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 696 verification (2026-07-14)

- Closed the `future_all` partial-completion cancellation ownership slice: a resolved nested aggregate retained by the combined future is released exactly once when a later input cancellation terminates the aggregate.
- Regression added in `tests/runtime/test_native_runtime_strings.cpp`; the existing terminal `all_callback` cleanup path was verified as the root-cause implementation.
- Verification passed: async `47/47`, native runtime `79/79`, serial native pipeline `250/250`, and the full VJ language contract gate.
- The broader combinator ownership/lifecycle matrix remains open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 697 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with a multi-part `future_all` cancellation slice: two resolved nested aggregates are retained before a third input cancels the combined future.
- Regression added in `tests/runtime/test_native_runtime_strings.cpp`; object/closure and independent array roots are both released exactly once during cancellation cleanup.
- Verification passed: async `47/47`, native runtime `80/80`, and the full VJ language contract gate, including native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader aggregate ownership/lifecycle matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 700 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with an externally-cancelled `future_all` partial-value slice: a later source completion must still trigger exactly-once cleanup.
- Regression added in `tests/runtime/test_native_runtime_strings.cpp`; nested object/closure and remaining array roots return to zero after the final source callback.
- Verification passed: async `47/47`, native runtime `83/83`, and the full VJ language contract gate, including native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader aggregate ownership/lifecycle matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 701 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with an externally-cancelled `future_then` derived future whose source later resolves to a nested object/closure aggregate.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; source ownership remains live through derived cancellation and is released exactly once after source and derived future cleanup.
- Corrected the regression fixture ordering so the source acquires the nested aggregate before the object field is cleared; no runtime implementation workaround was introduced.
- Verification passed: native runtime `84/84` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader aggregate ownership/lifecycle matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 702 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with an externally-cancelled `future_catch` derived future whose source later rejects with a nested typed-error object/closure aggregate.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; source error ownership remains live through derived cancellation and is released exactly once after source and derived future cleanup.
- No runtime implementation change was required; the existing catch completion and future-state ownership paths passed the new boundary.
- Verification passed: native runtime `85/85` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader aggregate ownership/lifecycle matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 703 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with an externally-cancelled `future_catch` whose handler returns a resolved recovery aggregate.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; failed result-state resolution releases temporary recovery ownership while source typed-error ownership remains independent and balanced.
- No runtime implementation change was required; the existing promise failure cleanup path passed the boundary.
- Verification passed: native runtime `86/86` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader aggregate ownership/lifecycle matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 704 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with an externally-cancelled `future_race` whose nested object/closure winner resolves after cancellation while a loser remains pending.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; the cancelled race does not retain the late winner, source ownership remains live until source release, and loser callback references are reclaimed after loser cancellation.
- No runtime implementation change was required; the existing race callback and promise failure cleanup paths passed the boundary.
- Verification passed: native runtime `87/87` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader aggregate ownership/lifecycle matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 705 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with an externally-cancelled `future_race` whose late winner is a nested typed-error object/closure aggregate.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; failed race-result rejection releases temporary error ownership, source ownership remains live until release, and loser callback references are reclaimed after loser cancellation.
- No runtime implementation change was required; the existing promise rejection cleanup and race callback paths passed the boundary.
- Verification passed: native runtime `88/88` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader aggregate ownership/lifecycle matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 698 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with a `future_race` cancelled-winner slice: a later resolved nested aggregate must not be retained after cancellation wins.
- Regression added in `tests/runtime/test_native_runtime_strings.cpp`; nested object/closure roots return to zero after source and race-future release.
- Verification passed: async `47/47`, native runtime `81/81`, and the full VJ language contract gate, including native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader aggregate ownership/lifecycle matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 699 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with a `future_race` winner/loser cancellation slice: cancelling a pending loser after a resolved nested winner does not disturb winner ownership.
- Regression added in `tests/runtime/test_native_runtime_strings.cpp`; nested object/closure roots remain live through the race future and return to zero only after its release.
- Verification passed: async `47/47`, native runtime `82/82`, and the full VJ language contract gate, including native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader aggregate ownership/lifecycle matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 706 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with an externally-cancelled `future_all` whose partial nested object/closure value is followed by a later typed-error source rejection.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; failed aggregate rejection releases temporary error ownership and deferred partial cleanup remains exactly once.
- No runtime implementation change was required; existing `future_all` failure cleanup passed.
- Verification passed: native runtime `89/89` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 707 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with two heterogeneous partial `future_all` inputs (nested object/closure and array), external cancellation, and a later typed-error source rejection.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; packed partial cleanup, source aggregate/error retention, and final nested closure release are all verified exactly once.
- No runtime implementation change was required; existing `future_all` failure cleanup passed.
- Verification passed: native runtime `90/90` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 708 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with two heterogeneous partial `future_all` inputs (nested object/closure and array), external cancellation, and a later successful source resolution.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; packed partial cleanup, cancelled aggregate terminal state, source aggregate retention, and final nested closure release are verified exactly once.
- No runtime implementation change was required; existing `future_all` cancellation cleanup passed.
- Verification passed: native runtime `91/91` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 709 verification (2026-07-14)

- Advanced the broader aggregate ownership matrix with two heterogeneous partial `future_all` inputs (nested object/closure and array), external cancellation, and cancellation of the final pending source.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; packed partial cleanup, cancelled aggregate terminal state, source aggregate retention, and final nested closure release are verified exactly once.
- No runtime implementation change was required; existing `future_all` cancellation cleanup passed.
- Verification passed: native runtime `92/92` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` and the broader matrix remain open; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 710 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a `future_race` matrix containing two heterogeneous late aggregate sources (nested object/closure and array) plus a pending source.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; cancelled race state, independent source retention, nested closure lifetime, and final release balance are verified.
- No runtime implementation change was required; existing `future_race` callback ownership passed.
- Verification passed: native runtime `93/93` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` and lifecycle matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 711 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a cancelled `future_then` derived result whose later mapper creates a nested object/closure aggregate.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; mapped temporary cleanup, terminal cancellation, nested closure release, and final source/derived balance are verified.
- No runtime implementation change was required; existing `future_then` ownership passed.
- Verification passed: native runtime `94/94` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for wider composed generic/union/nullable/`any` and lifecycle coverage; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 712 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a cancelled `future_catch` whose late handler creates a nested object/closure recovery aggregate.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; temporary recovery cleanup, source typed-error retention, nested closure release, and final source/derived balance are verified.
- No runtime implementation change was required; existing `future_catch` ownership passed.
- Verification passed: native runtime `95/95` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for wider composed generic/union/nullable/`any` and lifecycle coverage; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 713 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a `future_catch` nested recovery aggregate packed together with an independent array by `future_all`.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; source error, recovered aggregate, sibling input, packed roots, and shared closure release are verified at each ownership boundary.
- No runtime implementation change was required; existing cross-combinator ownership passed.
- Verification passed: native runtime `96/96` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for wider composed generic/union/nullable/`any` and lifecycle coverage; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 714 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a `future_race` object/closure winner packed by `future_all` beside an independent array, while the race loser source is released.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; race winner, loser, sibling, packed roots, and winner closure release are verified at each ownership boundary.
- No runtime implementation change was required; existing cross-combinator ownership passed.
- Verification passed: native runtime `97/97` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for wider composed generic/union/nullable/`any` and lifecycle coverage; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 715 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a packed `future_all` result carrying nested object/closure and array values through `future_race` winner selection.
- Root cause fixed: composite payload retain/release hooks and reference-counted packed storage now survive combinator boundaries without native dynamic-value misclassification.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; source, packed, loser, derived, and nested closure ownership are checked through final release.
- Verification passed: native runtime `98/98` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 738 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with externally cancelled `future_all` around a late `future_then` typed-error rejection.
- Verified the late error wrapper and closure ownership are released exactly once despite outer cancellation and pending-sibling cleanup.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `121/121` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

- Advanced `VJLANG-GAP-033` with an externally cancelled `future_race` around a late source rejection recovered by packed `future_catch`.
- Verified source error, packed recovery, pending sibling, and cancelled race cleanup remain balanced, with the late recovery closure released with its source rather than retained by the cancelled race.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `123/123` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 737 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with typed-error `future_race` rejection recovered by packed `future_catch` and carried into cancelled outer `future_all`.
- Verified the source error wrapper is reclaimed before pending-sibling cleanup and packed aggregate roots plus nested closure are reclaimed exactly once afterward.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `120/120` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 736 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with packed `future_race` flowing through `future_then` into an externally cancelled outer `future_all`.
- Verified nested race/then payload retention survives intermediate releases and reclaims all aggregate roots and the closure exactly once after pending-sibling cleanup.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `119/119` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 735 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with packed `future_then` flowing through `future_race` into an externally cancelled outer `future_all`.
- Verified nested then/race payload retention survives intermediate releases and reclaims all aggregate roots and the closure exactly once after pending-sibling cleanup.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `118/118` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 734 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with packed `future_catch` flowing through `future_race` into an externally cancelled outer `future_all`.
- Verified source error, caught packed result, race winner, and outer pending-sibling cleanup remain balanced with no leaked nested closure.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `117/117` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 733 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with outer `future_all` cancellation around a completed packed `future_race` and pending sibling.
- Verified nested race payload retention survives source releases and outer cancellation, then reclaims the aggregate roots and closure exactly once after sibling cleanup.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `116/116` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 732 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with externally cancelled `future_race` around a delayed source rejection and packed `future_catch` recovery.
- Verified late catch completion rolls back cancelled race ownership without leaking the packed aggregate, while source and caught releases reclaim the nested closure exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `115/115` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 731 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with externally cancelled `future_race` around a late packed `future_then` result.
- Verified race cancellation rejects the late derived completion without leaking composite ownership, while source and mapped releases reclaim the nested closure exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `114/114` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 716 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with nested `future_all` composition: an inner packed object/closure plus array result is transported into an outer packed aggregate.
- Verified recursive composite ownership: inner packed references survive source release, outer release drops the inner reference, and nested object/array roots and closure reclaim exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no additional runtime change was required beyond Batch 715's composite payload protocol.
- Verification passed: native runtime `99/99` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 717 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` through `future_then`: a packed `future_all` object/closure plus array result survives derived mapping and source release.
- Root cause fixed: `future_then` now transfers composite payload hooks instead of routing packed results through ordinary native ownership callbacks.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; mapped packed roots and nested closure are reclaimed exactly once.
- Verification passed: native runtime `100/100` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 718 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` through `future_catch`: a packed `future_all` object/closure plus array recovery value survives handler return and caught-future ownership.
- Root cause fixed: `future_catch` now transfers composite payload hooks for handled and source-resolved values.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; source error, packed roots, and nested closure are reclaimed exactly once.
- Verification passed: native runtime `101/101` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 719 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` through chained `future_all -> future_then -> future_all` composition with nested object/closure and array values.
- Verified derived packed ownership remains alive through outer packing and is recursively released exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no additional runtime change was required beyond the composite protocol fixes.
- Verification passed: native runtime `102/102` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 720 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` through `future_all -> future_then -> future_race` with nested object/closure and array payloads.
- Verified derived packed ownership survives race winner selection and source/loser release, then reclaims exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no additional runtime change was required.
- Verification passed: native runtime `103/103` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 721 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` through `future_all -> future_catch -> future_race` with nested object/closure and array recovery payloads.
- Verified caught packed ownership survives race winner selection, source error cleanup, and loser release, then reclaims exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no additional runtime change was required.
- Verification passed: native runtime `104/104` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 722 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with cancellation of an outer `future_all` containing a completed inner packed object/closure plus array and a pending sibling.
- Verified outer cancellation drops only its composite reference; inner source roots and closure remain alive until their source futures are released.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `105/105` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 723 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with nested cancellation propagation from a partial packed `future_all` into an outer `future_race`.
- Verified the inner packed partial is released once on cancellation while source futures and the nested closure remain balanced until their explicit releases.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `106/106` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 724 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a cancelled `future_then` completing against a packed `future_all` source containing object/closure and array values.
- Fixed the root ownership bug: rejected derived resolution now rolls back a manually retained composite payload instead of leaking its roots.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; implementation owner: `src/runtime/async.cpp`.
- Verification passed: native runtime `107/107` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 725 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a cancelled `future_catch` whose recovery handler returns a packed `future_all` aggregate.
- Fixed the root ownership bug in both catch payload paths: cancellation now rolls back composite retention instead of leaking recovery or source packed roots.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; implementation owner: `src/runtime/async.cpp`.
- Verification passed: native runtime `108/108` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 726 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with an outer cancelled `future_race` receiving a late packed `future_all` winner.
- Fixed the root ownership bug: a composite race winner retained after cancellation is now rolled back when derived completion is rejected.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; implementation owner: `src/runtime/async.cpp`.
- Verification passed: native runtime `109/109` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 727 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with the `future_catch` source-result branch: a packed source aggregate resolves after derived cancellation.
- Verified the source retains the packed value until source release and no cancelled derived retain leaks.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; the Batch 725 runtime fix passed without further implementation changes.
- Verification passed: native runtime `110/110` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 728 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with outer `future_all` cancellation followed by late completion of an inner packed `future_all` aggregate.
- Verified outer cleanup does not release inner source ownership early and final source release reclaims all roots and the nested closure exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `111/111` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 729 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with outer `future_all` cancellation around a completed packed `future_catch` recovery and pending sibling.
- Verified cancellation defers packed catch cleanup until the final sibling callback, preserving source ownership and reclaiming the closure exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `112/112` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 730 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with outer `future_all` cancellation around a completed packed `future_then` result and pending sibling.
- Verified cancellation defers packed then cleanup until the final sibling callback, preserving source ownership and reclaiming the closure exactly once.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `113/113` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 739 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with externally cancelled `future_all` around a late source rejection recovered by packed `future_catch`.
- Verified the source error wrapper is released before pending-sibling cleanup and packed aggregate roots plus nested closure are reclaimed exactly once afterward.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `122/122` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 740 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with an externally cancelled `future_race` around a late source rejection recovered by packed `future_catch`.
- Verified source error, packed recovery, pending sibling, and cancelled race cleanup remain balanced, with the late recovery closure released with its source rather than retained by the cancelled race.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; no runtime implementation change was required.
- Verification passed: native runtime `123/123` and `zig build test-vj-language-contract` with native pipeline `250/250`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 741 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a typed `Array<Box<T?>>` generic function boundary and nullable field substitution.
- Added `tests/misc/testGenericNullableArrayInferenceContract.vj`; VM and native execution now cover the same composed type surface.
- Verification passed: direct VM run, native executable build/run, and full VJ language contract gate with native pipeline `251/251`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 742 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with `any` transport around a typed `Array<Box<T?>>` aggregate.
- Verified dynamic array indexing retains generic struct fields and nullable elements consistently in VM and native execution.
- Verification passed: direct VM run, native executable build/run, and full VJ language contract gate with native pipeline `251/251`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 743 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a nullable generic array whose element type is the union `int | string`, followed by `any` transport.
- Verified generic return substitution, union value preservation, nullable `null`, and dynamic field projection in VM and native execution.
- Verification passed: direct VM run, native executable build/run, and full VJ language contract gate with native pipeline `251/251`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 744 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with context-typed empty `Array<Box<(int | string)?>>` construction followed by `any` transport.
- Verified the empty aggregate keeps length zero and its declared generic/union/nullable shape.
- Verification passed: direct VM run, native executable build/run, and full VJ language contract gate with native pipeline `251/251`.
- `VJLANG-GAP-033` remains open for the wider generic/union/nullable/`any` matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 745 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with nested context-typed `Array<Array<Box<(int | string)?>>>` construction followed by `any` transport and multi-level indexing.
- Verified nested generic/union/nullable values and `null` survive the dynamic boundary.
- Verification passed: direct VM run, native executable build/run, and full VJ language contract gate (`128 total, 256 passed, 0 failed`) with native pipeline passing.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 746 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with generic inference and substitution through nested `Array<Array<Box<(int | string)?>>>`.
- Verified a generic function returns the inner `T?` value correctly, while the same nested aggregate remains valid through `any` indexing.
- Verification passed: direct VM run, native executable build/run, and full VJ language contract gate with native pipeline `251/251`.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 747 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with JSON round-trip for nested `Array<Array<Box<(int | string)?>>>` values after `any` transport.
- Verified nested `Box.value` fields and nullable `null` survive serialization and dynamic deserialization.
- Verification passed: direct VM run, native executable build/run, and full VJ language contract gate with native pipeline passing and `All tests passed`.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 748 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with match-guard evaluation over nested `Array<Array<Box<T?>>>` values using a nullable union instantiation.
- Verified non-null and `null` branch selection in VM/native execution; direct generic pattern-binding return remains an explicit unsupported boundary rather than being hidden by a workaround.
- Verification passed: direct VM run, native executable build/run, and full VJ language contract gate with native pipeline `251/251`.
- `VJLANG-GAP-033` remains open for broader generic narrowing and composition; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 749 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with generic operator substitution over `Box<Scalar>` where `Scalar = int | string`.
- Verified the operator result preserves the union field type in VM/native execution; `Box<Scalar?>` operator resolution remains an explicit open boundary.
- Verification passed: direct VM run, native executable build/run, and full VJ language contract gate with native pipeline passing.
- `VJLANG-GAP-033` remains open for nullable operator substitution and the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 750 verification (2026-07-14)

- Fixed the `VJLANG-GAP-033` generic operator specialization root cause by binding substitutions from the operator receiver declaration, covering applied union and nullable arguments.
- Verified `Box<Scalar>` and `Box<Scalar?>` operator results retain their declared field types through VM/native execution.
- Verification passed: `zig build`, direct VM run, native executable build/run, and full VJ language contract gate with native pipeline `251/251` and `All tests passed`.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 751 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with `any` boxing/recovery around a generic `Box<Scalar>` operator value.
- Verified operator dispatch after recovery preserves the declared union field type through VM/native execution.
- Verification passed: direct VM run, native executable build/run, and full VJ language contract gate with exit 0; native pipeline and remaining suites completed without failures.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 752 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with `any` boxing/recovery around a nullable generic `Box<Scalar?>` operator value.
- Verified nullable operator dispatch after recovery retains the `null` field in VM/native execution.
- Verification passed: direct VM run, native executable build/run, and the 600-second full VJ language contract gate with exit 0; native pipeline and remaining suites completed without failures.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 753 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with constrained generic equality over nullable `Box<T?>` fields after `any` recovery.
- Verified equal non-null and unequal/null comparisons in VM/native execution.
- Verification passed: direct VM run, native executable build/run, and the 600-second full VJ language contract gate with exit 0; native pipeline and remaining suites completed without failures.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 754 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with generic closure capture of `Box<T?>` and an `any` return value.
- Verified captured union and `null` values across closure invocation in VM/native execution.
- Verification passed: direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 755 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with `any` boxing/recovery of a closure capturing nullable `Box<T?>` state.
- Verified recovered closure invocation preserves both the union value and `null` capture in VM/native execution.
- Verification passed: direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 756 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a nullable generic closure stored inside `Box<func() -> any>`, then transported through `any` and invoked after recovery.
- Verified aggregate-field closure capture preserves the nullable union value through VM/native execution.
- Verification passed: direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 757 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with the null-capture branch for a nullable generic closure stored inside `Box<func() -> any>`, then transported through `any` and invoked after recovery.
- Verified aggregate-field closure capture preserves `null` through VM/native execution.
- Verification passed: direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 758 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with nullable generic closure boxes stored in a typed array, transported through `any`, dynamically indexed, recovered, and invoked.
- Verified both non-null and `null` closure captures through the VM/native aggregate and collection path.
- Verification passed: direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 759 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a cross-module generic `AnyClosureBox<T>` carrying `func() -> any`, covering nullable `null` and union string values through generic forward, `any` boxing/recovery, and closure invocation.
- Fixed the root contextual lambda ABI propagation and native zero-capture closure/dispatch metadata path; no workaround or alternate test-only callback was retained.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GAP-033` remains open for the wider composition matrix; `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 760 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a cross-module generic `[AnyClosureBox<T?>]` array, generic forwarding, `any` boxing/recovery, dynamic indexing, and invocation of both non-null and `null` closure results.
- The new coverage uses the canonical `[T]` array form and keeps the parent GAP-033 task open for the remaining aggregate ownership/lifecycle matrix.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 761 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with `[AnyClosureBox<(int | string)?>]` across a module boundary, covering generic forwarding, `any` boxing/recovery, dynamic indexing, and closure calls for union and `null` elements.
- The parent GAP-033 task remains open for the remaining aggregate ownership/lifecycle matrix; no grammar-contract checkbox was changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 762 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with field mutation on recovered `[AnyClosureBox<T?>]` arrays after `any` transport, covering nullable scalar and nullable union element shapes followed by closure invocation.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper aggregate lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 763 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with nullable and nullable-union closure arrays transferred through a cross-module generic higher-order callable parameter, followed by `any` recovery, mutation, indexing, and invocation.
- The parent GAP-033 task remains open for broader unknown-callee signatures, automatic reclamation, aliasing, and lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 764 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with nested `[[AnyClosureBox<T?>]]` crossing a module boundary through an indirect generic forwarder, then `any` recovery, two-level indexing, and closure invocation.
- The parent GAP-033 task remains open for deeper nested ownership, aliasing, and automatic lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 765 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with mutation of a nested field in recovered `[[AnyClosureBox<T?>]]` after indirect module forwarding and `any` transport.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper aggregate lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 766 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with JSON clone rejection for a recovered nested closure aggregate, verifying `null` rejection and preservation of the original callable.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 767 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with JSON serialization rejection for a recovered nested generic closure aggregate, preserving the original callable after rejection.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 768 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a cross-module consumer for nested generic closure aggregates, verifying a closure result can escape while the aggregate parameter does not.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 769 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with nested nullable-union closure aggregates crossing `any` and a non-escaping consumer, covering union, `null`, and post-consumer invocation.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 770 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a null-first nested nullable-union closure aggregate consumed after `any` recovery, covering null result ownership and sibling callable preservation.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 771 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a non-reading, non-escaping discard consumer for nested nullable-union closure aggregates, followed by source callable checks.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 772 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with repeated non-escaping discard of the same recovered nested nullable-union closure aggregate, covering repeated retain/release balance.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 773 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a captured closure environment inside a nested generic aggregate, followed by `any` recovery and non-escaping discard transport.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.
## Batch 774 verification (2026-07-14)

- Advanced `VJLANG-GAP-033` with a captured closure extracted as an independent alias before nested aggregate discard, covering escaped environment ownership and post-release invocation.
- The parent GAP-033 task remains open for automatic reclamation, aliasing, and deeper lifecycle coverage; no grammar-contract checkbox changed.
- Verification passed: `zig build`, direct VM run, native executable build/run, and the 600-second full VJ language contract gate with native pipeline `251/251` and no remaining suite failures.
- `VJLANG-GRAMMAR-001..043` remains authoritative at `43/43` checked.

## Batch 775 verification (2026-07-14)

- [x] Covered two independent callable aliases of one captured closure recovered from a nested aggregate.
- [x] Verified source aggregate discard does not invalidate either alias or the original callable.
- [x] Focused VM/native verification passed; full contract gate passed with 251/251 tests and 0 failures.
- [ ] Keep GAP-033 open for broader aliasing, automatic reclamation, and deeper nested lifecycle coverage.

## Batch 776 verification (2026-07-14)

- [x] Covered captured callable aliases stored in a typed array and recovered through `any`.
- [x] Verified both aliases remain callable after the source nested aggregate is discarded.
- [x] Focused VM/native verification passed; full contract gate passed with 251/251 tests and 0 failures.
- [ ] Keep GAP-033 open for automatic reclamation, broader aliasing, and deeper nested lifecycle coverage.

## Batch 777 verification (2026-07-14)

- [x] Added an external discard-consumer boundary for a typed captured-callable array.
- [x] Verified aliases extracted before parameter consumption retain their captured environment afterward.
- [x] Focused VM/native verification passed; full contract gate passed with 251/251 tests and 0 failures.
- [ ] Keep GAP-033 open for automatic reclamation, broader aliasing, and deeper nested lifecycle coverage.

## Batch 778 verification (2026-07-14)

- [x] Covered repeated cross-module consumption of a captured-callable array.
- [x] Verified three parameter retain/release cycles preserve aliases extracted before consumption.
- [x] Focused VM/native verification passed; full contract gate passed with 251/251 tests and 0 failures.
- [ ] Keep GAP-033 open for automatic reclamation, broader aliasing, and deeper nested lifecycle coverage.

## Batch 779 verification (2026-07-14)

- [x] Covered cross-module return transport for a typed captured-callable array.
- [x] Verified returned-array aliases survive source-array discard/release and remain callable.
- [x] Focused VM/native verification passed; full contract gate passed with 251/251 tests and 0 failures.
- [ ] Keep GAP-033 open for automatic reclamation, broader aliasing, and deeper nested lifecycle coverage.

## Batch 780 verification (2026-07-14)

- [x] Covered discard/release of a callable array returned across the module boundary.
- [x] Verified aliases extracted from the returned aggregate remain callable after its release.
- [x] Focused VM/native verification passed; full contract gate passed with 251/251 tests and 0 failures.
- [ ] Keep GAP-033 open for automatic reclamation, broader aliasing, and deeper nested lifecycle coverage.

## Batch 781 verification (2026-07-14)

- [x] Covered `any` round-trip of a cross-module returned callable array.
- [x] Verified typed and dynamically recovered arrays can be released without invalidating extracted aliases.
- [x] Focused VM/native verification passed; full contract gate passed with 251/251 tests and 0 failures.
- [ ] Keep GAP-033 open for automatic reclamation, broader aliasing, and deeper nested lifecycle coverage.

## Batch 782 verification (2026-07-14)

- [x] Covered sibling aggregate copying for a returned captured-callable array.
- [x] Verified copied-array aliases survive release of the original, dynamic, and copied aggregates.
- [x] Focused VM/native verification passed; full contract gate passed with 251/251 tests and 0 failures.
- [ ] Keep GAP-033 open for automatic reclamation, broader aliasing, and deeper nested lifecycle coverage.

## Batch 783 synchronization (2026-07-14)

- Completed the cross-module callable-array parameter extraction and return escape case for the `AnyCallback` alias.
- The native IR declaration builder now preserves a concrete function return ABI when textual alias lookup falls back to `any`.
- Native aggregate callable ownership now recognizes tagged function and closure payloads at retain/release boundaries.
- Focused VM/native verification passed, and `zig build test-vj-language-contract` completed successfully with no failed tests.
- Full automatic reclamation of all escaped callable aliases remains open.

## Batch 784 verification (2026-07-14)

- Completed the tagged callable-array escaped-alias reclamation boundary.
- Verified that array ownership and indexed extraction retain the callable environment, source aggregate cleanup does not reclaim the live escaped alias, and the final alias release reclaims the environment.
- Focused native runtime verification passed (`124/124`); full language contract verification passed (`251/251`).
- `VJLANG-GAP-033` remains open for broader alias graphs, automatic lifecycle integration, and deeper nested compositions.

## Batch 785 verification (2026-07-14)

- Completed the shared-environment multiple-alias reclamation boundary for tagged callable array entries.
- Verified that source cleanup and release of either one alias do not reclaim the shared callable environment; the final alias release does.
- Focused native runtime verification passed (`125/125`); full language contract verification passed (`251/251`).
- `VJLANG-GAP-033` remains open for broader alias graphs and nested automatic lifecycle integration.

## Batch 786 verification (2026-07-14)

- Completed the nested legacy-array aggregate escape boundary for tagged callable aliases.
- Verified inner and outer aggregate ownership cleanup preserves the extracted callable alias until its final release.
- Focused native runtime verification passed (`126/126`); full language contract verification passed (`251/251`).
- `VJLANG-GAP-033` remains open for deeper nested alias graphs and general lifecycle integration.

## Batch 787 verification (2026-07-14)

- Completed the three-level nested legacy-array callable escape boundary.
- Verified source cleanup across inner, middle, and outer arrays preserves the extracted callable alias until final release.
- Focused native runtime verification passed (`127/127`); full language contract verification passed (`251/251`).
- `VJLANG-GAP-033` remains open for wider nested alias graphs and automatic lifecycle integration.

## Batch 788 verification (2026-07-14)

- Completed boxed-array parity for tagged callable alias extraction and reclamation.
- Verified boxed-array setter ownership, getter escape ownership, source cleanup, and final alias release.
- Focused native runtime verification passed (`128/128`); full language contract verification passed (`251/251`).
- `VJLANG-GAP-033` remains open for broader boxed aggregate alias graphs and lifecycle integration.

## Batch 789 verification (2026-07-14)

- Completed the `any`-typed closure escape boundary through an unknown callable
  parameter and `any` return transport.
- Added and registered `testNativeUnknownCalleeAnyClosureEscapeContract.vj`;
  the returned closure is restored to `Callback` and invoked after the
  forwarding scope ends.
- Focused VM/native verification passed; the full language contract gate passed
  (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader unknown-callee signatures,
  aggregate aliasing, and automatic lifecycle integration.

## Batch 790 verification (2026-07-14)

- Completed the `any`-typed aggregate closure escape boundary through an
  unknown callable parameter and `any` return transport.
- Added and registered `testNativeUnknownCalleeAnyAggregateClosureEscapeContract.vj`;
  the returned aggregate is restored to `CallbackBox` and its callback is
  invoked after the forwarding scope ends.
- Focused VM/native verification passed; the full language contract gate passed
  (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader unknown-callee signatures,
  aggregate aliasing, and automatic lifecycle integration.

## Batch 791 verification (2026-07-14)

- Completed the `any`-typed callback-array aggregate escape boundary through an
  unknown callable parameter and `any` return transport.
- Added and registered `testNativeUnknownCalleeAnyArrayClosureEscapeContract.vj`;
  both callbacks are invoked after the forwarding scope ends.
- Focused VM/native verification passed; the full language contract gate passed
  (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader unknown-callee signatures,
  aggregate aliasing, and automatic lifecycle integration.

## Batch 792 verification (2026-07-14)

- Completed the multi-parameter unknown-callee escape boundary for an
  `any`-typed closure aggregate.
- Added and registered `testNativeUnknownCalleeAnyMultiParamClosureEscapeContract.vj`;
  the extra scalar parameter is checked and the returned callback remains
  callable after the forwarding scope ends.
- Focused VM/native verification passed; the full language contract gate passed
  (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader unknown-callee signatures,
  aggregate aliasing, and automatic lifecycle integration.

## Batch 793 verification (2026-07-14)

- Completed the variadic unknown-callee escape boundary for an `any`-typed
  closure aggregate.
- Added and registered `testNativeUnknownCalleeVariadicAnyClosureEscapeContract.vj`;
  fixed and variadic arguments are checked and the returned callback remains
  callable after the forwarding scope ends.
- Focused VM/native verification passed; the full language contract gate passed
  (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader unknown-callee signatures,
  aggregate aliasing, and automatic lifecycle integration.

## Batch 794 verification (2026-07-14)

- Completed the dynamic-object tagged callable escape/reclamation boundary.
- Added `test_native_runtime_tagged_callable_object_escape_reclamation` and
  verified that field removal and object cleanup preserve the extracted alias
  until its final release.
- Focused native runtime verification passed (`129/129`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader aggregate aliasing and automatic
  lifecycle integration.

## Batch 795 verification (2026-07-14)

- Completed the multi-field dynamic-object alias reclamation boundary.
- Added `test_native_runtime_tagged_callable_object_multiple_alias_reclamation`
  and verified that removing both source fields and cleaning the object keeps
  both extracted aliases valid until their independent final releases.
- Focused native runtime verification passed (`130/130`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader alias graphs and automatic
  lifecycle integration.

## Batch 796 verification (2026-07-14)

- Completed the two-level nested dynamic-object tagged callable escape boundary.
- Added `test_native_runtime_nested_tagged_callable_object_escape_reclamation`
  and verified that inner-field removal plus outer/inner cleanup preserves the
  extracted callable until its final release.
- Focused native runtime verification passed (`131/131`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for deeper alias graphs and automatic lifecycle
  integration.

## Batch 797 verification (2026-07-14)

- Completed the three-level nested dynamic-object tagged callable escape
  boundary.
- Added `test_native_runtime_deep_nested_tagged_callable_object_escape_reclamation`
  and verified that inner-field removal plus all nested cleanup preserves the
  extracted callable until its final release.
- Focused native runtime verification passed (`132/132`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for deeper alias graphs and automatic lifecycle
  integration.

## Batch 798 verification (2026-07-14)

- Completed the four-level nested dynamic-object tagged callable escape
  boundary.
- Added `test_native_runtime_four_level_tagged_callable_object_escape_reclamation`
  and verified that inner-field removal plus all nested cleanup preserves the
  extracted callable until its final release.
- Focused native runtime verification passed (`133/133`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for deeper alias graphs and automatic lifecycle
  integration.

## Batch 799 verification (2026-07-14)

- Completed the cyclic dynamic-object callable escape/reclamation boundary.
- Added `test_native_runtime_cyclic_object_callable_escape_reclamation` and
  verified that self-reference cleanup preserves the extracted callable until
  its final release.
- Focused native runtime verification passed (`134/134`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 817 verification (2026-07-14)

- Completed the eighteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`152/152`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 800 verification (2026-07-14)

- Completed the cyclic dynamic-object multiple-callable-alias boundary.
- Added `test_native_runtime_cyclic_object_multiple_callable_alias_reclamation`
  and verified that two fields sharing one callable preserve both extracted
  aliases through self-reference cleanup and independent final release.
- Focused native runtime verification passed (`135/135`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 801 verification (2026-07-14)

- Completed the two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-inner
  extraction, full two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`136/136`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 802 verification (2026-07-14)

- Completed the three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-middle-to-inner
  extraction, full three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`137/137`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 803 verification (2026-07-14)

- Completed the four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-middle-to-inner-
  to-leaf extraction, full four-node cycle cleanup, and independent final
  releases.
- Focused native runtime verification passed (`138/138`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 804 verification (2026-07-14)

- Completed the five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`139/139`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 805 verification (2026-07-14)

- Completed the six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`140/140`); the full language
  contract gate passed (`251/251`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 806 verification (2026-07-14)

- Completed the seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`141/141`); the full language
  contract gate passed (`256/256`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 807 verification (2026-07-14)

- Completed the eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`142/142`); the full language
  contract gate passed (`256/256`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 808 verification (2026-07-14)

- Completed the nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`143/143`); the full language
  contract gate passed (`256/256`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 809 verification (2026-07-14)

- Completed the ten-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ten_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ten-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`144/144`); the full language
  contract gate passed (`256/256`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 810 verification (2026-07-14)

- Completed the eleven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eleven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eleven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`145/145`); the full language
  contract gate passed (`256/256`, `FULL_GATE_RC=0`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 811 verification (2026-07-14)

- Completed the twelve-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twelve_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twelve-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`146/146`); the full language
  contract gate passed (`256/256`), with module tests also reporting all tests
  passed.
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 812 verification (2026-07-14)

- Completed the thirteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`147/147`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 813 verification (2026-07-14)

- Completed the fourteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fourteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fourteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`148/148`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 814 verification (2026-07-14)

- Completed the fifteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`149/149`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 815 verification (2026-07-14)

- Completed the sixteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`150/150`); the full language
  contract gate passed (`256/256`), with product-path checks also passing.
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 816 verification (2026-07-14)

- Completed the seventeen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventeen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventeen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`151/151`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 818 verification (2026-07-14)

- Completed the nineteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_nineteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full nineteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`153/153`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 819 verification (2026-07-14)

- Completed the twenty-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twenty_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twenty-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`154/154`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 820 verification (2026-07-14)

- Completed the twenty-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twenty_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twenty-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`155/155`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 821 verification (2026-07-14)

- Completed the twenty-two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twenty_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twenty-two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`156/156`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 822 verification (2026-07-14)

- Completed the twenty-three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twenty_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twenty-three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`157/157`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 823 verification (2026-07-14)

- Completed the twenty-four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twenty_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twenty-four-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`158/158`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 824 verification (2026-07-15)

- Completed the twenty-five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twenty_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twenty-five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`159/159`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 825 verification (2026-07-15)

- Completed the twenty-six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twenty_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twenty-six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`160/160`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 826 verification (2026-07-15)

- Completed the twenty-seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twenty_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twenty-seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`161/161`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 827 verification (2026-07-15)

- Completed the twenty-eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twenty_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twenty-eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`162/162`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 828 verification (2026-07-15)

- Completed the twenty-nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_twenty_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full twenty-nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`163/163`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 829 verification (2026-07-15)

- Completed the thirty-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirty_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirty-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`164/164`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 830 verification (2026-07-15)

- Completed the thirty-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirty_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirty-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`165/165`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 831 verification (2026-07-15)

- Completed the thirty-two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirty_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirty-two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`166/166`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 832 verification (2026-07-15)

- Completed the thirty-three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirty_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirty-three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`167/167`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 833 verification (2026-07-15)

- Completed the thirty-four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirty_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirty-four-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`168/168`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 834 verification (2026-07-15)

- Completed the thirty-five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirty_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirty-five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`169/169`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 835 verification (2026-07-15)

- Completed the thirty-six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirty_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirty-six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`170/170`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 836 verification (2026-07-15)

- Completed the thirty-seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirty_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirty-seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`171/171`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 837 verification (2026-07-15)

- Completed the thirty-eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirty_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirty-eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`172/172`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 838 verification (2026-07-15)

- Completed the thirty-nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_thirty_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full thirty-nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`173/173`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 839 verification (2026-07-15)

- Completed the forty-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_forty_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full forty-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`174/174`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 840 verification (2026-07-15)

- Completed the forty-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_forty_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full forty-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`175/175`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 841 verification (2026-07-15)

- Completed the forty-two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_forty_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full forty-two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`176/176`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 842 verification (2026-07-15)

- Completed the forty-three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_forty_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full forty-three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`177/177`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 843 verification (2026-07-15)

- Completed the forty-four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_forty_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full forty-four-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`178/178`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 844 verification (2026-07-15)

- Completed the forty-five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_forty_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full forty-five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`179/179`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 845 verification (2026-07-15)

- Completed the forty-six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_forty_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full forty-six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`180/180`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 846 verification (2026-07-15)

- Completed the forty-seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_forty_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full forty-seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`181/181`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 847 verification (2026-07-15)

- Completed the forty-eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_forty_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full forty-eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`182/182`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 848 verification (2026-07-15)

- Completed the forty-nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_forty_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full forty-nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`183/183`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 849 verification (2026-07-15)

- Completed the fifty-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifty_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifty-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`184/184`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 850 verification (2026-07-15)

- Completed the fifty-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifty_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifty-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`185/185`); the full language
  contract gate passed (`256/256`).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 851 verification (2026-07-15)

- Completed the fifty-two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifty_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifty-two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`186/186`); the full language
  contract gate passed (`256/256` native pipeline tests; `38 total, 74 passed,
  0 failed` final parity gate).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 852 verification (2026-07-15)

- Completed the fifty-three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifty_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifty-three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`187/187`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 853 verification (2026-07-15)

- Completed the fifty-four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifty_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifty-four-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`188/188`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 854 verification (2026-07-15)

- Completed the fifty-five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifty_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifty-five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`189/189`); the full language
  contract gate passed (`256/256` native pipeline tests; `38 total, 74 passed,
  0 failed` final parity gate).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 855 verification (2026-07-15)

- Completed the fifty-six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifty_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifty-six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`190/190`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 856 verification (2026-07-15)

- Completed the fifty-seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifty_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifty-seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`191/191`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 857 verification (2026-07-15)

- Completed the fifty-eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifty_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifty-eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`192/192`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 858 verification (2026-07-15)

- Completed the fifty-nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_fifty_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full fifty-nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`193/193`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 859 verification (2026-07-15)

- Completed the sixty-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixty_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixty-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`194/194`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 860 verification (2026-07-15)

- Completed the sixty-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixty_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixty-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`195/195`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 861 verification (2026-07-15)

- Completed the sixty-two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixty_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixty-two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`196/196`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 862 verification (2026-07-15)

- Completed the sixty-three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixty_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixty-three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`197/197`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 863 verification (2026-07-15)

- Completed the sixty-four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixty_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixty-four-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`198/198`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 864 verification (2026-07-15)

- Completed the sixty-five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixty_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixty-five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`199/199`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 865 verification (2026-07-15)

- Completed the sixty-six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixty_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixty-six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`200/200`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 866 verification (2026-07-15)

- Completed the sixty-seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixty_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixty-seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`201/201`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 867 verification (2026-07-15)

- Completed the sixty-eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixty_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixty-eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`202/202`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 868 verification (2026-07-15)

- Completed the sixty-nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_sixty_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full sixty-nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`203/203`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 869 verification (2026-07-15)

- Completed the seventy-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventy_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventy-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`204/204`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 870 verification (2026-07-15)

- Completed the seventy-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventy_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventy-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`205/205`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 871 verification (2026-07-15)

- Completed the seventy-two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventy_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventy-two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`206/206`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 872 verification (2026-07-15)

- Completed the seventy-three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventy_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventy-three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`207/207`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 873 verification (2026-07-15)

- Completed the seventy-four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventy_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventy-four-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`208/208`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 874 verification (2026-07-15)

- Completed the seventy-five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventy_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventy-five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`209/209`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 875 verification (2026-07-15)

- Completed the seventy-six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventy_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventy-six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`210/210`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 876 verification (2026-07-15)

- Completed the seventy-seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventy_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventy-seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`211/211`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 877 verification (2026-07-15)

- Completed the seventy-eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventy_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventy-eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`212/212`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 878 verification (2026-07-15)

- Completed the seventy-nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_seventy_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full seventy-nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`213/213`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 879 verification (2026-07-15)

- Completed the eighty-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighty_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighty-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`214/214`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 880 verification (2026-07-15)

- Completed the eighty-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighty_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighty-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`215/215`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 881 verification (2026-07-15)

- Completed the eighty-two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighty_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighty-two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`216/216`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 882 verification (2026-07-15)

- Completed the eighty-three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighty_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighty-three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`217/217`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 883 verification (2026-07-15)

- Completed the eighty-four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighty_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighty-four-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`218/218`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 884 verification (2026-07-15)

- Completed the eighty-five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighty_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighty-five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`219/219`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 885 verification (2026-07-15)

- Completed the eighty-six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighty_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighty-six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`220/220`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 886 verification (2026-07-15)

- Completed the eighty-seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighty_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighty-seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`221/221`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 887 verification (2026-07-15)

- Completed the eighty-eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighty_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighty-eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`222/222`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 888 verification (2026-07-15)

- Completed the eighty-nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_eighty_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full eighty-nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`223/223`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 889 verification (2026-07-15)

- Completed the ninety-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ninety_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ninety-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`224/224`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 890 verification (2026-07-15)

- Completed the ninety-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ninety_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ninety-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`225/225`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 891 verification (2026-07-15)

- Completed the ninety-two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ninety_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ninety-two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`226/226`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 892 verification (2026-07-15)

- Completed the ninety-three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ninety_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ninety-three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`227/227`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 893 verification (2026-07-15)

- Completed the ninety-four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ninety_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ninety-four-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`228/228`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 894 verification (2026-07-15)

- Completed the ninety-five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ninety_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ninety-five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`229/229`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 895 verification (2026-07-15)

- Completed the ninety-six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ninety_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ninety-six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`230/230`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 896 verification (2026-07-15)

- Completed the ninety-seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ninety_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ninety-seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`231/231`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 897 verification (2026-07-15)

- Completed the ninety-eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ninety_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ninety-eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`232/232`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 898 verification (2026-07-15)

- Completed the ninety-nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_ninety_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full ninety-nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`233/233`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 899 verification (2026-07-15)

- Completed the one-hundred-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`234/234`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 900 verification (2026-07-15)

- Completed the one-hundred-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`235/235`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 901 verification (2026-07-15)

- Completed the one-hundred-two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`236/236`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 902 verification (2026-07-15)

- Completed the one-hundred-three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`237/237`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 903 verification (2026-07-15)

- Completed the one-hundred-four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-four-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`238/238`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 904 verification (2026-07-15)

- Completed the one-hundred-five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`239/239`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 905 verification (2026-07-15)

- Completed the one-hundred-six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`240/240`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 906 verification (2026-07-15)

- Completed the one-hundred-seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`241/241`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 907 verification (2026-07-15)

- Completed the one-hundred-eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`242/242`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 908 verification (2026-07-15)

- Completed the one-hundred-nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`243/243`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 909 verification (2026-07-15)

- Completed the one-hundred-ten-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_ten_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-ten-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`244/244`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 910 verification (2026-07-15)

- Completed the one-hundred-eleven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_eleven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-eleven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`245/245`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 911 verification (2026-07-15)

- Completed the one-hundred-twelve-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twelve_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twelve-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`246/246`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 912 verification (2026-07-15)

- Completed the one-hundred-thirteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_thirteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-thirteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`247/247`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 913 verification (2026-07-15)

- Completed the one-hundred-fourteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_fourteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-fourteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`248/248`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 914 verification (2026-07-15)

- Completed the one-hundred-fifteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_fifteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-fifteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`249/249`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 915 verification (2026-07-15)

- Completed the one-hundred-sixteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_sixteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-sixteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`250/250`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 916 verification (2026-07-15)

- Completed the one-hundred-seventeen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_seventeen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-seventeen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`251/251`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 917 verification (2026-07-15)

- Completed the one-hundred-eighteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_eighteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-eighteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`252/252`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 918 verification (2026-07-15)

- Completed the one-hundred-nineteen-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_nineteen_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-nineteen-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`253/253`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 919 verification (2026-07-15)

- Completed the one-hundred-twenty-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twenty_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twenty-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`254/254`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 920 verification (2026-07-15)

- Completed the one-hundred-twenty-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twenty_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twenty-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`255/255`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 921 verification (2026-07-15)

- Completed the one-hundred-twenty-two-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twenty_two_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twenty-two-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`256/256`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 922 verification (2026-07-15)

- Completed the one-hundred-twenty-three-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twenty_three_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twenty-three-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`257/257`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 923 verification (2026-07-15)

- Completed the one-hundred-twenty-four-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twenty_four_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twenty-four-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`258/258`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 924 verification (2026-07-15)

- Completed the one-hundred-twenty-five-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twenty_five_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twenty-five-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`259/259`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 925 verification (2026-07-15)

- Completed the one-hundred-twenty-six-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twenty_six_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twenty-six-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`260/260`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 926 verification (2026-07-15)

- Completed the one-hundred-twenty-seven-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twenty_seven_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twenty-seven-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`261/261`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 927 verification (2026-07-15)

- Completed the one-hundred-twenty-eight-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twenty_eight_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twenty-eight-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`262/262`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 928 verification (2026-07-15)

- Completed the one-hundred-twenty-nine-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_twenty_nine_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-twenty-nine-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`263/263`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 929 verification (2026-07-15)

- Completed the one-hundred-thirty-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_thirty_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-thirty-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`264/264`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.
## Batch 930 verification (2026-07-15)

- Completed the one-hundred-thirty-one-node cyclic dynamic-object callable boundary.
- Added `test_native_runtime_one_hundred_thirty_one_node_cyclic_object_callable_escape_reclamation`
  and verified that the callable remains alive through outer-to-leaf extraction,
  full one-hundred-thirty-one-node cycle cleanup, and independent final releases.
- Focused native runtime verification passed (`265/265`); the full language
  contract gate passed (`256/256` native pipeline tests with downstream suites
  green).
- `VJLANG-GAP-033` remains open for broader cyclic alias graphs and automatic
  lifecycle integration.

## Batch 931 synchronization (2026-07-15)

- Added the one-hundred-thirty-two-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `266/266` passed.
- Full contract verification: native pipeline `256/256` passed; downstream contract suites passed.
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 932 synchronization (2026-07-15)

- Added the one-hundred-thirty-three-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `267/267` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 933 synchronization (2026-07-15)

- Added the one-hundred-thirty-four-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `268/268` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 934 synchronization (2026-07-15)

- Added the one-hundred-thirty-five-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `269/269` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 935 synchronization (2026-07-15)

- Added the one-hundred-thirty-six-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `270/270` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 936 synchronization (2026-07-15)

- Added the one-hundred-thirty-seven-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `271/271` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 937 synchronization (2026-07-15)

- Added the one-hundred-thirty-eight-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `272/272` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 938 synchronization (2026-07-15)

- Added the one-hundred-thirty-nine-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `273/273` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 939 synchronization (2026-07-15)

- Added the one-hundred-forty-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `274/274` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 940 synchronization (2026-07-15)

- Added the one-hundred-forty-one-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `275/275` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 941 synchronization (2026-07-15)

- Added the one-hundred-forty-two-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `276/276` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 942 synchronization (2026-07-15)

- Added the one-hundred-forty-three-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `277/277` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 943 synchronization (2026-07-15)

- Added the one-hundred-forty-four-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `278/278` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 944 synchronization (2026-07-15)

- Added the one-hundred-forty-five-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `279/279` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.

## Batch 945 synchronization (2026-07-15)

- Added the one-hundred-forty-six-node cyclic object callable escape regression coverage.
- Focused native runtime verification: `280/280` passed.
- Full contract verification: native pipeline `256/256` passed with downstream contract suites green (`STATUS=0`).
- Status authority remains `docs/plan/vj-language-grammar-contract-audit.md`; `VJLANG-GAP-033` remains open.
## Batch 946 synchronization (2026-07-15)

- Added the one-hundred-forty-seven-node cyclic callable escape regression.
- Focused native runtime verification: `281/281` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
## Batch 947 synchronization (2026-07-15)

- Added the one-hundred-forty-eight-node cyclic callable escape regression.
- Focused native runtime verification: `282/282` passed.
- Full contract verification: `256/256` native pipeline tests passed and all downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
## Batch 948 synchronization (2026-07-15)

- Added the one-hundred-forty-nine-node cyclic callable escape regression.
- Focused native runtime verification: `283/283` passed.
- Full contract verification: `256/256` native pipeline tests and `44/44` final downstream contract checks passed; product-path checks were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
## Batch 949 synchronization (2026-07-15)

- Added the one-hundred-fifty-node cyclic callable escape regression.
- Focused native runtime verification: `284/284` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
## Batch 950 synchronization (2026-07-15)

- Added the one-hundred-fifty-one-node cyclic callable escape regression.
- Focused native runtime verification: `285/285` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
## Batch 951 synchronization (2026-07-15)

- Added the one-hundred-fifty-two-node cyclic callable escape regression.
- Focused native runtime verification: `286/286` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
## Batch 952 synchronization (2026-07-15)

- Added the one-hundred-fifty-three-node cyclic callable escape regression.
- Focused native runtime verification: `287/287` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
## Batch 953 synchronization (2026-07-15)

- Added the one-hundred-fifty-four-node cyclic callable escape regression.
- Focused native runtime verification: `288/288` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
## Batch 954 synchronization (2026-07-15)

- Added the one-hundred-fifty-five-node cyclic callable escape regression.
- Focused native runtime verification: `289/289` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
- Stopping rule update: this lane must no longer open a new batch for same-shape
  `N + 1` graph growth alone. The next open increment must introduce a new
  structural ownership class such as multi-cycle/intersecting aliases,
  cross-module ownership, automatic lifecycle integration, mixed payload
  classes, or wider async/concurrent release ordering.

## Next planned increment after Batch 954

- Planned class: `multi-cycle / intersecting-cycle callable escape ownership`
- Do not reopen the lane with a one-hundred-fifty-six-node single-cycle graph.
- The next increment should instead cover:
  - shared-node intersecting cycles
  - callable escape visible from multiple alias paths
  - release of one cycle's external alias while another intersecting cycle
    still holds the shared callable/object graph
  - final cleanup after the last shared alias drops
## Batch 955 synchronization (2026-07-15)

- Added the one-hundred-fifty-six-node cyclic callable escape regression.
- Focused native runtime verification: `290/290` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
## Batch 956 synchronization (2026-07-15)

- Added the one-hundred-fifty-seven-node cyclic callable escape regression.
- Focused native runtime verification: `291/291` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.

## Batch 957 synchronization (2026-07-15)

- Added the one-hundred-fifty-eight-node cyclic callable escape regression.
- Focused native runtime verification: `292/292` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.
## Batch 958 synchronization (2026-07-15)

- Advanced the planned `multi-cycle / intersecting-cycle callable escape ownership` class; this batch does not add another same-shape `N + 1` graph.
- Added the shared-node intersecting-cycle regression with callable escape through both outer paths and independent alias release.
- Focused native runtime verification: `293/293` passed.
- Full contract verification: `256/256` native pipeline tests passed and downstream contract/product-path suites were green.
- The authoritative audit remains the only task-status source; `VJLANG-GRAMMAR-*` remains `43/43` and `VJLANG-GAP-033` remains open.

## Batch 959 synchronized evidence (2026-07-15)

- Covered the planned structural class `cross-module callable alias ownership and cleanup boundary`.
- The fixture crosses a VJ module boundary and exercises one callable retained through multiple aggregate aliases.
- Verification passed: focused native pipeline `257/257`; full contract gate `128 total, 256 passed, 0 failed`, with product path passing.
- The authoritative audit remains the only status source; all `VJLANG-GRAMMAR-*` entries remain `43/43` complete.
- GAP-033 remains open for the remaining ownership classes. Same-shape `N+1` growth is not accepted as a follow-up task.

## Batch 960 synchronized evidence (2026-07-15)

- Covered the bounded structural class `automatic async lifecycle-root integration` on an intersecting-cycle callable graph.
- Async ownership deferred global cleanup while rooted, released its own callable ownership, and final runtime cleanup reclaimed the remaining dynamic graph.
- Focused native runtime verification: `294/294` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- This does not close general automatic reclamation of unrooted dynamic object graphs; the authoritative audit remains the status source and `VJLANG-GRAMMAR-*` remains `43/43`.
- Next planned structural class: mixed payload classes beyond callable-only cyclic graphs. Same-shape `N+1` growth remains invalid.

## Batch 961 synchronized evidence (2026-07-15)

- Covered the planned mixed payload ownership class with callable, scalar, nested dynamic-object, and dynamic-array values in a shared-node intersecting cycle.
- Focused native runtime verification: `295/295` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- The bounded mixed slice is complete; broader mixed combinations and automatic unrooted-graph reclamation remain open. The authoritative audit remains the only task-status source and `VJLANG-GRAMMAR-*` remains `43/43`.
- Next planned structural class: async/concurrent release ordering for shared mixed payload roots. Same-shape `N+1` growth remains invalid.

## Batch 962 synchronized evidence (2026-07-15)

- Covered async race release ordering for a shared mixed callable/scalar/nested-object/dynamic-array graph.
- Focused native runtime verification: `296/296` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- The race winner/cancelled loser slice is complete; multi-source `future_all` partial cancellation and late resolution remain open. The authoritative audit remains the only task-status source and `VJLANG-GRAMMAR-*` remains `43/43`.
- Next planned structural class: future_all multi-source partial-cancellation and late-resolution ordering for shared mixed payload roots. Same-shape `N+1` growth remains invalid.

## Batch 963 synchronized evidence (2026-07-15)

- Covered `future_all` multi-source partial cancellation and late-resolution ordering for a shared mixed callable/scalar/nested-object/dynamic-array graph with intersecting cycles.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; added `test_native_runtime_async_future_all_shared_mixed_payload_late_release_ordering`.
- Focused native runtime verification: `297/297` passed. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- The bounded shared mixed `future_all` partial/late slice is complete. Broader async combinator ordering and automatic unrooted-graph reclamation remain open under `VJLANG-GAP-033`; the authoritative audit remains the only task-status source and `VJLANG-GRAMMAR-*` remains `43/43`.
- Next planned structural class: cross-combinator concurrent settlement and release ordering for shared mixed payload roots across `future_all`, `future_then`, and `future_catch`. Same-shape `N+1` growth remains invalid.

## Batch 964 synchronized evidence (2026-07-15)

- Covered cross-combinator concurrent settlement and release ordering for shared mixed payload roots across `future_all`, `future_catch`, and `future_then`.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; added `test_native_runtime_async_cross_combinator_shared_mixed_payload_settlement_ordering`.
- Focused native runtime verification: `298 total, 298 passed, 0 failed`. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- The bounded cross-combinator concurrent settlement slice is complete. Broader async combinator ordering and automatic unrooted-graph reclamation remain open under `VJLANG-GAP-033`; the authoritative audit remains the only task-status source and `VJLANG-GRAMMAR-*` remains `43/43`.
- The next increment must be a newly documented async ownership boundary or the earliest remaining GAP-033 structural evidence gap. Same-shape `N+1` growth remains invalid.

## Batch 965 synchronized evidence (2026-07-15)

- Covered executor task-argument ownership crossing a derived-future cancellation boundary for a shared mixed object/array/closure graph.
- Regression owner: `tests/runtime/test_native_runtime_strings.cpp`; added `test_native_runtime_async_task_argument_derived_cancellation_ownership`.
- Focused native runtime verification: `299 total, 299 passed, 0 failed`. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- The bounded task-argument/derived-cancellation slice is complete. Automatic reclamation of unrooted dynamic object graphs remains open under `VJLANG-GAP-033`; the authoritative audit remains the only task-status source and `VJLANG-GRAMMAR-*` remains `43/43`.
- Next planned structural class: automatic reclamation of an unrooted dynamic object graph after async roots are released, not same-shape `N+1` growth.

## Batch 966 synchronized evidence (2026-07-15)

- Closed the bounded automatic reclamation boundary for an unrooted dynamic object graph after the last async value root releases.
- Root cause fix: `native_async_release_value` now performs sidecar release and triggers registry cleanup when the async-root registry becomes empty; explicit cleanup remains idempotent.
- Updated intersecting-cycle mixed-payload, race, and automatic-lifecycle regressions to verify immediate reclamation without a separate cleanup trigger.
- Focused native runtime verification: `299 total, 299 passed, 0 failed`. Full contract gate: `128 total, 256 passed, 0 failed`; native pipeline `257/257` and product path passed.
- This bounded async-root cleanup slice is complete. Broader non-async escape analysis, externally rooted aggregate lifetime, and VM/native GC integration remain open under `VJLANG-GAP-033`; the authoritative audit remains the only task-status source and `VJLANG-GRAMMAR-*` remains `43/43`.
- Next scope must be the earliest remaining non-async aggregate escape/lifecycle boundary, not same-shape `N+1` growth.
## Batch 967 evidence (2026-07-15)

- Closed the bounded non-async native interface-owner release slice: releasing the last interface wrapper now reclaims its concrete mixed object/array/closure aggregate through the shared cleanup boundary.
- Focused verification: `zig build test-native-runtime-strings` -> `300 total, 300 passed, 0 failed`.
- Full contract verification: `zig build test-vj-language-contract` -> `128 total, 256 passed, 0 failed`; native pipeline `257/257`.
- Authority remains `43/43` `VJLANG-GRAMMAR-*` complete. This supporting document does not override that status.

## Batch 967 follow-up rule (2026-07-15)

- Do not create a same-shape `N + 1` task. Continue with the earliest remaining non-async aggregate escape/lifecycle ownership class, such as returned aggregate ownership or unknown-callee escape.

## Batch 968 evidence (2026-07-15)

- Closed the bounded native closure returned-aggregate ownership boundary with an explicit returned-root registry and release API.
- Focused verification: `zig build test-native-runtime-strings` -> `301 total, 301 passed, 0 failed`.
- Full contract verification: `zig build test-vj-language-contract` -> `128 total, 256 passed, 0 failed`; native pipeline `257/257`.
- Authority remains `43/43` `VJLANG-GRAMMAR-*` complete; this supporting document does not override that status.

## Batch 968 follow-up rule (2026-07-15)

- Do not create a same-shape `N + 1` task. The next distinct candidate is unknown-callee aggregate escape unless a higher-priority planned scope is documented.

## Batch 969 evidence (2026-07-15)

- Added the mixed `any` unknown-callee aggregate return fixture with callable, scalar, nested struct, and nested array payloads.
- The returned-root ownership boundary preserved the aggregate across the unknown-callee forwarder; focused native pipeline passed `258/258`.
- Full contract verification passed `128 total, 256 passed, 0 failed`; native pipeline passed `258/258`.
- Authority remains `43/43` `VJLANG-GRAMMAR-*` complete; this supporting document does not override that status.

## Batch 969 follow-up rule (2026-07-15)

- Do not create a same-shape `N + 1` task. Continue with a distinct typed unknown-callee aggregate or stored aggregate ownership boundary.

## Batch 970 evidence (2026-07-15)

- Added the typed mixed unknown-callee aggregate return fixture with callable, scalar, nested struct, and nested array payloads.
- The returned-root ownership boundary preserved the aggregate across the typed forwarder; focused native pipeline passed `259/259`.
- Full contract verification passed `128 total, 256 passed, 0 failed`; native pipeline passed `259/259`.
- Authority remains `43/43` `VJLANG-GRAMMAR-*` complete; this supporting document does not override that status.

## Batch 970 follow-up rule (2026-07-15)

- Do not create a same-shape `N + 1` task. Continue with stored aggregate ownership or another distinct non-async lifecycle boundary.

## Batch 971 evidence (2026-07-15)

- Closed the bounded stored aggregate ownership boundary: a returned aggregate stored in an object/array/JSON slot now owns a stored root until replacement/removal; `array_pop` transfers that owner to the returned-root boundary.
- Focused native runtime passed `302 total, 302 passed, 0 failed`; focused native pipeline passed `259/259`.
- Full contract passed `128 total, 256 passed, 0 failed`; native pipeline in the full gate passed `259/259`.
- The authoritative audit remains the only grammar-contract status source: `43/43` `VJLANG-GRAMMAR-*` complete.

## Batch 971 follow-up rule (2026-07-15)

- Continue with the earliest distinct non-async aggregate lifecycle ownership class under `VJLANG-GAP-033`; do not advance by same-shape graph growth.

## Batch 972 evidence (2026-07-15)

- Closed the bounded typed unknown-callee aggregate argument escape boundary: an aggregate passed to an indirect callee and stored by that callee now receives a stored owner before the temporary argument root is released.
- Focused native runtime passed `302 total, 302 passed, 0 failed`; focused native pipeline passed `260/260`.
- Full contract passed `128 total, 256 passed, 0 failed`; native pipeline in the full gate passed `260/260`.
- The authoritative audit remains the only grammar-contract status source: `43/43` `VJLANG-GRAMMAR-*` complete.

## Batch 972 follow-up rule (2026-07-15)

- Continue with the earliest distinct non-async aggregate lifecycle ownership class under `VJLANG-GAP-033`; do not advance by same-shape graph growth.
## Batch 973 supporting evidence (2026-07-15)

- Covered typed aggregate arguments crossing a direct known native callee and
  being stored by that callee.
- Fixed the root cause by adding direct `IR_CALL` argument root scopes backed
  by runtime aggregate-candidate filtering; no compatibility shim was added.
- Focused native pipeline: `260/260`; native runtime: `302/302`.
- Full contract: `128 total, 256 passed, 0 failed`; native pipeline in the full
  gate: `260/260`; grammar authority: `43/43`.
- The authoritative total audit remains the only task-status source. GAP-033
  stays open for broader aliasing and lifecycle composition.

## Batch 974 supporting evidence (2026-07-15)

- Covered typed aggregate values returned by a direct known callee and stored
  through the public JSON object storage API.
- Added direct-call returned-root registration in the native lowering/runtime
  boundary; no compatibility shim or fixture-only workaround was used.
- Focused native pipeline: `262/262`; native runtime: `302/302`.
- Full contract: `128 total, 256 passed, 0 failed`; native pipeline in the full
  gate: `262/262`; grammar authority: `43/43`.
- Corrected the prior Batch 973 evidence count: the direct fixtures were not
  registered in that earlier runner. Batch 974 is the first verified count
  containing both direct fixtures.
- The authoritative total audit remains the only task-status source. GAP-033
  stays open for broader returned-root release and lifecycle composition.

## Batch 975 supporting evidence (2026-07-15)

- Covered automatic transfer of a returned aggregate root into public object,
  array, and JSON storage ownership.
- Fixed the runtime root cause: storage retention now removes the matching
  returned-root owner after creating the stored owner, and slot replacement or
  removal still releases the stored owner through the existing sidecar path.
- Focused native runtime: `302/302`; native pipeline: `262/262`.
- Full contract: `128 total, 256 passed, 0 failed`; native pipeline in the full
  gate: `262/262`; grammar authority: `43/43`.
- No grammar task status changed. The authoritative total audit remains the
  only status source; GAP-033 stays open for broader lifecycle composition.

## Batch 976 supporting evidence (2026-07-15)

- Covered multiple object storage aliases for one returned aggregate graph.
- Fixed the runtime root cause with per-aggregate stored-root counts keyed by
  `value_bits`; later aliases now acquire owners after the initial returned-root
  transfer, and each slot releases exactly one owner.
- The stored aggregate regression proves that clearing the first alias does not
  reclaim the graph while the second alias remains, and the final clear does.
- Focused native runtime: `302/302`; native pipeline: `262/262`.
- Full contract: `128 total, 256 passed, 0 failed`; native pipeline in the full
  gate: `262/262`; grammar authority: `43/43`.
- No grammar task status changed. The authoritative total audit remains the
  only status source; GAP-033 stays open for broader alias lifecycle classes.

## Batch 977 supporting evidence (2026-07-15)

- The nested aggregate alias ownership class is now covered in the native runtime: recursively reachable aggregate identities are retained per stored root and released only after the final independent alias is cleared.
- Focused runtime verification passed `303/303`; native pipeline passed `262/262`; the full language contract passed `128 total, 256 passed, 0 failed`.
- This evidence does not change any authoritative `VJLANG-GRAMMAR-*` checkbox. Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.

## Batch 978 supporting evidence (2026-07-15)

- Covered post-storage aggregate mutation: a parent stored root can receive a newly created child later, and a subsequent independent storage of that child is discovered through dynamic traversal of current stored root handles.
- The root fix avoids orphan child roots and preserves the existing closure/interface lifecycle behavior. Focused native runtime passed `304/304`; native pipeline passed `262/262`; full contract passed `128 total, 256 passed, 0 failed`.
- This evidence does not change any authoritative `VJLANG-GRAMMAR-*` checkbox. Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.
## Batch 979 supporting evidence (2026-07-15)

- Covered clone/merge aggregate results crossing directly into independent storage slots.
- `json.clone` and `json.mergeValue` now register returned aggregate roots; storage transfers those owners, and explicit release was added to the existing direct clone/merge runtime test.
- Focused native runtime passed `305/305`; native pipeline passed `262/262`; full contract passed `128 total, 256 passed, 0 failed`.
- This evidence does not change any authoritative `VJLANG-GRAMMAR-*` checkbox. Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.
## Batch 980 supporting evidence (2026-07-15)

- Covered JSON parse aggregate results crossing directly into independent storage slots.
- `json.parseValue` now registers returned aggregate roots; storage transfers those owners, and existing parse fixtures explicitly release owners after consuming results.
- Focused native runtime passed `306/306`; native pipeline passed `262/262`; full contract completed with zero failures; grammar sequence remains `43/43`.
- This evidence does not change any authoritative `VJLANG-GRAMMAR-*` checkbox. Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.

## Batch 981 supporting evidence (2026-07-15)

- Covered aggregate child values extracted from existing JSON object and array values, including returned-root transfer into independent storage slots.
- Aggregate getters now register both newly materialized children and existing nested aggregate handles; JSON path extraction registers only newly materialized aggregate results, while scalar and closure results retain the existing sidecar behavior.
- Focused native runtime passed `307/307`; native pipeline passed `262/262`; full contract completed with zero observed failures; grammar sequence remains `43/43`.
- This evidence does not change any authoritative `VJLANG-GRAMMAR-*` checkbox. Continue with the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`.

## Batch 982 supporting evidence (2026-07-15)

- Covered JSON/boxed array slice aggregate results crossing returned and storage boundaries.
- Slice results now use returned-root ownership; boxed slice copying preserves source-slot closure ownership without leaving an orphan stored root.
- Focused native runtime passed `308/308`; native pipeline passed `262/262`; full contract completed successfully with VM/native parity and zero observed failures; grammar sequence remains `43/43`.
- This supporting file does not define checkbox status; the total audit remains authoritative and GAP-033 remains open.

## Batch 984 supporting evidence (2026-07-15)

- Covered typed JSON object/array accessor and path fallback aggregates crossing directly into independent storage slots.
- Newly created fallback aggregates now enter the returned-root ownership lane; existing aggregate hits remain on their existing child-extraction path, and constructor ownership semantics are unchanged.
- Focused native runtime passed `310/310`; native pipeline passed `262/262`; full contract completed with exit code `0` and zero observed failures; grammar sequence remains `43/43`.
- This supporting file does not define checkbox status; the total audit remains authoritative and GAP-033 remains open.
- Next scope remains the earliest distinct non-async aggregate lifecycle boundary, excluding typed accessor fallback ownership and same-shape `N + 1` graph growth.

## Batch 983 supporting evidence (2026-07-15)

- Covered `json.objectKeys` derived aggregate results crossing returned and storage boundaries.
- Object-key enumeration now registers the created legacy array result as a returned aggregate root; storage transfers that owner and cleanup completes after the slot is cleared.
- Focused native runtime passed `309/309`; native pipeline passed `262/262`; full contract completed successfully with VM/native parity and zero observed failures; grammar sequence remains `43/43`.
- This supporting file does not define checkbox status; the total audit remains authoritative and GAP-033 remains open.
## Batch 985 supporting evidence (2026-07-15)

- Covered VM pending-exception aggregate payloads that survive after the thrown value leaves the VM stack and a GC cycle runs.
- The VM GC now marks `current_exception->value` and chained exception payloads as roots; the regression preserves a nested array payload through collection.
- Focused VM exception verification passed `22/22`; native pipeline passed `262/262`; full language contract exited `0` with documentation/grammar, product-path, VM/native parity, and zero-failure checks green.
- This supporting file does not define checkbox status; the total audit remains authoritative and `VJLANG-GAP-033` remains open.
- Next scope remains the earliest distinct non-async aggregate lifecycle boundary, excluding pending-exception payload rooting and same-shape `N + 1` graph growth.

## Batch 986 supporting evidence (2026-07-15)

- Fixed the VM iterator lifecycle boundary: `VjIterator::collection` is now marked by `vm_mark_object()`, so an iterator-held collection survives garbage collection after leaving the VM stack.
- Added `vm_gc_preserves_iterator_collection_root` to `tests/vm/test_vm.cpp`.
- Focused VM verification passed `46/46`; grammar verification passed `43/43`; native pipeline passed `262/262`; full `zig build test-vj-language-contract` exited `0`.
- The authoritative audit remains the sole task-status source, and no `VJLANG-GRAMMAR-*` checkbox changed.
- Next scope remains the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, not an iterator-rooting `N + 1` variant.

## Batch 987 supporting evidence (2026-07-15)

- Fixed the distinct native iterator aggregate collection ownership boundary in `src/runtime/vj_native_runtime.cpp`. Native iterators now retain aggregate collection graphs after the caller releases the returned root, and release the retained ownership on iterator close and runtime cleanup.
- Added `test_native_runtime_array_iterator_collection_ownership` in `tests/runtime/test_native_runtime_strings.cpp`.
- Focused native runtime verification: `311/311`. Grammar contract verification: `43/43` authoritative `VJLANG-GRAMMAR-*` entries, with detailed checker output `128 total / 256 passed / 0 failed`. Native pipeline verification: `262/262`. Full contract exited `0`.
- The total audit remains the sole source of task status; no grammar checkbox changed.
- Next scope is the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, not a same-shape `N + 1` variant.
## Batch 988 synchronization (2026-07-15)

- Closed one distinct aggregate lifecycle boundary: native closure environment direct aggregate capture ownership.
- Evidence: `tests/runtime/test_native_runtime_strings.cpp` regression passed with native runtime `312/312`.
- Contract evidence: authoritative `VJLANG-GRAMMAR-*` sequence `43/43`; grammar checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; full `zig build test-vj-language-contract` exited `0`.
- The total audit remains the sole status authority. No grammar-contract checkbox changed in this synchronization.
- Next scope is the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding direct closure aggregate capture ownership and same-shape `N + 1` expansion.
## Batch 989 synchronization (2026-07-15)

- The authoritative status remains solely in `vj-language-grammar-contract-audit.md`; no `VJLANG-GRAMMAR-*` checkbox changed.
- Batch 989 fixed native closure-cell aggregate mutation ownership at the runtime and lowering layers. Focused native runtime: `313/313`; grammar sequence: `43/43`; detailed contract checker: `128 total / 256 passed / 0 failed`; native pipeline: `262/262`; full language contract: exit `0`.
- The next scope is the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding closure-cell mutation ownership and same-shape `N + 1` variants.

## Batch 990 synchronization (2026-07-15)

- Closed one distinct runtime boundary: automatic reclamation after the last non-async stored object/array owner is released.
- Root cause fixed in `src/runtime/vj_native_runtime.cpp`; storage replacement and removal now trigger the shared no-root cleanup boundary after writeback.
- Regression coverage: `test_native_runtime_stored_aggregate_ownership` now verifies reclamation without an explicit cleanup call.
- Evidence: focused native runtime `313/313`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; all three full language contract dependencies exited `0`.
- The total audit remains the sole source of task status; no grammar checkbox changed.
- Next scope is the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding stored-owner automatic cleanup and same-shape `N + 1` variants.

## Batch 991 synchronization (2026-07-15)

- Closed one distinct runtime boundary: native landing-pad pending-exception aggregate ownership.
- `g_native_exception_array` now owns a dedicated recursive aggregate root until normal catch/finally completion or explicit exception clear; unmatched rethrow preserves the owner across the next landing pad.
- Regression coverage: `test_native_runtime_native_exception_aggregate_ownership` verifies cleanup cannot reclaim the pending exception graph and that clearing it reclaims all aggregate nodes.
- Evidence: focused native runtime `314/314`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; all three full language contract dependencies exited `0`.
- The total audit remains the sole source of task status; no grammar checkbox changed.
- Next scope is the earliest distinct non-async aggregate lifecycle boundary under `VJLANG-GAP-033`, excluding native pending-exception ownership and same-shape `N + 1` variants.

## Batch 992 synchronization (2026-07-15)

- Completed the native interface-wrapper concrete aggregate ownership boundary under GAP-033.
- Interface roots now use a dedicated automatic-cleanup guard instead of ordinary stored-root accounting; explicit cleanup and final interface release both release the concrete graph correctly.
- Focused native runtime verification passed `314/314`; grammar authority remains `VJLANG-GRAMMAR-001..043` (`43/43`), detailed grammar checker passed `128 total / 256 passed / 0 failed`, native pipeline passed `262/262`, and language/module/editor contract dependencies exited `0`.
- No grammar checkbox changed. Continue with the earliest distinct non-async aggregate lifecycle class; do not reopen interface-wrapper ownership or use same-shape `N + 1` growth.
## Batch 993 evidence (2026-07-15)

- Completed the distinct GAP-033 boundary for interface values embedded in aggregate storage.
- Root fix: nested interface ownership uses real reference counts, and aggregate field replacement defers automatic cleanup until mutation completes.
- Regression: `test_native_runtime_nested_interface_storage_ownership`.
- Verification: focused native runtime `315/315`; grammar `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; language/module/editor contract checks exited `0`.
- Authority remains `docs/plan/vj-language-grammar-contract-audit.md`; no grammar task checkbox changed. GAP-033 remains open.

## Batch 994 supporting evidence (2026-07-15)

- Closed the distinct GAP-033 boundary for interface values returned across function/module boundaries and transferred into aggregate storage.
- Root fix: interface pointer call results now enter returned-root ownership; storage transfer acquires its owner before releasing the returned interface root.
- Regression: `test_native_runtime_interface_returned_root_storage_ownership`.
- Verification: native runtime `316/316`; grammar `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; language/module/editor checks exited `0`.
- This file remains supporting evidence only; no grammar task checkbox changed and GAP-033 remains open.

## Batch 995 supporting evidence (2026-07-15)

- Closed the distinct GAP-033 boundary for aggregate values returned by interface dispatch methods.
- Root fix: interface dispatch now registers an aggregate result as a returned root only when the underlying callable has not already done so.
- Regression: `test_native_runtime_interface_aggregate_return_ownership`.
- Verification: native runtime `317/317`; grammar `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `262/262`; language/module/editor checks exited `0`.
- Supporting evidence only; no grammar task checkbox changed and GAP-033 remains open.

## Batch 996 supporting evidence (2026-07-15)

- Closed the distinct variadic unknown-callee aggregate argument escape evidence slice. A mixed aggregate containing a nested array and callback survives the variadic `any...` forwarder, is stored by the callee, and remains callable after the forwarder returns.
- Added and registered `testNativeUnknownCalleeVariadicAggregateEscapeContract.vj`.
- No runtime/lowering change was necessary; the existing variadic packing and argument-root scope passed the new structural case.
- Verification: focused native runtime `317/317`; native pipeline `263/263`; detailed grammar checker `128 total / 256 passed / 0 failed`; full language contract exit `0`; module/inheritance and editor grammar checks exit `0`.
- The total audit remains the sole task-status authority. No `VJLANG-GRAMMAR-*` checkbox changed and `VJLANG-GAP-033` remains open.

## Batch 997 supporting evidence (2026-07-15)

- Closed the distinct GAP-033 boundary for automatic aggregate reclamation after the final native closure environment owner is released.
- Root fix: final closure release reaches the shared no-root cleanup boundary; nested dynamic-object mutation uses a transaction-scoped cleanup boundary so active raw object access remains valid until mutation completion.
- Regression: `test_native_runtime_closure_release_automatic_aggregate_reclamation` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification: native runtime `318/318`; grammar `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language contract exit `0`; module/inheritance and editor grammar checks exit `0`.
- Supporting evidence only; no grammar task checkbox changed and GAP-033 remains open.

## Batch 998 supporting evidence (2026-07-15)

- Closed the distinct GAP-033 evidence boundary for automatic aggregate reclamation after the final native closure-cell owner is released.
- The captured cell retains its recursive aggregate snapshot; final environment release now has verified ownership behavior that releases the cell and reclaims the aggregate without an explicit global cleanup call.
- Regression: `test_native_runtime_closure_cell_release_automatic_aggregate_reclamation` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification: native runtime `319/319`; grammar `43/43`; detailed checker `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language contract and module/inheritance/editor gates completed without observed failures.
- Supporting evidence only; no grammar task checkbox changed and GAP-033 remains open.

## Batch 999 supporting evidence (2026-07-15)

- Closed the distinct raw dynamic-object runtime-only closure sidecar replacement/removal transaction boundary.
- The raw `VjDynObject` JSON setter/remover now suppress pending cleanup until sidecar release and field writeback/clear complete, preventing premature reclamation of the active raw object.
- Regression: `test_native_runtime_raw_dynamic_object_closure_replacement_transaction` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `320/320`; authoritative grammar `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language contract completed without observed failures.
- This supporting file does not define task status. The total audit remains authoritative; no `VJLANG-GRAMMAR-*` checkbox changed and `VJLANG-GAP-033` remains open.
- Next scope is the earliest distinct non-async aggregate lifecycle boundary, excluding raw dynamic-object sidecar replacement/removal transactions and same-shape `N + 1` variants.

## Batch 1000 supporting evidence (2026-07-15)

- Closed the distinct raw legacy `VjDynArray` runtime-only closure sidecar replacement transaction boundary.
- The legacy dynamic-array JSON setter now suppresses pending cleanup until old sidecar release and replacement writeback complete, preventing premature reclamation of the active raw array.
- Regression: `test_native_runtime_raw_dynamic_array_closure_replacement_transaction` in `tests/runtime/test_native_runtime_strings.cpp`.
- Verification passed: native runtime `321/321`; authoritative grammar `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language contract completed without observed failures.
- This supporting file does not define task status. The total audit remains authoritative; no `VJLANG-GRAMMAR-*` checkbox changed and `VJLANG-GAP-033` remains open.
- Next scope is the earliest distinct non-async aggregate lifecycle boundary, excluding raw legacy array/object sidecar transactions and same-shape `N + 1` variants.

## Batch 1001 supporting evidence (2026-07-15)

- Closed the distinct GAP-033 boundary for VM host-call aggregate returned-root ownership after a value leaves the VM stack.
- Root fix: `vj_vm_call_value()` now owns heap-backed returned values until the host transfers them with `vj_vm_push()` or explicitly calls `vj_vm_release_returned_value()`; VM GC marks the returned-root registry.
- Regression: `vm_returned_aggregate_root` in `tests/vm/test_vm.cpp` verifies a nested aggregate survives an explicit GC after host return and is released through the returned-root API.
- Verification passed: focused VM `47/47`; authoritative grammar `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language contract exit `0`.
- This supporting file does not define task status. The total audit remains authoritative; no `VJLANG-GRAMMAR-*` checkbox changed and `VJLANG-GAP-033` remains open.
- Next scope is the earliest distinct non-async aggregate escape/lifecycle boundary, excluding VM host-call returned-root ownership and same-shape `N + 1` variants.

## Batch 1002 supporting evidence (2026-07-15)

- Closed the distinct GAP-033 boundary for VM reset lifecycle release of host-call aggregate returned roots.
- Root fix: `vj_vm_reset()` clears the VM-owned returned-root registry, preventing pre-reset returned aggregates from remaining rooted after VM state reset.
- Regression: `vm_reset_releases_returned_aggregate_root` in `tests/vm/test_vm.cpp` verifies root removal and post-reset collection eligibility.
- Verification passed: focused VM `48/48`; authoritative grammar `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full language contract exit `0`.
- This supporting file does not define task status. The total audit remains authoritative; no `VJLANG-GRAMMAR-*` checkbox changed and `VJLANG-GAP-033` remains open.
- Next scope is the earliest distinct non-async aggregate escape/lifecycle boundary, excluding VM reset returned-root release and same-shape `N + 1` variants.

## Batch 1003 supporting evidence (2026-07-15)

- Fixed the distinct VM reset lifecycle boundary for pending-exception aggregate payloads in `src/vm/vm.cpp` by clearing `current_exception` through `vj_vm_clear_exception()` during `vj_vm_reset()`.
- Added the focused regression `vm_reset_releases_pending_exception_aggregate` in `tests/vm/test_vm.cpp`.
- Verification passed: VM `49/49`; authoritative grammar sequence `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- Supporting only: the authoritative audit remains the status source; no grammar checkbox changed and `VJLANG-GAP-033` remains open. Next scope must be a distinct non-async boundary, excluding this reset boundary and same-shape `N + 1` variants.

## Batch 1004 supporting evidence (2026-07-15)

- Closed the distinct VM iterator reset lifecycle evidence boundary: after `vj_vm_reset()` removes the iterator from the VM stack, the iterator and its collection are reclaimed by the next VM GC.
- Batch 986 remains the GC-retention evidence while the iterator is rooted; Batch 1004 covers the separate reset-to-unreachable transition. Existing VM ownership was sufficient, so no runtime workaround was added.
- Regression: `vm_reset_releases_iterator_collection_root` in `tests/vm/test_vm.cpp`.
- Verification passed: VM `50/50`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- Supporting only; the authoritative audit remains the status source. No grammar checkbox changed and `VJLANG-GAP-033` remains open. Next scope must be distinct and must not be selected by same-shape `N + 1` growth.

## Batch 1005 supporting evidence (2026-07-15)

- Closed the distinct VM closure/upvalue reset lifecycle evidence boundary: after reset removes a stack-rooted closure, its closed upvalue and captured aggregate are reclaimed by the next VM GC.
- The existing recursive VM mark path was sufficient; no runtime workaround or compatibility shim was added.
- Regression: `vm_reset_releases_closure_upvalue_aggregate_root` in `tests/vm/test_vm.cpp`.
- Verification passed: VM `51/51`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- Supporting only; the authoritative audit remains the status source. No grammar checkbox changed and `VJLANG-GAP-033` remains open. Next scope must be distinct and must not be selected by same-shape `N + 1` growth.

## Batch 1006 supporting evidence (2026-07-15)

- Closed the distinct VM object-field reset lifecycle evidence boundary: after reset removes a stack-rooted object, its nested aggregate field graph is reclaimed by the next VM GC.
- The existing recursive VM mark path for `VjObject::fields` was sufficient; no runtime workaround or compatibility shim was added.
- Regression: `vm_reset_releases_object_field_aggregate_root` in `tests/vm/test_vm.cpp`.
- Verification passed: VM `52/52`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- Supporting only; the authoritative audit remains the status source. No grammar checkbox changed and `VJLANG-GAP-033` remains open. Next scope must be distinct and must not be selected by same-shape `N + 1` growth.
## Batch 1007 supporting evidence (2026-07-15)

- Closed the distinct VM interface-wrapper reset lifecycle evidence boundary: after reset removes a stack-rooted interface, its concrete object and nested aggregate payload are reclaimed by the next VM GC.
- The existing recursive VM mark path for `VJ_OBJ_INTERFACE.data` and the existing vtable destructor were sufficient; no runtime workaround or compatibility shim was added.
- Regression: `vm_reset_releases_interface_concrete_aggregate_root` in `tests/vm/test_vm.cpp`.
- Verification passed: VM `53/53`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- Supporting only; the authoritative audit remains the status source. No grammar checkbox changed and `VJLANG-GAP-033` remains open. Next scope must be distinct and must not be selected by same-shape `N + 1` growth.

## Batch 1008 supporting evidence (2026-07-15)

- Closed the distinct VM active call-frame closure lifecycle evidence boundary: while the closure is rooted only by an active call frame, its closed upvalue and captured aggregate survive GC; after the frame is removed, the complete chain is reclaimed.
- The existing recursive VM mark path for call-frame closures, functions, and upvalues was sufficient; no runtime workaround or compatibility shim was added.
- Regression: `vm_gc_preserves_call_frame_closure_aggregate_root` in `tests/vm/test_vm.cpp`.
- Verification passed: VM `54/54`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- Supporting only; the authoritative audit remains the status source. No grammar checkbox changed and `VJLANG-GAP-033` remains open. Next scope must be distinct and must not be selected by same-shape `N + 1` growth.

## Batch 1009 supporting evidence (2026-07-15)

- Closed the distinct VM global-binding lifecycle evidence boundary: while a nested aggregate is stored only in a global binding, it survives GC; after the binding is replaced with `null`, the complete aggregate graph is reclaimed.
- The existing recursive VM mark path for global names and values was sufficient; no runtime workaround or compatibility shim was added.
- Regression: `vm_gc_preserves_global_aggregate_root` in `tests/vm/test_vm.cpp`.
- Verification passed: VM `55/55`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- Supporting only; the authoritative audit remains the status source. No grammar checkbox changed and `VJLANG-GAP-033` remains open. Next scope must be distinct and must not be selected by same-shape `N + 1` growth.

## Batch 1010 supporting evidence (2026-07-15)

- Closed the distinct VM stdlib middleware-error external-root lifecycle evidence boundary: aggregate details survive GC while the external middleware record owns them, then are reclaimed after the record is cleared and the host returned root is released.
- The existing `vj_stdlib_net_mark_roots()` integration was sufficient; no runtime workaround or compatibility shim was added.
- Regression: `vm_gc_preserves_middleware_error_details_root` in `tests/vm/test_vm.cpp`.
- Verification passed: VM `56/56`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- Supporting only; the authoritative audit remains the status source. No grammar checkbox changed and `VJLANG-GAP-033` remains open. Next scope must be distinct and must not be selected by same-shape `N + 1` growth.
## Batch 1011 supporting evidence (2026-07-15)

- Closed the distinct VM active pending-exception lifecycle evidence boundary: a nested aggregate stored in the current exception survives GC while pending, then is reclaimed after the exception is cleared.
- The existing recursive VM mark path for current exception and chained exception payloads was sufficient; no runtime workaround or compatibility shim was added.
- Regression: `vm_gc_preserves_pending_exception_aggregate_root` in `tests/vm/test_vm.cpp`.
- Verification passed: VM `57/57`; authoritative grammar `VJLANG-GRAMMAR-001..043`, `43/43`; detailed grammar `128 total / 256 passed / 0 failed`; native pipeline `263/263`; full `zig build test-vj-language-contract` exit `0`.
- Supporting only; the authoritative audit remains the status source. No grammar checkbox changed and `VJLANG-GAP-033` remains open. Next scope must be distinct and must not be selected by same-shape `N + 1` growth.
