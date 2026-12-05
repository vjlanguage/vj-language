# Database diagnostic identity contract

Status: proposed observation boundary; no scheduling or performance improvement claim.

## Problem and scope

The fair-writer mixed workload passes correctness but fails write p95 in 16 ten-round comparisons. The complete native ledger shows large query admission waits, but it cannot identify statement, transaction or connection ownership. Add diagnostic metadata at accepted ownership boundaries, before choosing a scheduling change. Rust and database semantics remain unchanged.

## Identities and ownership

A pool identity is the creating DbOpen job identity within its service epoch. A transaction identity is its accepted DbBegin job identity within the same epoch. A physical lease identity is (pool identity, slot index, lease generation). Generations are already the native retirement authority; observations copy immutable lease fields and never inspect SQLite from the host. Zero pool/transaction identity means unavailable/not applicable and must never be guessed from pointers. Slot zero is valid; generation zero means no lease observed.

Keep identifiers on the existing pool/transaction owners. They are diagnostics only: no authorization, selection, cancellation, queue order or lifetime rule depends on them. Disabled observation avoids timestamp reads and statement registry allocations. Begin and transaction statements share the begin identity. A deferred writable-query probe and final attempt retain the original job identity but may use distinct lease generations; capture both rather than overwriting the probe identity.

SQL identity must be collision-free within the epoch: an owned exact-byte statement registry assigns an ordinal, retains no parameter values, and publishes the original bytes as hexadecimal. A hash alone is not an identity. Bound registry statement count and total bytes, fail closed when enabled observation cannot retain its contract, and disclose limits. Keep registry cost in instrumented diagnostics only.

## Waiting observations

Record writer request and successful lease binding at the owner. Writer authority may be granted before a connection becomes available, so request-to-binding is not pure writer wait. Separate granted authority from connection binding only through an immutable ticket observation under the existing pool mutex; do not add a new admission rule. Any missing boundary remains explicitly unknown. A transaction holding interval ends at native retirement acknowledgement, not guest commit-task settlement.

## Failure and validation

Cover slot/generation reuse, distinct pools, begin/commit/rollback identity continuity, failed begin, deferred writable query generations, cancellation, pool close and cleanup. No borrowed statement, lease pointer or mutable worker connection state crosses a result boundary. Full ledgers require unique identities, server PID/epoch binding, complete terminal counts and zero dropped records. Window summaries retain their incomplete-per-job scope.

Backend benefit is trustworthy concurrent-write diagnosis. Agent benefit is reproducible cost ownership. Placement is opt-in internal runtime observation, not a public language or standard-library feature. Validation is component ownership/ledger tests followed by a fresh instrumented ordinary-product acquisition with unchanged equivalent workload. Previous uninstrumented scores remain tied to their exact binary.


## Pool observation component checkpoint

[ASan/UBSan component evidence](../plan/evidence/cpp-database-observation-component-20261008T081111Z/README.md) (unavailable) passes slot/generation reuse and grant-versus-binding observations, with unchanged input hashes. Read-only C++ review reports no actionable issue. The service does not yet emit these fields, and SQL identity/transaction retirement observation remain unimplemented. Architecture review of the full contract remains pending. The production binary and its scored results are unchanged.


## Architecture review decisions

The review accepts scoped immutable origins but requires publication only after external task creation and work retention succeed. Store both origin epoch and accepted job on database/transaction owners: a database can be observed by another service, so the current row epoch cannot substitute its creating epoch. An owner created with observation disabled retains an explicitly unavailable zero origin.

Retirement must retain its stable origin through cleanup acknowledgement, including cancelled begin before capability publication. Guest task settlement is not the retirement endpoint. SQL identity staging must be bounded and rollback-safe before task admission; commit its ordinal only on successful acceptance, reject observation failure before native dispatch, and update ledger/consumer completeness and schema for dictionary/retirement events. The exact-byte registry limits will be 4,096 distinct statements and 8 MiB aggregate SQL bytes, with checked accounting. Diagnostic files retain the existing owner-only 0600 creation policy; parameter values remain excluded.

Writer request, grant observed by the owner, connection binding and native-retirement acknowledgement are separate endpoints. Grant observation is not the exact in-mutex transition instant. The first origin-key integration adds identitySchema 1 fields to existing full/window job records; it does not yet emit a SQL dictionary or retirement events and cannot qualify complete transaction cost attribution.


## SQLite observation comparison

