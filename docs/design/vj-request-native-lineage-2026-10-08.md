# Request-to-native creation lineage

Status: implemented in C++; reviewed sanitizer and ordinary-product correctness gates pass. A complete instrumented mixed-source acquisition validates creation lineage. No database admission policy or scored performance acceptance is established.

## Owning boundary and purpose

Native-cost evidence has complete SQL, lease and transaction identities but no authoritative HTTP request origin. Aggregate admission percentiles cannot establish which waits lie inside a slow response. Attach an immutable numeric observation key to tasks at creation, inherit it across scheduler-created descendants, and snapshot it into native job rows. Record HTTP admission and response handoff on the same monotonic clock. Retain unknown origins explicitly.

[Go runtime trace tasks](https://go.dev/src/runtime/trace/annotation.go) associate work across execution units through a context. [OpenTelemetry context](https://opentelemetry.io/docs/specs/otel/context/) separates execution-scoped propagation from mutable global state. VJ borrows immutable creation context and scoped restoration; it does not add a telemetry dependency, distributed tracing API or scheduling policy.

## Contract and invariants

- A key is `(HTTP dispatcher epoch, transport request ID)`, both nonzero. Zero means no observed request; it is never inferred from timing or SQL text.
- An observed host callable receives its key before enqueue publication. Intrinsic async/spawn children copy their parent's key; native external tasks copy the key of the active owner turn. Fresh submitted/root tasks default to unknown.
- The scheduler restores the previous active key on every normal, exceptional or suspended exit. Slot reuse constructs a fresh task with no stale identity. Keys contain no heap reference, cancellation authority or ownership pin.
- Awaiting an existing/shared task does not reparent it. Detached descendants may outlive a response. Creation lineage alone is not a complete dependency graph or an exclusive critical path; interval analysis must disclose these limits.
- HTTP observation is optional and writes a separate diagnostic ledger. Disabled operation performs no observation clock reads or output. Ordinary responses, failure sanitization, cancellation and native ownership are unchanged.
- Observation records HTTP acceptance after valid handler admission, response handoff after successful transport enqueue, and aborted terminal retirement separately. Handoff is not client receipt or socket-drain completion. Failed sends retain the request and its observation until retry or abort.
- Full database rows and window exemplars add a versioned optional origin extension. Unknown origin is a pair of zeros. Existing service, SQL and native ownership keys remain authoritative for their domains.

## Implementation and acceptance

Use a shared internal callable-admission implementation for ordinary and observed host dispatch. Do not add a separate executor or benchmark route. Keep the public C ABI unchanged. Validate distinct origins, inherited native children, unrelated/shared tasks, slot reuse, synchronous Task<Response> wrappers, rejected responses, abort and successful send retry. Rebuild affected sanitizer targets before ordinary product gates. An instrumented fixed mixed cohort must reconcile HTTP records with every nonzero database origin and validate response/persistence correctness. Product performance remains unknown until a fresh uninstrumented generation satisfies the fixed four-lane calibration and ten-round thresholds.

## Product disposition

This improves diagnosis and repair of backend request contention without adding VJ language features. It belongs in internal scheduler/host diagnostics; it exposes no public standard-library API. Complexity is bounded numeric task context plus an optional request ledger. Request-critical dependency edges and admission-reason intervals remain separate work unless required by observed ambiguity.

## Implemented evidence (2026-10-08)

[The rebuilt component acquisition](../plan/evidence/cpp-request-lineage-components-v2-20261008T122154Z/result.json) (unavailable) passes 12 sanitizer gates. Observed plain, synchronous Task<Response> wrapper and rejection fixtures reconcile their HTTP ledgers, including failed sends, abort, GC retirement and replacement request identity. The enabled HTTP ledger requires a new file on first process use; additional dispatchers in that process may share only its original path/device/inode. A new process rejects an existing ledger without changing its bytes, preventing appended origin collisions. Descriptor ownership is guarded through successful FILE transfer.

[Fresh ordinary product](../plan/evidence/cpp-request-lineage-product-20261008T122257Z/acquisition-state.json) (unavailable), binary `23c293f9ee6007668750d9536edf60bf1bd5457b3bb355329693a47aee336f23`, passes 121 semantic commands, 1,116 literal response checks and 32 write/fault cases. Source inputs are authenticated and copied independently from the generated product. These are correctness gates, not new performance scores.

[The mixed-source lineage acquisition](../plan/evidence/cpp-request-lineage-diagnostic-20261008T122546Z/lineage-check.json) (unavailable) validates 14,000 workload responses and persistence replay. There are 14,002 HTTP dispatch windows (including readiness/authentication), 61,204 request-associated database jobs and four unknown-origin startup/close jobs. No request-associated job retires after its observed response handoff. Both optional ledgers are enabled together, and fresh read/write input authority is authenticated before acquisition.

[Request cost analysis](../plan/evidence/cpp-request-lineage-diagnostic-20261008T122546Z/request-cost-summary.json) (unavailable) selects the unchanged 2,800 admin mutations for analysis only: 400 POST, 2,000 PATCH and 400 DELETE. Server dispatch-to-handoff p95 is 106.265 ms. The 141 requests at or above that boundary have median 16 native jobs, 94.396 ms single-attempt admission intervals and 0.931 ms native CPU. Their associated database-job intervals do not overlap and cover a median 99.415% of each request window. This is observed creation-associated coverage, not an exclusive dependency graph or Node latency differential; admission is restricted to single-attempt unclassified jobs.

[Ownership-context analysis](../plan/evidence/cpp-request-lineage-diagnostic-20261008T122546Z/wait-context-summary.json) (unavailable) further locates the tail: standalone-read admission median 90.167 ms, BEGIN admission 0.088 ms and pinned-transaction admission 0.005 ms. These separate medians are not additive. A concrete 208.314 ms PATCH has four pre-transaction lookup waits of 29.314, 28.082, 40.405 and 23.902 ms, then a post-transaction editor lookup wait of 36.955 ms. All 16 jobs in that request are single-attempt; native CPU totals 1.323459 ms. This supports investigating repeated standalone reacquisition around a transaction rather than changing writer fairness or native execution language.

The execution-policy candidate must use authoritative scheduler continuation ownership, never these opt-in observation keys. A bounded continuation handoff may preserve locality between dependent operations, but its fairness, shared-task and lease-lifetime contract is not yet implemented or measured. [Go runnext](https://go.dev/src/runtime/proc.go) inherits the current scheduling time slice and requires preemption against starvation; [Tokio scheduling](https://docs.rs/tokio/latest/tokio/runtime/index.html) bounds repeated LIFO use and preserves cooperative budgets. These mechanisms motivate comparing bounded locality with FIFO fairness; they do not prove SQLite lease handoff is suitable for VJ.
