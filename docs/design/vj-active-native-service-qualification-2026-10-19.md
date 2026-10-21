# Active native service cancellation and shutdown qualification

Status: acceptance design before test implementation, 2026-10-19. Production
service code and ordinary product binaries remain unchanged. The acquisition is
`docs/plan/evidence/active-host-close-20261019T052432Z`.

## Boundary and invariants

The existing canonical native-operation inbox, Task store, cancellation scopes,
root leases and service worker pools remain the owners. This work adds maintained
acceptance controls, not a runtime selector, backend replacement or interrupt
mechanism. Backend and automation programs need shutdown that conserves native
resources and cannot mistake a cancellation notification for physical retirement.
Explicit test barriers let agents distinguish these states without timing guesses.
The complexity belongs in host-owner integration tests, not the language core.

[Go cancellation](https://pkg.go.dev/context#CancelFunc) requests abandonment
without joining work. [Tokio's blocking-task contract](https://docs.rs/tokio/latest/tokio/task/struct.JoinHandle.html#method.abort)
allows already-started native work to continue, while join completion observes
destructor completion. VJ's current services likewise wait for synchronous native
calls, release detached input, publish terminal tickets and join workers before
close returns. Cancellation of entered filesystem writes does not roll them back.

The existing quiescent-close tests cannot establish active close. A sleep or a
close-intent flag also cannot prove that the owner has entered close. Instead,
observe a real outstanding native call and stop the owner inside the canonical
service close's `std::thread::join` before releasing the native work. Do not force
thread exit, synthesize a completion, replace hashing, skip native instructions,
or invoke managed code from debugger callbacks.

## Controls

1. Filesystem active cancellation uses a real FIFO and a nonblocking reader.
   After the first byte arrives, an unread-byte query must prove that the full
   4 MiB input has not been delivered. The owner cancels the execution scope and
   drains; its Task must remain pending. A helper then drains and validates every
   byte until EOF, proving writer descriptor release. Only then does the owner
   drain the completion. The cancelled Task settles, independent queued work
   succeeds, capacity is reusable and caller input mutation cannot change bytes.
2. Filesystem active close holds the FIFO reader helper behind an atomic barrier.
   The debugger stops the owner in the service close's join, with the native
   worker still inside write. A test-only atomic release function unblocks the
   reader. Close must join workers and drain cancellations; both the entered Task
   and independent queued Task cancel, the queued file must be absent, and EOF
   and exact bytes must establish descriptor retirement.
3. Bcrypt active cancellation stops the real native `BF_crypt` call after the
   fixture's two hash-generation invocations. A test-only atomic signal lets
   only the execution-owner thread run. It cancels and drains, proves the native
   Task remains pending, and stops at a test marker. Resume all threads through
   the real hash. The cancelled Task retires and independent queued work succeeds.
4. Bcrypt active close uses the same native barrier, then stops the owner at the
   canonical close join. Native work must still be on the worker stack. Resume
   the real computation. Close must cancel the queued Task without invoking its
   hash, join the worker, drain both Tasks and reject later admission.

The bcrypt library performs its actual hash and an internal self-test for each
valid invocation. Count six `BF_crypt` entries for active-cancel (fixture, entered
request, independent request), and four for active-close (fixture and entered
request only). Authenticate the native implementation, resolved breakpoint,
inferior status and exact binary. The debugger may execute only named test
atomic signal functions; they are not compiled into the ordinary product.

## Lifetimes, concurrency and failures

The execution owner alone handles managed Task/root operations. Native workers
own copied strings/bytes. The FIFO reader helper touches only its descriptor,
bytes and atomics. Keep the reader open until the writer is done, so validation
does not introduce SIGPIPE. Join the helper before fixture destruction. Assert
ordinary syscall errors, malformed debugger states and watchdog expiry; never
turn these into passing skips. Watchdogs bound the fixture, not runtime latency.
POSIX FIFO evidence is platform-scoped, not cross-platform release acceptance.

Debugger expression calls must not require mutexes, allocation or managed entry.
Capture all thread stacks at the barrier. Prove the owner really entered the
expected marker/join and that the native worker remains in the expected call.
If thread-specific resume cannot preserve that state, the acquisition is invalid;
redesign the observer rather than infer that native work was still running.

## Migration and acceptance

Capture the existing source, tests, producer hashes and sealed parent references
before editing. Add the controls to the maintained host-services fixture and
reuse its existing guarded Fast/Safe build graph and shared roots. Default tests
include ordinary FIFO cancellation; debugger-only active-close modes are explicit
integration diagnostics. Run all existing fixture groups in both configurations.
Retain failures and observer repairs. Changes are test-only: verify every prior
production input and ordinary product remains byte-identical, except the named
fixture source. Reuse ordinary qualification only within that proven scope.

Record each control independently. These controls can qualify the corresponding
host-owner lifecycle boundary, but do not close full G5, cross-tier GC/fallback,
the package/transition audit, or any performance metric. No Node comparison runs.
