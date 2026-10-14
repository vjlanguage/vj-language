# C++ Host Root Publication and Startup Findings

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-01

Status: the non-collecting host-call root-snapshot change is implemented and
measured. The source-startup diagnosis is evidence-backed. A C++ single-function
IR materialization API now owns the existing reachable-body path; runtime
first-call installation remains unimplemented and unmeasured.

## Scope

This record covers the current C++ product execution lane using the ordinary
cold-source `vj run` path for the VJBlog API. The request benchmark validates
`GET /health`, `GET /api/posts`, and `GET /api/metadata`, including status,
body, and relevant response headers. It does not establish differential
correctness for every VJBlog route. Warm-artifact results remain unknown.

## Request-path decision

The C++ product runner declares that synchronous host callbacks cannot trigger
garbage collection. The scheduler performs collection between typed-CFG
execution steps, after it has published the live continuation frames. Building
the current execution's complete root vector before each individual host call
therefore repeated work without protecting any collection safepoint.

Scheduler-owned executions now carry the scheduler's host collection contract.
When collection from a host callback is allowed, the interpreter still
enumerates and supplies the active roots. When it is forbidden, host calls
receive an empty borrowed root span; roots are published at the next scheduler
safepoint. Non-scheduler execution keeps the conservative default. The host
callback must not introduce re-entrant collection while this contract is
disabled.

Completed task results are rooted only while reachable through a live Task
handle or another published root. Terminal unreachable task slots are reclaimed
at coordinated collection and reused with a new generation. This prevents
completed HTTP request tasks from pinning every result for the lifetime of the
server.

## Request-path evidence

A five-second sample of the previous C++ build under the ordinary 30,000
request, concurrency-16 load contained 370 samples in `collect_active_roots_into`
out of 2,894 main-thread samples (about 12.8%). The same path rebuilt a live
root vector before each host call despite the product's non-collecting host
contract. The sample is diagnostic attribution, not a timed benchmark.

After task-slot reclamation, a one-round 30,000-request diagnostic passed all
response checks and ended at 59.4 MiB RSS versus 94.2 MiB for Node. The prior
unreclaimed process reached about 488 MiB under the same diagnostic. These are
single-run retention observations, not the formal performance gate.

After host-call root-snapshot elision, the fresh ReleaseFast C++ product passed
10 paired ordinary cold-source rounds of 300 requests at each concurrency.
Every response passed the request contract. Medians were:

| Concurrency | VJ/Node throughput | VJ/Node p95 | VJ/Node CPU per response | VJ/Node RSS | VJ/Node startup |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.531 | 1.564x | 1.500x | 1.344x | 3.404x |
| 4 | 0.561 | 1.487x | 1.500x | 1.350x | 3.402x |
| 16 | 0.560 | 1.520x | 1.375x | 1.383x | 3.648x |

The full paired distributions and confidence intervals are in
`../plan/evidence/cpp-vjblog-native-host-roots-elision-2026-10-01.json`.
These figures qualify only the three measured routes. They show that runtime
throughput, p95, CPU, and RSS meet the initial two-times/equivalent-work gates
for this slice. Cold source startup does not.

## Cold-start diagnosis

An instrumented ordinary source run reports approximately 214-223 ms from
process launch to the first valid health response. The trace records less than
1 ms for entry parsing, about 63 ms for source-interface preparation, and
about 78 ms for IR generation. The `semantic.analysis` event currently reports
elapsed time from the start of the encompassing semantic phase, so its roughly
65 ms value overlaps the preceding interface-preparation event. A separate
semantic profiler measured the entry analyzer itself at about 2.5 ms. The
remaining startup interval includes checked-CFG lowering, application
initialization, database setup, and listener publication; it has not yet been
fully split into phases.

The source-interface profile visited 51 modules and 168 dependency edges. Its
about 63 ms wall duration includes about 17 ms parsing the graph, 10 ms loading
module state, 7 ms scanning edges, and 46 ms cumulatively promoting dependency
modules through semantic analysis; these subphase values overlap and must not
be added together.
VJBlog's 18 application modules account for about 185 KB of the 223 KB graph
source; standard-library and intrinsic parsing together took under 1 ms.
Therefore filesystem reads and lexer/parser throughput do not explain the
startup gap. Static checking across the full imported source graph and building
IR for imported module support are the largest measured frontend costs.

The current C++ product still consumes the legacy semantic analyzer and
`IRBuilder` output before lowering reachable functions to checked CFG. Complete
static checking must remain before user-visible side effects. Any redesign may
defer execution IR for functions not required to publish the listener, but it
must continue checking every body and must materialize a body before execution.
The current scheduler/interpreter ownership model does not yet provide a
safe, measured on-demand IR/CFG materialization boundary. Do not enable the
legacy lazy-body flag for the C++ product until function identity, closure
reachability, async bodies, stable program storage, and failure behavior are
designed and tested.

## C++ IR construction attribution update

