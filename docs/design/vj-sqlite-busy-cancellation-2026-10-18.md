# SQLite lock-wait cancellation in the shared worker contract

Date: 2026-10-18. Status: invariants before implementation; baseline experiment pending.

## Evidence and boundary

The historical reset acquisition still lacks reset/completion ordering. No current
repair can manufacture that missing witness or uniquely attribute its cause.
Keep the original observation open. Current SQLite cancellation installs only a
progress handler. Native busy-timeout sleeps are outside VM instruction progress;
a configured long busy budget may delay physical cancellation and shutdown join.
Establish that failure with actual contended SQL, not a fabricated operation or
timer-only assertion.

SQLite's official [busy handler](https://www.sqlite.org/c3ref/busy_handler.html)
owns lock-retry decisions and must not re-enter, mutate or close its connection.
[Busy timeout](https://www.sqlite.org/c3ref/busy_timeout.html) replaces that handler
and accumulates sleeping before returning BUSY. The documented
[interrupt](https://www.sqlite.org/c3ref/interrupt.html) API is cooperative and
requires connection lifetime to span cross-thread calls. It does not provide a
portable guarantee that native busy sleeps wake immediately.

## Alternatives and selected design

Reducing the configured timeout changes ordinary contention semantics. Racing a
raw sqlite handle from the scheduler adds lifetime/lease coordination without a
documented bounded busy-sleep guarantee. Retain the detached atomic token and
install a token-aware SQLite busy callback only during the existing lease-exclusive
CancellationScope. Outside the scope retain native sqlite3_busy_timeout behavior.
The callback accumulates bounded sleeps up to the configured budget, checks the
token before/after each sleep, and returns BUSY on cancellation. Existing Task
cancellation, terminal publication and transaction cleanup remain authoritative.
No new worker, runtime, selector, cancellation queue or host API.

## Invariants, lifetime, concurrency and failure

- Only the lease-exclusive worker installs/restores callbacks while holding the
  connection mutex. Callback context is the stable shared Impl; token storage is
  pinned by the existing request/CancellationScope lifetime. No raw connection
  escapes to scheduler or another thread. The callback reads only the atomic and
  its own retry counters; it allocates nothing and does not acquire the mutex.
- One connection has one busy policy. Yield-mode temporary zero timeout and its
  restoration must preserve token-aware behavior; sqlite3_busy_timeout otherwise
  silently removes the custom callback. Centralize policy installation rather
  than retain independent replacement/restoration paths.
- Keep configured busy_timeout_milliseconds unchanged. Zero means no retries.
  With no cancellation, accumulate at least the configured sleeping budget before
  BUSY, unless SQLite itself declines to invoke the handler for deadlock avoidance.
  Retry pacing may differ from SQLite's default; performance cost is unknown.
- Each retry sleeps at most10ms before another token observation. This is a
  cooperative polling interval, not a real-time cancellation latency guarantee.
  Use overflow-safe accumulated sleep arithmetic even for INT_MAX budgets.
- Clear both busy and progress callback token references before worker lease
  retirement/reuse. Restore the configured native busy handler before cleanup
  rollback, checkpoint or close. Cancellation must not poison a subsequent query.
- A cancelled Task remains cancelled even if native work reports BUSY or completes
  concurrently. Retain existing writer reclassification, rollback, queue drain and
  exactly-once terminal publication. Registration on a valid SQLite connection is
  an invariant; fail closed on unexpected API rejection.

## Baseline and acceptance

The retained initial baseline uses SQLite's public extension trace API to observe
entry into an ordinary INSERT while an independent connection retains a write lock.
Its statement-entry barrier orders cancellation before retry, without replacing the
busy handler. With a30s policy it fails physical retirement within the existing8s
liveness watchdog. Retain exact source, executable, command and failure.

Strengthen final tests after that baseline: trace marks only the target statement;
a test-only [public VFS wrapper](https://sqlite.org/vfs.html) pauses its first native
sleep and delegates that sleep and all locking/file methods to the original VFS.
Cancellation now occurs after the busy callback's pre-sleep check, inside actual
lock retry. No product hook, selector, lock replacement or private SQLite API is
added. Restore the original default VFS and unregister the wrapper only after all
fixture connections/workers close. This upgraded test must also pass both scope
cancellation and shutdown; it is distinct from the weaker retained baseline.
The watchdog and37ms uncancelled budget lower bound are correctness checks, not
performance scores or a universal cancellation-latency guarantee.

For cancellation, require cancelled Task, physical worker/writer retirement before
lock release, no persisted cancelled row, valid subsequent write/read and clean
close. For shutdown, require bounded ordinary close while the external lock remains
held, no pending work/lease/writer, cancelled Task, idempotent close and reopening
with unchanged committed contents. Add finite uncancelled contention coverage to
verify budget expiry and recovery; preserve configured timeout and yield policy.

Run guarded Fast/Safe prelude/product/database/GC/scheduler/profile and fresh import,
initializer, authority, promotion, ordinary services, diagnostic services and
computation cancellation on the final producer. Require scoped C++ review and
authenticated inputs. Preserve failures/products. No Node comparison before the
complete replacement correctness gate. G8/R4/I4/C12/P6 remain fixed; a current busy
wait repair does not close the historical reset observation.

Placement is the common SQLite connection/worker cancellation contract. Backend
and automation users gain stoppable long lock waits and shutdown; agent repair
uses one token and one scoped policy installer. Complexity is one callback and
sleep counter; startup, throughput, latency, CPU and memory improvement is unknown.
