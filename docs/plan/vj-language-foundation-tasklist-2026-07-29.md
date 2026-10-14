# VJ Language Foundation Task List

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Status:** Complete (`VJLANG-FOUNDATION-001..016` complete)
**Authority:** This document owns the bounded language-foundation work for the
VJ design goal: simple, gradual, general-purpose, and capable of building real
products. It does not replace the grammar-contract audit, the design-defect
closure plan, or the portable-release plan.

## 1. Purpose

VJ is intended to be a simple, gradual language that can be used to build
servers, games, tools, desktop applications, and other products. Server
development is one target, not the language's identity. This task list closes
the minimum language and runtime foundations needed for that direction.

The goal is not to reproduce Rust, Go, TypeScript, Swift, or Python. Those
languages are comparison points only. Every task must answer whether a
capability is required by VJ's own product philosophy before adding syntax or
semantic complexity.

## 2. Locked design principles

1. **Simple first:** a new user should be able to understand the core language
   without learning multiple overlapping abstraction systems.
2. **Gradual typing:** code may start with few annotations and become more
   precise without a semantic rewrite.
3. **Product foundation:** prioritize capabilities needed by real applications,
   not language-feature completeness as a goal by itself.
4. **GC by default:** VJ does not pursue Rust-equivalent ownership or borrow
   checking in this scope. Resource lifetime still needs an explicit contract.
5. **Native and VM parity:** the same VJ source must have the same language
   meaning on VM and supported native targets.
6. **Explicit boundaries:** dynamic values, errors, resources, modules, FFI,
   and concurrency must have visible and testable boundaries.
7. **No fake surface:** reserved or future features must not be taught as
   current language behavior.
8. **No scope by imitation:** a feature enters VJ only when it solves a VJ
   product problem with an acceptable complexity cost.

## 3. Scope boundaries

### Included

- Core language philosophy and surface-area reduction
- Gradual typing and type-system ergonomics
- Fundamental collections
- Errors and deterministic resource cleanup
- Modules, packages, FFI, and executable product boundaries
- VM/native semantic parity
- GC, latency, and product performance observability
- A minimal general-purpose concurrency foundation
- Compiler, formatter, language-server, debugger, and profiler contracts
- Representative server, game, and tool product acceptance

### Not included in this wave

- A Web-specific async/Promise language
- Rust-style borrow checking or ownership inference
- Full typeclass/HKT/associated-type machinery
- Reflection as a replacement for typed APIs
- A second workflow language or Canvas-specific syntax
- Reopening completed `VJLANG-GRAMMAR-*`, GAP-033/034, or `VLDD-*`
  tasks without a new reproduction and owner task

## 4. Ordered tasks

### Wave A — Define the language identity

- [x] **VJLANG-FOUNDATION-001** Freeze the VJ language charter
  - Write the one-page answer to: who uses VJ, what products it targets, what
    VJ optimizes for, and what it deliberately does not optimize for.
  - Define the priority order among simplicity, gradual typing, native
    performance, runtime safety, iteration speed, and domain breadth.
  - Verify that the charter agrees with the product-direction document and
    contains no Web-first or feature-count goal.
  - Evidence: [VJ Language Charter](vj-language-charter-2026-07-29.md) freezes
    the product range, priority order, GC/native boundary, VM/native parity
    rule, library-before-domain-syntax rule, and explicit non-goals. It was
    checked against `vj-product-direction-2026-07-18.md`; no Web-first or
    feature-count objective was introduced.

