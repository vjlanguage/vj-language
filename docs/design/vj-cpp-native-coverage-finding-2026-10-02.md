# C++ Native Coverage Diagnostic

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Verified observation

The ordinary Debug native product completed the fixed 19-path public-read application workload at concurrency 16. All 1,000 measured response bodies and headers validated; the process exited normally without forced shutdown. No Rust code was changed. This run is diagnostic, not a performance measurement.

The strategy trace contains 149 eligible and 406 ineligible function records: 60 async, 85 non-scalar-result, and 261 unsupported-opcode records. Dynamic dispatch records contain 54,479 backend calls and 41,833 fallbacks. The largest fallback names are `routeMatches` (22,418), `text` (8,541), `safeRequestId` (2,040), and `queryDatabase` (1,453). Two compilation failures are also recorded and require separate diagnosis.

## Interpretation and limits

These observations establish that substantial actual application dispatch remains outside the native backend. They do not establish its CPU share or prove that incomplete compilation coverage explains the entire Node gap. Debug tracing deliberately routes ineligible calls through the dispatch hook and flushes each event. Counts include startup and qualification requests; async task spawning may bypass this hook. Do not use the traced throughput or latency as benchmark scores.

The next design investigation must map unsupported opcodes and failed compilations to general backend capabilities, then quantify their costs. A resumable compiled function ABI must preserve continuation state, liveness spills, GC roots, host-call ownership and failure propagation before async eligibility can change. Removing eligibility guards alone is invalid.

## Evidence

- [Qualified workload](../plan/evidence/cpp-native-coverage-2026-10-02.json)
- [Raw strategy events](../plan/evidence/cpp-native-coverage-2026-10-02.jsonl)
- [Event summary and compiler identity](../plan/evidence/cpp-native-coverage-summary-2026-10-02.json)

## Confirmed compilation failure mechanism

The retained workload stderr identifies both failures as invalid LLVM PHI predecessor edges and consequent dominance errors. `routeMatches` expects `cfg.9` but its actual incoming predecessor is `call.ok191`. `isPolicyResponseHeader` has the same pattern after host-result validation (for example `host.result.valid14`).

`native_program.cpp` currently adds checked-CFG PHI incoming edges using the initial LLVM block (`blocks.at(input.predecessor)`). Lowering a call or host-result check splits that source block into additional LLVM blocks; its outgoing branch originates in the final continuation block. Thus the source-block identity is not the LLVM predecessor identity. This is an owning code-generation defect, not an unsupported VJ feature.

The correction must track each source CFG block's final LLVM exit block after instruction lowering. Create PHIs before lowering instructions, but attach their incoming values and actual exit blocks only after all source blocks have been emitted. This supports forward edges, loops, and call-generated splits uniformly. Keep LLVM verification enabled. Regression coverage must exercise PHIs after direct calls and validated host calls, plus a loop backedge. Then repeat the ordinary traced workload to require both previously failed functions to compile and validate responses before uninstrumented five-strategy benchmarking.

LLVM requires PHI incoming labels to be actual predecessor blocks; its control-flow tutorial also explicitly updates the predecessor after nested code generation changes the insertion block. References: [LLVM language reference](https://www.llvm.org/docs/LangRef.html#phi-instruction), [LLVM control-flow tutorial](https://releases.llvm.org/19.1.0/docs/tutorial/MyFirstLanguageFrontend/LangImpl05.html).

The rejected opcode mapping is indirect calls (19), closure creation (20), global stores (17), and global loads (16). `safeRequestId` and the traced `text` variants are rejected for indirect calls. `queryDatabase` is rejected for its non-scalar result. These capability gaps are separate from the confirmed PHI defect and require ABI/ownership design; correcting PHIs does not establish their support.

## Implemented PHI correction and application confirmation

The C++ lowerer now retains final LLVM exit blocks and attaches PHI inputs after all source blocks are emitted. Read-only C++ review found no blockers; the guarded Debug native build passed. The repeated ordinary 19-path application diagnostic validated 1,000 response bodies and headers and exited normally. Both `routeMatches` and `isPolicyResponseHeader` emitted successful compilation events; no `compile_failed` event remained. This verifies removal of the observed compilation failures, not a throughput improvement. Dedicated loop/backedge regression coverage and uninstrumented five-strategy comparison remain pending.

- [Post-correction qualified workload](../plan/evidence/cpp-native-phi-coverage-2026-10-02.json)
- [Post-correction strategy trace](../plan/evidence/cpp-native-phi-coverage-2026-10-02.jsonl)

The focused native C++ suite now passes with an explicit direct-call-split loop backedge regression. The regression also exercises forward PHI values and verifies the sum 0 through 9 equals 45. Read-only review found no blockers. Five-strategy release comparison is the next gate.