[SQLite trace_v2](https://www.sqlite.org/c3ref/trace_v2.html) attaches a callback to a native connection, and each connection has at most one such callback. This is useful for native statement observations, but its connection callback alone does not identify VJ task acceptance, writer authority or cleanup ownership. Keep those identities at their authoritative service/retirement boundaries; do not replace pool/job ownership with a SQLite statement pointer. Native SQLite tracing can supplement a later diagnostic if it answers a remaining execution question. This is a design comparison, not an implemented hook or measured improvement.

## Origin identity service integration checkpoint

The service now stages accepted Begin origin on retirement ownership, constructs immutable database/transaction origins from accepted jobs, and publishes row origins only when capability settlement succeeds. Transaction statements copy the owner's origin. Dispatch captures detached lease slot/generation; deferred writable-query classification preserves its first lease identity separately from the final attempt. Full and window records serialize these additive identity fields. No SQL dictionary or native retirement event is implemented at this checkpoint.

Initial C++ review identified missing successful-open row attribution and premature failed-Begin attribution. Both were corrected, and re-review reports no new issue. Failed/abandoned Begin attempts remain identifiable through their accepted job and retirement candidate; they are not labeled as published transaction capabilities. Component qualification is recorded separately below.


[Final component evidence](../plan/evidence/cpp-database-owner-identity-final-20261008T081719Z/README.md) (unavailable) passes ASan/UBSan service/window tests and JSON origin/probe checks. It covers 156 tasks, 17 published pool origins, 23 published transaction origins and two writable-query classification probes. SQL registry and native-retirement event integration remain pending. No production or performance gate is transferred to the changed source.


## Atomic statement registry component checkpoint

The exact-byte registry now stages a single execution-owner reservation before task acceptance, rolls back failed admission without publishing an ordinal, and commits without allocation after external-task creation and work retention succeed. It bounds 4,096 distinct statements and 8 MiB of SQL bytes. Capacity/allocation failures reject before native dispatch and invalidate observer completeness. Registry activity cannot outlive its owner.

Full schema 3 and window schema 4 emit SQL hex dictionaries and registry completion receipts; each SQL job/exemplar carries statement ordinal and parameter count. Parameter values remain excluded. Older diagnostic consumers require explicit schema updates; old acquisitions retain their original schema and evidence.

[Final component evidence](../plan/evidence/cpp-database-sql-identity-final-20261008T082147Z/README.md) (unavailable) passes ASan/UBSan registry/service/window tests, C++ review and complete dictionary/reference validation. The first validation attempt wrongly required an epoch inside window exemplars; the corrected checker uses the containing window epoch and retains the failed attempt. Native-retirement events, writer timestamps and a fresh product acquisition remain pending.


## Writer and retirement observation semantics

Accepted retirement owners retain origin key, pool origin and source operation. Observe writer request, the owner's first granted-state observation and first physical lease binding separately. Begin, transaction statements and cleanup share the accepted origin; cancelled/unpublished Begin is an accepted attempt, not a published transaction. Native retirement observation occurs after a generation-specific receipt is ready. A queued owner with no lease records that absence explicitly.

Schema 5 (full) and schema 6 (windows) add owner_retirement_observed and owner_retirement_complete. Their completeness is observation accounting, not cleanup success: receipt readiness acknowledges lease retirement but does not carry a per-generation rollback outcome, so cleanupOutcome is explicitly unobserved. Independent cleanup outcome correctness remains an acceptance requirement. Missing or duplicate owner acknowledgements invalidate service observation completeness.

Retirement events release writer authority before output. Opt-in stream I/O and flushing are diagnostic overhead and must not be interpreted as uninstrumented performance. Multiple timelines may share one append file through distinct streams. A process-wide output mutex spans opening header+flush, individual retirement event+flush, and the entire final dictionary/job/window batch through close. This fixes interleaving at the journal owner rather than adding malformed-line recovery. Raw acquisition containing eight malformed rows is retained as unqualified evidence.


[Final retirement component evidence](../plan/evidence/cpp-database-retirement-final-20261008T082859Z/README.md) (unavailable) passes ASan/UBSan service checks with full/window/disabled observation and read-only C++ review. Full and window ledgers each retain 47 unique acknowledgements (45 bound, two unbound) with exact counts and valid phase ordering. This qualifies observation structure only; fresh ordinary-product build/gates and instrumented workload acquisition remain required.

## Optional native failure phase extension

Full job rows and window maximum-job exemplars now expose `nativeErrorPhaseSchema: 1` and `workerErrorPhase`. Values are 0 unknown/no error, 1 prepare, 2 bind, 3 step, 4 statement release/reset, and 5 transaction control. Existing row schemas and identities remain unchanged; this is an additive independently versioned observation. A successful native completion has phase zero. Unknown validation, allocation, setup and cleanup failures must not be inferred as step failures. The field describes the failing API boundary, not lock-holder identity or elapsed phase duration.

Evidence: [corrected component gates](../plan/evidence/cpp-native-error-phase-components-20261008T092432Z/corrected/result.json) (unavailable), [full/window serialization](../plan/evidence/cpp-native-error-phase-components-20261008T092432Z/corrected/serialization-result.json) (unavailable), [mixed native step failure](../plan/evidence/cpp-native-error-phase-diagnostic-20261008T092703Z/native-phase-check.json) (unavailable).

## Optional native attempt accounting extension

Full job rows and window exemplars expose `workerAttemptsSchema: 1`, `nativeAttemptCount`, `nativeActiveWallNs`, `nativeActiveCpuNs`, and `parkedNs`. Existing worker timestamps and CPU describe the final accepted attempt. Active totals sum individually timed worker invocations, including writable-query classification; classification must not be added again to those totals. Parked duration accumulates host waiting between an eligible BUSY return and resubmission or terminal discard. Neither cumulative active wall nor parked time describes exclusive HTTP critical-path cost. Thread CPU clocks start and end on the same worker invocation, even if a later retry uses another thread.

The synthetic resumed-row fixture independently checks final-attempt phase intervals separately from cumulative totals. Actual service fixture observations retain 163 full rows and 217 window exemplars, including real BUSY resumption. They intentionally contain exactly one premature DbOpen Task settlement: its rejected native publication reports an incomplete service ledger. Validators must authenticate that known fixture failure and reject additional failures; they must not relabel the ledger complete. Ownership acknowledgement counts, SQL dictionary ordinals and decoded byte totals are reconciled independently.

Evidence: [component observations](../plan/evidence/cpp-cooperative-query-observation-v3-20261008T105900Z/result.json) (unavailable), [stronger retained-byte validation](../plan/evidence/cpp-cooperative-query-observation-v3-20261008T105900Z/auxiliary-recheck-result.json) (unavailable). This extension qualifies diagnostic structure, not product performance.
