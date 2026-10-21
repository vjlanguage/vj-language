# Current ReleaseSafe database and service qualification (2026-10-20)

The current guarded ReleaseSafe build ran the maintained component database
suite successfully. The suite covered the `wal-full-local` storage profile,
active query cancellation, active transaction-write cancellation, active
database shutdown, rollback, and connection recovery.

The same rebuilt binary then ran the ordinary VJ service correctness workload
for Express-shaped HTTP and VJ Blog across source, checked-program, and AOT
lanes. Each lane validated 8 Express responses and 94 Blog responses, with
diagnostic tier tracing and coordinated promotion enabled. Inputs and emitted
artifacts remained stable.

This closes the previous scoped ReleaseSafe WAL-profile failure and provides
current VJ-only service evidence. Node.js comparisons remain intentionally
unrun until the complete replacement correctness gate passes; performance
values and ratios therefore remain unknown.

Evidence cohorts:

- `telemetry-sustained-20261020-database-profile-v2`
- `telemetry-sustained-20261020-service-correctness-v2`

Both cohorts were sealed and verified before source release to the external
evidence archive.
