# Dense Local Slots in Typed CFG

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Status

Implemented in the replacement typed CFG and interpreter. The engine and
product-path correctness suites pass. A qualified 20-pair cold-source public
route slice has been measured for this build; warm artifacts, full-application
equivalence, peak memory, and steady-state memory remain unmeasured.

## Evidence and scope

The owner-thread diagnostic profile recorded `SipHasher::write` as 9.3% of
top-frame samples, `HashMap<LocalBindingId, RuntimeValue>::insert` as 1.6%, and
local-frame creation as 2.3%. These are sampled leaf/top-frame counts from one
short diagnostic run, not exclusive CPU attribution and not a causal estimate.
The stack traces include semantic local/declaration map operations. This is
enough to test direct local addressing as a design hypothesis, but not to claim
that local maps explain the overall VJ/Node gap.

## Decision

Typed CFG lowering assigns every semantic local a dense `LocalSlotId` in
`[0, local_count)`. Runtime instructions, array mutation operations, loop
bindings, and closure-construction operands carry slots rather than
`LocalBindingId`. Each activation stores local values in a `Vec<Option<RuntimeValue>>`.
The compiler-side binding-to-slot map is used during lowering only; execution
does not hash semantic binding identities to read or write local values.

Semantic binding IDs remain in CFG local metadata for diagnostics and mapping
at function entry. The metadata remains sorted by binding identity, so
slot-indexed metadata must be obtained by matching `CfgLocal.slot`, never by
using the slot as the vector index. Runtime argument/capture setup maps the
function's declared bindings to their assigned slots before executing the CFG.

Closure capture descriptors identify a caller-frame slot plus capture mode and
type. The closure's own typed-CFG function has its own dense slots, populated
from the captured environment at invocation. Shared mutable captures continue
to use managed cells. Async suspension liveness operates on slots; semantic
binding IDs are retained in the liveness result for source-facing consumers.

The portable artifact validator checks that local slots are unique and dense,
that `local_count` matches the slot metadata, and that every local operand,
capture, and array-iteration binding is in range. CFG artifact format and
compiler ABI versions are advanced so stale layouts are rejected before
execution and rebuilt by the ordinary product path.

## Mature implementation comparison

