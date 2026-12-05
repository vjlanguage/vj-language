# C++ Spawn Root-Source Ownership

Date: 2026-10-03. Status: implementation, correctness qualification, retained native comparison and five-policy Node read/write qualification complete; overall goal remains active.

## Owning contract

Replace both spawn callback root-array parameters with one synchronous borrowed RootSource descriptor, matching existing direct native root-source handoffs. This is a breaking C++ callback ABI change: recompile consumers; do not retain a flat-array compatibility lane. The source describes the current parent execution, shared globals/cells/closure captures and current live frames. It is non-null for the whole callback and is retired immediately on callback return. Callbacks cannot retain the descriptor, its context, enumerated spans or argument storage. Enumeration is synchronous, cannot suspend, mutate frames, execute user code or initiate collection; the callback may materialize completed enumeration before collecting.

The built-in scheduler validates parent/arena/target ownership, constructs the child privately, preserves registered completion identity and publishes after successful construction. Its body admission, activation allocation, closure installation and frame-root snapshot use runtime containers and metadata, not VJ heap collection. Existing externally supplied materializers remain responsible for their own effects; the runtime does not execute user bodies during construction. The root source remains available to an external spawn callback that has a legitimate collection point. No callback identity selector or built-in-only omission is introduced.

Allocation or callback failure does not advance the caller instruction or publish a Task result. Existing child creation/publication and failure boundaries remain unchanged. Parent execution storage must outlive the synchronous callback. Root enumeration reads execution-owned activation storage at its published call cursor, so independent child construction cannot invalidate the parent's descriptor. Existing host collection, suspended task root snapshots and scheduler collection owners remain unchanged.

## Expected effect and acceptance

Remove eager shared/frame root-array reconstruction from every async call; preserve actual enumeration at required collection boundaries. The sparse census records 105,861 attempted async root publications in each 30,000-response acquisition, but its sampled sums do not predict saved CPU or end-to-end gain. The intended metric is reduced ordinary request CPU, with startup unchanged or independently measured.

Extend the existing external spawn fixture to materialize borrowed roots, reject a sink, collect with those roots, preserve a parent Task and shared heap string, reclaim an unreachable string, create the child and re-enumerate while the callback is live. Retain nested async/lazy completion, closures/shared cells, scheduler collection, independent instances, bad arenas/handles and callback failure acceptance. Require C++ review, assertion-active components, five rebuilds/source gates and frozen old/new plus Node read/write measurements. No Rust/Cargo edits or benchmark-specific path.

## Initial correctness qualification

The assertion-active typed component passes with diagnostics disabled and enabled. The external spawn fixture now rejects one sink, performs real collection preserving the global string and parent Task root membership, reclaims an unreachable string, deliberately fails before child creation, then retries and creates the child. It re-enumerates and collects while the same callback borrow remains live. This verifies heap collection and Task root membership; it does not independently establish coordinated Task reclamation. Existing scheduler collection tests remain part of broader qualification.

Final C++ review approves both callback wrappers, the private no-collection child factory and the host callable-dispatch caller. The private factory no longer accepts an unused root parameter. Only the callback protocol borrows a root source; host dispatch calls the same constructor after its existing ownership/signature checks. Retired Spawn and never-invoked Direct flat-root profiler entries are removed; active Snapshot, Host and coordinated-collection output remains valid.

Full 58/58 Debug components and assertion-active frontend qualification pass. Five ReleaseFast builds, fifteen route checks and all 155 ordinary-source gates pass; frozen source/product/resource identities match. Previous-generation Node scores remain historical and do not qualify this generation.

## Measurement acquisition

The frozen ordinary-source native predecessor/candidate control completed twenty alternating pairs at concurrency 16 with 120,000 validated responses per child. All forty children exited normally, without forced shutdown. All 4.8 million response bodies, headers and statuses pass the nineteen-path fixture contract. Verification matches 7,389 source identities and 124 product/resource identities for each generation. Neither observer nor source artifacts are enabled; operating-system caches are not purged.

| Metric | Predecessor median | Candidate median | Paired candidate/predecessor median | Paired bootstrap 95% interval |
|---|---:|---:|---:|---:|
| First valid readiness response | 43.369 ms | 43.706 ms | 1.009742 | 0.996639–1.024876 |
| All sampled paths ready | 51.826 ms | 52.063 ms | 1.003266 | 0.992727–1.025319 |
| Process CPU per validated response | 0.066458 ms | 0.065042 ms | 0.977358 | 0.970400–0.983020 |
| Sustained throughput | 20,014.392 responses/s | 20,556.818 responses/s | 1.027735 | 1.021939–1.035189 |
| End RSS | 85,180,416 bytes | 84,656,128 bytes | 0.993831 | 0.986916–1.000390 |
| p95 response latency | 1.566250 ms | 1.532354 ms | 0.977651 | 0.973743–0.980729 |

