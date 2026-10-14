# C++ Demand-Driven Function Materialization

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Proposed architecture direction; not implemented or benchmarked.

## Root-Cause Correction: The Frontend Is a Co-Primary Cost

The initial evidence below isolates eager IR generation, but it is not the
whole startup root cause. A separate native source-path diagnostic reports 51
prepared source modules and 168 import edges. Its phase totals were:

| Work | Observed time |
| --- | ---: |
| Parse and discover the source graph | 17.220 ms |
| Load modules during graph admission | 9.927 ms |
| Scan and resolve dependency edges | 6.872 ms |
| Promote shallow interfaces and fully analyze modules | 45.514 ms |
| Generic IR construction | 77.627 ms |

These values come from an instrumented diagnostic and are attribution data,
not an accepted benchmark result. Phase totals can include nested work and
must not be summed as if they were disjoint. The evidence is recorded in
`docs/plan/evidence/cpp-vjblog-native-interface-phase-profile-2026-10-01.json`
and the startup trace
`docs/plan/evidence/cpp-vjblog-ir-function-profile-startup-trace-releasefast-2026-10-01.jsonl`.

The corrected conclusion is that startup pays for both a source-module
admission/checking pipeline and whole-graph executable IR construction. The
interface phase is not merely filesystem overhead: about 45.5 ms is spent
promoting shallow module interfaces and running full semantic passes. The
77.6 ms IR phase then constructs executable representations across 47
modules. Removing or deferring only one phase cannot be treated as a complete
startup solution. No confirmed function-level hotspot accounts for this
aggregate cost.

## Module-System Design Implication

Mature compilers separate a module's checked public declaration facts from
its implementation bodies. Go's compiler export data carries the type and
declaration information needed by importers, and its indexed unified format
allows portions of that data to be decoded on demand. Swift serializes
compiler-owned module interfaces and semantic state for reuse. These designs
reduce repeated source work across compilation units, but their artifacts are
versioned compiler inputs, not unchecked shortcuts.

For VJ, complete static checking stays on the cold-source path. A prior
AST-only source-owner A/B removed shallow-interface promotion, but the ordinary
startup remained about 3.5x Node and dependency-ordered semantic analysis still
took 43.95 ms. Therefore, deleting shallow-interface promotion or merging its
publication step is not an accepted performance strategy by itself. The
measured ~45 ms cost belongs primarily to full semantic analysis of the
imported graph. Any checker redesign must reduce the algorithmic cost of that
required analysis, such as redundant symbol/type resolution or sequential
work across independent modules, while preserving import ordering and full
diagnostics.

The second measured target is executable representation construction. IR
generation takes about 77.6 ms for 441 function bodies, while lowering the
resulting IR into checked CFG takes about 6.6 ms in the traced run. This
supports evaluating a single canonical checked executable representation,
provided that it removes measured work from the IR builder rather than merely
moving it before readiness. A persistent checked-module format can help a
separately reported reusable-artifact path, following Go/Swift module
serialization, but it cannot count as a cold-source improvement.

The existing profile establishes phase costs, not which type-checking
operation dominates. Before choosing parallel semantic analysis or a cache,
attribute the 43.95 ms across resolver/type-resolution/validation operations
and module dependency layers with low-overhead sampling or counters, then
prototype one algorithmic change behind an independent C++ build option. The
replacement must preserve nominal types, reexports, cycles, cross-module
diagnostics, and complete pre-entry checking.

Primary references: Go's [compiler architecture and export data](https://go.dev/src/cmd/compile/README)
and Swift's [binary module serialization design](https://github.com/swiftlang/swift/blob/main/docs/Serialization.md).

## Evidence

The ordinary cold-source ReleaseFast VJBlog path currently performs complete
static checking of its imported source graph and then constructs 441 unique
function bodies across 47 modules before the C++ runtime starts. Opt-in
function-level timing found no single dominant body: the largest body took
2.429 ms inclusive, while the top 20 account for only a small share of the
roughly 78 ms IR-build phase. This points to aggregate eager work across the
program graph rather than one pathological function.

