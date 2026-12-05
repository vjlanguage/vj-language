# Database task diagnostic observations

<!-- VJ-DOC-SCOPE: current implementation map; reviewed 2026-12-06 -->

`DatabaseTaskTimeline` is an opt-in diagnostic owner enabled by
`VJ_CPP_DATABASE_TASK_TIMELINE_FILE`; mode is `full` or `windows`. The job row
borrows task, pool, transaction, lease, statement, worker-attempt and error
phase identities from their lifecycle owners. Workers return detached numeric
observations; this timeline does not own scheduling or database semantics.

Full records use schema 5 and window records schema 6. They include bounded
SQL dictionaries (4,096 distinct statements, 8 MiB total SQL bytes), statement
IDs and parameter counts, attempt totals, parked duration, error phase, and
owner-retirement timing. SQL is emitted as hex; parameter values are omitted.
Window records summarize jobs and retain maximum-job exemplars, not complete
per-job ledgers. Retirement records explicitly report `cleanupOutcome` as
unobserved. A complete timeline requires complete service, registry, and
retirement receipts; observation completeness does not prove cleanup success.

Owners and serialization:

- `engine/cpp/include/vj/database_task_timeline.hpp`
- `engine/cpp/include/vj/database_task_service.hpp`
- `engine/cpp/include/vj/database_statement_registry.hpp`
- `engine/cpp/tests/database_task_timeline_test.cpp`
- `engine/cpp/tests/database_task_timeline_test.py`

The tests exercise schema records, statement registry receipts, retirement
counts, window exemplars, resumed attempts and incomplete ledgers. The
October mixed-write performance and component-acquisition files cited in the
former proposal are unavailable here; no product performance conclusion is
made by this implementation map.
