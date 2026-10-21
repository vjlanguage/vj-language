# Native service cancellation and input retirement

Status: proposed before implementation, 2026-10-19. The current acquisition is
`docs/plan/evidence/host-retirement-20261019T050036Z`. This document does not
close the complete replacement correctness gate or authorize Node comparisons.

## Boundary and decision

Filesystem and bcrypt remain services over `ComponentNativeOperations`, the
canonical Task store, execution cancellation scopes and construction roots.
Native workers own detached inputs and tickets; only the execution owner drains
completions into managed values. No additional runtime, selector or adapter is
introduced. Backend services benefit from avoiding obsolete password work and
from explicit shutdown ownership. The change belongs in the existing native
host service, not language syntax or a platform package. Complexity cost is one
pre-entry cancellation check and explicit input lifetime, with maintained tests.

[Go's CancelFunc](https://pkg.go.dev/context#CancelFunc) requests cancellation
without waiting for work to stop. [Tokio's blocking-task contract](https://docs.rs/tokio/latest/tokio/task/struct.JoinHandle.html#method.abort)
distinguishes work that has started from work that can still be prevented from
starting. VJ uses the same distinction while retaining its existing owned
worker pool and ticket publication model. Forced thread termination would
violate native stack and resource lifetimes; a separate interruptible bcrypt
implementation would duplicate the cryptographic owner. Both are rejected.

## Invariants and failure modes

- Submission copies inputs before publishing a Task. Allocation failure before
  publication leaves no admitted operation. Queue admission failure afterwards
  abandons its owned ticket through the existing failure path.
- Before entering native work, a worker observes the authoritative ticket's
  cancellation flag. Already observed cancellation skips native execution.
  Cancellation racing after that observation may allow native execution.
- A running bcrypt or filesystem call is not forcibly interrupted. Filesystem
  writes may already have effects; cancellation is not rollback. After return,
  native inputs are destroyed before success, failure or cancellation is
  published. Resource leases and managed roots retire on the execution owner.
- Bcrypt borrows null-terminated strings from its detached request. It preserves
  password length/NUL rules, accepted hash syntax, cost range 4 through 16 and
  constant-time comparison. It does not allocate C++ string copies inside a
  `noexcept` worker. Invalid hashes still produce false.
- Close requests cancellation, rejects subsequent admission, joins every worker,
  drains terminal tickets and requires quiescence. Notification alone does not
  establish physical retirement. No fallback may run an independent verifier.

## Baseline, migration and acceptance

Keep the old header and exact build/test identities before changing production
code. First add a maintained service fixture to the existing scheduler test
recipe and expose a dedicated test step using that same executable. A legal
preallocated completion wake pauses the sole worker after its first real native
completion, so subsequent submissions are demonstrably queued while their
execution scope is cancelled and drained. No managed code or inbox reentry runs
inside the wake. Watchdogs are liveness bounds, not performance results.

Use the actual bcrypt library and filesystem operations. A debugger breakpoint
on `bcrypt_hashpw` independently counts native entries for queued-cancellation
controls; C++ allocation instrumentation separately detects worker string
copies and injects allocation failure. Do not treat zero allocations as proof
that bcrypt was skipped. Filesystem checks validate cancelled-path absence,
independent file contents, input detachment, Task outcomes and capacity reuse.
Check success, mismatch and malformed bcrypt inputs, scope isolation, close,
quiescence and rejected post-close admission in Fast and Safe builds.

After the targeted owner passes, production changes require fresh ordinary
product qualification. Previous binaries remain historical/unchanged-binary
evidence and must not be attributed to the modified source. G4/G5 and complete
replacement correctness remain open until their full applicable gates pass.