The existing `-Dcpp-ir-startup=reachable` experiment builds declaration stubs,
then materializes 336 bodies synchronously before backend startup. One traced
run spent 28.769 ms in initial IR construction and 45.001 ms in materialization,
for 73.770 ms total before the backend. It failed to start the listener because
the C++ checked backend rejected an erased/dynamic `Any` type shape. This mode
is not a valid runtime path or a performance result. It demonstrates that
moving materialization later within startup does not remove callback-body work.

## Decision Direction

Separate program validation from executable-body construction:

1. Parse and semantically check every function body in the entry module's
   transitive static-import graph before user-visible side effects.
2. Retain the checked declaration graph, source ownership, function identity,
   callable signature, and the minimum scope/capture facts needed to materialize
   a body later.
3. Before running module initializers, perform a backend-capability validation
   over the checked representation. Unsupported semantics must still fail
   before user code runs; deferred code generation must not defer language
   errors.
4. Materialize executable CFG/code only for entry points, module initializers,
   and work that actually executes during startup. Register callback functions
   as stable callable cells without generating their executable bodies.
5. When the runtime first invokes an unmaterialized callable cell, generate and
   verify its checked executable body, publish it to the owning program, then
   invoke it with the original closure environment and call ABI.

The current compilation session must own all deferred inputs. A
`ProgramInstance` must retain the session, source buffers, AST arena, semantic
facts, symbol identities, and module graph until every callable cell is either
materialized or unreachable. A function body is keyed by canonical module and
declaration identity, with a specialization key only where generic
instantiation changes executable shape. Closure instances refer to that stable
body identity and keep their own captured environment.

For the current single-owner execution model, a callable cell can use the
states `Unmaterialized`, `Materializing`, `Ready`, and `Failed` without a
cross-thread compilation lock, provided all calls and publication stay on the
runtime owner. Re-entrant compilation, async resumption, cancellation, and
host-callback thread ownership need explicit contracts before that assumption
is accepted. A failed materialization must publish one stable error and must
never expose a partially built body.

## Mature-Implementation Basis

V8's [lazy parsing design](https://v8.dev/blog/preparser) retains scope facts
from a preparsing pass and parses/compiles a function when execution requires
it. The benefit is less work for functions never called; the costs include
scope-summary work up front and repeated scope work at first call. VJ must keep
full static checking, so it should defer executable lowering rather than
language validation.

Go's [compiler architecture](https://go.dev/src/cmd/compile/README) exports
complete types for declarations while carrying function-body IR only when
needed for inlining or generic instantiation. Unified IR also supports lazy
decoding. Go compiles packages ahead of execution; VJ's applicable lesson is
the separation between declaration facts and executable bodies, not Go's
package build schedule.

## Migration and Acceptance Gates

Implement this as a replacement ownership model, not as another independent
startup selector:

1. Define the checked declaration/body contract and backend-capability pass.
2. Make checked `Any` values representable in the C++ runtime, or prove that a
   function containing them is not required by the checked workload without
   weakening callback semantics.
3. Add stable callable cells and a session-owned first-call materialization
   transaction; remove the synchronous reachable-body sweep.
4. Verify static errors in uncalled bodies still reject the program before
   initializers, and verify closures, recursive calls, generics, async
   functions, module initialization, host callbacks, and repeated invocation.
5. Run the ordinary cold-source `vj run app.vj` path against the same Node.js
   application and data. Validate every response's status, body, and relevant
   headers. Report listener readiness, first successful request per route,
   sustained throughput, p95, CPU per validated response, and memory
   independently.

The startup gate requires at least 10 counterbalanced cold-source pairs before
claiming a change. A candidate that only shifts work from initial IR generation
to a pre-listener materialization phase fails the gate. No performance claim
is accepted until the listener starts and all required route responses pass
the equivalence contract.

## Open Engineering Questions

- Which callable identity is shared by imported aliases, methods, closures,
  and generic instantiations?
- Can backend-capability validation be derived from the checked semantic graph,
  or does it need a compact backend-neutral executable plan?
- How does a first-call compiler report failure without leaving a half-published
  function or violating the program's error and side-effect ordering?
- Which runtime owner may compile callbacks when HTTP work is dispatched or
  resumed asynchronously?

These questions are implementation work items, not reasons to retain eager
body lowering as the target design. The design remains proposed until its
invariants are proven in the C++ execution path and the ordinary workload passes
correctness and benchmark gates. Rust and Cargo are outside this workstream.
