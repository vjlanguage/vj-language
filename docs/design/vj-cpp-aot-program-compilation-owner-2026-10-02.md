# AOT Program Compilation Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: tested and rejected; production restored to the host-effects baseline.

## Evidence and scope

Current ordinary AOT diagnostics recorded 60 compilation jobs, 219 function
appearances and only 89 distinct functions in a 10,000-response process. Worker
CPU was approximately 984 ms. A 120,000-response process recorded 63 jobs, 242
appearances, 94 distinct functions and approximately 1,190 ms worker CPU. These
whole-job clocks overlap startup, load and shutdown; they cannot be subtracted
from timed load CPU. Responses and normal exit were qualified in both cases.

The executor compiles each called root's transitive native closure into a separate
object. Shared callees consequently have multiple machine-code owners. This is
an architectural ownership defect, not a justification for dropping compiler
work from accounting or excluding responses during compilation.

## Tested boundary (withdrawn)

The checked program owns one immutable native compilation plan containing every
function whose entire synchronous call graph is supported by the AOT backend.
The existing eligibility contract defines this set; no route, observed profile,
hotness threshold, request count or benchmark name participates in selection.
The first eligible invocation submits that entire plan once. While compilation
is pending, the existing checked scheduler continues execution. One completion
publishes source-function-to-object-entry mappings for the whole plan, only when
no native backend frame is active. Independent entries and shared callees use the
same object owner. Replacing per-root object ownership requires no persistent
artifact cache or per-function deduplication side table.

Unsupported functions still execute on the common checked scheduler. Async native
code generation and full application AOT remain incomplete; this component must
not be presented as a finished whole-application AOT compiler. It moves the native
partition toward that end state rather than introducing another production lane.

## Invariants and failure lifecycle

- Eligibility and source indices are immutable for the executor's checked program.
- Each eligible function appears once in the object and has one source/entry mapping.
- All covered functions become pending together; there is at most one AOT job.
- Compilation failure marks the whole plan failed, preventing repeated admission
  of the same broken plan through different call roots. Execution retains the
  existing checked fallback and diagnostic failure reporting.
- A failed admission publishes no function or object mapping.
- The worker owns its copied CFG; the executable owner retains the object until
  no active native frames remain. Teardown joins the worker before releasing
  compiled objects, program state or diagnostics.
- Full static checking, effects, collection boundaries, failure encoding and host
  lifecycle remain unchanged.

## Mature implementation comparison

[Go's compiler overview](https://go.dev/src/cmd/compile/README) describes object
code and export data as outputs of compilation units, with checked information
available to downstream units. [LLVM ORC](https://llvm.org/docs/ORCv2.html)
defines symbol materialization and resource ownership around compilation units.
The applicable principle is authoritative code ownership and explicit publication.
This design uses one native partition of VJ's current checked program; it does
not copy Go package semantics or treat an ORC object loader as full AOT support.

## Acceptance

Component tests must invoke independent entries and a shared callee, verify one
AOT completion, preserve unsupported-function fallback and host collection
behavior, and check results across all five build flags. Ordinary fixtures,
uncalled-body rejection and lifecycle gates precede measurement. Retain old/new
products, use the unchanged equivalent 19-route workload, and compare readiness,
all-path readiness, throughput, p95, CPU/response and RSS with all compilation
work included. Repeat the compilation diagnostic to verify the object/unique
function invariant; diagnostic improvement alone is not a performance result.

## Measured rejection and next boundary

The [controlled experiment](vj-cpp-aot-program-owner-five-result-2026-10-02.md)
qualified 1,400,000 comparison responses plus separate diagnostics. Candidate
throughput fell 9.82%, CPU/response increased 10.34%, p95 increased 11.39%, and
end RSS increased 70.38%; their paired intervals exclude no change. Startup
improvement was not confirmed. The one-object diagnostic compiled 257 distinct
functions and consumed approximately 2,041 ms worker CPU at 10,000 requests,
compared with 89 distinct functions and approximately 984 ms in the baseline.
Eager partition compilation adds substantial unnecessary work for this workload.
Removing duplication alone did not justify the admission policy.

The two implementation/test edits were withdrawn after all measurement processes
terminated. All 7,274 current source identities match the accepted host-effects
baseline, and its ten focused component executions passed again. Candidate
binaries, source snapshots, diagnostics, raw comparison rounds and SHA-256
identities remain separately retained. This document does not select the rejected
implementation for production.

The next boundary is one symbol owner with demand-driven disjoint materialization
units. It must give every source function a stable global identity, bind cross-unit
calls to that owner's definitions, compile newly needed functions once, and publish
object entries atomically. Relocations, recursive references, function values,
collection effects, failure propagation and object teardown must be specified
before implementation. A per-root object cache or a second executor does not
establish this boundary. The design is proposed, not implemented or measured.
