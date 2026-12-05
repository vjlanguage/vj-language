# Canonical Value Flow and Publication Ownership

Status: the initial lexical canonical-value/projection slice is implemented and
validated in the ordinary macOS ARM64 product. Paired source CPU is 0.278816
ms/valid response (9.82× Node), 2.29% below the shared synchronous checkpoint.
The full language and value-flow goals remain open. The diagnostic/proposal below
records the evidence and reasoning that preceded this component replacement.

## Evidence and experiment closure

A temporary lexical probe covers only `ExecutionBorrow::publish`, including the
existing staging copy, complete value walk, reference validation and final copy.
It excludes scalar/reference producer methods, external frame publication, and
argument/return transfer outside activation advance. Two pairs use the ordinary
source application, unchanged response/input contract, period 1024, five seconds
per control/profile lane and concurrency 16. Responses are independently replayed.

| Observation | Round 1 | Round 2 |
| --- | ---: | ---: |
| Borrowed publications per timed valid response | 2728.84 | 2728.78 |
| Selected publication intervals | 41410 | 42332 |
| Mean sampled inclusive interval (ns) | 115.02 | 112.69 |
| One median clock-read sensitivity (ms/response) | 0.08739 | 0.08100 |
| Profile/control CPU ratio | 1.05716 | 1.03999 |

Counts include startup/qualification and are approximately normalized to timed
responses. Inclusive phase intervals overlap. Clock calibration is 83 ns; raw
publication estimates (0.30749–0.31388 ms/response) approach or exceed measured
process CPU and cannot be read as exclusive attribution. Clock subtraction is
a sensitivity, not a correction or a promised gain. The disabled probe changes
the binary and can itself cost CPU. No complete remaining cause is established.

The source proves a common validity boundary for every synthesized result:
`publish_payload` stages words, recursively walks the admitted shape, validates
references through the retained runtime owners and copies into the canonical
destination. Field projections and type-preserving copies can originate in
already initialized, checked canonical storage, yet are flattened into scratch
words and published through that same raw-word boundary. The probe establishes
the frequency of that boundary; a causal implementation intervention must still
establish the avoidable portion of its CPU cost.

The probe, ordinary CLI checks and profile test are terminal. All five original
source files are restored byte for byte. Original/probe bytes and hashes, review,
replay and generated-storage closeout are retained. The probe is not a production
selector or a benchmark optimization.

## Mature mechanisms and limits

