# C++ Startup Cost Ownership After Direct CFG Admission

Status: retained dependency reanalysis plus implemented C++ lowering subphase instrumentation and three fresh ordinary-source acquisitions. No engine performance improvement is claimed by this report. Rust is unchanged.

## Evidence boundary

The historical 75 ms generic-IR cost is not the current C++ startup path. The ordinary C++ branch in `src/main.cpp` calls `vj_cpp_product_run` and returns before the legacy generic-IR branch. The current checked source owner still constructs every checked CFG body eagerly.

The [retained input and aggregate evidence](../plan/evidence/cpp-startup-owner-breakdown-2026-10-03/summary.json) (unavailable) contains three authenticated diagnostic logs, their SHA-256 identities, and hashes of the inspected source. These are the previous activation-owner acquisition, not new runs. Each acquisition completed 10,000 validated public-read responses. Timers and synchronous diagnostic output affect timings; none of the following values is a comparative performance score.

## Dependency checking attribution

Every acquisition has exactly 53 distinct dependency parse records, 53 module analysis records, and 159 distinct module/pass records: one declaration collection, one type resolution and one validation record per module. There is no evidence of repeated full dependency parsing in these acquisitions. The entry module is outside this dependency-only breakdown.

| Diagnostic scope | Run 1, ms | Run 2, ms | Run 3, ms |
|---|---:|---:|---:|
| Dependency graph preparation and publication | 20.520 | 20.793 | 19.977 |
| Recorded dependency parse sum | 4.155 | 4.155 | 4.141 |
| Declaration collection sum | 1.761 | 1.734 | 1.620 |
| Type resolution sum | 2.679 | 2.705 | 2.492 |
| Validation sum | 4.658 | 4.734 | 4.344 |
| Module setup sum | 0.417 | 0.426 | 0.386 |
| Module analysis total sum | 10.784 | 10.866 | 10.104 |
| Import resolution within graph preparation | 2.400 | 2.530 | 2.503 |

These scopes overlap. Do not add all rows or subtract their sum from application readiness. Unattributed differences include surrounding operations and diagnostic output; they are not automatically removable compiler work.

The graph contains 18 application modules, 20 installed standard-library modules and 15 intrinsic modules. Their module-analysis totals are respectively 7.014–7.572 ms, 1.874–2.039 ms and 1.216–1.333 ms. The largest individual module is `mediaMutationRoutes.vj`, at 0.938–1.033 ms. This rejects a single dominant slow-module explanation for the measured dependency stage; it does not prove the stage is optimal.

Graph ordering already uses Kahn's algorithm, checks cycles before publishing, and prepares each canonical module once. Another topological-sort rewrite has no demonstrated benefit. The type graph already uses reverse edges and smaller-splitter partition refinement; treating it as an unbounded recursive alias expander would misdescribe current source.

## Remaining structural work

### Fresh direct-source measurements

The C++ typed-slot ReleaseFast product now passes the existing synchronous startup
trace callback into `CheckedSourceProgram`. Optional sequential stage markers do
not alter checking, discovery or lowering order and perform no clock reads when
tracing is disabled. Disabled instrumentation still adds stack and branch overhead;
zero runtime cost is not claimed. The borrowed callback/context are not retained
by the returned program. Callbacks must remain synchronous, nonthrowing and
nonreentrant. Read-only C++ review approved these additions without blocking findings.

The build passed, followed by three fresh ordinary-source public-read runs at
concurrency 16 and 10,000 requests each. All 30,000 response bodies and headers
passed equivalence checks; each child exited normally with graceful shutdown.
Modified-source, executable and installed-resource identities were checked after
acquisition. This does not establish whole-language correctness or a new five-backend
performance checkpoint.

| Direct-source diagnostic stage | Run 1, ms | Run 2, ms | Run 3, ms |
|---|---:|---:|---:|
| Module discovery | 0.525 | 0.506 | 0.535 |
| Binding discovery, executable reference closure and nominal discovery | 1.222 | 1.192 | 1.268 |
| Function/global identities | 0.097 | 0.066 | 0.068 |
| Body and type discovery | 0.245 | 0.229 | 0.247 |
| Owned type capture and canonicalization | 1.360 | 1.467 | 1.331 |
| Host type binding | 0.015 | 0.016 | 0.014 |
| Aggregate binding | 0.111 | 0.127 | 0.105 |
| Runtime type maps | 0.058 | 0.068 | 0.057 |
| Ordinary function CFG bodies | 2.186 | 2.067 | 2.129 |
| Lambda CFG bodies | 0.062 | 0.063 | 0.066 |
| Initializer bodies and view-table sizing | 0.023 | 0.009 | 0.009 |
| Parent checked-program lowering | 6.159 | 6.034 | 6.053 |

