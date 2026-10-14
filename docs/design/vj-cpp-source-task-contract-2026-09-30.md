# C++ source Task contract and product integration

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: selected implementation contract for the C++ strategy stage. The source type core implements the result edge, equality, substitution and inference; source Task applications, checked async/await signatures, Task IR type graphs and high-level await instructions are implemented for the validated cases. Backend suspension lowering and product scheduling remain incomplete. This document supersedes the source-integration assumptions of the earlier C++ continuation candidate; it does not claim scheduler or application completion.

## Confirmed architecture gap

The following initial diagnosis is historical. Subsequent checkpoints describe the implemented replacements and remaining product boundary.

The shared semantic frontend inserts a legacy `std/promise` dependency and rewrites await into Promise helper calls. The C++ source type system has no independent Task category. Await inference recovers result metadata from particular call declarations and helper shapes rather than the operand's type. Saving a task into a local therefore cannot reliably retain its completion type. The focused `cppAsyncSourceBoundary.vj` stores a child task and awaits that local; ordinary typed-slot execution currently fails binary and return type checking. This fixture imports no HTTP or database services.

The checked IR scalar adapter also rejects `IRFunction::is_async` and emits zero for the ABI asynchronous flag. Its synchronous restrictions cannot be treated as evidence about the scheduler implementation. The scheduler and suspension ABI have separate tests, but the source path does not connect to them.

Evidence: `../plan/evidence/cpp-async-source-boundary-2026-09-30.json` and `../plan/evidence/cpp-module-read-diagnosis-2026-09-30.json`. Neither is a performance benchmark.

## Semantic invariants

1. `Task<T>` is a compiler-owned opaque type constructor with exactly one result argument. It is neither `any`, a source-name alias, a record layout nor a raw pointer. Identity derives from the checked result type, not declaration spelling.
2. `async func f(...) -> T` describes a body that returns T and a callable that returns Task<T>. A synchronous function may explicitly return Task<T>. A declared body result of Task<T> yields Task<Task<T>>; settlement must not silently flatten it.
3. Await checks the operand's resolved type. `await Task<T>` produces T. This applies uniformly to locals, parameters, fields, aliases, function results and joins. Awaiting a non-Task is a static error, including in unused bodies.
4. Task assignment is invariant in T for the initial contract. Task handles preserve identity under copying; copying never copies the computation or creates a second settlement authority. Shared result values retain the language's normal aggregate value semantics when extracted.
5. Await is permitted only in an async body. `Task<void>` may be awaited as a statement but has no expression value usable in arithmetic or storage.
6. Complete static checking precedes all user effects. Async declarations remain source declarations during checking. The C++ pipeline does not inject `std/promise` or publish synthetic source wrappers.
7. Async calls are hot: create a typed task and make its activation runnable. The initial scheduling contract queues child execution under one owner; it does not promise inline execution before the call returns. FIFO runnable ordering and exactly-once continuation scheduling are explicit runtime invariants.

## Compiler and runtime ownership

The compilation session owns canonical source types and the checked program. Type substitution, equality, diagnostics, imported signatures and generic instantiation must traverse Task's result edge. Typed IR contains a distinct Task type, async callable signatures and explicit await suspension/resumption operations. Capturing the checked graph preserves the result edge into pointer-free owned nodes. Physical Task handle representation must not erase exact checked result identity.

A function descriptor separates body completion type from callable return type. Checked async calls return Task handles; body Return settles the declared completion result. Await splits the CFG, spills liveness-defined state, and resumes with the exact awaited result identity. Phi uses on resume edges and locals across suspension participate in the same liveness owner.

The product program owner outlives its activations and tasks. The C++ scheduler owns ready/waiting state, dependency edges, terminal result or failure, and task reclamation. Host services may create external tasks, but completion returns to this owner. Parked frames, runnable frames, task results, call arguments and captured values are traced as roots. Failure and cancellation resume or terminate dependents through explicit outcomes; they must not become successful null results. A terminal task cannot settle again, and stale generational handles are rejected.

Async main creates the root task after checking and module initialization. The product loop drives it and real host I/O until completion or failure. A waiting root without a live completion source is a diagnostic failure, not a spin loop. Shutdown cancels owned work, drains completion ownership and releases activations before compiled code and value arenas.

## Mature mechanisms and adaptation

Rust's [Future trait](https://doc.rust-lang.org/std/future/trait.Future.html) separates `Output` from the resumable computation and defines Pending/Ready progression. This supports a typed completion edge and explicit suspension state. VJ does not adopt Rust's lazy-start behavior or its ownership language; the current C++ scheduler uses hot tasks and managed handles.

