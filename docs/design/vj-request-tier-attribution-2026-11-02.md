# Request-level tier attribution boundary

Status: provisional implementation; not yet qualified on the candidate.

The ARM64 candidate `8b4e9d19bad222586b45ce5431ffcb111d6b04ef51996373da1f8d55e1f5fab3`
has real JIT work and an observed HTTP abort in a warmed process. The existing
process-wide function counters cannot prove that the aborted request executed
that JIT work: earlier requests called the same function. A separate control
process is not a subtraction baseline for the observed process.

`ComponentJobScheduler::reserve_slot` obtains an execution scope through
`ComponentTaskStore::execution_scope`. That method inherits an active scope,
and `advance_impl` permits nested advances. Consequently, a cancellation scope
is not by itself a proven unique HTTP request identity. In particular, do not
join two request records merely because their scope pointers match. The HTTP
coordinator owns the transport-to-root-job admission relation; scheduler slot
identities include an owner and generation and must not be replaced by a slot
index alone.

The Node.js async-context documentation distinguishes execution context and
causal triggering, while Perfetto models asynchronous work on explicit tracks:
<https://nodejs.org/api/async_hooks.html> and
<https://perfetto.dev/docs/instrumentation/track-events>. These are design
references, not evidence of VJ behavior.

## Required invariants before implementation

* Bind a distinct diagnostic request identity to the committed HTTP root
  submission. Keep transport identity, scheduler identity, and causal parent
  identity separate. An ambiguous or duplicate binding invalidates attribution.
* Charge only completed tier work to the currently executing job's diagnostic
  identity and exact checked function. Native publication is not execution.
  Nested advances must restore the previous identity and never double-charge.
* Define propagation for separately scheduled children and detached work from
  their actual admission relationship; do not infer it from cancellation scope.
  Unresolved ownership remains unknown rather than being assigned to a request.
* Slot recycling, cancellation, request completion, shutdown, and generation
  retirement must not allow an old identity to be reused. Diagnostics must not
  retain managed values, request headers, bodies, or GC roots.
* Bound diagnostic memory and output independently of request volume. Report
  saturation, lost attribution, invalid identities, and write failures; any of
  these makes the affected evidence incomplete. Disabled diagnostics must not
  alter scheduling, native selection, fallback, cancellation, or shutdown.
* Test overlapping requests calling the same function, nested advances,
  asynchronous children, slot reuse, abort and drain, failure and bounded-buffer
  overflow. Then reacquire source and program HTTP cancellation evidence on the
  exact candidate; retain the existing strict single-activation oracle until
  the new independent attribution is verified.

No new Node.js performance comparison is authorized by this observation.
The full candidate correctness gate and request-specific JIT cancellation
remain incomplete.

The provisional ledger captures a request's existing per-function tier counts
in the HTTP abort callback before scheduler cancellation. Work recorded later
does not change that snapshot. A missing entry is not evidence of zero or of
execution, and an incomplete ledger cannot qualify the observation. The
snapshot still requires real HTTP and asynchronous-child validation, including
concurrent requests and slot reuse; the standalone ledger test is not that proof.
