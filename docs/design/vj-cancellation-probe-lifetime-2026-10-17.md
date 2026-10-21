# Cancellation probe lifetime and terminal observation

Status: implemented and scoped qualification passes; the original historical reset observation remains unattributed.

## Evidence and confirmed boundary defect

The fixed producer passed six unchanged source workload rounds and six with four
bounded external CPU processes. These results do not explain or erase the earlier
failure. A controlled observer pause of 200ms after the pending-socket observation
and before reset reproduces the exact missing-abort error. Before reset, MSG_PEEK
sees an already delivered HTTP 500. A sampled server owner is idle in kevent, not
blocked inside cancellation. SQLite's default busy budget is 100ms; prior parked
history is not proof that the request remains pending when reset occurs.

The original failure lacks a client reset timestamp or server completion witness.
Its similar trace shape is indirect evidence only. Do not claim it has been proved
to be the same race. Keep the registered cancellation blocker open until its
observability and required lifecycle evidence support closure.

Evidence cohort: `docs/plan/evidence/http-reset-attribution-20261016T232918Z/`.
The observer-pause case is diagnostic fault injection, not an equivalent benchmark
or accepted cancellation response. Its HTTP 500 counts as zero validated responses.

## Decision and invariants

Add opt-in, owner-thread lifecycle metrics at existing successful HTTP response
completion and abort callback entry. Reuse the existing startup trace owner and
transport IDs. Do not change response, cancellation, scheduler, GC, native work,
shutdown, timeout or busy-budget behavior. No managed values, roots, new owners,
threads or allocations are added to the disabled diagnostic path. Native request
completion means successful transport response publication, not client validation
or proof of network delivery. Existing aborted acknowledgement remains after
cancellation; the new observed event is not an acknowledgement.

Record local wall-clock bounds around actual client reset. On a missing required
acknowledgement, retain all traces and the original failed result. Only an exact
same-request completion timestamp strictly before reset begins can identify an
expired probe. Missing, malformed, equal or later timestamps prove no such order.
The clocks share one host; they provide ordering diagnostics, not duration or
performance acceptance. Wall-clock adjustments remain a qualification limitation.

An expired probe cannot pass the service gate or count as a response. Its four
fixed cancellation nodes may preserve proven admission/parking, but abort/native
cancel nodes remain unknown instead of falsely proving a runtime failure. No
retry-on-failure behavior is added. The unresolved original observation remains
registered and the overall lifecycle condition stays open.

This follows mature category-gated runtime tracing ([Node trace events](https://nodejs.org/api/tracing.html)), while
keeping product lifecycle ownership separate from observation. Reject increasing
the five-second deadline, increasing SQLite's busy budget, sleeping in product
code, suppressing failures or accepting a later passing retry as repair.

## Scope, migration and acceptance

Place metrics in the current HTTP coordinator and witness classification in the
product correctness oracle/report reader. Backend and automation tasks benefit
from distinguishing abandoned work from completed work; agents gain exact request
identity and ordering evidence. The complexity is two disabled diagnostic sites
and a bounded witness scan in the existing test acquisition.

Before acceptance, prove response-completion and abort-entry records on ordinary
source/program/AOT services. Unit-test exact identity, before/equal/after reset,
malformed timestamps and expired-probe unknown nodes. Re-run the observer-pause
negative: it must remain nonpassing, but retain a completion-before-reset witness.
Rebuild the ordinary CLI through the guarded recipe; retain new source, binary,
package and workload identities. Current producer results remain historical after
that change. Full correctness and all performance metrics remain unproven.

## Verified acquisition

The final ordinary producer is SHA-256
`0c56158ea26431bbb56be347ab8e5b118ff10b1ffa0b53c0afb0756826c84780`.
Its installed compiler alias matches. Stable guarded ReleaseFast install/product/
database and ReleaseSafe product/database acquisitions pass. The fresh source,
program and AOT gate validates 237 responses and preserves cancelled-request count
zero. All 240 admitted requests have exactly one completion or abort acknowledgement:
each lane has eight Express responses and 71 Blog responses plus one aborted Blog
request. Abort observation precedes the required acknowledgement. These counts
verify lifecycle instrumentation coverage, not throughput or reliability.

The new observer-pause negative retains a successful HTTP response publication
strictly before reset starts. It remains a failed acquisition with zero validated
cancelled responses; the reporter reads its admitted/parked nodes as passed and
abort/cancel nodes as unknown. It cannot turn into acceptance through a stored
label: exact well-typed raw event identity and timestamp evidence are mandatory.
Equal/later ordering, forged timestamp booleans, malformed admission/job IDs and
wrong-request events do not qualify. Eight service-oracle and nine progress tests
pass, and scoped C++/Python reviews have no remaining blockers.

The prior fixed producer's six ordinary and six CPU-contention source rounds are
historical diagnostic evidence after this rebuild. They do not erase the original
failed acquisition. The original case contains no reset timestamp or response
publication witness, so its exact cause remains unknown. Do not retrospectively
synthesize either record, relax deadlines, infer performance improvement or close
the native-cancellation registry item from this observability change alone.