.NET's [async return types](https://learn.microsoft.com/en-us/dotnet/csharp/asynchronous-programming/async-return-types) distinguish the value returned by the async body from Task<TResult> returned to its caller. Await retrieves TResult. VJ adopts this separation while retaining its existing source annotation convention (`async ... -> T`) and complete static checking. Runtime state, cancellation and failure still require VJ-owned definitions and tests.

## Implementation and acceptance order

- Introduce source Task types and result edges; implement equality, substitution, generic/import resolution and diagnostics. Test Task<int>, Task<string>, Task<void>, nested tasks and wrong arity/result assignments.
- Preserve async AST declarations; give body checking T and call checking Task<T>; check await from typed operands. Remove C++ Promise injection/desugaring only when these owners exist. Prove all invalid unused bodies fail before stdout or host effects.
- Introduce checked Task IR and explicit suspension edges. Preserve them through graph capture, liveness, scalar adaptation and exact runtime type registration. Validate malformed descriptors and result mismatches.
- Connect the ordinary C++ product runner to the shared scheduler and real host completion. Validate local/parameter/record task transport, nested calls, loops across await, failure, cancellation, forced collection and shutdown.
- Implement suspension in each selected execution strategy. A strategy without support must reject explicitly; it must not execute through another strategy or the legacy VM. Build identities must report the selected implementation.
- Run ordinary full applications with their actual service semantics. Only then measure cold source startup, hot artifact startup and the fixed Node-equivalent request workload for all five build flags. Correctness fixtures do not establish performance or JIT activation.

No Rust source, Rust FFI, Cargo or Rust build changes are part of this implementation order. The Rust fallback remains unavailable unless qualified complete-application C++ measurements establish that every C++ strategy is ineffective.

## Type-core implementation checkpoint

`TYPE_TASK` is an independent category with one checked result edge. Constructor, typed view, equality, invariant assignment, nullable assignment direction, diagnostic spelling, substitution and inference traversal are implemented in C++. Inference performs exact result comparison after applying generic bindings, preventing nested numeric widening from changing a task completion contract. Occurs checking follows the Task edge. Legacy native size/alignment utilities publish no usable Task layout; checked IR and runtime layout integration remain pending.

The final typed-slot validation passed 63 type tests, 37 inference tests, 55 compatibility tests, semantic regression (including 47 semantic analyzer checks) and the product build. Task tests include nested and Void results, generic substitution, nullable assignment, generic inference, nested function-result mismatch and the Task-variable occurs check. Evidence: `../plan/evidence/cpp-task-type-core-2026-09-30.json`. Intermediate evidence is explicitly separate. Two review findings (nullable assignment and nested widening) were fixed and covered; final review approved the delta.

This does not enable source `Task<T>` annotations or async execution. The ordinary source fixture must pass after subsequent integration; current type tests do not replace that gate. The other execution strategies were not rebuilt for this type-core checkpoint. No Rust source was changed and no application performance was measured.

## Source semantic integration checkpoint

The selected C++ frontend now resolves Task applications through semantic and imported/local checker owners, requiring exactly one result argument. Async callable signatures return Task of the body result while body returns are checked against the unwrapped result. Await reads the operand's Task result edge and rejects non-Task/nullable operands; its async-context check remains active. Async declarations stay in the checked AST, and the C++ source path no longer injects or desugars to legacy Promise wrappers. Source struct, enum, interface and alias declarations cannot redefine Task.

Four ordinary source fixtures passed semantic checking and then failed at the explicitly unfinished Task/await IR boundary: local task storage, explicit Task parameters, imported Task aliases and nested tasks. Six negative fixtures rejected before IR: non-Task await (with a main stdout marker that did not execute), wrong completion result, wrong arity, await outside async, reserved type declaration and implicit nested-task flattening. Evidence: `../plan/evidence/cpp-task-source-checking-2026-09-30.json`. These are phase-specific results, not successful program execution. The semantic regression command passed, including 47 semantic analyzer checks. C++ review approved the source increment.

The latest ordinary full application probe no longer reports an implicit `std/promise` open failure. Missing intrinsic service modules still prevent application checking. Task IR types, suspension/resumption instructions, exact graph capture and scheduler/product integration are the next owners to implement. Imported records containing tasks, generic alias combinations, captured async handlers, cancellation and failures require subsequent coverage. Other strategies were not rebuilt for this semantic checkpoint, and full application performance remains unknown. Rust was not edited.

## Task IR type checkpoint