The paired medians support a modest 2.264% CPU reduction, 2.774% throughput increase and 2.235% p95 reduction for this frozen native control. They establish neither a startup improvement nor an end-RSS improvement: those intervals include one. Ratios are medians of paired ratios, not quotients of the independently reported medians. Bootstrap uses 10,000 paired-median draws with seed 42. Raw ranges and every outlier are retained in the archived summary and reports. CPU is the child process CPU delta across snapshots bracketing the timed load, not exclusive handler CPU; startup, readiness and shutdown CPU are excluded; end RSS is not peak memory. Readiness polling resolution remains part of the externally observed endpoint. This bounded control cannot establish maximum capacity, long-duration stability or results for the other policies.

The same serial pipeline completed five-policy Node read and persisted-mutation comparisons. Final independent verification records 13 million validated responses, 200 normal exits, 600 individual and sixty central/interval gates passing, with all sixty bootstrap intervals reproduced. Startup investigation must continue independently; removing eager root publication does not solve source preparation or executable materialization. [Qualification archive, control results, source snapshots and reproduction scripts](../plan/evidence/cpp-spawn-root-source-owner-2026-10-03/README.md) (unavailable).

### Partial policy checkpoints

The acquisition checkpoints below are historical within this generation. Their pending status is superseded by the complete five-policy read/write result linked at the end.

The native-baseline public-read acquisition has completed ten pairs: 2.4 million validated responses, twenty normal child exits. Paired median VJ/Node ratios are first valid response 0.695806, all sampled paths ready 0.690437, throughput 1.269488, CPU/response 1.021032, p95 0.885664 and end RSS 0.741310. Every individual initial 2x gate passes. Bootstrap qualification is deferred to the terminal five-policy summarizer; this checkpoint is not complete read/write acceptance. Absolute medians and ratio ranges are retained in `native-read-checkpoint.json`. No Node score is transferred from another source generation.

The typed-slot interpreter public-read acquisition has also completed ten pairs: another 2.4 million validated responses and twenty normal exits. Paired median VJ/Node ratios are first valid response 0.736741, all sampled paths ready 0.720888, throughput 1.144653, CPU/response 1.099191, p95 0.992484 and end RSS 0.397833. Every individual initial gate passes. Exact absolute medians and ratio ranges are archived in `typed-read-checkpoint.json`; bootstrap and mutation qualification remain pending. These separately acquired Node comparisons do not constitute a randomized direct native/interpreter causal comparison.

The tiered-JIT public-read acquisition completed ten pairs with 2.4 million validated responses and twenty normal exits. Paired median VJ/Node ratios are first valid response 0.645482, all sampled paths ready 0.647148, throughput 1.264394, CPU/response 1.070018, p95 0.892042 and end RSS 0.842932. Every individual gate passes. `tiered-read-checkpoint.json` preserves absolute medians and ratio ranges. Three read policies are verified; trace/AOT read, terminal bootstrap and all persisted-mutation qualification remain pending. No policy ranking or all-application acceptance is inferred from these partial acquisitions.

The trace-JIT public-read acquisition completed ten pairs with 2.4 million validated responses and twenty normal exits. Its complete workload metadata matches the native acquisition. Paired median VJ/Node ratios are first valid response 0.684136, all sampled paths ready 0.679511, throughput 1.118061, CPU/response 1.121819, p95 1.015504 and end RSS 0.399842. Every individual initial gate passes, while CPU and p95 medians remain above Node. `trace-read-checkpoint.json` preserves absolute medians and ratio ranges. Four policies now have verified raw read reports, totaling 9.6 million responses. Source and all five product/resource identities match their frozen manifests. AOT read, terminal bootstrap and persisted-mutation acquisition remain pending.

## Complete five-policy public-read qualification

All five products now have ten terminal VJ/Node pairs: 12 million validated responses, 100 normal exits, all 300 individual initial gates and thirty central/interval gates pass. Raw paired values and medians are independently recomputed; source/product/resource identities match. AOT paired ratios are first valid 0.668758, all paths 0.672255, throughput 1.292987, CPU/response 1.008651, p95 0.876302 and end RSS 0.741445. CPU medians remain above Node in every policy; trace p95 remains above Node. The AOT label does not establish complete application-native coverage.

[Every policy's six absolute medians, min/max ranges, paired ratios, bootstrap intervals and qualification limits](../plan/evidence/cpp-spawn-root-source-owner-2026-10-03/read-results.md) (unavailable). Full streams, reproduction scripts and independent read verification are archived alongside that result. The serial pipeline is now acquiring persisted category edits; full read/write acceptance remains pending. No Rust/Cargo edits or overall-goal completion is claimed.

## Final read/write qualification

The pipeline has terminated with zero exits for all stages. Independent final verification covers 13 million responses, 200 normal children, 600 individual gates and sixty central/interval gates, reproduces every bootstrap interval and matches frozen source/product/resource identities. The additional native retained control brings this generation's evidence to 17.8 million responses and 240 exits. Mutation CPU medians remain 1.075–1.198x Node, and tiered mutation end RSS remains 1.097x Node. Initial workload gates pass; full application AOT, valid-artifact startup and broader product acceptance remain incomplete. C++ is effective, so no Rust fallback is selected.

[Complete five-policy read/write results with sixty absolute metric rows, variations and confidence intervals](vj-cpp-spawn-root-source-five-policy-results-2026-10-03.md). This final section supersedes earlier acquisition status, and closes only this source generation's measurement stage.