- Rust MIR models locals as indexed `Local` identities into an `IndexVec` of
  local declarations. This gives compiler passes a stable function-local
  identity and direct indexed metadata access. VJ adopts the explicit local
  identity and dense layout, while keeping its semantic binding ID separately
  for diagnostics. Source: [Rust MIR local declarations](https://github.com/rust-lang/rust/blob/main/compiler/rustc_middle/src/mir/mod.rs).
- Go's compiler pipeline assigns stack-frame offsets to locals and computes
  pointer liveness at GC safe points. Its register allocator also assigns
  machine registers and spill locations from SSA liveness. VJ adopts the
  compile-time slot layout, while interpreter frames remain movable heap
  objects and use the existing async liveness model. Source: [Go compiler
  pipeline](https://github.com/golang/go/blob/master/src/cmd/compile/README.md),
  [Go SSA register allocator](https://github.com/golang/go/blob/master/src/cmd/compile/internal/ssa/regalloc.go).
- V8's Ignition is a register-based interpreter whose bytecode addresses frame
  registers directly. This supports direct indexed storage for interpreter
  locals and temporaries, without implying that VJ should copy V8's tiering
  architecture. Source: [V8 architecture overview](https://github.com/v8/v8/blob/main/docs/overview.md).

These systems separate semantic variable identity from execution storage.
VJ uses that separation to remove hashing from local instruction execution.
The tradeoff is per-frame slot capacity and `Option` occupancy state, including
slots for locals not initialized on the current path. Memory, CPU, startup,
throughput, and latency must therefore be checked independently.

## Invariants and failure behavior

1. Lowering assigns each local exactly one slot; slots cover `[0, local_count)`.
2. A local load from an uninitialized slot returns the existing missing-local
   runtime error. A slot outside the frame is invalid control flow.
3. Store, append, indexed mutation, closure creation, and loop assignment use
   the same slot identity produced by lowering.
4. Shared-cell closure captures preserve aliasing and mutation semantics.
5. Async liveness retains every local needed after suspension and clears dead
   local slots.
6. An invalid serialized slot is rejected by artifact validation before a
   frame can be created.

## Migration and removal

The legacy compiler/runtime remain outside this typed-CFG replacement path and
are not adapted to the new slot representation. The replacement typed CFG no
longer carries binding identities on runtime local instructions. Semantic
binding identity is retained only where it is needed for compile-time mapping,
diagnostics, and language-level analysis.

## Validation and benchmark gate

The engine and CLI suites must pass, including closure mutation, array append
and assignment, array iteration, async suspension/resumption, and artifact
validation. Formatting and strict lint are also required. Only then rerun the
fixed, 16-route, ten-pair interleaved source-cold VJBlog benchmark and validate
all response contracts. Cold startup, warm artifact startup, throughput, p95,
CPU per valid response, peak memory, and stable memory remain separate metrics.
No performance improvement is claimed until those measurements qualify.

## Current cold-source measurement (2026-09-28)

The Release binary was measured through ordinary `vj run vjblog/api.vj` on the
fixed 16-path VJBlog public-read slice. Each process served 10,000 requests at
concurrency 4. Twenty interleaved VJ/Node pairs passed exact status, body, and
relevant-header checks. The source lane disabled adjacent artifacts and the
run cache; the populated response-contract-v2 fixture and schema were prepared
outside the measured process interval. The binary SHA-256 is
`658f558f0b7e42441ce8213bffd91d93633c48bdce9af2232f534c4f97f09878`.
Full application parity is incomplete.

| Metric | VJ median | Node median | Paired VJ/Node ratio (95% CI) | Gate |
| --- | ---: | ---: | ---: | --- |
| Listener ready | 18.677 ms | 61.339 ms | 0.304 (0.299–0.311) | Pass |
| All 16 paths ready | 24.995 ms | 67.979 ms | 0.366 (0.359–0.376) | Pass |
| Throughput | 7,767 req/s | 15,446 req/s | 0.503 (0.501–0.505) | Pass |
| p95 latency | 0.754 ms | 0.431 ms | 1.753 (1.742–1.768) | Pass |
| CPU per validated response | 0.196 ms | 0.074 ms | 2.664 (2.628–2.699) | Fail |
| End-of-sample RSS | 110,157,824 bytes | 95,600,640 bytes | 1.152 (1.150–1.154) | Pass |
| Peak / steady-state memory | Unknown | Unknown | Unknown | Unknown |

The exact medians, ranges, IQRs, confidence intervals, and raw pair data are in
`docs/plan/evidence/vjblog-public-routes-2026-09-28/dense-local-slots-cold-source-extension-raw.json`.
The first ten-pair sweep was noisy and the independent ten-pair repeat had a
throughput interval that straddled 0.5; the 20-pair extension classifies the
slice's throughput gate as Pass. This is slice-level progress only. CPU remains
above the 2.0 threshold, and a fresh profile is needed before selecting the
next runtime cost to redesign. The separate first non-health business response
time is not collected; `/health` readiness is the startup observation.

In separate, non-paired sweeps, median throughput moved from 6,733 req/s at the
closure-safepoint checkpoint to 7,767 req/s here, median p95 from 0.868 ms to
0.754 ms, and median CPU per valid response from 0.219 ms to 0.196 ms. Those
figures do not isolate local slots as the sole cause; use the latest qualified
VJ/Node comparison above and make no standalone causal claim from cross-run
differences.

The later CFG-owned-call-argument 20-pair sweep supersedes this row as the
current score. See the benchmark evidence report and
[Owned Call Arguments in Typed CFG](vj-cfg-owned-call-arguments-2026-09-28.md).
