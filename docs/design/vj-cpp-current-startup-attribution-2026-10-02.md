# Current C++ Startup Attribution

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: source-backed diagnostic; no new implementation or benchmark improvement.

Three runs used the retained contiguous-activation typed-slot compiler through ordinary `vj run vjblog/api.vj`. All 19 public read responses passed fixture validation in each run. Complete dependency checking remains enabled. The old 44/75 ms semantic/IR figures do not describe this revision.

| Phase | Run 1 ms | Run 2 ms | Run 3 ms |
|---|---:|---:|---:|
| semantic.analysis | 21.745 | 21.851 | 21.742 |
| ir.generate | 17.937 | 14.913 | 15.504 |
| cpp.checked-program-lowering | 6.602 | 6.358 | 6.411 |
| cpp.typed-program-setup | 4.935 | 4.915 | 4.988 |
| cpp.host-services-setup | 2.074 | 2.118 | 2.099 |

These are instrumented phase intervals, not externally measured readiness. Nested intervals overlap, and logging adds cost. They cannot be summed into a benchmark prediction.

## Concrete replacement boundary

`CheckedScalarProgram::lower_function` first enumerates linked generic IR blocks into pointer-to-ID tables, scans all instructions for stack locals, then converts values and instructions into contiguous checked tables. The backend consumes the checked tables. This is a real representation translation, but it also implements required normalization, ABI checks, captures, phi edges, and type layouts. Removing it requires moving these operations into the canonical producer rather than skipping them.

The semantic-fact inventory records unresolved call targets and contextual facts required by generic IR. Simply removing the type resolver already failed the Handler-return contract in an earlier experiment. Complete checking must publish these decisions before a direct producer can replace the handoff.