- [x] **VJLANG-FOUNDATION-002** Establish the minimum core-language surface
  - Inventory every active, reserved, and future keyword/operator/type form.
  - Classify each as core, product-library, advanced, historical, or deferred.
  - Remove or quarantine duplicate concepts whose semantics are not distinct,
    such as overlapping function, mutability, metaprogramming, or pointer
    surfaces.
  - Verify parser, formatter, language reference, editor grammar, and invalid
    fixtures agree.
  - Evidence: [core surface classification](vj-language-core-surface-2026-07-29.md)
    freezes the product-level categories and duplicate-concept policy. The
    generated syntax inventory was regenerated to 287 rows. The editor parser
    now rejects reserved `use` declarations and no longer adds `default`,
    `override`, or `virtual` to its keyword set; its reserved expression
    diagnostics remain covered by tests.
  - Verification: `python3 scripts/checks/language/check_vj_syntax_inventory.py` passed with
    287 explicit rows; `python3 scripts/checks/language/check_vj_language_grammar_contract.py`
    passed with 121 tokens and 83 rules; `python3
    scripts/checks/language/check_vj_editor_grammar_contract.py` passed with 49 keywords and
    36 operators; `npm run compile && npm test` passed the language-server
    parser/LSP suite, including reserved-expression and reserved-`use` tests.

- [x] **VJLANG-FOUNDATION-003** Define the language complexity budget
  - Establish a measurable budget for core concepts, special cases, implicit
    conversions, and syntax forms.
  - Require a design note for any new core keyword or type-system rule showing
    the product problem, alternatives rejected, and user-facing complexity.
  - Verify a machine-readable feature inventory can detect undocumented
    surface growth.
  - Evidence: [complexity budget](vj-language-complexity-budget-2026-07-29.json)
    freezes the current 49 lexer keywords, 46 operator-like tokens, 121
    grammar tokens, 83 grammar rules, 287 generated inventory rows, one
    compatibility alias, three metaprogramming layers, and zero implicit
    dynamic conversions. `scripts/checks/language/check_vj_language_complexity_budget.py`
    compares those declarations with the source lexer, grammar enums, operator
    matrix, and generated inventory; `make check-vj-language-complexity-budget`
    is the maintained entrypoint.
  - Verification: `python3 scripts/checks/language/check_vj_language_complexity_budget.py`,
    `make check-vj-language-complexity-budget`, `python3 -m json.tool
    docs/plan/vj-language-complexity-budget-2026-07-29.json`, and `git diff
    --check` all passed. The checker reports `49/49` keywords, `46/46`
    operators, `121/121` grammar tokens, `83/83` grammar rules, `287/287`
    inventory rows, and zero implicit dynamic conversions.

### Wave B — Make gradual typing usable

- [x] **VJLANG-FOUNDATION-004** Lock the value/type boundary
  - Freeze the roles of `any`, `unknown`, `object`, `JsonValue`, nullable
    types, structs, enums, interfaces, and unions.
  - Define when inference, explicit annotation, narrowing, and runtime checks
    are required.
  - Keep the hard `any` boundary; do not solve ergonomics by reopening implicit
    `any -> T`.
  - Verify VM, native, compiler diagnostics, docs, and editor behavior use the
    same matrix.
  - Evidence: [value/type boundary matrix](vj-language-value-type-boundary-2026-07-29.json)
    freezes nine roles: `any`, internal `unknown`, open `object`, library-owned
    `JsonValue`, nullable values, structs, enums, interfaces, and unions. It
    also freezes inference, narrowing, hard-any, diagnostic, and VM/native
    parity rules. The maintained checker is
    `scripts/checks/language/check_vj_language_value_type_boundary.py`, exposed through
    `make check-vj-language-value-type-boundary`.
  - Verification: `python3 scripts/checks/language/check_vj_language_value_type_boundary.py`,
    `make check-vj-language-value-type-boundary`, JSON validation, and
    `git diff --check` passed. VM positive fixtures and negative compile
    fixtures passed. Native builds and executions of
    `testAnyAsIntNarrowContract.vj` and `testNullTypeNativeContract.vj` also
    passed; the stale design-doc fallback from unresolved inference to `any`
    was corrected to `unknown`.

