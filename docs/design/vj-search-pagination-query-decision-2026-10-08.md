# Search pagination query ownership and snapshot design

Status: measured problem and design proposal; implementation pending.

## Evidence and scope

The D14K concurrency-1 full workload passed all performance floors but aggregate p95 remained approximately 1.44 times Node. Its largest route gap is out-of-range search pagination. The unchanged VJ path first runs a wide joined window-count query at the requested offset, then counts separately when no rows return, clamps the page, and runs the joined query again. Node counts before selecting its page.

The unscored ordinary-route acquisition `../plan/evidence/cpp-search-pagination-sql-diagnosis-20261008T052845Z/` validates 200 responses per runtime. VJ step CPU was 6.096098 seconds versus approximately 6.162834 seconds of VJ process CPU and 3.735256 seconds of Node process CPU. Query/lifetime and process brackets differ; Node per-statement CPU is unknown. The evidence supports a query-work cause for this route, not a universal engine bottleneck.

## Contract

Search trimming, validation, public visibility, case/LIKE behavior, page-size limits, safe numeric parsing, clamping, ordering ties, payload types/fields and required headers remain unchanged. Count, chosen page and returned items must describe one database snapshot under concurrent writers. Required relation/schema failures propagate; no empty-success fallback hides missing tables. Resource ownership ends only after the statement completes and its result is transferred.

SQLite's [isolation rules](https://www.sqlite.org/isolation.html) and [query planning guidance](https://www.sqlite.org/eqp.html) are the primary references. A single statement avoids a gap between separate count and page requests. [CTE materialization](https://www.sqlite.org/lang_with.html) can keep reusable match identifiers narrow, but is an optimization fence with temporary-storage costs and requires plan/real-workload validation.

## Compared designs

1. Count first, then fetch: avoids the out-of-range retry and wide window count, but unprotected statements may observe different snapshots. It is insufficient for the selected concurrent consistency contract.
2. Count and fetch in a reserved read transaction: provides consistency, but requires explicit read-transaction mode, connection reservation and failure/rollback handling, with additional scheduling and lock lifetime. Existing write-oriented transaction APIs must not be assumed to provide the right read behavior.
3. One SQL statement: materialize matching IDs/order keys once; derive count and clamped pagination; select only the page IDs; join payload tables only for selected IDs. A stats row with an outer join represents an empty match set without losing total/page metadata. This is the implementation candidate, pending query-plan and correctness comparison.

## Invariants and failure modes

No request-specific cached result, benchmark-only selector or literal-data shortcut is allowed. Bind query patterns and pagination normally. Matching records and page selection share the statement snapshot. Materialize narrow keys, not every summary field. Preserve deterministic final order. Empty-result sentinel rows never become fake items. Integer pagination must avoid arithmetic overflow and preserve existing input normalization. Missing required tables must still fail at query admission/execution.

The Node control must adopt the same consistency contract before new comparisons. SQL algorithms may differ only after their semantic and actual-workload consequences are disclosed and qualified. A changed application/control generation invalidates transfer of prior benchmark conclusions.

## Placement and acceptance

This is an application data-access change, not a new language/core/standard-library feature. It benefits backend correctness and removes repeated work while keeping the agent-visible ownership boundary to one statement. No Rust change is needed. Complexity cost is a more explicit SQL/result shape, justified only by verified semantics and whole-workload results.

Before claiming improvement: prove empty/nonempty/default/oversized/invalid pagination and ordering contracts; validate concurrent insert/delete consistency and schema failures; inspect plans and exact statement work; run source/artifact/installed read and write gates, then equivalent multi-round workloads with new byte identities. Do not use SQL-only timings as whole-product performance evidence.


## Candidate contract checkpoint

The single-statement candidate is retained in `../plan/evidence/cpp-search-snapshot-query-contract-20261008T053041Z/candidate.sql`. It matches three D14K search response oracles, preserves an in-flight snapshot across separate-connection WAL insert/delete commits, and rejects six required-table failures including zero-match cases. This qualifies the SQL candidate only under the recorded Python SQLite version.

Implementation must exclude the empty-result null-ID sentinel, retain input normalization and payload ordering/types, and use the recorded stats page rather than retry the requested offset. The Node control must implement the same single-snapshot contract. Product-level concurrent writers, actual bundled SQLite plans, full correctness gates and equivalent performance remain pending.


## Application implementation checkpoint

VJ and Node now execute the selected single-statement query and exclude the empty sentinel. Product validation found that Node REAL parameter binding changes SQLite division semantics; both parameter CTEs now explicitly CAST requested page and size AS INTEGER. A non-divisible count regression is retained. The failed pre-cast generation remains archived.

`../plan/evidence/cpp-search-snapshot-product-gates-v2-20261008T053424Z/` passes 1,116 response cases and 32 transaction/fault cases. Node public-route tests pass 7/7; code review found no actionable discrepancy. Performance, HTTP concurrent snapshot behavior and installed application validation remain pending. The engine binary is unchanged; this is a new application/control generation requiring fresh benchmark identities.


## Full-workload measurement checkpoint

The new application/control generation passes ten-round D14K source-read concurrency-1 performance floors in both same-generation VJ replicas: 200/200 checks. Aggregate p95 is now approximately 1.02–1.06 times Node in the paired replica/control samples. The out-of-range search route is approximately 10.7–10.8 ms in VJ versus 10.2 ms in Node. Historical values are separate acquisitions and do not prove an exact causal gain.

See `../plan/evidence/cpp-search-snapshot-d14k-c1-score-20261008T053613Z/`. New-generation higher concurrency, concurrent HTTP writers and installed performance remain pending.