Mature compilers do not universally use one IR. [Go compiler documentation](https://go.dev/src/cmd/compile/README) explicitly describes checked syntax, Unified IR, compiler IR, and SSA. [Rust type collection](https://rustc-dev-guide.rust-lang.org/hir-typeck/summary.html) canonicalizes equivalent written types. The useful principle is authoritative checked facts and purpose-specific lowering, not counting representations.

Next implementation boundary: publish canonical selected call/member/type identities from checking, then make executable lowering consume them. A direct checked-CFG producer must cover closures, async, host calls, globals, and source diagnostics across all five C++ strategies before generic IR can leave the ordinary path. Benefit remains unmeasured. Rust implementation is outside scope.

## Evidence

[Raw three-run attribution](../plan/evidence/cpp-current-startup-attribution-2026-10-02.json). Reproduction helper and full traces are retained under `docs/plan/evidence/cpp-current-startup-*`; immutable binaries remain in `zig-out/performance/cpp-contiguous-activation-2026-10-02`.

## Semantic expression recovery diagnostic

A new typed-slot ReleaseFast instrumented ordinary source run recorded 6,485
`ir_builder_get_semantic_expr_type` calls and 99,674 ns of outer query time.
Recursive calls are counted individually but their intervals are not added
twice. This single run validated 30 responses across the default three public
read paths. It does not cover every type conversion or establish benchmark
improvement. Semantic expression recovery is not supported as the remaining
IR phase's dominant cost. Instruction construction, graph assembly, allocation,
and representation conversion still require operation attribution.

The run initially exposed a correctness regression: HTTP transport construction
after asynchronous database initialization registered its completion source
while `HostLoop::run` was active, which the registry rejected. The owner now
permits dynamic registration and removal; retained callback records, tombstones,
and a fixed per-pass source count protect callback mutation. Eight named Debug
checks passed, including registration during run, self-removal, removal of a
pending callback, and 100 new callbacks forcing registry growth. The same eight checks passed under ASan/UBSan.
Five-strategy validation of this change remains pending. SIGTERM still bypasses
source cleanup. Rust sources remain untouched by this work.

[Diagnostic evidence](../plan/evidence/cpp-semantic-recovery-attribution-2026-10-02.json)
and [ordinary-run output](../plan/evidence/cpp-semantic-recovery-diagnostic-2026-10-02.json).
The profiler writes an additional JSONL record with `semanticTypeCalls` and
`semanticTypeOuterNanoseconds`; consumers must distinguish record fields.

## Current function construction attribution

Three ordinary typed-slot source runs validated 30 responses each with the
fixed 19-path public-read workload. Imported-function construction took
10.602–11.098 ms. Each profile contained 441 body records and 103 dependency
collection records. The sum of inclusive body intervals was 8.326–8.766 ms;
the largest individual body interval was 317–336 microseconds. These nested
intervals are not additive phase totals. No individual source function is
identified as the dominant startup cause by this evidence.

The next diagnostic separates AST statement translation from borrowed-pointer
escape validation inside the common function producer. This distinguishes
required validation from execution-representation construction before choosing
which owner to replace. Neither operation is presumed removable.

[Three-run operation attribution](../plan/evidence/cpp-current-ir-operation-attribution-2026-10-02.json).

The first substage run validated the same 19-path workload. It recorded 441
statement-translation intervals with an inclusive sum of 9.297 ms, versus
9.677 ms for full function-body construction. All 441 borrowed-pointer
validation intervals rounded down to zero at microsecond resolution; this
does not prove zero cost. Dependency collection recorded 103 intervals totaling
0.601 ms inclusively. Nested intervals and instrumentation prevent subtraction
from being interpreted as a guaranteed rewrite benefit. This narrows the next
investigation to the shared AST statement/expression producer and its emitted
objects, rather than borrowed-pointer validation or a single business function.

[Substage diagnostic](../plan/evidence/cpp-ir-body-substage-2026-10-02-summary.json).

## Binding lookup candidate rejected as the main cost

One instrumented ordinary typed-slot run validated the fixed 19-path workload.
Symbol-to-value lookup performed 171 calls and 919 pointer comparisons in
2,667 ns. Local-name lookup performed 4,276 calls and 13,853 `strcmp` calls in
97,235 ns. Counts are computed at query exit, without a counter in every scan
iteration. These numbers do not support replacing binding lookup as the main
startup optimization. They do not include semantic symbol-table lookup or
allocation inside statement lowering. A new binding container is not selected
on this evidence.

Rust's [name resolution design](https://rustc-dev-guide.rust-lang.org/name-resolution.html)
illustrates scope stacks and binding identity, but copying a different container
would not remove measured statement-generation cost here. The direct checked
producer still needs authoritative bindings, contextual types, and capture
facts for correctness; this structural requirement is separate from a claim
that lookup dominates startup.

[Binding operation evidence](../plan/evidence/cpp-ir-binding-attribution-summary-2026-10-02.json).

## Node-level attribution and call target ownership

A new shared diagnostic stack subtracts nested statement and expression
intervals from each node's self time. In one validated ordinary 19-path run,
2,485 call expressions accounted for 7.579 ms self time, versus 0.942 ms for
3,831 identifiers and 0.727 ms for 1,188 binary expressions. Instrumentation
changes absolute costs; self time includes on-demand preparation that is not
inside a child node scope. This identifies call lowering for further analysis,
not a guaranteed removable interval.

A follow-up recorded 1,243 function-reference preparations with a 1.232 ms
inclusive sum. 1,273 declaration-resolution records rounded down to zero at
microsecond resolution. Neither can be subtracted from the node run because
these are separate instrumented runs.

Source inspection found `build_call` rescanned the entire generated function
chain to recover the target's async flag. That query now uses the existing
compilation-owned positive function index (`ir_find_compiled_function`), whose
entries are cleared at program build and invalidated during function rollback.
Missing targets still follow the original fallback behavior. This is a compiler
identity lookup change, not an execution artifact or benchmark cache. Its
end-to-end benefit and five-strategy correctness remain unverified.

[Node attribution](../plan/evidence/cpp-ir-node-attribution-named-2026-10-02.json)
and [call preparation attribution](../plan/evidence/cpp-ir-call-preparation-2026-10-02-summary.json).

The indexed call-target change passed the guarded typed-slot ReleaseFast build,
scoped code review, and an uninstrumented ordinary source run with 30 validated
responses across the fixed 19 public-read paths. This is sampled correctness
acceptance. It does not establish a controlled startup improvement, sustained
performance, whole-language parity, or acceptance of all five strategies.
[Sampled acceptance](../plan/evidence/cpp-ir-call-target-index-acceptance-2026-10-02.json).

## Call cost partition after resolution synchronization

The mutex-fixed typed-slot ReleaseFast product passed an ordinary instrumented
19-path run with 30 qualified responses. New inclusive helper records were:

| Helper | Calls | Sum ms |
| --- | ---: | ---: |
| Function reference preparation | 1,243 | 1.652 |
| Call argument preparation | 1,275 | 0.722 |
| Call instruction construction | 2,472 | 0.060 |
| Expression IR type recovery | 2,897 | Below microsecond resolution per record |
| Call declaration resolution | 1,273 | Below microsecond resolution per record |

These intervals overlap translated child expressions and each other, and record
allocation/timing adds overhead. No sum or difference is a predicted speedup.
The body-translation inclusive sum was 8.401 ms. This evidence does not support
call instruction allocation or declaration lookup as the largest remaining
cost; call classification and namespace/member preparation remain candidates.

[Partition evidence](../plan/evidence/cpp-ir-call-cost-partition-2026-10-02-summary.json).

## Capture reconstruction is not the dominant IR startup cost

After synthetic capture aliases were removed, an opt-in diagnostic scope measured the complete effective-capture reconstruction block in `translate_lambda_expr`, including temporary scan vector cleanup and excluding subsequent function emission. Three ordinary typed-slot ReleaseFast source runs each validated 30 response bodies and headers across the fixed 19 public-read paths. Each recorded 45 reconstruction calls: 15,625 ns, 17,124 ns and 15,583 ns in total. Inclusive body-translation sums were 8,146,451 ns, 8,145,456 ns and 7,927,630 ns. These nested intervals cannot be summed or subtracted into a predicted speedup.

The evidence rejects capture reconstruction as the primary explanation for the remaining IR construction time in this workload. This scope does not include semantic capture discovery and does not prove that all closure work is negligible. Capture ownership replacement remains a correctness and direct-producer prerequisite; it must not be advertised as the largest measured startup optimization. Return performance investigation to common producer construction and the larger semantic/dependency stages.

Guarded ReleaseFast build and scoped C++ review passed. The build initially hit the disk watermark. Inactive local object-cache pruning exposed stale cache manifests retaining missing generated cmark headers; invalidating the local manifests allowed the unchanged generated-header build owner to recreate dependencies and the product build completed. Retained five-strategy binaries and measurement evidence were preserved. No Rust source was modified.

[Three-run capture attribution](../plan/evidence/cpp-capture-reconstruction-attribution-2026-10-02-summary.json). Full ordinary-run JSON, logs and opt-in profiles use the same evidence prefix. No new uninstrumented five-strategy performance claim is made.

## Phase refresh after capture alias removal

Three ordinary typed-slot ReleaseFast source runs with startup tracing and without IR function profiling each validated 30 response bodies and headers across the fixed 19 public-read paths. Semantic analysis took 22.495, 22.166 and 22.399 ms, including source-interface preparation of 21.874, 21.579 and 21.795 ms. Generic IR generation took 13.801, 14.041 and 13.963 ms; checked-program lowering took 6.889, 6.654 and 6.729 ms; typed-program setup took 5.389, 5.026 and 5.205 ms. These instrumented nested intervals are not additive benchmark predictions.

A separate interface-profile run qualified the same workload and recorded 51 modules and 168 edges. Graph preparation took 13.294 ms, including module loading at 5.851 ms and edge scanning at 6.853 ms. Dependency-first checking/publication took 9.041 ms, for a total of 22.335 ms. This directs the next startup investigation to graph discovery and canonical module identity, alongside the common executable producer. It does not justify skipping complete checking or predict the benefit of removing filesystem operations.

Source inspection confirms that edge discovery resolves an import to canonical identity and then passes it to `build_paths_equal`, which invokes `realpath` on both target and importer. The fraction of edge time attributable to that repeated work is not measured yet. Investigate it within the compilation-session module graph owner before selecting a replacement. Retain symlink, self-import, package identity, unresolved-import and complete-checking correctness gates.

[Phase refresh](../plan/evidence/cpp-current-phase-refresh-2026-10-02-summary.json), [interface refresh](../plan/evidence/cpp-interface-refresh-2026-10-02-summary.json). Full raw JSON and logs use the same prefixes. These diagnostics are not a new five-strategy performance comparison. Rust was not modified.

## Edge identity comparison attribution

A new opt-in counter measures the existing `build_paths_equal` self-import check independently of canonical import resolution. All three ordinary typed-slot ReleaseFast source runs validated 30 response bodies and headers across the fixed 19 paths. Each recorded 168 comparisons, totaling 2.360340, 2.339165 and 2.334629 ms. Canonical resolution totaled 4.435995, 4.016995 and 3.924585 ms; complete edge scans took 7.168, 6.717 and 6.619 ms. The first run also had elevated module load time (10.531 ms versus 5.737 and 5.598 ms); retain this variation rather than presenting only the faster runs.

These results establish repeated edge identity comparison as a measurable component, not the sole startup root cause or a guaranteed removable interval. The next implementation boundary should establish canonical importer identity once at graph admission, then compare canonical target and importer identities without repeating filesystem normalization per edge. Preserve symlink equivalence, direct self-import rejection, unresolved import diagnostics, and full transitive semantic admission. Other callers of `build_paths_equal` do not inherit this canonical contract automatically.

The initial per-edge records were absent from the harness retained log tail. Missing records were not accepted as zero cost: aggregate counters were added to the final graph summary and the three-run diagnostic was repeated. Failed graph preparation has no completed summary and cannot qualify this measurement. Guarded ReleaseFast build and scoped C++ review passed. No Rust source was modified. No new equivalent five-strategy speedup is claimed.

[Qualified aggregate evidence](../plan/evidence/cpp-edge-identity-attribution-2026-10-02-summary.json). Full JSON and logs use the same prefix.

## Canonical edge identity consumer implemented

Edge discovery now obtains the importer's canonical identity once from the loader, retains the original importer spelling for relative import resolution, and compares canonical target/importer strings directly for self-import rejection. Other `build_paths_equal` callers remain outside this contract. Failure to resolve the importer rejects graph preparation. Virtual intrinsic modules use the resolver's existing canonical identity handling.

Guarded typed-slot ReleaseFast build and scoped C++ review passed. Ordinary `vj run` fixtures qualified relative imports and a symlink entry, and rejected a symlink self-import, missing module, and an invalid uncalled function in a dependency. Evidence: `../plan/evidence/cpp-canonical-edge-2026-10-02/results.json`.

Three ordinary instrumented 19-path application runs each validated 30 response bodies and headers. The 168 string identity comparisons totaled 0.002799, 0.002711 and 0.002710 ms. Edge scans took 4.333, 4.261 and 4.619 ms; graph preparation took 10.464, 10.314 and 11.238 ms; complete interface preparation took 19.180, 19.026 and 21.264 ms. Importer canonicalization occurs before the edge subinterval and is included in the enclosing graph total. The prior independent diagnostic measured identity comparisons at 2.33–2.36 ms. This shows removal of repeated per-edge filesystem comparison; these separate instrumented runs do not establish a controlled end-to-end startup improvement.

Remaining canonical resolution still took 3.894–4.249 ms. This change neither skips full checking nor eliminates the generic IR handoff. Five-strategy uninstrumented equivalent remeasurement remains required before updating performance conclusions. Rust was not modified. [Current diagnostic](../plan/evidence/cpp-canonical-edge-attribution-2026-10-02-summary.json).

## Current accepted product refresh after direct-source cutover

Three ordinary typed-slot executions used the frozen AOT target-policy stage's
retained products and current source. All 90 load response bodies and headers
qualified, and each child exited normally without forced shutdown. The 7,274
source identities and all five strategies' product binary identities were
verified before and after. No production implementation changed in this audit.

| Instrumented interval | Run 1 ms | Run 2 ms | Run 3 ms |
| --- | ---: | ---: | ---: |
| Complete semantic analysis | 19.765 | 20.268 | 20.587 |
| Dependency graph discovery and parsing | 10.165 | 10.659 | 10.651 |
| Module checking and publication | 8.947 | 9.016 | 9.325 |
| Checked-source CFG lowering | 5.835 | 5.736 | 5.890 |
| Typed-program setup | 3.924 | 3.966 | 3.818 |

Full stderr preserves all 51 module setup and pass records, avoiding diagnostic
log-tail loss. Imported-module builtin registration totals approximately
0.26 ms per execution. The former multi-millisecond repeated builtin setup and
75 ms generic-IR diagnosis no longer describe this product. No ir.generate
event occurs in these runs.

The graph interval contains module loading (5.208-5.490 ms) and edge scanning
(4.100-4.314 ms); canonical resolution accounts for 3.777-3.991 ms within the
edge interval. These nested scopes are not independent or predicted removable
costs. Current module_resolve_path still invokes package resolution and then
probes legacy search-path candidates when package resolution fails. This is a
confirmed architectural mechanism, not proof that those probes dominate the
resolution interval. Split first-resolution cost among package discovery,
legacy candidate probes and canonicalization before choosing a resolver rewrite.
Likewise, split module loading into source I/O and parsing before attributing
its full interval to either subsystem. Keep complete checking before effects.

Go's [compiler overview](https://go.dev/src/cmd/compile/README) describes
authoritative checked representations and indexed export metadata;
[V8 preparsing](https://v8.dev/blog/preparser) retains scope information to avoid
repeated preparation. These support explicit ownership and reusable checked
facts. They do not justify omitting VJ's complete static checking or claiming
that all remaining compiler phases are unnecessary.

[Full diagnostic, raw runs and stderr](../plan/evidence/cpp-startup-owner-refresh-2026-10-02/summary.json).
This refresh is not a new Node comparison or an implementation speedup. The
accepted five-strategy score remains the target-policy stage.

## First package resolution attribution and rejected predicate reorder

Three instrumented ordinary typed-slot runs qualified 90 load responses and
normal shutdown. Package resolution took 3.721, 3.330 and 3.264 ms; exact-case
validation took 3.186, 3.010 and 2.941 ms within those intervals. Each run
recorded 19 exact-case calls, 152 directory-open attempts and 2,253 examined
directory entries. Counts include failed attempts; timing includes diagnostic
clock and counter overhead.

Per-import records identify successful VJBlog self-package imports as the
measured calls. Each exact-case check traverses eight absolute-path components.
The measured cause is repeated absolute-root validation on successful imports,
not repeated checks of missing package candidates. Earlier candidate speculation
about missing paths is rejected by this evidence.

A candidate checked file/directory existence before exact-case validation. Six
ordinary-command package fixtures passed: valid entry, wrong case, missing
subpath, symlink, directory instead of file, and invalid uncalled package body.
Ten alternating retained baseline/candidate pairs with Node controls qualified
400,000 responses across 19 paths at concurrency 16. Normal shutdown and source
and binary identities were verified. Paired candidate/baseline results:

| Metric | Baseline median | Candidate median | Ratio | 95% bootstrap interval |
| --- | ---: | ---: | ---: | --- |
| Ready ms | 49.5784 | 49.1263 | 1.0195 | 0.9149-1.0801 |
| All paths ready ms | 57.6781 | 57.3676 | 1.0199 | 0.9247-1.0584 |
| Valid responses/s | 10434.9984 | 10466.5332 | 0.9999 | 0.9925-1.0313 |
| CPU ms/response | 0.1245 | 0.1240 | 1.0000 | 0.9806-1.0081 |
| p95 ms | 3.0366 | 3.0340 | 1.0000 | 0.9913-1.0061 |
| End RSS bytes | 53477376 | 53354496 | 0.9986 | 0.9963-1.0031 |

Ratios are medians of per-pair ratios, not ratios of absolute medians. All
intervals include no change. Three subsequent instrumented candidate runs
qualified another 90 responses and recorded canonical resolution
3.909-3.992 ms, consistent with this reorder failing to remove the main work.
The candidate was withdrawn after terminal measurements. Exact original
production source and all baseline source identities were restored and verified.
No new performance improvement or five-strategy acceptance is claimed.

The next owning-design boundary is compilation-session package identity: admit
and authenticate the package root once, bind imports to that identity, and
validate package-relative subpaths without re-enumerating absolute ancestors.
This requires explicit lifetime, root spelling, symlink, manifest precedence,
failure atomicity and source-snapshot rules. An unversioned global path cache or
removing case checks is not selected. Package-root authentication must not leak
across sessions or bypass complete checking. Benefit remains unmeasured.

Node's [CommonJS loader source](https://github.com/nodejs/node/blob/main/lib/internal/modules/cjs/loader.js)
uses internalModuleStat for candidate type checks. This was a useful comparison
for the rejected ordering experiment; it does not implement VJ's strict
exact-case contract or establish a VJ speedup.

[Profiles, fixture output, controlled samples, source snapshots and withdrawal](../plan/evidence/cpp-package-resolution-attribution-2026-10-02/retention-decision.json).