- [x] **VJLANG-FOUNDATION-005** Reduce dynamic-boundary annotation tax
  - Measure real product code that crosses JSON, database, file, network, and
    FFI boundaries.
  - Add only the smallest set of typed helpers or inference rules that reduce
    repetitive casts without weakening soundness.
  - Verify before/after annotation counts, negative type cases, and VM/native
    behavior on representative product fixtures.
  - Evidence: [dynamic-boundary tax measurement](vj-language-dynamic-boundary-tax-2026-07-29.json)
    audits 207 first-party VJ files across JSON, database, file/network, and
    FFI boundaries. It records zero first-party call-site dynamic casts before
    and after the existing helper surface. `std.json` already provides typed
    object/array/path getters, `std.jsonValue.fromAny` provides explicit JSON
    ingress, and database mixed-parameter `any` is an intentional boundary.
    No new inference rule, syntax, or duplicate helper family was justified.
    The maintained checker is
    `scripts/checks/language/check_vj_language_dynamic_boundary_tax.py`, exposed through
    `make check-vj-language-dynamic-boundary-tax`.
  - Verification: the measurement checker, JSON validation, VM positive and
    negative fixtures, native object/ABI fixtures, and `git diff --check` pass.

- [x] **VJLANG-FOUNDATION-006** Complete the fundamental type-composition
  contract
  - Freeze the supported product subset of generics, constraints, interfaces,
    `impl`, function types, enum payloads, pattern matching, and operator
    overloads.
  - Document unsupported combinations instead of leaving accidental behavior.
  - Verify positive, negative, cross-module, VM, and native fixtures for the
    chosen subset.
  - Evidence: [type-composition contract](vj-language-type-composition-contract-2026-07-29.json)
    freezes seven finite groups: generics, constraints, interfaces/`impl`,
    function types, enum payloads, patterns, and operator overloads. It keeps
    explicit composition, nominal structs, explicit `impl` conformance,
    dynamic narrowing, and VM/native semantic parity as global rules. HKT,
    typeclasses, automatic duck typing, implicit inheritance, refutable
    declaration patterns, operator dispatch by overload set, and index
    assignment remain explicitly unsupported. The maintained checker is
    `scripts/checks/language/check_vj_language_type_composition_contract.py`, exposed through
    `make check-vj-language-type-composition-contract`.
  - Verification: the composition checker, JSON validation, positive,
    negative, cross-module, and native fixture paths pass; focused fixture
    execution confirms the selected subset and rejects the documented edges.

### Wave C — Provide product-grade foundations

- [x] **VJLANG-FOUNDATION-007** Add the minimum typed collection foundation
  - Decide and implement the minimum product collection set beyond arrays,
    tuples, and open objects; Map and Set are the default candidates.
  - Define iteration, mutation, equality, hashing, generic typing, ordering,
    serialization, and native/VM representation.
  - Verify server, game, compiler-tool, and native smoke fixtures.
  - Evidence: [typed collection foundation audit](vj-language-collection-foundation-audit-2026-07-29.md)
    freezes the bounded `Map<K,V>` / `Set<T>` contract, supported hashable
    domain, insertion-order iteration, explicit JSON serialization, and
    gradual handle boundary. The semantic generic type surface, VM/native
    value-preserving operations, aggregate GC/native ownership, structural
    equality, and legacy compatibility boundaries are covered by executable
    fixtures. Product-shaped server, game/update-loop, and compiler-tool
    fixtures pass on both VM and native executable paths.

- [x] **VJLANG-FOUNDATION-008** Define errors and resource cleanup
  - Decide the role of `throw/catch`, typed errors, returned error values, and
    `defer` for product code.
  - Define deterministic cleanup for files, sockets, locks, native handles,
    graphics resources, and external processes without requiring a borrow
    checker.
  - Evidence: [error and resource contract](vj-language-error-resource-contract-2026-07-29.md)
    defines exceptional throws, ordinary returned-error values, LIFO
    `defer`, explicit resource ownership, and the unsupported-resource
    boundary. VM destruction now closes abandoned database connections and
    result sets instead of leaking process-global handle state. Defer/throw,
    typed-error, database-cleanup, VM/native, and FFI destruction fixtures
    provide executable evidence.

