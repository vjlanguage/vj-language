# Blog HTTP drain equivalence

## Observed boundary and attribution

The ordinary API baseline uses the current qualified VJ ReleaseFast product,
Node.js v24.14.1 and identical closed migrated Blog databases. A finite SQL
trigger keeps an ordinary authenticated post insertion active. Three external
SQLite writer probes prove that its transaction owns the writer lock before
SIGTERM; the client has received no response at that point. This trigger is a
correctness fixture, not a performance workload or runtime selector.

VJ closes admission, finishes the accepted request, returns 201 and persists
the post and revision. The Node application returns 500 and persists neither.
The raw baseline is retained under
`docs/plan/evidence/http-drain-20261019T081859Z/baseline/`.

The VJ coordinator's `begin_drain` transitions Open to Draining and delegates
listener closure while retaining active requests. The Node application's
`shutdown` instead aborts every active request controller before `server.close`.
The resulting request signal interrupts the database lease and rolls back the
transaction. This is an application shutdown-policy mismatch, not a measured
runtime cost or evidence of a VJ compiler defect.

## Compared designs and decision

Abort every request on a normal signal is incompatible with the accepted
drain contract. Moving database close before the listener's close callback
would have the same defect because database close cancels active leases.

Use the existing HTTP server's drain mechanism: stop admission, retain admitted
request ownership until responses settle or clients disconnect, then close the
database. Node's [official HTTP documentation](https://nodejs.org/api/http.html#serverclosecallback)
describes admission and idle connection closure while active requests remain.
Its documented idle-close behavior dates from Node 19; actual acceptance here
uses the pinned Node 24 executable, not the documentation's current release.

## Invariants, lifetimes and failure modes

- SIGINT/SIGTERM with no failure cause starts one idempotent drain; it does not
  abort an admitted request's signal.
- Each request retains its controller and database lease contract. Client
  disconnect still cancels that request, including during drain.
- Database close follows HTTP drain acknowledgement, so a post's transaction,
  revision attempt and final read can complete before handles retire.
- Fatal server failure retains cancellation and nonzero error shutdown. Startup
  without an open listener still closes partially acquired database handles.
- The shutdown promise remains the sole owner. Repeated signals join the same
  transition. No timeout, fallback selector or second database runtime is added.
- A disconnected response may stop HTTP ownership before asynchronous handler
  cleanup finishes; database close must still await native lease completion.

## Implementation and acceptance

Change the existing Node API application owner, keeping fatal-cause cancellation
and removing normal-signal cancellation. Preserve ordinary VJ execution and the
checked package/runtime boundary.

Verify successful pending-write drain with 201, policy headers, exact body and
complete database/file effects. Verify active client reset with and without a
preceding drain, native rollback, listener refusal, exit status and exclusive
database lock acquisition after shutdown. Retain failed baselines. Run startup
shutdown and database ownership regressions. Reacquire current API equivalence
after the application source changes; previous acquisitions become historical.

This application change benefits backend deployment and agent-verifiable
shutdown behavior. It belongs in the Node workload application, not VJ core or
standard library. Complexity is one existing shutdown branch plus bounded
correctness evidence; no performance benefit is asserted.
