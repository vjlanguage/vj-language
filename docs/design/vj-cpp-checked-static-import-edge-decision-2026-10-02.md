# Checked Static Import Edge Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented and verified for the disclosed ordinary C++ source workload.

## Scope and measured reason

The current C++ product already lowers checked source directly to CFG. The
remaining producer nevertheless resolved every source import twice: once while
discovering checked sessions and again while recovering initialization edges.
The dependency admission owner had already resolved and checked these imports.
The existing session resolver table can satisfy repeated queries without new
filesystem access; query repetition is not proof of repeated filesystem cost.
The current measured producer interval is approximately 5.8-6.1 ms; the fraction
attributable to those two resolver loops is not yet separately measured. No
speedup estimate is asserted.

This component replacement removes the two canonical-resolution query loops from
executable lowering. It does not claim to have replaced the entire module
loader or the temporary CLI admission graph. Those remain further ownership
boundaries subject to current workload measurements.

## Owner and lifetime

Each SemanticAnalyzer owns a source-ordered CheckedStaticImport table plus the
exact ASTProgram for which declaration collection published it. A table edge
borrows its import declaration and the canonical VJModule definition owner
selected by semantic admission. The loader owns modules; the analyzer owns the
vector. All borrowed pointers are valid only within that compiler session.

Reset and full reanalysis invalidate the table. Declaration collection clears
and republishes it. A syntax clone receives no table from another analyzer.
Body-only validation in the same checked program retains admitted import facts;
a consumer rejects facts associated with a different program. Completely checked
program lowering remains mandatory and rejects semantic failures, missing edges,
missing canonical owners, or modules whose bodies remain deferred.

The executable output copies its types, layouts, constants, signatures, and CFG
and retains no frontend pointer. Destroying the analyzer and loader after
lowering remains valid.

## Consumer and deleted work

CheckedSourceProgram::lower_checked_graph consumes the ordered checked edges
while discovering sessions and records initialization relationships during that
same traversal. It checks edge/declaration identity and count. Existing source
module readiness, namespace-owner consistency, dependency consistency, cycle,
and static-body admission gates remain in force. There is no resolver fallback
when an edge is missing.

Canonical filesystem resolution and imported-symbol publication still occur
at admission. This is neither a persistent cache nor an alternative command.
All five C++ execution strategies use the changed ordinary product producer.

## Failure and remaining boundary

A failed checker may contain partial edges, but lowering rejects an incomplete
or erroneous session before consuming them. A failed module may not publish a
ready executable. Under allocation failure, vector publication follows the
existing compiler allocation-failure policy; this change does not establish a
new recoverable-OOM guarantee.

An interface-only owner is not admitted by direct source lowering. A later
interface/source replacement requires explicit rechecking/republication before
claiming support; this scoped change does not establish that lifecycle. It does
not add support for cyclic initialization or unrelated unsupported semantics.

## Verification and benchmark contract

The direct module graph fixtures check named and namespace imports and an
indirect callback, lifetime after destroying frontend owners, missing edge,
missing owner, wrong checked program, incomplete dependency, and source-path
spelling changes after admission. Complete static checking still rejects invalid
uncalled imported bodies in ordinary product fixtures.

Retain the preceding native-root-chain products as a controlled baseline.
Build all five flags with ReleaseFast, qualify import and shutdown fixtures, and
run the same 19-path public-read workload with response/header validation, no
source execution cache, concurrency 16, ten alternating VJ/Node pairs per flag,
and normal shutdown. Record readiness, first valid path readiness, throughput,
p95, process CPU per valid response, and end RSS independently. Controlled
before/after startup comparison is separate from five-strategy Node comparison.
No wider workload, peak memory, artifact warm-start, or full goal claim follows
from this component's acceptance.


## Measured outcome

The [result](vj-cpp-checked-import-edge-five-result-2026-10-02.md) records five
ReleaseFast builds, ordinary fixtures, one million validated five-strategy load
responses, and a separate 400,000-response controlled comparison. Readiness,
throughput, p95 and CPU improvements are not confirmed; sampled all-path readiness
has a small improvement. This boundary is not selected as the largest remaining
performance cost. Runtime root publication/collection capability is the next
cost investigation, not an asserted future speedup.