- [Go SSA](https://github.com/golang/go/blob/master/src/cmd/compile/internal/ssa/README.md)
  carries types and operation semantics on values and models memory dependencies
  explicitly. Its transferable mechanism is preserving admitted facts through
  lowering. This adds compiler verification responsibility; Go's native execution
  and source type rules cannot be assumed for VJ.
- [Swift Ownership SSA](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md)
  carries ownership constraints on value-use edges and verifies them before
  ownership lowering. Guaranteed borrows rely on an enclosing lifetime. VJ can
  preserve exact owner/lifetime evidence across projections without adopting
  Swift's ARC or source ownership syntax. This requires a verifiable IR contract.
- [Rust value validity](https://doc.rust-lang.org/reference/behavior-considered-undefined.html)
  is an invariant of typed values and the contract of unsafe implementations.
  This motivates producer-owned validity; it does not authorize turning VJ
  semantic errors into undefined behavior. Foreign words and invalid dynamic
  discriminators still require explicit rejection.

## Design comparison

| Option | Mechanism | Disposition |
| --- | --- | --- |
| Skip validation through a flag | Treat all internal scratch words as trusted | Reject: no evidence for producer validity or lifetime |
| Add scalar/record special cases to raw publication | Reduce selected traversal/copy costs | Reject as the final architecture: preserves lost provenance and duplicate validity policy |
| Carry canonical value evidence through admitted operations | Derive checked projections/copies from initialized storage and commit under its authority | Preferred design to implement and measure |
| Replace the entire managed call stack now | Consolidate per-call frame/call/activation ownership | Defer until allocation and transfer costs are isolated; does not establish publication validity |

## Boundary and invariants

1. Raw-word admission remains the boundary for foreign/native results that have
   not established canonical validity. It checks Bool bits, discriminators,
   active payloads, exact reference namespaces and concrete owner identities.
2. A canonical borrowed value carries its admitted shape, exact frame/heap
   authority, initialized extent and lexical lifetime. Its evidence constructor
   is private to the storage/operation owner. A caller cannot assert trust with
   an annotation, mutable bit, ordinal alone or arbitrary raw span.
3. A frozen operation plan records result shape, operands, component offsets and
   value derivation. Frame/program identity must agree. Resolved static facts
   are admission work, independent of application/function names. Ordinary
   source and artifact admission both construct the same plans before effects.
4. Projection preserves validity only for the admitted child of a checked value.
   Dynamic record/array indices, active union/enum alternatives and optional
   presence are checked before obtaining the corresponding child evidence.
   Heterogeneous fields cannot be reinterpreted as the destination shape.
5. Derived copies share the exact reference/root owner and cannot cross GC,
   source callbacks, suspension, shared-local mutation or resource-retirement
   boundaries. Registered roots keep their active references live. Foreign or
   cross-owner copies retain their checked transfer contract.
6. Fully validated construction derives new canonical evidence from exact valid
   operands and its admitted constructor plan. It must cover zero-width children,
   inactive padding and every active word. Newly produced references originate
   in their heap/Task/callable owner; scratch bytes alone do not prove authority.
7. Publication validates evidence before destination mutation, uses overlap-safe
   copies, and marks initialization only after a complete commit. Failure and
   native exceptions leave destination/cursor uncommitted. Native code cannot
   unwind C++ exceptions; release the borrow before propagation.
8. Retain one semantic derivation for reference/native execution. Generic raw
   validation continues at genuine admission boundaries; there is no permanent
   legacy adapter or optional product execution selector.

The initial replacement should implement the common evidence/commit contract and
inline projections/type-preserving movement. Pooled references, typed heap element
borrows, constructors and native direct projection lowering extend that same
contract after proving their owner-specific validity/lifetime rules. Do not add
a per-value boxed mirror, per-op transaction allocation or workload-only lane.

## Acceptance and expected benefit

Expected direction: fewer recursive validations and staging copies during ordinary
execution. Numerical benefit is unknown; the clock sensitivity is not a target.
Operation plans can increase admission time, code size or RSS and must be measured.
Full transitive static checking, including uncalled bodies, remains before effects.

Before changing production, test exact/foreign owners, uninitialized and shared
locals, invalid Bool/tags, heterogeneous and dynamic projections, inactive garbage,
zero-width/multiword values, overlapping destinations, stale references, collection,
constructor OOM, failure-before-commit, exception retirement and cancellation.
Native/reference quantum and ordinary source/artifact behavior must agree.

Then repeat the unchanged three-round ordinary source/artifact/Node comparison,
validate every response and lifecycle, publish all metric ranges/ratios, and
compare against the 0.285365 ms checkpoint. Measure startup and memory regressions
explicitly. If the intervention does not improve real CPU, reject or revise its
causal premise and investigate managed-call/allocating ownership next. This work
belongs in core execution for backend/automation workloads; explicit value evidence
helps agents verify invariants while increasing the compiler's proof obligations.

Evidence:

- [Publication diagnosis](../plan/evidence/component-publication-probe-diagnostic-1791590709871869000/publication-attribution.json) (unavailable)
  and [independent replay](../plan/evidence/component-publication-probe-diagnostic-1791590709871869000/diagnostic-independent-replay.json) (unavailable).
- [Probe source/restoration](../plan/evidence/component-publication-probe-source-1791590605903067000/probe.json) (unavailable)
  and [review](../plan/evidence/component-publication-probe-source-1791590605903067000/review-disposition.json) (unavailable).
- [Ordinary CLI checks](../plan/evidence/component-publication-probe-cli-1791590617883011000/validation.json) (unavailable)
  and [profile test](../plan/evidence/component-publication-probe-unit-1791590619025146000/validation.json) (unavailable).

## Initial candidate contract

`ExecutionBorrow::CanonicalValue` has a private constructor, deleted copy/move
construction, exact physical-borrow identity, a mutation epoch and admitted shape.
`with_value` and `with_child` expose it only to a synchronous lexical consumer.
Consumers must not retain its address or word span. Every successful helper write
invalidates prior views; failed publication does not. Generated scalar writes
cannot interleave with a live view: the synchronous helper returns only after its
lexical consumers have retired. This is not a validity claim for an arbitrary
C++ pointer retained outside its contract.

Typed publication verifies borrow/epoch/destination shape before an overlap-safe
copy and initialization commit. Record children and active variant/optional
children preserve the initialized source's canonical validity without another
recursive raw-word admission. The shared aggregate computation selects the same
index/alternative and reports the same errors on reference/native execution; it
passes derivation to the borrowed publication owner. Public boundary completion
continues to validate raw words. Canonical copy uses this same value contract.

The initial candidate covers record reads, variant copy/payload and optional
unwrap. Constructors, literal references, typed heap element views, allocating
operations and general per-op frozen derivation plans remain unfinished. This is
the first replacement component, not a narrower final architecture or a change
to the performance goal. Its new tests exercise exact/foreign borrows, invalidated
views, heterogeneous destinations, active alternatives, inactive garbage, empty
payloads, alias-safe copies, invalid raw producers and projected-reference roots.
No numerical performance gain is claimed before an ordinary paired intervention.

### Canonical type identity correction

The initial twelve normal and twelve sanitizer suites passed, but ordinary
database-write integration failed. The projection carried a raw child-table
index while the destination carried its canonical representative. The graph
can contain multiple equivalent primitive/structural nodes. A minimal reproduction
confirmed this mismatch before the fix.

The private evidence constructor now records `graph.identity(shape) - 1`, as
frame admission does. This preserves exact semantic type checks, nominal identity
and ordered alternatives; it does not introduce structural compatibility fallback.
The retained duplicate primitive-child regression also covers a nullable child.
The rejected initial generation is not performance acceptance evidence.

## Accepted intervention and remaining priority

Twelve normal and twelve independent CMake ASan/UBSan targets, fifteen ordinary
source/build/artifact checks and invalid uncalled-body rejection pass. Three
uninstrumented 15-second rounds per source/artifact/Node lane preserve the fixed
application and response contract and pass independent replay. Source CPU is
0.278816 (0.278725–0.281518) ms/valid response versus the prior 0.285365
(0.285226–0.290638); paired Node is 0.028407 (0.028327–0.028743). The CPU
improvement is 2.29%; throughput rises 2.27%. Artifact CPU falls 2.05%. Startup,
p95 and RSS ranges overlap; no improvement is inferred for those metrics.

The implemented projection contract yields a modest gain and makes its validity
invariants explicit. The prior publication sensitivity is not a demonstrated
exclusive share or a prediction for this subset. The full 9.82× remaining CPU
cause is unproven. General resolved operation plans and direct native lowering
remain pending; so do typed heap/literal producers and constructor evidence.
Quantify repeated admitted-operation dispatch/static checking and managed call
ownership next. A frozen operation plan or job-owned stack redesign must preserve
dynamic indices/tags/callable identity, reference authority, GC safe points, quantum
accounting, suspension, failure atomicity and cleanup. Do not stack local copies
or remove checks without the owning proof/lifetime contract.

See the [paired intervention](../plan/evidence/canonical-value-flow-performance-stage-1791591884789164000/derived-comparison.json) (unavailable)
and [current scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md).
