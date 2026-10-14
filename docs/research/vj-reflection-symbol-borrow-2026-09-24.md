# Source startup: reflection symbol ownership, 2026-09-24

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

The Node-equivalent startup/runtime goal remains open. This experiment removes
repeated symbol-table copies from ordinary source compilation. It does not
establish Node parity or source-free startup acceptance.

## Root cause and implementation

The live VJBlog diagnostic recorded 2,926 linked calls. Slow global resolution
accounted for 158.432 ms, while name constants, global lookup, function identity
lookup and closure publication together accounted for only 0.232 ms. The slow
resolver invokes the lazy module provider: the cost was module compilation,
not the indexed binding-cell lookup.

`ir_builder_build_program` collects reflection exports from every ready module.
It previously requested an isolated lowering symbol table for each module.
That accessor clones every scope and symbol, even though reflection export
collection only reads a declaration's semantic type. Every lazily loaded module
repeated those copies. The clone already shallow-copied `Type*`, so it added no
type ownership or lifetime isolation for this read operation.

The collector now accepts `const SymbolTable*` and borrows finalized semantic
tables. Export names resolve in the global scope explicitly, matching the
previous worker clone's initial scope. The export inventory, type pointers,
origin names and module ownership remain represented as before; lowering still
uses isolated mutable symbol snapshots.

The collector also previously scanned every accumulated export and reallocated
its array once per item. It now indexes `(owner module, export name)` in a hash
table and grows the ordered record array geometrically. The ordered array
remains the serialized/runtime representation; the index lives only for the IR
builder. New export keys move into the index so construction does not build
the same composite string twice.

