# Current Trace-JIT Write Waiting Diagnostic

Status: independently replayed instrumented observations; no new performance score.

## Retained generation and workload

The retained cleanup-owner C++ trace product and fixed Node/SQLite comparator ran
ten alternating pairs of the ordinary source category-edit workload: 10,000
persisted validated writes per process, concurrency 16, DELETE + FULL, no source
cache. The acquisition completed before subsequent service-configuration code
changes. These results belong to those retained products.

Independent client replay verifies 200,000 response spans and 20 normal exits.
Independent server replay verifies ten measured server PIDs, 400,730 complete
database job lifecycles, no missing services and no dropped ledger records.
The exact source/product/dependency guards passed before and after acquisition
and replay. Server records include setup, authentication and qualification.

## Per-process observations

| Round / PID | HTTP p95 ms | Slowest write worker wall ms | CPU of that exact job ms | Maximum lease wait ms | Client loop delay maximum ms | Client GC maximum ms |
|---|---:|---:|---:|---:|---:|---:|
| 1 / 40224 | 5.022708 | 1.877000 | 0.252333 | 16.419000 | 11.370495 | 0.553708 |
| 2 / 40365 | 4.694458 | 1.105000 | 0.272041 | 2.958000 | 1.722367 | 0.988125 |
| 3 / 40378 | 4.954625 | 10.227000 | 0.236458 | 20.736000 | 12.566527 | 0.915208 |
| 4 / 40514 | 4.817833 | 1.067000 | 0.338583 | 3.710000 | 1.831935 | 0.881250 |
| 5 / 40524 | 4.958000 | 1.449000 | 0.304875 | 16.058000 | 15.122431 | 1.008375 |
| 6 / 40762 | 4.664500 | 1.621000 | 0.315708 | 3.375000 | 1.748991 | 0.892292 |
| 7 / 40772 | 4.932625 | 1.704000 | 0.277500 | 15.410000 | 13.967359 | 1.123584 |
| 8 / 41105 | 4.735083 | 1.550000 | 0.237667 | 3.298000 | 2.096127 | 1.199250 |
| 9 / 41117 | 5.099083 | 1.406000 | 0.296084 | 16.711000 | 14.630911 | 0.904625 |
| 10 / 41276 | 4.812833 | 12.781000 | 0.248208 | 29.803000 | 1.926143 | 1.042458 |

The largest write worker wall interval is 12.781 ms, with 0.248208 ms thread
CPU; the same process has a maximum lease wait of 29.803 ms. This localizes a
mostly non-CPU worker interval and connection waiting in this new process. It
does not identify its syscall, map that job to a particular HTTP request, or
prove that the prior scored trace-JIT outlier had the same cause.

This cohort did not reproduce the earlier 2.896680x p95 failure. Its absence is
not a repair or evidence that instrumentation improved performance. The original
uninstrumented failed pair remains retained and the stable goal remains unmet.

## Measurement and next implementation boundary

Node [performance measurement APIs](https://nodejs.org/docs/latest-v24.x/api/perf_hooks.html)
provide client GC entries and event-loop delay histograms. These observations
belong to the load generator. Their sampling and retained request spans add
work; no observed duration is subtracted from server scores.

Client hrtime and server CLOCK_MONOTONIC have not been correlated, and there is
no request-to-job identity map. Phase sums from overlapping jobs are not exclusive
HTTP latency. The existing older syscall captures establish storage-bound waits
in different processes; they do not explain this scored PID retrospectively.

Continue the selected WAL + FULL durability-owner candidate through its required
configuration, cleanup-error and recovery gates. Its purpose is to reduce repeated
journal lifecycle work while preserving commit durability. No predicted p95 gain
is assigned, and a fresh five-policy uninstrumented comparison remains required.

## Evidence

`docs/plan/evidence/cpp-write-client-wait-diagnostic-2026-10-04/` retains exact
commands/environments, terminal receipts, report and ledger hashes, all raw spans
and per-PID records, and independent replay outputs. It references the sealed
cleanup-owner generation and does not overwrite its scored results.
