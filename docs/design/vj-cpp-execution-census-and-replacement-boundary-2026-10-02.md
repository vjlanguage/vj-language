# C++ Execution Census and Replacement Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: measured diagnostic and design investigation;
no performance improvement or completed replacement is claimed.

## Current startup boundary

The ordinary C++ product calls `CheckedSourceProgram::lower_checked_graph`
directly after complete static checking. It does not construct generic IR.
The historical 44 ms semantic / 75 ms generic-IR diagnosis is superseded.
The retained startup diagnostic records approximately 20 ms of complete
semantic checking and 6 ms of direct CFG lowering. These are instrumented,
nested intervals, not externally measured readiness or removable costs.

The package resolver now owns admitted roots within a compilation session.
It validates the root once and checks package-relative suffixes on subsequent
imports. This implementation must not be proposed again as unimplemented.
Its retained control establishes no overall startup benefit; correctness and
local work removal are distinct from end-to-end improvement.

References: [startup attribution](vj-cpp-current-startup-attribution-2026-10-02.md),
[package-root retention decision](../plan/evidence/cpp-package-root-owner-2026-10-02/retention-decision.json).

## Diagnostic contract

An optional census on the ordinary C++ execution path counts interpreted
instructions, interpreted entries, suspensions, and native boundary outcomes.
It does not time instructions or count instructions inside generated native
callees. Names are bound only when diagnostics are enabled; malformed UTF-8
or a mismatched table is rejected. Each run exclusively owns its output file
and uses one runtime owner. Multi-process append and global program identity
are not supported by this diagnostic contract.

Both typed-slot and whole-program-AOT products ran 19,000, 38,000, and 19,000
requests over the fixed 19 public-read paths at concurrency 16. All 152,000
responses passed status, body, and header qualification. Each process exited
normally. All six dumps contain 455 unique function records, balanced native
boundary outcomes, and no native failures. Source and retained binary hashes
were verified after collection and before archival.

The incremental estimate subtracts the mean of the two 19,000-request dumps
from the 38,000-request dump, then divides by 19,000. This controls repeated
startup/probe instruction counts, not startup CPU time. The two typed-slot
short dumps have identical counts. AOT synchronous fallback counts vary with
compilation installation timing; async dispatcher counts remain identical.
Negative deltas and raw records are retained.

## Measured executed work

| Incremental interpreted work per request | Typed-slot | AOT |
| --- | ---: | ---: |
| All interpreted instructions | 4,131.8421 | 1,865.0191 |
| `dispatch` instructions | 1,550 | 1,550 |
| `dispatch` share of interpreted instructions | 37.51% | 83.11% |
| `dispatch` host-call instructions | 350 | 350 |
| `routeMatches` instructions | 1,015.1579 | Mostly native; not comparable as total work |

The hot function is `engine/stdlib/std/httpRouter.vj::dispatch`, not the
legacy Express dispatcher. The typed-slot census records 22 `routeMatches`
entries per incremental request. The AOT census demonstrates that compiling
synchronous matching does not remove the dispatcher's repeated traversal.
Neither interpreted share nor call count is a CPU share, a fraction of the
Node gap, or a forecast of a possible speedup.

## Source-confirmed mechanisms

1. Dispatch scans registered routes for every request, testing method and
   pattern before selecting a candidate. Registration order and componentwise
   literal specificity determine ambiguous matches. Returning the first
   matching route would change semantics.
2. Checked record reads, array reads, and array length operations lower to
   generic host calls. Even statically known fields require host identities,
   argument preparation, validation, and result decoding.
3. `ValueStore::copy` allocates a new handle entry for records and arrays while
   sharing their backing data. Record/array reads can invoke this operation.
   Sharing the same mutable handle would violate independent value semantics;
   simply substituting borrowed inspection is not a valid replacement.
4. Async functions remain outside native execution coverage. Native async
   compilation alone would retain the route scan and aggregate operations.

These mechanisms are confirmed in source. Their individual allocation and CPU
costs have not yet been isolated in the qualified workload.

## Compare replacement mechanisms before implementation

| Mechanism | Work it addresses | Required invariant | Evidence still needed |
| --- | --- | --- | --- |
| Method/path index or trie | Repeated route candidate traversal | Preserve candidate registration order, partial specificity, decoding, 400/404 behavior | Route-count scaling and end-to-end CPU/latency controls |
| Typed aggregate operations with explicit borrow/copy distinction | Generic host transitions and unnecessary value copies | Mutation isolation, owner lifetime, suspension spills, GC roots, checked layouts | Host-operation census and allocation attribution |
| Native async state machines | Remaining interpreted continuation execution | Exact suspension/resumption, settlement, failure, cancellation and roots | Residual CPU after algorithm/value work and full lifecycle validation |

No mechanism is selected solely because its implementation is easy or because
it dominates instruction counts. First extend the common host boundary census
to identify module/operation counts and inclusive allocation deltas, covering
both interpreted and native callers. Then isolate CPU costs before selecting
the highest-impact owning design. Diagnostic timings must not be used as
product benchmark scores.

## Mature implementation comparisons

[V8 preparsing](https://v8.dev/blog/preparser) defers unnecessary execution
preparation while retaining scope facts. VJ can defer executable materialization
after complete checking; V8's syntax-only preparsing cannot replace VJ's chosen
static checking contract.

[Swift SIL](https://github.com/swiftlang/swift/blob/main/docs/SIL/SIL.md)
retains language-level semantics in an SSA representation; the
[Swift compiler pipeline](https://www.swift.org/documentation/swift-compiler/)
also performs mandatory dataflow diagnostics before lower-level code generation.
The useful comparison is expressing ownership and aggregate operations where
the compiler can reason about them, rather than hiding all accesses behind
generic external calls. Multiple representations are justified by their jobs,
not by compatibility with an old implementation. Swift's ownership mechanisms
must be studied further before a VJ borrow/copy contract is adopted.

## Evidence and reproduction

[Archived census](../plan/evidence/cpp-execution-census-2026-10-02/diagnostic-runs.json),
[typed delta](../plan/evidence/cpp-execution-census-2026-10-02/cpp-typed-slot-interpreter-delta.json),
[AOT delta](../plan/evidence/cpp-execution-census-2026-10-02/cpp-whole-program-aot-delta.json),
and [checksums](../plan/evidence/cpp-execution-census-2026-10-02/SHA256-MANIFEST.json).
The archive includes run/build helpers, raw results, logs, dumps, unit
acceptance, frozen source identities, and before/instrumented source snapshots.
Retained product binaries are under
`zig-out/performance/cpp-execution-census-2026-10-02`.

Reproduction from the repository root uses that stage's `build_two.py`,
`check_units.py`, and `run_census.py`, with the source snapshots restored in an
isolated checkout. The run helper rejects changed frozen inputs and binaries.
No Node performance comparison was made in this instrumented experiment.
The last adopted uninstrumented checkpoint remains native global code
generation. Full-goal acceptance remains incomplete. Rust was not modified.