- [x] **VJLANG-FOUNDATION-009** Freeze modules, packages, and FFI as one product
  boundary
  - Define import/export visibility, package identity, dependency versions,
    module initialization, cyclic imports, native linking, and public ABI rules.
  - Make the smallest supported package workflow reproducible from a clean
    checkout and a clean host.
  - Evidence: [module, package, and FFI contract](vj-language-module-package-ffi-contract-2026-07-29.md)
    freezes canonical module identity, export visibility, dependency-graph
    initialization, package/lockfile identity and source policy, native C
    ABI ownership, and FFI destruction rules. Multi-module VM/native,
    cross-module diagnostics, clean-project package installation, and FFI
    ownership fixtures pass.

- [x] **VJLANG-FOUNDATION-010** Establish runtime and native semantic parity
  - Create one parity matrix for values, calls, closures, errors, collections,
    modules, GC-visible behavior, FFI handles, and unsupported operations.
  - Every supported language feature must either pass both paths or be clearly
    marked as target-limited.
  - Verify the matrix through executable fixtures rather than documentation
    claims.
  - Evidence: [VM/native semantic parity matrix](vj-language-vm-native-parity-matrix-2026-07-29.md)
    defines the shared exit-status/stdout/stderr contract across primitive
    values, aggregates, calls, closures, errors, `defer`/`finally`, typed
    collections, modules, and GC-visible aggregate retention. FFI host-handle
    lifecycle remains owned by the native FFI suite rather than being falsely
    represented as a pure VJ fixture.
  - Verification: `python3 scripts/checks/language/check_vj_vm_native_parity.py` passed every
    matrix row with zero VM/native mismatches; `zig build test-ffi` passed
    `27/27`.

### Wave D — Support real products without over-specializing the language

- [x] **VJLANG-FOUNDATION-011** Define the minimal concurrency/task foundation
  - Decide the runtime/standard-library baseline for threads, tasks, channels or
    message passing, cancellation, synchronization, and shutdown.
  - Do not add Web Promise syntax unless the general product model requires it.
  - Define the GC and native interaction rules for concurrent code.
  - Verify a server workload, a game-style frame/update workload, and a tool
    workload with deterministic failure and shutdown behavior.
  - Evidence: [concurrency foundation](vj-language-concurrency-foundation-2026-07-29.md)
    freezes a runtime/library baseline without adding async syntax, Promise, or
    channel concepts to the core language. The executor now honors configured
    multi-threaded runs; future cancellation, shutdown, explicit ownership, and
    GC/native aggregate transport are documented as visible boundaries.
  - Verification: `zig build test-async` passed `55/55`, including the
    thread-pool overlap regression, server/game/tool workload regression, and
    existing future/task ownership, cancellation, combinator, and shutdown
    tests.

- [x] **VJLANG-FOUNDATION-012** Define GC and real-time product behavior
  - Measure allocation, collection pauses, memory growth, closure retention,
    native handles, and large-object behavior.
  - Define the observability and control surface needed by game and long-running
    product developers.
  - Verify bounded representative workloads; do not claim hard real-time
    guarantees unless the runtime can prove them.
  - Evidence: [GC and real-time contract](vj-language-gc-realtime-contract-2026-07-29.md)
    freezes GC-by-default behavior, stop-the-world versus incremental modes,
    time-budget configuration, root/pinning/write-barrier boundaries, native
    async ownership, explicit resource shutdown, and the absence of a hard
    real-time guarantee.
  - Verification: `zig build test-gc` passed `32/32`, `zig build
    test-mem-compact` passed `23/23`, and `zig build test-mem-profile` passed
    `23/23`.

- [x] **VJLANG-FOUNDATION-013** Complete the developer-tool foundation
  - Align compiler diagnostics, formatter, language server, debugger, profiler,
    test runner, and build commands around the same language contract.
  - Prioritize source spans, type explanations, module paths, runtime failures,
    and VM/native comparison.
  - Verify a new user can create, run, test, debug, and profile a small product
    without undocumented commands.
  - Evidence: [developer-tool foundation](vj-language-tooling-foundation-2026-07-29.md)
    aligns compiler/LSP diagnostics, formatter comment trivia, test runner,
    debugger diagnostics ABI, and memory/profile tooling. It also records that
    auxiliary tools remain source-checkout tools until separately distributed.
  - Verification: `zig build vjfmt`, `zig build test-test-runner` (`22/22`),
    `zig build test-diagnostics-abi`, `zig build test-vm-debug`, `zig build
    test-mem-profile` (`23/23`), the real `vj profile` integration, and the
    formatter comment fixture diff all passed. The nonexistent
    `test-profiler` build step is explicitly not treated as evidence.

