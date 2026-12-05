# Checked continuation compilation (2026-10-02)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Dated implementation and performance record. Its cited
> acquisition directory is unavailable in this checkout. Measurements and
> implementation snapshots are not current-source qualification.

The October record described a partial native continuation implementation for
checked asynchronous execution. It explicitly distinguished that implementation
from complete native async execution and general AOT acceptance. Its historical
measurements include rejected variants as well as the selected candidate; none
is promoted here to a current performance result.

## Current owner

Current asynchronous tier eligibility and continuation observations are owned
by [`component_execution_tiers.hpp`](../../engine/cpp/include/vj/component_execution_tiers.hpp).
The scheduler and frame owners define execution, suspension, and settlement.
Current routing remains the [architecture map](vj-current-architecture-2026-11-09.md).

The October record reported a generic trace continuation threshold of 32. The
current trace tier defines `trace_async_continuation_threshold` as 32; this
source constant does not establish that the October measured strategy or
workload remains active.

## Historical evidence boundary

The detailed October report cited
`docs/plan/evidence/cpp-checked-continuation-compilation-2026-10-02/`, including
source snapshots, build logs, raw runs, and paired results. That acquisition
directory is absent from this checkout. Keep its reported results as historical
claims only; do not use them as current CPU shares, end-to-end acceptance, or
complete AOT proof.
