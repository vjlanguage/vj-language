# C++ execution owner convergence

Status: source and immutable-artifact execution owners converge on ExecutionSession.
The cold source CLI and public artifact runner use its shared runtime factory,
host dispatch and lifecycle. REPL and debugger convergence is not implemented.
This work does not establish performance gains or change the C++-first decision.

## Confirmed ownership split

- `src/main.cpp` now transfers the already checked cold-source generation to
  `CheckedSourceSession` through `vj_cpp_product_run_source`.
- `CheckedSourceSession` owns semantic declarations and compiler execution slots,
  composing `ExecutionSession`. The latter now owns type/layout catalogues,
  ValueStore, Task arena, host services, scheduler, strategy and close state.
- Artifact/build execution enters `VjCppProductSession`, now a public API facade
  over CheckedArtifactSession and the common ExecutionSession. ProductRuntime
  and its duplicate dispatch, service preparation, pump and close implementation
  have been deleted. The facade preserves result-output and exception boundaries.
- `CheckedSourceProgram::owned_tables()` carries a validated immutable graph,
  function/type tables, literal metadata and compiler host nominal anchors.
  Its graph contains local `nominal_declaration_id` and generic arguments; these
  are not accepted source declaration identities from a live compiler session.
- REPL/debug still have separate legacy compiler and execution owners.

The former product problem was duplicated lifecycle and admission ownership. Recreating source
from artifact metadata, or treating equal type names as equal declarations, would
not resolve it. No profile proves this split is the largest runtime CPU cost;
convergence is a product correctness and maintainability requirement.

## Mechanisms from mature implementations

