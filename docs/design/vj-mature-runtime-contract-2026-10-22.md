# VJ Mature Runtime Contract

Status: working contract for the replacement runtime. This document is an implementation boundary, not a completion claim.

## Purpose and philosophy

VJ treats a program as one checked semantic object whose execution may move between representations. A tier is an optimization of that object, not a second language implementation. Correctness belongs to the checked program and its host-effect contract; performance belongs to replaceable artifacts that can be rejected, retired, or deoptimized without changing observable behavior.

The governing rule is **prove first, specialize second, measure third**:

1. define the semantic and lifetime invariant;
2. admit only artifacts that can prove the invariant;
3. execute through the shared scheduler, roots, cancellation, and host-effect boundary;
4. fall back at the exact unsupported boundary;
5. measure an equivalent ordinary workload and retain provenance.

This is the common idea behind V8's tiered execution, JVM deoptimization, LLVM's explicit IR and safepoints, Rust ownership, Go's scheduler, Swift ARC/concurrency, Zig's explicit build model, LuaJIT traces, CPython's reference interpreter, and .NET tiered compilation. VJ adopts the invariant, not their implementation language or APIs.

## Cross-layer invariants

| Layer | Mature-language precedent | VJ contract | Current owner | Acceptance evidence |
|---|---|---|---|---|
| Philosophy | JVM/V8: semantics survive tier changes | one checked program and one value/effect model | `ComponentExecutionTiers` + checked component program | semantic oracle and lane equivalence |
| Architecture | LLVM/JVM: immutable IR/code versions with safepoints | published artifacts are generation-scoped; retirement invalidates all optional tiers | `ComponentExecutionTiers::publication_mutex_`, `retire()` | invalidation and stale-source checks |
| Scheduler | Go runtime/V8: work is explicit and cancellable | every tier returns through the same scheduler/cancellation/shutdown protocol | `ComponentJobScheduler`, component frames | cancellation, drain, shutdown oracle |
| Memory/roots | Rust ownership, Swift ARC, JVM GC | native/trace code may use only authenticated roots and typed slots; no hidden owner | component frames and root registration | GC/root stress and deoptimization tests |
| Specialization | LuaJIT traces, V8 feedback vectors | feedback is execution work, not response count; specialization is asynchronous and reversible | `record_feedback`, JIT/trace publication | tier trace + fallback equivalence |
| Host effects | CPython/Node native boundaries | host calls remain explicit effect boundaries; unsupported effects fall back | `native_direct_call_eligible`, host executor | host-effect and side-effect oracle |
| Packaging | .NET ReadyToRun/AOT, Zig reproducible builds | source-cold, checked-artifact, promoted, and AOT are separate package identities | package manifest/artifact admission | authenticated startup lanes |
| Evidence | LLVM/V8 benchmark discipline | no Node ratio before full correctness gate; unknown stays unknown | `docs/plan/evidence`, `docs/plan/metrics` | reproducible multi-round reports |

## Implementation consequences

- No compatibility adapter may become a permanent execution owner.
- No tier may introduce a private value representation, scheduler, GC root model, host-effect path, or shutdown protocol.
- A native entry must either complete under the checked activation contract or return to the typed-slot cursor with enough state to resume exactly once.
- Publication is immutable and generation-checked. A stale artifact is a correctness failure and must be rejected, never silently reused.
- Thresholds are policy only. A threshold change is accepted only when it preserves tier ordering, asynchronous publication, fallback correctness, and measured ordinary-workload benefit.
- Diagnostics are observational. They must not alter scheduling, effect ordering, cancellation, or result validation.

## Design review checklist

For every compiler, VM, GC, JIT, ownership, async, or memory-model change, record:

1. semantic boundary and owner;
2. value and root lifetime;
3. scheduler and cancellation behavior;
4. publication, invalidation, and deoptimization rule;
5. failure and fallback path;
6. mature-runtime comparison and why the invariant transfers;
7. correctness test and representative workload;
8. exact artifact, source revision, command, and evidence path.

## Current gaps that remain measurable

- Ordinary source/program Blog and Express lanes pass scoped semantic checks, but the complete replacement correctness gate is not yet admitted; Node ratios therefore remain `unknown`.
- Optimized observations are present in the Blog API/AOT lanes, while short Express/migration lanes often stop at baseline/JIT/trace. This is a workload heat and publication question, not permission to lower thresholds without evidence.
- Linux x86_64 Blog API still has an unresolved native crash boundary. Until a target-native debug artifact identifies the owning instruction and passes the same correctness gate, x86 performance is not publishable.
- Startup, throughput, p95 latency, CPU/validated-response, and memory remain independently unmeasured against Node for the current replacement generation.

This contract is complete only when each gap has current, reproducible evidence; the table is deliberately not a percentage score.
