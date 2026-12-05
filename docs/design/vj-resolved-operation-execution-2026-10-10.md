# Resolved Operation Execution

Status: the resolved synchronous catalog, exact descriptor helper ABI, static
String binding and direct native record projection are implemented candidates.
Twelve normal/sanitized targets, fifteen ordinary CLI checks and three-round
equivalent telemetry comparison pass. Source CPU is 0.209244 ms/valid response,
24.95% lower and 7.21× paired Node. The full performance goal remains open.
The original diagnosis/design below does not claim exclusive attribution.

## Measured problem and causal limits

The fixed ordinary telemetry application performs approximately 2,728.74–2,728.76
synchronous operations and creates 152.10 session frames per timed valid response.
Frame creation is measured at the actual session factory, rather than inferred
from managed-call boundaries. Its descriptors account for approximately 6,001
value entries and 7,295 component words per response; these are layout counts,
not total allocation bytes. Externally prepared callback frames are excluded.
Counts include startup and qualification and use timed valid responses as an
approximate denominator.

Two five-second pairs reverse control/profile order, use the same binary and
unchanged application/response contract, and pass independent response replay.
Profile/control CPU ratios are 1.06381 and 1.05793. Sampled intervals overlap.
The raw synchronous interval estimates, 0.42158–0.42574 ms/response, exceed
measured process CPU and are not exclusive attribution. Subtracting one median
clock-read interval gives a sensitivity of 0.19510–0.19925 ms/response; it is
neither corrected CPU nor a forecast. Frame-factory raw estimates are
0.03002–0.03098 ms/response, also inclusive and perturbed.

The current source proves this repeated execution chain:

1. The baseline emitter recognizes a nonallocating instruction at compile time.
2. Generated code nevertheless calls a generic synchronous helper with its
   instruction index.
3. Activation resolves the source instruction and invokes a virtual execution
   owner with function and instruction indices.
4. The owner resolves the source instruction again and classifies its host
   identity/module to choose String or aggregate execution.
5. The selected executor verifies exact frame/reference ownership, classifies
   the operation again, reconstructs argument spans and computes its result.
6. String execution also searches the binding table and checks immutable
   operand/result signature facts. Aggregate execution reads graph/layout
   metadata and switches over the original operation representation.

This retains operand decoding and operation dispatch inside baseline machine
execution. It is a confirmed architectural redundancy. The acquisition does
not prove that this redundancy explains all of the 9.82× production CPU gap.
The last projection intervention improved CPU only 2.29%, so another local
copy change cannot be justified as a complete solution. A causal replacement
must measure the avoidable portion rather than extrapolate sampled intervals.

## Mature mechanisms

