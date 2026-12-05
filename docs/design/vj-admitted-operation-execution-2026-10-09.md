# Admitted operation execution

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-05 -->

Checked operation records are owned by `CheckedComponentProgram` as immutable
`ComponentOperationPlan` entries. Baseline native invocation receives the
admitted plan through the native helper ABI. Artifact decoding restores
authenticated records into the same checked-program boundary.

See the [current operation-plan contract](vj-resolved-operation-execution-2026-10-10.md)
for source owners and focused probes. The original telemetry and intervention
acquisitions cited by this design are unavailable; its numerical attribution
is retained only in the historical performance ledger and does not qualify
current performance.
