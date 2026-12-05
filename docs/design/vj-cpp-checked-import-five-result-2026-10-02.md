# Checked Import Failure Boundary: Five-Strategy Result

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

This October 2026 report covered a checked-import failure-boundary correction
and five historical C++ strategy comparisons. The raw per-policy result files
and stage manifests are unavailable in this checkout, so detailed rows and
identity claims cannot be independently replayed here.

The scoreboard retains the scoped outcome: no performance gain was attributed
to the correctness repair; typed-slot passed the reported six public-read
gates, native CPU was unstable near its gate, tiered/AOT CPU failed, and trace
failed throughput, p95 and CPU. The run did not establish full application or
language acceptance. See the
[checked-import checkpoint](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md#2026-10-02-checked-import-five-strategy-acceptance).

These five strategy results are historical evidence, not current production
selection or qualification. The current release-content contract selects only
`component-runtime`.