This follows the distinction between immutable declaration information and
mutable compilation state described by [Clang's AST design](https://clang.llvm.org/docs/InternalsManual.html#the-ast-library).
[V8's lazy compilation design](https://v8.dev/blog/preparser) also separates
function identity/preparation from body compilation. These are mechanism
references, not performance evidence for VJ.

An earlier experiment skipped imported metadata preparation for transient
modules. Its diagnostic cost did not improve materially, and it was reverted.
The retained change borrows read-only symbols without removing metadata.

The same investigation found a correctness defect: the lazy module provider
can grow the module-cache array and global table while the resolver holds
pointers into them. The resolver now reacquires those pointers after the
provider returns, including unsuccessful returns. Nested linked-call profiling
also restores the previous profiling state instead of clearing the outer scope.

## Reproducible application experiment

Host: macOS 27.0 (26A428), arm64. Node harness: v24.14.1. VJ: ReleaseFast,
LLVM 18.1.8. Worktree base: `b6d1f1a8a518a22d6a5c2105d48dcb8fbb21c979`, with
existing uncommitted work; this is not a comparison to clean HEAD.

Before and after: real `vjblog/api.vj`, populated fixture, 3 sequential rounds,
300 requests per round, concurrency 1, keep-alive, the same `/health`,
`/api/posts`, `/api/metadata` workload. All 900 response bodies per variant
passed validation, all responses were HTTP 200, and all processes exited 0
without forced shutdown. Migration runs before timing in an isolated database.

```sh
BENCHMARK_ROUNDS=3 BENCHMARK_REQUESTS=300 \
BENCHMARK_CONCURRENCIES=1 BENCHMARK_VJBLOG_LANE=source \
BENCHMARK_POPULATED_FIXTURE=1 BENCHMARK_STARTUP_TRACE=0 \
BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN=1 \
BENCHMARK_OUTPUT=/tmp/vj-reflection-source.json \
node scripts/benchmarks/run_vjblog_api_baseline.mjs
```

| Median of three rounds | Before | After |
| --- | ---: | ---: |
| Process launch to validated readiness | 405.575 ms | 305.343 ms |
| Measured request throughput | 1,867 req/s | 2,433 req/s |
| Sampled process RSS | 440,532,992 bytes | 149,389,312 bytes |

Observed startup reduction: 24.7%; sampled RSS reduction: 66.1%. Throughput
increased 30.3% in this short concurrency-1 workload. These sequential local
samples are not a randomized statistical study or a sustained-load guarantee.
The source lane explicitly disables run/adjacent-artifact reuse to expose
compiler cost; it is not the entire ordinary product selector contract.

An ordinary-command control used the same parameters with
`BENCHMARK_VJBLOG_LANE=default`. All 900 bodies passed. Readiness was 474.303,
374.006 and 32.638 ms. Only round 1 had verified source-compiler selection;
rounds 2–3 were reported `unverified` by the harness. They are retained as
observations only, not claimed as source or artifact performance improvements.
That control also starts automatic background publication, unlike the explicit
cold-source experiment.

After adding the hash index and geometric growth, a fresh three-round run of
the same cold-source benchmark produced 306.190, 283.080 and 292.103 ms
readiness; 2,426, 2,566 and 2,183 req/s; and 206.6, 151.6 and 155.2 MB RSS.
Every round validated all 300 response bodies and exited cleanly. The medians
were 292.103 ms, 2,426 req/s and 155.2 MB. Against the preceding read-only
borrow run (305.343 ms, 2,433 req/s, 149.4 MB medians), these short runs show
no reliable throughput or memory gain from the index. The algorithmic path is
now expected O(1) duplicate lookup and amortized O(1) append; performance
benefit at this graph size remains unproven.

The explicit Node-equivalent lane used the same seeded database, three GET
paths, concurrency 1, keep-alive, 300 requests per round, exact response-body
validation and graceful shutdown. Its rounds were 101.147, 62.377 and 63.524
ms to readiness; 6,239, 6,895 and 7,496 req/s; and 75.3 MB median RSS. Compared
with the latest VJ cold-source medians, this workload leaves VJ 4.60x slower to
readiness, 2.84x slower in throughput, and at 2.06x the RSS. The benchmark
launches a fresh child for every round.

The ordinary `default` lane was also run for five rounds with its temporary
root retained. It measured 1,155 ms on round 1 and about 31–33 ms on rounds
2–5, but every round's artifact-selection field remained `unverified`; the
retained run root contains no selected VJ API image or run-cache artifact.
These numbers do not establish what the ordinary selector ran and are not used
as a performance result. Selector provenance remains a blocker for a valid
ordinary-command versus Node comparison.

Opt-in diagnostics after the change recorded 78.213 ms of slow binding
resolution. The profiler attaches a debugger and changes tier behavior; its
timings rank compiler work and are not clean benchmark measurements. IR phase
trace includes both migration and API compilation, so its sums must not be
reported as API-only costs. The IR trace first singled out reflection export
collection; the linear scans and per-record reallocations it exposed are now
removed. No clean run establishes that this asymptotic change improves this
application workload at its current graph size.

## Correctness evidence and remaining gap

- ReleaseFast product build passed.
- `vm_lazy_binding_survives_provider_table_growth` passed. It forces module
  cache/global-table growth for provider true/false results, checks a predeclared
  global read, and checks creation of a missing global after provider relocation.
- VM execution-profile gate passed with 5,250,448 count-table instructions.
  Its parser was corrected to avoid also counting the time-ranked table.
- Source VM passed standard reflection, module-global initialization, and
  cross-module struct access fixtures.
- Native compilation and execution passed those three fixtures and
  `testReflectModuleReexport.vj` (4/4).
- Source VM `testReflectModuleReexport.vj` failed before IR generation with
  `Could not prepare shallow source interface`. The owner is
  `module_loader_prepare_shallow_source_interface`, and VM/native parity for
  that fixture remains open. This failure is not accepted or bypassed.
- Focused C++ review found no remaining blocker in the borrowing and pointer
  reacquisition changes. clang-tidy/cppcheck were unavailable on PATH.

Raw benchmark, diagnostic and fixture results are stored in
`evidence/vj-reflection-symbol-borrow-2026-09-24/` (unavailable retained target: `evidence/vj-reflection-symbol-borrow-2026-09-24/`).
The cold-source Node comparison confirms a large remaining performance gap.
The goal remains active, including verified ordinary selector evidence, first
request compilation boundaries and sustained runtime measurements.

## Transactional append follow-up

C++ review found that a failed export-name allocation could publish a nameless
record and deduplication key. Insertion now allocates and copies the name before
publishing the array count or hash index, and capacity arithmetic rejects
overflow. The guarded ReleaseFast build passed, as did source VM runs of
standard reflection, module-global initialization and cross-module struct
access. The profile gate again verified 5,250,448 instructions.

A repeat of the three-round cold-source HTTP workload measured 295.033,
300.118 and 306.627 ms readiness; 2,426, 1,570 and 2,216 req/s; and 206.6,
152.2 and 155.3 MB RSS. All 900 response bodies validated and all children
exited cleanly. Medians were 300.118 ms, 2,216 req/s and 155.3 MB. This noisy
follow-up makes no performance claim. Raw results are in
`evidence/vj-reflection-symbol-borrow-2026-09-24/source-after-transactional.json`.