The C++ IR now preserves Task as a distinct appended type category with an exact result edge. Semantic conversion publishes a cached, tracked placeholder before traversing the result. Source applied-type conversion also tracks its placeholder before resolving the result, so allocation and conversion failures retain cleanup ownership. Module destruction follows Task result edges through its visited graph. Pointer-free checked graph capture preserves nested, shared and cyclic edges and rejects a missing completion type.

Source-to-IR tests verify Task parameter and return signatures, including nested Task of Task of string. The typed-slot product and frontend build passed; all eight C++ backend tests passed. Final read-only C++ review approved the ownership correction. Evidence: `../plan/evidence/cpp-task-ir-types-2026-09-30.json` records source and binary hashes, commands and the ordinary source probe. Allocation failure was reviewed but not fault-injected.

The ordinary async fixture passes semantic checking and fails IR generation at await with `Invalid unary operator`. This is an integration failure, not successful async execution. The checked scalar adapter still rejects async functions and does not map Task to an exact runtime completion identity. No other strategy was rebuilt for this checkpoint, and no full-application performance was measured. Rust source, FFI and Cargo were not modified.

The next integration must establish one coherent boundary: an await instruction must preserve its typed Task operand, explicit resume destination and completion type; an async descriptor must distinguish callable Task return from body completion; the scalar adapter must preserve both and feed the selected engine's suspension ABI. Product entry must drive the C++ scheduler. Merely accepting async functions or mapping Task to an untyped handle would violate this contract. Each strategy must implement the boundary or reject it explicitly.

## High-level await IR checkpoint

The C++ frontend emits `IR_AWAIT` with one checked Task operand and the exact completion type from that operand's result edge. Non-Void completion defines a typed SSA result; Void completion defines no result. The instruction is a side-effecting scheduling boundary even when its value is unused. Function metadata records the presence of an await. Its opcode is appended without renumbering existing instructions; diagnostic names, typed views and visitor dispatch preserve its identity.

This is a high-level instruction within the source CFG, not yet a backend suspension terminator. Backend lowering must split the block at this instruction, preserve predecessor/phi identity, compute the complete live state, and introduce the suspension/resume ABI. It must not interpret await as an ordinary unary arithmetic operation or erase it as a pure expression. The scalar owner still explicitly rejects async functions, so there is no silent execution fallback.

Frontend tests cover Task integer parameters, nested double await with intermediate Task transport, and Task Void statement await with an absent SSA result. Product and frontend builds passed. Read-only C++ review found the initial Void register error; the final implementation corrected it and the reviewer approved. Ordinary probes and source/binary hashes are recorded in `../plan/evidence/cpp-await-ir-2026-09-30.json`. These probes report the precise remaining integration failure rather than application success. Full-application metrics remain unknown, and no Rust code or build configuration was changed.

## Async callable and body completion checkpoint

C++ declaration signatures and defined functions now derive the async callable return from the checked semantic Task type rather than a textual body annotation. The function signature owns Task<T>; `ir_function_completion_type` derives T from that canonical edge. This avoids a duplicate completion graph with separate ownership. Body default returns, unreachable return handling and expected struct-return resolution use the completion edge, while calls retain the callable Task result. C++ signature construction rejects an async declaration lacking its checked Task completion edge.

Frontend assertions cover integer, string and Void completion, async functions without await, and a body returning Task<int> whose callable returns Task<Task<int>>. Return operands retain body completion representation. The typed-slot product/frontend build passed and read-only C++ review approved the signature and ownership changes. Exact source and binary identities and ordinary probes are recorded in `../plan/evidence/cpp-async-signature-split-2026-09-30.json`.

The scalar backend adapter still rejects async functions. Runtime suspension splitting, exact completion type registration, scheduler/product integration and the other four strategy qualification runs remain incomplete. This checkpoint provides no application performance result. Rust source, FFI, Cargo and Rust build configuration were not changed.

## Async backend descriptor checkpoint

The scalar adapter now accepts an async descriptor only with a checked Task callable result and a non-null completion edge. It lowers the body using that completion type and retains `asynchronous = 1` in the CFG ABI. Body Return must match the checked completion representation; aggregate result copying uses the completion layout. Synchronous descriptors retain their ordinary return type and zero async flag.

Backend tests validate Task<int> callable metadata with integer completion, rejection of non-Task and missing-result async signatures, and rejection of a value Return against Void completion. The typed-slot product/frontend build and all eight backend tests passed; C++ review approved. Evidence: `../plan/evidence/cpp-async-backend-descriptor-2026-09-30.json`.

