# C++ Single Entry Image: Qualified Results and Runtime Blocker

Status: installation and predecessor/new acquisition qualified; fresh five-strategy Node qualification incomplete.

## Scope and correctness

The three-file C++ entry/build change retains complete static checking and ordinary source execution. All five products passed 65 CLI probes, 100 ordinary-source semantic gates, 130 before/after HTTP contract responses, and 50,000 application responses from initially absent compiler-only installation directories. The full native engine suite was not rerun for this entry/build-only delta. Rust and Cargo were not modified. No commit or push occurred.

7,357 source/build/test/workload inputs, 15 executables and 109 installed resources were frozen. Ordinary and compiler command bytes match in every product; all installed resources match the retained predecessor. The OS filesystem cache was not flushed.

## Controlled predecessor/new comparison

Ten alternating pairs per strategy/profile completed 2,000,000 valid responses through ordinary `vj run vjblog/api.vj`. Public reads use the populated response contract; category edits validate authentication and persistence. Health readiness is measured by the client polling protocol, not an exact listener timestamp. Paired bootstrap intervals below describe this short experiment.

| Strategy | Profile | Ready before → after (ms) | Paired after/before [95% interval] | Throughput after/before | CPU/response after/before |
|---|---|---:|---:|---:|---:|
| cpp-native-baseline | category-edit | 48.777 → 48.900 | 1.0016 [0.9022, 1.0178] | 1.0021 | 1.0015 |
| cpp-native-baseline | public-read | 48.511 → 43.813 | 0.9007 [0.8770, 0.9343] | 1.0020 | 1.0000 |
| cpp-tiered-jit | category-edit | 49.104 → 48.794 | 0.9838 [0.8975, 1.0143] | 0.9982 | 1.0124 |
| cpp-tiered-jit | public-read | 48.585 → 48.031 | 0.9888 [0.9156, 1.0133] | 0.9981 | 1.0000 |
| cpp-trace-jit | category-edit | 49.107 → 48.889 | 0.9896 [0.8969, 1.0078] | 1.0014 | 0.9958 |
| cpp-trace-jit | public-read | 48.946 → 44.079 | 0.9049 [0.8824, 0.9443] | 1.0001 | 1.0000 |
| cpp-typed-slot-interpreter | category-edit | 48.854 → 47.187 | 0.9664 [0.9075, 0.9974] | 0.9987 | 1.0000 |
| cpp-typed-slot-interpreter | public-read | 48.819 → 43.951 | 0.9106 [0.8788, 1.0082] | 0.9953 | 1.0118 |
| cpp-whole-program-aot | category-edit | 49.153 → 49.588 | 1.0130 [0.9973, 1.0175] | 1.0135 | 0.9955 |
| cpp-whole-program-aot | public-read | 49.074 → 48.247 | 0.9810 [0.9103, 1.0233] | 1.0052 | 0.9946 |

Native and trace public-read readiness show approximately 10% paired reductions with intervals below one. Typed-slot write readiness improves approximately 3.4% in this batch. Other startup results are inconclusive. There is no consistent sustained throughput or CPU improvement; removing one executable transition does not remove frontend checking or runtime value/call costs. CPU measurement quantization also limits small-effect interpretation. Full absolute distributions and intervals for six metrics are retained in `qualified-before-after-metrics.json` and the raw cell reports.

## Fresh Node acquisition failure

The first four public-read strategies completed ten Node/source pairs each (800,000 valid responses). AOT completed five pairs plus the sixth Node run (110,000 partial valid responses), then its sixth source run exceeded the 10-second request deadline at request 60 on `/health`. No response was received, and graceful termination failed; the driver eventually used SIGKILL. The authoritative producer exited 1. The failing run is retained and excluded from qualified scores. Fresh category-edit Node acquisition did not start.

The buffered stdout ending at “Phase 1” does not locate the failure: this request belonged to sustained load, after readiness and warmup. An independent diagnostic reproduction retains live process IDs, full streams and optional startup traces; a watchdog samples any process still alive after three seconds. These instrumented acquisitions are diagnostics, not comparative performance. The failure reproduced in source round 71 of an independent alternating Node/VJ diagnostic acquisition, again at request 60 on `/health`. A live sample places both the main thread and background compiler in LLVM target-registry lookup. The first diagnostic completed 300,000 responses; the second retained 1,400,000 valid partial responses before failure. These 1,700,000 diagnostic responses are not performance acceptance. Source confirms independent unsynchronized native-target registration in continuation and program/JIT session creation. LLVM requires clients to exclude registration from concurrent registry access. The registry linked list becoming cyclic is a source-supported inference; list pointers were not captured. Registration ownership repair has not yet been implemented. Successful retries cannot erase the original failed stability result.

## Remaining work

Replace distributed LLVM registration with one registry admission owner, preserving lazy provider loading and provider lifetimes. Verify concurrent first use of continuation, native and trace compilers. Then requalify the full five-strategy Node comparison, keeping failed acquisition history. For startup, decompose the remaining complete semantic admission, direct checked lowering and executable setup costs before selecting the next representation/ownership change. Preserve the full uncalled-body checking contract. Effective-artifact startup, peak memory, full application parity, broad workloads/platforms and long duration acceptance remain open. The overall goal is not achieved.

Design and installation boundaries: [one entry image](vj-cpp-single-entry-owner-2026-10-03.md). [Raw evidence and checksums](../plan/evidence/cpp-single-entry-owner-2026-10-03) (unavailable) retain failed generations, qualified comparisons, reproduction commands and the live sample.
