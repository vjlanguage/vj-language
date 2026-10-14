# Checked Capture Ownership Replacement

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: proposed replacement contract based on current source inspection. Not implemented, measured, or a performance conclusion. C++ only; Rust sources remain outside this stage.

## Confirmed split ownership

`semantic_analyze_lambda_captures` scans names against enclosing scopes before complete body checking. It publishes AST capture metadata and creates typed aliases for nested lambda analysis. `translate_lambda_expr` then reconstructs effective captures using both `ir_collect_nested_lambda_captures` and `ir_collect_lexical_capture_identifiers`, consulting name-indexed locals and parent capture names. Read, assignment, and increment lowering separately select environment transport. Current checked-binding precedence fixes ordinary local shadowing, but does not remove these duplicate owners.

Current ordinary execution evidence is in `../plan/evidence/cpp-capture-identity-reproduction-2026-10-02/`: original failure, intermediate postfix rejection, final corrected values, and negative controls. Five-backend scoped acceptance is recorded in [the checked-binding comparison](vj-cpp-checked-binding-five-result-2026-10-02.md). Neither evidence establishes the avoidable capture cost.

## Mature mechanisms and limits

[Lua 5.4 parser source](https://www.lua.org/source/5.4/lparser.c.html) resolves lexical variables into local/upvalue descriptors and records whether an upvalue originates in a parent stack slot or parent upvalue. Transfer the resolved identity and explicit forwarding mechanism; Lua performs name lookup during compilation, so its implementation is not evidence that every spelling lookup is invalid.

[Rust closure capture inference](https://rustc-dev-guide.rust-lang.org/closure.html) derives an environment from semantic uses and their required access modes. Transfer the single owner of capture facts and access requirements. Do not import Rust borrowing or move semantics into VJ implicitly. VJ mutable cells and aggregate handle behavior require an explicit, separately checked contract.

## Replacement invariants

1. The checking session owns canonical module, declaration, lexical scope, and function identities. A borrowed Symbol pointer is an in-session reference, not an artifact ID. Scope depth and spelling are insufficient identity, especially across sibling functions and same-named declarations.
2. Complete checking publishes a binding reference for every ordinary use and declaration. Capture inference runs on those checked references and their lexical function owners. Unchecked or cloned syntax must be checked before executable lowering.
3. Each closure has one ordered capture table, deduplicated by binding identity. A descriptor includes defining binding, checked type, access/storage mode, immediate parent source, environment index, and source location. Immediate parent source is either ParentLocal(binding) or ParentCapture(index). Global references have explicit global identity and do not masquerade as stack captures.
4. A nested closure requiring a grandparent binding induces forwarding through every intervening closure, even if the intermediate body does not otherwise read the binding. Processing nested requirements before final parent publication prevents backend repair scans.
5. Read, assignment, compound assignment, and increment/decrement consume the same resolved access descriptor. Current-function locals cannot select an unrelated environment slot by spelling.
6. Mutable captures share one cell for the defining binding; capture creation, nested forwarding, and external observers retain that cell. Immutable capture transport must preserve aggregate alias semantics and cannot infer deep copying from immutability. Allocation failure and invalid lifetime ownership reject explicitly.
7. Capture descriptors borrow checked session facts only during compilation. Executable metadata owns its type graph, indices, and environment layout. Artifact serialization uses versioned stable identities and never stores pointers.

## Replacement sequence

First establish lexical function ownership for parameter, variable, pattern, receiver, and capture-alias bindings. Eliminate synthetic alias identity ambiguity in the semantic owner rather than teaching the backend to guess equivalence. Then infer captures once from checked references, including transitive forwarding, and publish a finalized checked closure descriptor. Replace all IR capture reconstruction and spelling selectors together once the normal application and language coverage qualify. Direct checked-CFG construction consumes this descriptor; generic-IR compatibility is not the final owner.

This does not justify extending the legacy name collectors with more exceptions or assuming all checked identifiers already provide complete function ownership. Current binding fields are a prerequisite, not a finished checked-program contract.

## Acceptance and cost attribution

Correctness gates include no-capture locals, same-named local shadowing, captured parameter shadowing, nested and sibling closures, grandparent forwarding, escaping mutable cells, repeated mutation, global access, aggregates, default parameters, clone/recheck invalidation, allocation failure, and async suspension lifetimes. Verify executed values and negative controls through the ordinary product command across all five explicit C++ flags.

Record capture descriptor counts and producer phase costs on the fixed real application before assigning expected savings. Repeat ordinary cold-source and warm-artifact startup, first valid requests, sustained throughput, p95, CPU per valid response, and memory after replacement. Correctness and removal of duplicate owners alone do not establish a performance gain. Keep the overall goal incomplete until its full equivalent-workload gates pass.

## Implemented prerequisite: declaring scope identity

Symbols now retain a borrowed `declaring_scope` pointer assigned by their defining symbol table. Function overloads share the declaration scope; worker clones bind both ordinary symbols and overloads to destination scopes rather than retaining source scope pointers. Equal depth in sibling scopes is no longer the only available provenance. The pointer remains compilation-local and is not an artifact identity or a complete lexical function identity.

The guarded Debug `test-symbol-table` command with `cpp-typed-slot-interpreter` passed 25 of 25 tests, including same-named sibling parameters, overload provenance, clone rebinding, and destination identity after source destruction. `git diff --check` passed. This prerequisite does not replace capture discovery or generic IR and has no measured performance benefit. Ordinary product and five-strategy benchmark qualification for this delta remain pending.

## Implemented prerequisite: checked lambda scope

`ASTLambdaExpr::checked_scope` now records the actual function scope created by the type checker. It is a borrowed session identity, not proof that checking succeeded. Rechecking clears the old identity before any allocation or contextual inference; a failed scope allocation rejects before checking the body. Syntax clones clear the field and receive their own scopes when checked.

The guarded Debug lambda semantic suite passed 46 of 46 tests and the IR builder suite passed 44 of 44 tests with `cpp-typed-slot-interpreter`. Tests verify parameter ownership, separate clone scopes, restoration of the enclosing scope, invalidation when no symbol table is available, and three nested lambdas whose innermost reference retains the exact outer parameter binding. Scoped C++ implementation review approved initialization, invalidation, scope restoration, and lifetime behavior.

This completes another identity prerequisite only. Synthetic capture aliases, semantic pre-scans, IR capture repair scans, and generic IR conversion remain present. No product benchmark was run for this delta and no startup or throughput gain is claimed. The existing five-strategy measurements belong to their retained source revision.

## Removed synthetic capture declarations

`semantic_analyze_lambda` no longer defines typed variable aliases for capture names. Existing lexical lookup and capture discovery already traverse parent scopes. The aliases replaced original declaration identity and added symbol allocation, insertion, and repeated lookup without being necessary for lexical visibility. Capture descriptors remain; this change does not yet replace the semantic pre-scan or IR capture reconstruction.

The new `semantic_capture_keeps_original_declaration` test checks a mutable enclosing declaration used alongside a nested lambda, verifies that semantic inference retains its exact binding and creates no alias, then repeats complete lambda type checking. Guarded Debug lambda semantics passed 47/47 and IR builder passed 44/44. Scoped C++ review approved removal. Guarded ReleaseFast `cpp-typed-slot-interpreter` product build passed. Ordinary `vj run` passed four executed-value capture/postfix fixtures and a division-by-zero wrong-result negative control; evidence is `../plan/evidence/cpp-capture-alias-removal-fixtures-2026-10-02.json`.

One ordinary source-lane application smoke round at concurrency 16 validated 30 response bodies and headers over the harness default three public-read paths; evidence is `../plan/evidence/cpp-capture-alias-removal-product-2026-10-02.json` and its log. This is correctness qualification only, not an equivalent paired Node performance comparison. Five-strategy measurement for the new revision remains pending. Rust sources were not modified.