- [x] **VJLANG-FOUNDATION-014** Run three representative product validations
  - Build one small server, one small game/update-loop program, and one small
    CLI/tool program using only supported VJ capabilities.
  - Record where the language forces accidental complexity, unsafe escape
    hatches, excessive annotations, or native/VM divergence.
  - Convert only reproduced problems into new bounded tasks; do not expand the
    plan from imagined future requirements.
  - Evidence: [representative product validation](vj-language-product-validation-2026-07-29.md)
    covers a server listener, a game/update-loop program, and a CLI/compiler
    tool, plus a shared server/game/tool collection workload. The samples use
    the current core language and libraries without adding Web-specific syntax.
  - Verification: server VM and native listener smoke passed; game and CLI
    samples passed on VM and native executable paths; shared product acceptance
    passed on both paths. No new defect was reproduced.

### Wave E — Freeze and maintain the foundation

- [x] **VJLANG-FOUNDATION-015** Publish the VJ language foundation contract
  - Consolidate the charter, core surface, type rules, collections, errors,
    resources, modules, runtime parity, concurrency baseline, and tooling
    guarantees into canonical documentation.
  - Add CI checks preventing docs/editor/examples from teaching deferred
    features as current.
  - Verify a clean-host user can follow the documented path for all three
    representative products.
  - Evidence: [VJ language foundation contract](vj-language-foundation-contract-2026-07-29.md)
    consolidates the charter, core surface, typing, collections, errors,
    cleanup, modules, parity, concurrency, GC, tooling, and product-validation
    owners. The machine gate checks all evidence links, task closure, and stale
    deferred-feature wording.
  - Verification: `make check-vj-language-foundation-contract` passed with
    `16/16` tasks and evidence checks; the documented clean-checkout commands
    are executable through the existing build and test lanes.

- [x] **VJLANG-FOUNDATION-016** Create the post-foundation change gate
  - Require every future language proposal to identify its product need,
    complexity cost, VM/native impact, diagnostics impact, and migration plan.
  - Require focused implementation, contract fixtures, documentation, and an
    independent commit for each accepted language change.
  - Stop this task list after the foundation contract is published; future work
    must enter through new finite owner tasks.
  - Evidence: [post-foundation change gate](vj-language-foundation-change-gate-2026-07-29.md)
    requires a product reproduction, complexity analysis, VM/native and
    diagnostics impact, migration plan, focused fixtures, documentation, and an
    independently reviewable change record. It explicitly rejects parser-only
    claims, wrappers, aliases, compatibility shims, and reopened historical
    buckets.
  - Verification: `make check-vj-language-foundation-contract` validates all
    `001..016` checkboxes, evidence documents, and deferred-feature wording.

## 5. Dependency order

```text
001 -> 002 -> 003
          └-> 004 -> 005 -> 006
006 -> 007 -> 008 -> 009 -> 010
010 -> 011 -> 012 -> 013 -> 014
014 -> 015 -> 016
```

`VJLANG-FOUNDATION-001..003` are design gates. No broad implementation wave
should begin before those gates define what belongs in the language core.

## 6. Completion definition

This task list is complete only when:

- the VJ charter and complexity budget are published;
- the active language surface has one documented owner per feature;
- gradual typing is safe and practical on real product boundaries;
- fundamental collections, errors, cleanup, modules, and FFI have stable
  contracts;
- VM and native paths share executable semantic evidence;
- server, game, and tool validation programs work without undocumented
  language assumptions;
- deferred capabilities are clearly labeled and do not appear as current
  product claims.

Completion does not mean VJ has every feature in Rust, Go, TypeScript, Swift,
or Python. It means VJ's own simple, gradual, product-oriented foundation is
coherent and usable.