Temporary counters on the ordinary C++ source path found 2,897 expression-type
queries and 7,327 checked-type conversions. The linear metadata-type cache held
172 entries and examined 164,850 entries over 3,216 probes; the nullable cache
held 29 entries and examined 1,533 entries over 106 probes. Replacing these
small vectors with hash maps was measured in two separate ten-pair sweeps. The
candidate did not improve startup or sustained performance beyond noise, so the
hash-map change and all counter branches were removed. These counters are
diagnostic only and do not establish that cache lookup is a material startup
cost.

The same instrumented build counted 488 generic IR functions, 3,373 generic IR
blocks, and 18,542 generic IR instructions before lowering. The resulting
checked CFG contained 443 functions, 3,507 blocks, and 25,170 instructions.
Thus the CFG has about 36% more instructions than generic IR, while about 91%
of generic IR functions survive into the checked program. A separate
un-instrumented source phase trace attributes about 69 ms to imported-function
IR construction. Together these observations reject the hypothesis that
removing a small number of unreachable function bodies or optimizing the small
type-cache vectors will close the cold-start gap. They point instead to the
cost of constructing and lowering the predominantly reachable imported
program, but do not yet split that cost by function, module, or lowering pass.

### Imported helper-generation attribution

A second temporary diagnostic split module support generation into phases.
Across 51 source modules, inclusive module-local timings attributed 69.953 ms
to `local-helpers` (maximum 16.263 ms in `replacementMarkdown.vj`), versus
7.209 ms to exported-function generation and less than 1 ms each to globals,
initializers, reflection, and type methods. The largest helper-generation
modules were `replacementMarkdown.vj` (16.263 ms), `mediaMutationRoutes.vj`
(11.353 ms), `postMutationRoutes.vj` (8.780 ms), and `authLoginRoutes.vj`
(7.419 ms).

These are diagnostic timings from a build that opened and flushed a trace file
for each event. Their summed module-local values are not an uninstrumented wall
time and must not be used as a performance claim. `dependency-support` is
recursive and inclusive: its 156.860 ms sum double-counts nested module work.
The probe has been removed. Source inspection explains the hot phase: for each
module, `ir_compile_module_local_helpers` repeatedly scans declarations and
fully builds every private function with an explicit signature or concrete
semantic function type. This is executable-body generation, not required
module identity or complete semantic checking.

The architecture-level finding is now more specific: the source path first
checks the complete import graph, then eagerly emits private helper bodies into
generic IR, then copies executable IR into checked CFG. The checked CFG retains
about 91% of the generic IR functions, so merely skipping a few unreachable
functions cannot explain the measured cost. But function reachability is also
the wrong deferral boundary: the existing `reachable` mode follows function
values created during route registration and materializes those bodies before
listener publication. It therefore moves the same work instead of compiling a
registered handler when its body is first invoked.

The C++ IR builder now exposes `ir_builder_materialize_function_by_name` and
the existing reachable-closure experiment reuses it. This makes individual
body emission addressable by canonical function identity while retaining its
owning declaration, module path, symbol table, and closure context. All five
ReleaseFast C++ products build with this API, and the typed-slot reachable
product passed the ordinary 300-request route contract. That smoke run is one
pair only (207.82 ms VJ ready, 98.51 ms Node ready) and is diagnostic; it makes
no performance claim. The API is not yet called from a runtime function-call
boundary, so it has not deferred production startup work.

The next implementation must separate stable function identity and complete
semantic validation from executable-body materialization. A program-owned
function registry should retain the checked signature, closure layout, source
owner, and stable function ID for each body. Calls should resolve the ID
without requiring a body; a single-owner materialization transaction should
produce and install that function's checked CFG at first invocation, before it
can execute. The design must preserve recursion, async suspension, GC roots,
compile failure behavior, and immutable active frames. If those invariants
cannot be met without rebuilding the surrounding graph, the larger canonical
checked-program pipeline remains the correct redesign target.

Complete static checking of all transitive imported bodies remains before
entry and side effects. This is not an endorsement of V8's weaker language
checking model: the transferable mechanism is the separation of function
metadata from executable-body generation. The temporary timing probe has been
removed from production code.

V8's documented lazy parsing/compilation mechanism supports separating
startup-critical code from code used only later. Its preparser still checks
syntax and records metadata, then compiles a function on demand. The applicable
VJ lesson is to keep complete semantic checking while making execution-body
materialization lazy; copying JavaScript's reduced checking contract would
violate VJ's selected semantics. See [V8's lazy parsing design](https://v8.dev/blog/preparser).

## Next design and acceptance

The next C++ architecture task is to design a stable checked-program function
registry that can materialize a fully checked function's typed CFG on first
reach without invalidating active frames or changing function/closure identity.
The design must cover async suspension, concurrent ready tasks, recursive
calls, compile failure after listener publication, and immutable type/layout
ownership. Before implementation, measure how much of the current 78 ms IR
phase belongs to functions unreachable from listener startup and from the
three exercised routes.

Accept a change only if complete static checking remains before `main`,
ordinary cold-source correctness is unchanged, the exact three-route contract
still passes, and an uninstrumented 10-pair benchmark demonstrates a reduction
in startup time without regressing sustained throughput, p95, CPU per response,
or RSS. The 2x startup threshold remains unmet.
