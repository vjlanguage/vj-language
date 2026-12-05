# C++ Persistent-Write Wait: Current Generation Diagnostic Results

Status: complete client and server acquisition with successful source-bound independent replays. These instrumented observations are not performance scores.

## Scope and provenance

The retained literal-owner C++ products run the ordinary source application. Three cohorts contain ten alternating VJ/original synchronous Node pairs each: trace JIT with rollback/FULL, native baseline with rollback/FULL, and trace JIT with local WAL/FULL. Each process completes 10,000 authenticated category edits at concurrency 16. The acquisition validates status, headers, bodies, persisted state and graceful shutdown. Source caching is disabled. Client request diagnostics are enabled for both runtimes; the existing database-task ledger is enabled for VJ only. Observer overhead prevents scoring these runs.

The new harness creates fresh fixture directories under the evidence acquisition directory on independently admitted internal APFS. Each final database receives an immediate quiescent logical backup. Independent replay reopens both source and backup, checks integrity and exact committed rows, and authenticates their hashes. The earlier temporary-fixture acquisition remains sealed as incomplete evidence; this acquisition does not repair its missing database provenance.

The [evidence directory](../plan/evidence/cpp-trace-write-latency-persistent-evidence-2026-10-04/) (unavailable) retains all command receipts, raw reports, ledgers, inputs, database sources and backups, replay sources and terminal execution receipts. It also retains the first replay failure: a SQLite Row-versus-tuple comparison error in the verifier. The corrected verifier normalizes all integrity messages; a separate immutable check confirms both row representations for all three backups. Acquisition data was not changed or rerun.

Both final independent replays exit zero with unchanged executed sources. They validate 60 application processes, 600,000 indexed request spans, 30 measured VJ database services and 1,202,190 complete database jobs. Seven component tests and the diagnostic-only server-timeline scoring rejection pass. All five retained C++ products and 3,399 Rust/Cargo inputs remain guarded and unchanged.

## Per-cohort diagnostic observations

All times below are milliseconds. Phase maxima are across distinct non-open jobs and must not be added together. Job phases are disjoint within a job, but different jobs overlap. The ledger includes bootstrap, authentication and qualification, not only load requests.

| Policy / profile | VJ client p95 range | Maximum lease wait | Maximum worker wall | Maximum owner handoff | Non-open worker jobs at least 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Trace JIT / rollback FULL | 7.950792–9.060583 | 45.308 | 10.317 | 14.664 | 0 |
| Native baseline / rollback FULL | 7.772542–8.979875 | 87.397 | 74.422 | 16.041 | 3 |
| Trace JIT / local WAL FULL | 3.081500–3.897125 | 17.287 | 2.753 | 13.967 | 0 |

Client/server clocks are not aligned and HTTP requests are not mapped to database jobs. These values cannot establish a per-request CPU decomposition, an overall performance gain, or the cause of the earlier scored outlier. Profile differences in these new runs are observations, not proof that WAL eliminates every wait.

## Confirmed wait and amplification boundary

Native process 41632, round 10, database job 6179 (`DbExecuteOrNull`) records:

| Same job phase | Time |
| --- | ---: |
| Lease wait before submission | 12.954 ms |
| Worker queue wait | 0.021 ms |
| Worker execution wall | 74.422 ms |
| Worker CPU | 0.503041 ms |
| Result owner handoff | 0.022 ms |
| Settlement | 0.002 ms |

Within that server's monotonic clock, 15 other jobs have connection-lease waits overlapping the worker interval; the greatest overlap is the entire 74.422 ms. The retained `native-long-worker-overlap.json` lists their identities and overlap durations; raw intervals are in the retained database timeline ledger. This proves a low-CPU worker interval and concurrent lease-wait amplification in this new process. It does not identify the blocking syscall, SQLite lock, or OS scheduling event, and does not prove the cause of any older process.

Source inspection confirms that the runtime owner acquires the lease before dispatch and releases a nontransactional completion lease after converting and publishing the result. This creates a dependency between connection reuse and owner completion handling. However, the observed long job's owner handoff is only 0.022 ms. An earlier-release or connection-executor redesign alone cannot account for that job's 74.422 ms worker interval. The candidate is therefore not selected as the root fix on this evidence.

## Next action and acceptance

The next probe must attribute the worker interval using the existing external syscall-observation approach against these retained products and equivalent application semantics. Cover regular-file and directory sync, positioned writes, truncate, journal removal and close; preserve arguments, results and errno, authenticate the probe and exact loaded dependency identities, retain observation failures, and keep results unscored. Account separately for residual wall time and OS scheduling. Historical syscall evidence from another generation is a mechanism reference, not attribution of this process.

Select a production change only after its owning boundary and removable cost are supported. Preserve FULL durability, each successful write's persistence, transaction affinity, exactly-once task settlement, rollback and observable close failures. Do not combine transactions, skip SQL work or introduce workload-specific execution.

The original uninstrumented trace-JIT rollback write p95 failure, 19.145792 ms versus Node 8.909750 ms (2.148858x), remains unresolved. This stage supplies a stronger current wait boundary, not acceptance of the complete language goal. Warm checked-artifact loading, default-product integration and broader workload/platform qualification remain separate unfinished work. No Rust implementation is selected or changed.
