# Request Tail Attribution and Benchmark Client Ownership

Status: client diagnostic implementation reviewed and acquired; runtime attribution remains open. The trace-JIT category-edit failure is preserved; its cause is unknown. No Rust or execution-path changes are selected.

## Preserved observation

The source-type-interning acquisition has trace-JIT category-edit round 10 at p95 17.705459 ms, versus Node 8.489958 ms. VJ's median latency is 4.468875 ms versus 4.279–4.347 ms in earlier rounds; p99 is 33.398250 ms. Load duration grows to 3992.120625 ms from approximately 2719–2803 ms, while CPU per response grows to 0.357 ms from 0.344–0.350 ms. These facts establish a tail/wall-time discrepancy. They do not identify a scheduler, database, GC, compiler or operating-system cause.

## Measurement gap

`requestOnce` measures response latency on the Node load-generator event loop. The benchmark records server CPU but not client CPU, event-loop delay or chronological completion windows. A delayed client can contribute to end-to-end response timing. Client-side body/contract validation also runs within that process. The sorted final latency distribution cannot locate a slowdown in time.

[Node's performance hooks](https://nodejs.org/api/perf_hooks.html) provide event-loop delay histograms, event-loop utilization and GC observations. These are diagnostic mechanisms, not a way to adjust a benchmark score after acquisition. Do not subtract client delay from requests, discard outliers or replace the preserved failed round.

## Ownership and lifecycle

- One optional client diagnostic owner exists only during sustained load. Normal source and Node applications, inputs, correctness checks and lifecycle remain unchanged.
- It records client CPU, event-loop delay/utilization, bounded GC events and completion latency distributions in chronological windows. Monotonic timestamps use the same client process.
- No request bodies, credentials, tokens or user data are retained by diagnostics.
- Start follows readiness/authentication/warmup. Stop precedes after-load body validation and shutdown. Failure cleanup stops timers/observers even if a request or child fails.
- Diagnostic collection is bounded, reports truncation explicitly, and performs no file writes during the measured load.
- Diagnostic runs are labeled instrumented and cannot replace uninstrumented comparative scores. The disabled path creates no timers or observers.
- A temporal correlation can select the next investigation but cannot by itself prove causation. Low observed client delay also cannot prove all waiting belongs to the server.

## Acceptance and next decision

Check start/stop and idempotent failure cleanup, bounded windows/events and completed-request accounting. Acquire ordinary trace-JIT and Node category-edit runs with all response/header/persistence/lifecycle gates. Authenticate product and workload identities. Retain the existing failure separately from new acquisition, whether or not it recurs.

If request tail windows overlap client pauses, investigate load-generator capacity and allocation before changing VJ. If tails recur with a responsive client, acquire native thread stacks and split database admission, worker execution, completion delivery and scheduler resumption. Runtime instrumentation or replacement must follow those owning boundaries, not assume SQLite or trace-JIT is the cause from the backend label.

## Acquired client observations

The reviewed diagnostic report contains 20 alternating trace-JIT/Node category-edit pairs: 40 children and 400,000 validated responses. Product binaries and installed resources come from the retained source-type-interning checkpoint. Response contracts, persistence and graceful exit passed; 7,363 source/build/workload input identities were checked after acquisition. No observer or window/sample/event truncation occurred.

| Diagnostic observation | VJ trace-JIT | Node equivalent |
|---|---:|---:|
| Per-round request p95 range, ms | 4.872833–5.182292 | 8.192084–8.703500 |
| Median client CPU per response, ms | 0.03074225 | 0.03071090 |
| Largest observed client event-loop delay, ms | 2.207743 | 13.590527 |

These are instrumented observations, not comparative scores. The original VJ tail failure did not recur; this does not explain or invalidate it. The Node maximum event-loop delay also cannot establish a cause for the earlier VJ failure. Histograms and GC callbacks have sampling and delivery limits.

The acquisition explicitly reports `performanceScoringEnabled: false` and `pairedSummary: null`. Completion samples are captured in the HTTP end callback before promise continuation and contract validation. Diagnostic callback failures reject the request through the normal cleanup path. Read-only review approved these boundaries; four diagnostic-owner tests and Node syntax checks passed on Node 24.14.1. Other Node versions were not verified.

An earlier 400,000-response diagnostic acquisition is retained separately as preliminary evidence. It still generated a paired summary and bucketed completion samples after synchronous validation. Its generated comparative summary is invalid for performance acceptance, and its chronological windows must not be used as precise completion attribution. The corrected acquisition does not erase either this preliminary acquisition or the original uninstrumented failed performance gate.

[Reviewed acquisition summary](../plan/evidence/cpp-request-tail-client-qualified-2026-10-03/summary.json) (unavailable), [raw reviewed report](../plan/evidence/cpp-request-tail-client-qualified-2026-10-03/report.json) (unavailable), and [pre-review acquisition](../plan/evidence/cpp-request-tail-client-diagnostic-2026-10-03/report.json) (unavailable) are archived with commands, provenance, frozen input identities and SHA-256 checksums. No C++ runtime or Rust execution change was made for these client acquisitions.
