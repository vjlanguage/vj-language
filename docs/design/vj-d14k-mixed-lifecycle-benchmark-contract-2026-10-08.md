# D14K mixed lifecycle benchmark contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Selected workload protocol and pilot checkpoint recorded 2026-10-08. No sustained mixed performance qualification is established here.


## Purpose and placement

Measure ordinary backend read/write work on the admitted D14K dataset. The collector belongs in benchmark tooling, not the language core or standard library. Its complexity is an explicit state machine and independent response/persistence oracle. This helps agents reproduce failures without adding product selectors or changing runtime semantics. Rust remains outside this work.

## Work and concurrency

Each lane starts from an independent identical D14K database copy and uses ordinary source or validated artifact startup. Authenticate through the public login endpoint before the scored phase; report authentication and startup separately. Use identical durability, rate-limit configuration, payloads and mutation order in VJ and Node synchronous/worker controls.

Each mutation worker owns a distinct slug and post. A lifecycle performs draft creation, draft editing, future scheduling, due scheduling, publication, archiving and deletion. Forms exercise Markdown rendering, cover metadata, category/tag replacement, SEO fields and audit revisions. Public detail reads follow each transition: hidden states return the exact 404 contract; visible states return the complete expected post, cover and taxonomy payload. Deletion removes core/taxonomy rows and retains six audit revisions under the existing application contract. These steps follow the executable lifecycle gate in `scripts/benchmarks/check_vjblog_post_atomicity.py`.

Run fixed writer counts 1, 4 and 16 with respectively 0, 12 and 48 independent public-read workers. Every writer completes the same fixed number of lifecycle cycles; reader workers complete the same fixed number of admitted D14K cases. Writer-owned posts are excluded from background oracle routes by using exact seeded post detail, fixed page detail and queries that do not match the mutation fields. Do not use list totals that silently assume an unchanged dataset. The default candidate counts are 100 lifecycle cycles per writer and 100 repetitions of each fixed read case per reader. Before scoring, use an explicitly unscored calibration to ensure the fastest control has at least five seconds of request-phase work. If necessary, increase fixed counts equally for all controls, then freeze them before acquisition. Small protocol qualification runs do not establish sustained performance. Finish all declared operations; neither early termination nor timed best-effort counting is accepted.

## Correctness and independent state

Allocate unique slugs per worker and cycle. The response's created identifier is recorded and then checked against persisted slug ownership; no assumption about concurrent ID allocation order is allowed. Treat timestamps as explicit bounded fields: UTC syntax, creation within the POST interval, immutable creation time after updates, and update time within its corresponding write interval. All other response fields are literal oracle values. Persist request attempts before dispatch, including failures, status, headers, body and monotonic timing.

Perform persistence checks after the scored phase and again after graceful shutdown. Require all worker posts and taxonomy edges deleted, the expected audit revision contents and count, unchanged seeded business rows, and no orphan relationships. Avoid external database inspection within scored request timing. Failure, unexpected response, resource-observer mismatch or forced process cleanup fails the cohort; retain it rather than counting only successes. Existing isolated fault/busy tests remain separate correctness gates, not performance shortcuts.

## Metrics and ownership

One server process group owns the cohort. Workers own their HTTP agents and distinct post state; failure stops new dispatch, settles in-flight attempts and closes agents. Retirement validates exit status and absence of surviving group members. SIGTERM acceptance remains separate from public task cancellation.

Report startup to first valid health response, authentication time, total completed operations, complete lifecycle cycles, per-operation and aggregate p95, elapsed phase time, process CPU per validated operation and per lifecycle, and process peak RSS. The phase includes attempt/outcome journal I/O in the client process; request latency ends before validation and outcome capture. CPU brackets include collector startup/teardown if not synchronized more narrowly; disclose that scope. Do not count incomplete cycles as completed business work. Report read and write metrics separately as well as aggregate values so read dominance cannot hide write costs.

Acquire ten alternating rounds for each configuration, pin binary/app/control/dependencies/dataset/collector identities, verify them at completion, and archive raw evidence independently of products. Compare only identical configurations and completed work. Apply each Node floor independently: time/CPU/RSS/p95 <=2 and throughput >=0.5; publish absolute values, ranges and paired ratios. Source, artifact and installed paths have separate evidence bindings.

## Remaining boundaries

This post lifecycle mix does not cover every blog mutation. Category, tag, page, media and authorization mutation owners need their own explicit contracts before the full W01 row can pass. Request cancellation, storage permission faults, readiness versus first-response separation and historical small-read CPU attribution remain independent requirements.


## Implementation and pilot record

The client, ordinary-product runner, local protocol tests, and replay draft are maintained in [`d14k_mixed_client.mjs`](../../scripts/benchmarks/d14k_mixed_client.mjs), [`bench_vjblog_mixed.py`](../../scripts/benchmarks/bench_vjblog_mixed.py), [`d14k_mixed_client.test.mjs`](../../scripts/benchmarks/d14k_mixed_client.test.mjs), and [`replay_vjblog_mixed_benchmark.py`](../../scripts/benchmarks/replay_vjblog_mixed_benchmark.py). The dated checkpoint reports 19 collector tests and four protocol lanes passing. Its pilot had one round and was too short to establish sustained performance. Replay remained a draft at that checkpoint.