[V8 Sparkplug](https://v8.dev/blog/sparkplug) lowers bytecode directly and shares
frame representation with the interpreter. Shared builtins retain complex
semantics, while operand decoding and bytecode dispatch are precompiled. For
VJ, a helper call alone is not the defect: feeding it an unresolved generic
instruction and redoing immutable admission work is the defect. Machine-specific
lowering adds port maintenance and can increase code size.

[Go SSA](https://github.com/golang/go/blob/master/src/cmd/compile/internal/ssa/README.md)
associates operation/type information with values and models memory dependencies.
VJ should retain admitted operand and result facts through execution lowering.
This increases verifier responsibility; it does not justify deleting dynamic
validity checks or copying Go's source semantics.

[Swift ownership verification](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md)
keeps lifetime constraints explicit before lowering. VJ's physical frame borrow
must delimit direct reads and commits. A retained descriptor proves immutable
layout facts, not that a dynamic reference remains valid across collection.

## Alternatives and decision

| Alternative | Assessment |
| --- | --- |
| Change C++ to Rust or another host | Does not remove the measured execution chain; outside the current C++ scope |
| Remove runtime checks without a replacement authority | Reject: violates dynamic validity and owner contracts |
| Add workload-specific direct handlers | Reject: introduces selectors and does not fix generic lowering |
| Resolve typed operations once and lower the same plans in native/reference execution | Selected next intervention; benefit must be measured |
| Replace the entire managed-call stack first | Deferred: frame factory is now counted, but its exclusive cost and other call costs remain unresolved |

## Execution boundary and data flow

Keep full transitive static checking, including uncalled bodies, before effects.
After immutable source/artifact admission and canonical frame layout construction,
produce one immutable operation catalog owned by that exact checked program.
It is execution metadata, not another general IR or a second semantic checker.

Each operation records its semantic family, operand value IDs and canonical
ranges, result type/range, static layout derivation and effect contract. Record
projections retain child offsets/widths and exact destination identities; tagged
operations retain valid alternatives and payload layouts. Immutable host
identity/signature selection is bound to the exact implemented runtime owner
before execution. Store compact fixed metadata and shared tables, rather than
one allocated object per instruction.

The native emitter consumes the admitted plan, lowering simple typed movement
and tests directly and passing resolved descriptors to shared complex builtins.
The reference executor consumes the same plan and semantic operation contract.
Neither reinterprets a function/instruction pair to rediscover its static facts.
Allocating, asynchronous, foreign and collecting operations remain explicit
boundaries. There is no prepared benchmark route or alternate production selector.

## Invariants, ownership and failure

- Descriptor construction is private to admission/binding. Descriptor identity
  is scoped to the retained program generation and implementation owner.
- The immutable program catalog contains no session, heap or callback pointers.
  Exact session-bound builtin authority and lexical scratch are separate owners.
  Binding must not introduce program/session ownership cycles. Executable storage
  retains its descriptor generation and every embedded descriptor/leaf pointer.
- Every resolved operation/native exit retains original CFG block, instruction
  and predecessor coordinates. Phi entry and the first instruction keep their
  existing combined budget debit. Yield, allocation/effect handoff, Await and
  Return expose the coordinates consumed by current root liveness/pruning.
  Fused work cannot expose a cursor ahead of uncommitted results.
- Bounds, canonical operand/result identities, offsets, widths and overflow are
  verified before publishing the catalog. Publication is transactional on OOM.
- A session binds program, heap, reference namespace and builtin implementation
  once. A physical activation borrow authenticates its exact registered frame.
  Shared locals retain their cell owner; descriptors cannot bypass that owner.
- Dynamic projection verifies the selected child's canonical identity against
  the destination, as well as its index/tag and active payload. Bounds alone
  do not establish heterogeneous result validity.
- Runtime checks remain for initialization, index bounds, active tags, absent
  optionals, callable selection, concrete resources and reference validity.
  An immutable signature does not authenticate a dynamic callable or handle.
- Direct typed copies/projections require admitted initialized storage, registered
  roots and a noncollecting physical borrow. They cannot span source callbacks,
  suspension, shared mutation, collection or frame retirement.
- Derived values commit only after all failure-prone work succeeds; overlapping
  movement is safe, and initialization/cursor changes occur after a complete
  commit. Invalid dynamic selection leaves the destination uncommitted.
- Native helpers never unwind through generated frames. Exception handoff occurs
  after the borrow retires. Quantum accounting and failure behavior remain equal
  to reference execution; failed/deferred helpers cannot double-debit a step.
- The scheduler remains the execution thread. Plans are immutable and shareable;
  mutable scratch and frame capabilities belong to that session/borrow.
- Suspension, cancellation and task completion continue to retire their owners
  and registered roots exactly once. Descriptors do not retain borrowed pointers.

## Component migration and acceptance

1. Define and verify the catalog's compact operand/layout/effect contract.
   Cover exact/foreign generations, duplicate canonical types, empty and
   multiword values, heterogeneous selections, overflow and construction OOM.
2. Replace synchronous operand resolution and dispatch with the catalog for
   native and reference execution. Initial implementation slices must extend
   the same boundary, not become permanent parallel interpreters.
3. Lower typed movement/projection directly and bind complex helpers to resolved
   descriptors. Preserve raw admission at genuine foreign/dynamic boundaries.
4. Retire repeated classification, signature decoding and superseded execution
   owners as the replacement passes the relevant semantic/lifecycle gates.
5. Run normal and sanitizer correctness, ordinary source/build/artifact checks,
   invalid uncalled-body rejection, GC, exceptions, quantum, cancellation and
   cleanup cases. Then use the unchanged three-round product comparison.

Expected direction is lower CPU and dispatch overhead. Numerical benefit is
unknown. Admission/startup time, catalog/code bytes and RSS can regress and must
be reported. Compare against the accepted 0.278816 ms source checkpoint, not
this probe binary. If real CPU does not materially improve, revise the causal
premise and investigate the remaining allocating/call/runtime owners; do not
claim the architectural redundancy explains the overall goal.

This work belongs in core execution for backend services and automation. Its
benefit is one verifiable contract spanning admission and execution; its cost is
additional descriptor verification and architecture-specific lowering. It adds
no source-language feature or platform responsibility. All changes remain C++.

## Evidence and experiment closure

- [Owner attribution](../plan/evidence/component-execution-owner-probe-diagnostic-1791593407288633000/execution-owner-attribution.json) (unavailable)
- [Paired acquisition](../plan/evidence/component-execution-owner-probe-diagnostic-1791593407288633000/validation.json) (unavailable)
- [Independent replay](../plan/evidence/component-execution-owner-probe-diagnostic-1791593407288633000/diagnostic-independent-replay.json) (unavailable)
- [Source custody and exact restoration](../plan/evidence/component-execution-owner-probe-source-1791593168854647000/probe.json) (unavailable)
- [Probe review](../plan/evidence/component-execution-owner-probe-source-1791593168854647000/review-disposition.json) (unavailable)

All acquisitions are terminal. Four temporary probe files have been restored
byte for byte. Their original/probe bytes, hashes, source archives, logs and
response evidence are retained independently of generated storage. Probe CLI,
unit and diagnostic generated products are verified and retired. Shared build
caches are not removed. Diagnostic measurements are excluded from performance
acceptance; production metrics remain at the prior accepted checkpoint.


## Implemented candidate boundary

`CheckedComponentProgram::freeze` constructs a private-populated operation catalog
for each immutable function. Plans retain semantic operation kinds, exact frame
identity, canonical result/aggregate shapes and source-owned operand spans. The
retained source/program owns those spans; catalogs contain no runtime pointers.
Copied or foreign plans fail exact catalog-address authentication.

Generated synchronous helpers receive a retained plan pointer rather than an
instruction index. Activation authenticates its current function/catalog and
runtime owner; reference execution uses the same plans. Session dispatch and
aggregate computation consume resolved kinds and operands rather than decode
source instructions again. Source and artifact admission use the same catalog.

The host owner resolves supported String binding pointers, exact signatures,
argument extents and result categories before effects. Completed binding-map
nodes remain stable for that owner. Its private shared String computation still
validates dynamic heap-issued views and indices. General standalone/foreign
String entry retains its raw contract validation. There is no trust flag.

Native record projection lowers from the same admitted plan into initialization
checks, an unsigned dynamic-index bound, exact selected-child/result identity,
overlap-safe complete component movement and initialization commit. Invalid
selection refunds its uncommitted debit and exposes the original cursor to the
existing semantic failure owner. No helper or callback runs during direct copy.
Zero-width results still receive initialization; rooted references remain under
the physical noncollecting borrow.

Direct typed lowering for other operation families, resolved allocating/indirect
host boundaries, producer-derived constructor validity and segmented managed-call
ownership remain unfinished. Aggregate helpers still derive some tagged/layout
facts and validate raw synthesized publication. This is a component replacement
within the full redesign, not the final execution architecture or performance
goal.

The initial twelve regression suites passed. The first additional native-gate
build was rejected for a local test declaration collision. Review also found
that native positive tests reused a populated reference destination and retained
the parent during collection; both evidence gaps were repaired before acceptance.
Final gates use independent native destinations and isolate projected roots.


## Accepted comparison and experiment closeout

The accepted source CPU is 0.209244 (0.207085–0.210842) ms/valid response,
versus the preceding 0.278816 (0.278725–0.281518); paired Node is 0.029020
(0.028924–0.029321). Source CPU falls 24.95%, observed throughput rises 32.11%
and p95 falls 13.55%. This supports a material avoidable execution cost in this
combined intervention, without isolating each component's exclusive contribution.
The remaining CPU factor is 7.21×; p95 is 4.10×. Observed throughput is 0.1810
of paired Node and Node capacity remains unqualified.

First valid source business response is 26.249 (25.709–28.010) ms versus the
preceding 23.662 (18.076–25.942). The median rises 10.93% with narrowly overlapping
ranges. No startup gain is claimed; admission/code generation versus launch noise
needs a bounded phase investigation. RSS ranges overlap. Full filesystem coldness,
listen readiness, workload breadth, other ports and full language acceptance remain
open. These are ordinary product measurements, without cost profiling enabled.

All acquisitions are terminal and response replay/sealing passes. Source archives,
original/candidate bytes, reviews, rejected-gate logs and benchmark records remain
under evidence ownership. Generated product storage is retired only after custody
and identities are verified; shared caches are retained. See the
[comparison](../plan/evidence/resolved-operation-performance-stage-1791594574805594000/derived-comparison.json) (unavailable)
and [scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md).