Backend builds and eight regression tests also passed for native baseline, tiered JIT, trace JIT and whole-program AOT: forty backend tests across five flags in total. Evidence: `../plan/evidence/cpp-async-descriptor-other-strategies-2026-09-30.json`. These tests verify shared lowering correctness; they do not qualify async product execution or establish any strategy's application performance. Only the typed-slot ordinary product was rebuilt for this checkpoint. Its source probe now reaches Task local adaptation and rejects the unsupported stack-local type.

This supersedes the blanket async rejection described in earlier checkpoints. Task-valued parameters, locals and calls, await suspension/resumption and product scheduler integration still require implementation. An unsupported source program rejects at its first unsupported boundary; descriptor acceptance is not successful async execution. Full-application performance remains unknown. No Rust implementation or build configuration was changed.

## Checked Task slot compatibility checkpoint

The scalar adapter uses a dedicated Task slot category and requires an owned checked graph plus captured source-type identities for Task compatibility. It compares result graphs iteratively with visited node pairs, preserving primitive kinds, nesting, array shape and ordered child edges without recursively unfolding cycles. Distinct record nodes remain nominally distinct, matching the aggregate owner's layout identities; metadata spelling or identical field shape does not establish record identity. Shared canonical record result edges compare equal.

Parameter, return, load, store, direct-call result and phi boundaries now use checked Task compatibility rather than scalar-category equality. The program owner supplies one captured graph to all function adapters. A standalone adapter without that graph rejects Task compatibility. Tests validate Task parameter/return transport, separately allocated equal primitive Task types, unequal results and nesting, cyclic comparisons, invalid graph identities and nominal record distinction. Load/store/call/phi checks are implemented and reviewed; the tests do not yet cover all malformed combinations independently.

Typed-slot product/frontend and backend builds passed, as did eight backend regression tests. Review found an initial structural comparison error for nominal records; the final comparison follows the aggregate owner and regression covers both rejection and shared-record acceptance. Source/binary hashes and ordinary source probes are in `../plan/evidence/cpp-task-slot-compatibility-2026-09-30.json`. The other four strategies were not rebuilt for this checkpoint.

This is checked representation transport, not a runtime Task completion registry. Task fields in managed aggregates, suspension/resume CFG splitting, exact runtime completion identities, product scheduler integration and real host services remain incomplete. No async application or performance result is claimed. Rust code and build configuration were not changed.

## Canonical completion identity checkpoint

Raw captured node IDs distinguish source objects, so equivalent separately allocated Task completion graphs could produce different runtime IDs. The checked graph now computes canonical partitions once after capture, replacing repeated pairwise graph comparisons. Ordered transition labels distinguish function results/parameters, union alternatives and nominal arguments. Reverse edges, per-label transition snapshots and smaller splitters process cycles without recursive expansion. Record nodes remain distinct nominal terminals. Equality then compares owned representatives; nonzero completion identities are representative node IDs plus one. Identities are compilation-local, not stable artifact or process-global IDs.

The checked program owner retains one canonical completion identity for each reachable function. Missing completion edges reject. This table is available for scheduler registration; it has not yet been installed by the product runner. Await suspension lowering must obtain its completion identity from the same graph, ensuring equivalent result edges share an ID.