Children are sequential scopes. Their parent includes diagnostic publication and
surrounding work; do not add parent and children. Synchronous trace publication is
excluded from the following child. Return-time moves and temporary destruction
after the final marker are outside the named child scopes. Failed lowering may
produce incomplete sequences; a missing marker is not zero cost. Submillisecond
output rounding and the three-run sample limit precision.

The measurements change the next action: body/type discovery alone is only
0.229–0.247 ms. It is not the primary explanation of this 6 ms stage. Ordinary
body lowering, type capture and binding discovery are the largest measured
children. Deferring CFG alone cannot legitimately be advertised as eliminating
the whole stage. Keep the complete checked catalog design, but investigate its
type and binding owner boundaries rather than replacing the small AST walk alone.
The binding stage still requires decomposition; no individual reference-closure
or nominal-query cost has been isolated.

[Fresh commands, traces, product identities, source snapshots and qualification inputs](../plan/evidence/cpp-startup-subphases-2026-10-03/diagnostic/subphase-summary.json) (unavailable)
are archived with SHA-256 checksums. The retained predecessor/Node score remains
the preceding activation-owner checkpoint; these instrumented values do not replace it.

`CheckedSourceProgram::lower_impl` performs the following operations after complete semantic checking:

1. Canonicalize function and global binding identities.
2. Traverse every canonical function and initializer to discover expression types, local binding types, lambdas and host signatures.
3. Capture an owned executable type graph and canonicalize its identities.
4. Bind aggregate layouts, build source-to-runtime type and record maps, and publish signatures.
5. Lower all function bodies, lambdas and global initializers into checked CFG.

This is a confirmed eager whole-program execution preparation boundary. The fresh subphase acquisition above now distinguishes the main operations. Counts of unentered functions cannot establish their individual cost or predict savings.

`semantic_publish_compiler_hosts` also scans compiler host contracts during each module's type-resolution pass. `resolve_compiler_host_type` creates a new local resolved-type table per top-level call, so repeated result and parameter queries cannot share that table. This is a confirmed repeated construction boundary. Its share of type-resolution time is unknown; the 2.492–2.705 ms pass total cannot all be assigned to it. Module setup totals below 0.5 ms do not justify claiming that builtin setup explains the overall startup gap.

## Mature implementation comparison

[V8's preparser](https://v8.dev/blog/preparser) separates syntax/scope evidence from compilation of executable bodies. Its JavaScript contract does not provide VJ's selected complete static checking. VJ can adopt the separate executable admission boundary while checking all imported and uncalled bodies before effects. Delaying checks or repeatedly reparsing a body is not the selected design.

[Go's compiler phases](https://go.dev/src/cmd/compile/README) separate syntax and type checking from executable IR construction. This supports a canonical checked program as an explicit owner. Go's ahead-of-time command lifecycle is not an equivalent cold-source `vj run` benchmark and cannot be used to claim that cold checking disappears.

## Next replacement boundary and acceptance

The target is one compilation-session-owned checked catalog, followed by a separate executable materialization owner. Full checks must establish bindings, signatures, closure schemas, global initialization rules and executable capability validity before effects. Runtime materialization consumes that immutable evidence without import resolution, inference or a competing checker.

Direct-source stage timing is implemented and acquired above. Before replacing the whole catalog, add function, AST visit, source-type query and unique-type counts to identify repeated work within the measured large children. Instrument host publication separately from ordinary type resolution, including contracts considered and types constructed. Use the ordinary product and existing diagnostic channel; diagnostics remain disabled for comparative scoring.

If host reconstruction accounts for a material portion, move its canonical types to the compilation session. Never retain analyzer-owned mutable types in a process-global cache; nominal identities must refer to finalized checked declaration owners. Module scopes retain local shadowing and import visibility. Failure must publish no partially resolved catalog. The session must outlive all consumers, and construction must not resolve a nominal before its dependency is checked.

If body discovery or eager CFG lowering dominates, implement the checked catalog/materialization design with one body owner. Preserve all pre-effect static and capability rejection. Initializers, callbacks, first calls, closures, suspension, precise root maps and all five backend admission rules must retain their semantics. Whole-program AOT must disclose any eager requirement.

Every implementation requires retained predecessor/current comparisons with diagnostics disabled, first valid requests to previously unused routes, sustained CPU/throughput/p95 and lifecycle checks. A readiness improvement that worsens first-request or sustained cost is rejected. The activation-root-owner change already demonstrated why this gate matters: its first candidate regressed throughput and was rejected.

This report narrows the investigation; it does not declare either candidate the largest root cause. Hot artifact startup, peak memory, broader application parity and long-duration validation remain unknown. See the [current measured checkpoint](vj-cpp-root-metadata-activation-results-2026-10-03.md) for actual product results.