| Primary source | Mechanism | VJ application and cost |
|---|---|---|
| [V8 embedding guide](https://v8.dev/docs/embed) | Isolates own a heap; contexts supply execution environments; handles have explicit lifetime scopes. | Put heap, scheduler and services under one execution owner. Compilation input must not select another heap/lifecycle implementation. This does not require V8's value representation or snapshot design. |
| [Rust incremental compilation](https://rustc-dev-guide.rust-lang.org/queries/incremental-compilation-in-detail.html) | Compiler-session identifiers need stable equivalents when hashed across sessions. | Never serialize pointers or confuse artifact-local IDs with live source declarations. Versioned identity metadata and mapping validation have explicit startup/storage costs. |
| [Rust serialization](https://rustc-dev-guide.rust-lang.org/serialization.html) | Metadata and incremental-cache encoding have context-specific handling of compiler identities. | Decode into an admitted immutable transport owner; map into an execution session through a typed boundary, not string lookup. |
| [JVM loading specification](https://docs.oracle.com/en/java/javase/26/docs/specs/jvms/jvms-5.html) | Class identity includes defining loader as well as binary name. | Scope nominal identity to its admitted declaration domain. Equal names in different domains must remain distinct. VJ does not adopt the JVM class format or class-loader model. |

These are design inferences for VJ, not claims of equivalent implementation or
measured benefits. Reusing the ownership principle is more useful here than
copying a foreign runtime's entire type or memory model.

## Alternatives

| Approach | Consequence | Decision |
|---|---|---|
| Reparse source for every artifact execution | Repeats frontend work and makes source-free execution unavailable. | Reject. |
| Keep immutable artifact runner beside source runner | Permanent duplicate host dispatch, memory and shutdown behavior. | Reject as the final architecture; current code is migration state. |
| Admit source and artifact generations into one execution owner | Requires explicit identity-domain admission and extraction of shared runtime responsibilities. | Select for implementation, subject to the gates below. |

## Target responsibilities

`ExecutionSession` owns exactly one ValueStore, Task arena, canonical execution
type/layout catalogue, globals, function catalogue, scheduler, selected C++ strategy,
host/service catalogue and close state. It has one owner thread and one serialized
publication/drive boundary. All five build-selected strategies use this owner.
There is no runtime selector keyed on source versus artifact origin.

The source frontend owns checked source generations, semantic declarations and
compiler-to-execution slot mapping. Artifact decoding owns a validated immutable
executable generation. Producers differ; runtime lifecycle and dispatch do not.
The public source session remains a compiler/session facade with declaration
continuity, rather than a second execution implementation. Artifact API wrappers
must consume the same owner and must not retain the old ProductRuntime.

A generation supplies complete checked CFG functions, captures, signatures,
result types, globals, initializer order, literals, host function contracts and
host nominal anchors. Admission resolves these once into the session's catalogue;
run performs no source/artifact-specific remapping.

## Identity and publication invariants

1. Source nominal identity originates from authenticated accepted declarations.
   Artifact identity is scoped to its admitted immutable generation plus its
   local declaration ordinal. Independent IR records use a disjoint node-owner
   domain when no declared ordinal exists. Generic arguments and enum alternatives remain
   part of canonical identity. Names and paths alone never unify declarations.
2. Artifact factories validate complete graph/table relationships and compiler
   host anchors before runtime allocation/publication. Malformed or foreign
   ownership leaves the current session unchanged.
3. Artifact-local declaration ordinals must not be passed to source-session
   interning as if they were already accepted source IDs. Introduce a typed
   domain/mapping boundary, with no caller-created numeric authentication token.
4. Artifact-to-source semantic continuity requires explicit admitted semantic
   export metadata. Current tables are not sufficient to seed arbitrary REPL
   source resolution. Do not synthesize AST declarations by name or reparse
   accumulated session text as a workaround.
5. Metadata preparation performs no user code, listener open or database open.
   Fallible validation precedes publication; committed leases no longer depend
   on retired service lifetimes. Initializers run exactly once after publication.
6. One close boundary reports cleanup failure and retires HTTP/services before
   scheduler and heap. Invalid outputs/foreign-thread/busy operations fail before
   consuming generation ownership. Both run and close diagnostics remain visible.
7. Checked source storage is retained only for semantic/revision/debug needs.
   Artifact execution does not acquire a compiler arena just to mimic source
   input. Compiler transport and runtime values have separate ownership.

## Implementation sequence

1. Extract the proven heap/type/layout/host/scheduler/strategy/close owner from
   CheckedSourceSession. Keep source declaration/slot admission with its frontend.
2. Make executable generation admission accept both the exact source publication
   and validated artifact domain. Use the same prepared host/layout binders.
3. Replace VjCppProductSession initialization/dispatch/drive/close with the common
   owner and delete ProductRuntime and repeated resource setup. Preserve the
   public artifact contract without a permanent fallback to the removed owner.
4. Replace REPL and debugger execution using syntax-based checked submissions and
   explicit debug controls over that owner. Add semantic export identity metadata
   only where the artifact/source interactive contract actually requires it.
5. Reacquire correctness and equivalent performance results for exact products;
   retain cold-source and valid-artifact results separately.

## Acceptance gates

- Five real build-selected CLI products pass ordinary source, full checking,
  storage policy, binary HTTP, async cleanup and signal/error lifetime checks.
- One shared lifecycle/dispatch owner is used by source, artifact, REPL and debug;
  source/artifact origin does not choose a second runtime or host implementation.
- Valid artifact execution works after compiler storage retires and where its
  existing source-free contract permits source absence. Bad graph/signature/
  nominal/host references fail before user effects, with unchanged output state.
- Same-name foreign-domain types remain distinct. Legitimate serialized generic
  and recursive shapes retain exact identity and field layout after admission.
- Repeated REPL submissions retain globals and resources without replaying old
  initializers. Failed submissions preserve accepted state and destroy private
  preparations. Debug stop/step/resume uses the same scheduler and owner.
- Cleanup failures, partial creation, busy close and abandoned submissions are
  verified on the applicable public entry. No compatibility adapter keeps the
  replaced ProductRuntime or legacy VM alive in selected production paths.
- Representative semantic-equivalent Node applications, source/data/config pins,
  cold/hot startup, valid responses, throughput, p95, CPU and RSS are reacquired.
  Tests and this proposal establish no current performance ratio.

## Source-side extraction acceptance

Evidence: `docs/plan/evidence/cpp-execution-owner-extraction-v5-20261005/`.
Five strategy frontend suites, 20 protocol executions, full frontend acceptance
and actual tiered-JIT CLI build/six cases pass. Raw mutable state is private;
pending-lease destruction is guarded before retirement; foreign-thread Task
handle observation is rejected. This implements the ownership extraction part
of step 1. Runtime bootstrap construction has subsequently moved into ExecutionSession;
artifact generation/domain admission has not been added. It is not performance
evidence or complete producer convergence.

## Shared runtime bootstrap factory — 2026-10-05

Evidence: `docs/plan/evidence/cpp-shared-bootstrap-v1-20261005/`.
ExecutionSession now owns program/context/strategy/scheduler/service bootstrap
creation. Source preparation takes that single owner and delegates runtime
construction. One prepared bootstrap jointly owns its host-service lease and
runtime, withdrawing services before scheduler on all failures. Exact-owner,
thread/open-state and complete metadata checks precede creation. Publication
remains source slots, layouts, host metadata, then noexcept runtime transfer.

The full frontend suite, five selected strategy frontend executions, 20 protocol
test executions, actual tiered-JIT CLI build and six ordinary CLI cases pass.
All pinned source inputs are stable and 44 Rust/Cargo inputs remain unchanged;
all three acquisition groups are independently observed retired. This core
factory removes repeated construction/rollback responsibility from the source
frontend and provides the next artifact admission boundary. It does not yet
replace artifact ProductRuntime or qualify other-strategy CLI builds for this
new source generation. The transaction token costs one small allocation; no
performance gain is claimed. Current Node startup/throughput/p95/CPU/RSS ratios
remain unknown. Next: scoped artifact identity and explicit type/layout operand
binding, then removal of the duplicate artifact runtime.

## Immutable admitted type facts — 2026-10-05

Evidence: `docs/plan/evidence/cpp-artifact-type-facts-20261005T054610Z/`.
Complete publication retains the exact SSA/local type facts already derived by
CFG admission. Their identities remain local to the immutable program graph;
artifact admission must explicitly translate them to execution catalogue IDs.
This avoids guessing CallIndirect operand meanings or repeating type transfer
merely because its successful result was discarded. It does not implement the
artifact binder or retire ProductRuntime.

All five selected C++ strategies rebuilt and passed the focused product-session
owner fixture, including inference without optional SSA hints. Ten build/test
results passed with stable touched source, 44 unchanged Rust/Cargo inputs and
independently observed process-group retirement. This is not current CLI or
representative application acceptance. Retained facts cost O(SSA values + local
slots) words plus vector metadata. Node performance ratios remain unknown;
no measured benefit is claimed. Next: artifact-scoped nominal admission, explicit
type/layout operand binding, then public artifact cutover and duplicate removal.

## Common artifact execution owner — 2026-10-05

Evidence: `docs/plan/evidence/cpp-artifact-owner-v2-20261005T055623Z/`.
Public artifact/build execution now uses CheckedArtifactSession over the same
ExecutionSession as cold source. ProductRuntime and duplicate dispatch, service
setup, pump and teardown are deleted. An immutable admitted domain supplies
nominal tokens; explicit type/layout/optional operand maps and retained type
facts supply runtime bindings. No source reparse, second heap, fallback, Rust
change or wire-format change was introduced.

Five public-owner suites, full root frontend acceptance, five strategy-linked
frontend executions and 20 protocol executions pass. Six source-free encoded/
decoded cases cover aggregates, recursive enums, closures, optional arrays and
first-class public std.http calls. The actual tiered-JIT CLI passes six source
cases and eleven artifact build/run operations, including absent entry source,
corruption rejection, three SQLite profiles and binary HTTP with async cleanup
and SIGTERM drain. Forty-three final command records pass with stable source;
44 Rust/Cargo inputs match and four acquisition groups are independently retired.
The failed v1 fixture acquisition remains archived. Dedicated public-owner
replay records qualify that gate after initial log-label overlap.

This internal boundary makes backend/automation resource lifetime consistent and
agent repair/verification clearer. Artifact admission costs bound table copies,
exact type facts and explicit mapping/catalogue preparation; no measured gain is
claimed. JIT catalog and execution census naming share the factory; the removed
artifact-only host allocation probe supplies no current allocation evidence.
Other four actual CLI products, adversarial mapping, broader workloads, REPL/
debug, default-owner and release gates remain open. Current Node startup,
throughput, p95, CPU and RSS ratios remain unknown. Next: finish these product
acceptance boundaries and rebuild all five actual products for equivalent
performance acquisition; standard-library redesign remains deferred.