Mechanism references: LLVM distinguishes identified record identity from structurally uniqued literal types in its [type-system rewrite](https://blog.llvm.org/2011/11/llvm-30-type-system-rewrite.html). V8 exposes canonical type IDs and recursive-group registration in its [canonical type header](https://chromium.googlesource.com/v8/v8/+/cfa8d0b35acb42e79382004e0f1625d5ae1a7493/src/wasm/canonical-types.h). VJ adapts the separation of canonical identity and source storage; it does not adopt LLVM literal-record semantics or V8's process-global registry. The partition algorithm here is VJ-owned and is not claimed to reproduce either implementation's algorithm. The attempted full-page reads did not complete; the reference review used the official search excerpts, not a complete source audit.

Tests compare every node pair in a 48-node cyclic, ordered multi-edge graph against an independent graph-walk oracle, retain deep graph capture coverage, and verify equivalent Task completion IDs and distinct nominal records. The function completion table test verifies equal integer completion identities. C++ review approved partition correctness, bounds and move ownership. Product/frontend and backend validation is recorded in `../plan/evidence/cpp-canonical-completion-identities-2026-09-30.json`. No full-application metric is known, no async product execution is claimed, and Rust was not changed.

All five C++ backend builds and their eight tests passed for this checkpoint (forty tests total). The typed-slot ordinary product and frontend build also passed. The other four ordinary product binaries were not rebuilt here. These regressions verify the canonical type owner, not suspension execution or application performance.

## Await suspension CFG checkpoint

The C++ adapter now lowers non-Void await into suspension and resume-value ABI operations. Await validates its operand's Task category and requires canonical graph equality for completion, declared instruction type and result type. It attaches the graph's nonzero completion identity to the suspension. Private lowering markers are removed before a backend view is published.

After entry constants and source operations are emitted, each await splits its source block. Original entry IDs remain branch targets; newly allocated resume IDs identify continuation segments. Phi predecessor IDs map to the source block's final exit, preserving joins and loop backedges. Blocks are ordered by their dense IDs before publication. Multiple awaits in one source block retain evaluation order.

Backend tests validate nested Task then integer completion, two suspensions in one block, a loop entry target, remapped join phi predecessor, constant placement and malformed await type rejection. Typed-slot compilation validates both generated CFGs and their liveness. Product/frontend and eight backend tests passed, and final C++ review approved. Evidence: `../plan/evidence/cpp-await-cfg-splitting-2026-09-30.json`. The other four backends were not rebuilt for this checkpoint.

Task Void await remains explicitly unsupported at this boundary because the current runtime suspension contract requires a resume value. Ordinary source probes proceed into execution but require the missing product scheduler callback. Next work must install canonical completion identities, connect the C++ product scheduler and complete Void suspension without fabricating a Void SSA value. No async application or performance acceptance is claimed, and Rust was not changed.

## Ordinary typed-slot product scheduler checkpoint

The ordinary typed-slot product runner now installs the canonical function completion table before creating its C++ scheduler. Synchronous and async entry bodies use this one scheduler path. The scheduler drives the program's ready queue and existing synchronous runtime hosts. Scheduled callbacks preserve source metadata and active roots; no external async host is fabricated. The scheduler and compiled program use RAII, with scheduler destruction preceding program destruction and both preceding their borrowed checked/value owners. Task and value handles have separate tags and share the unique program owner identity; this path creates exactly one scheduler per owner.

Thirteen ordinary source probes passed with checked results: local Task storage, explicit Task parameters, imported aliases, nested Task completion, repeated awaits across a loop, managed string completion, queued parent/child/resume ordering, and synchronous direct calls, stdout, environment operations, arrays, records and source-name spoof rejection. The ordering fixture uses real stdout. A first loop fixture used invalid `var` syntax; it was corrected to the current `mut` declaration and the first-pass failure was retained separately. Product/frontend and backend builds passed, including eight backend tests. Final C++ implementation and fixture reviews approved. Evidence: `../plan/evidence/cpp-product-task-scheduler-2026-09-30.json` includes ordinary traces, exact expectations and source/binary hashes.

This supersedes the missing scheduler callback in the preceding checkpoint. Task Void awaits, real asynchronous host completion, pending-root host event pumping, ordinary failure/cancellation/forced-collection coverage, closure services, full application support and the other four strategies' async product paths remain incomplete. No representative application benchmark has run; all full-application metrics remain unknown. Rust code, FFI, Cargo and build configuration were not changed.


## Void await product checkpoint (2026-09-30)

The C++ typed-slot product now lowers `await Task<void>` into a suspension
and a Void resume instruction with an absent result identity (`UINT32_MAX`).
The captured completion type still supplies the canonical type identity.
The backend validates the absent destination and canonical Null settlement,
consumes the settlement, and resumes without defining or writing a register.
Existing liveness excludes Void definitions; no fabricated value slot is added.

Eight backend CTest suites passed, including rejection of malformed Null and
wrong-tag settlements and invalid Void destinations. Five ordinary source
probes passed: Void completion with real stdout ordering, repeated Void awaits,
Void async entry completion, nested non-Void Tasks, and non-Void stdout ordering.
Using a Void await as an Int initializer is rejected by static checking before
IR generation or stdout effects. C++ implementation and regression review
approved. Evidence: `../plan/evidence/cpp-task-void-await-2026-09-30.json`.
The first-pass record retains two test expectation errors, corrected against
the existing ABI rather than accommodated in production code.

This supersedes the preceding checkpoint's Void-await gap for strategy B.
Real asynchronous host I/O and event pumping, ordinary failure/cancellation
coverage, closure services, complete applications, and async product integration
for strategies A/C/D/E remain incomplete. Application startup and sustained
performance remain Unknown. Debug trace timings are not benchmark results.
No Rust source, FFI, Cargo configuration, or Rust build path was changed.
