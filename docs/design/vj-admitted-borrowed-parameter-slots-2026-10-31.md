# Admitted Borrowed Parameter Slots

## Purpose and measured cause

ARM64 VJ-only diagnostic profiles show substantial reference-bearing
synchronous argument transfer in the Blog source workload. Borrowed parameter
slots are already used on the ordinary checked/native path for eligible
immutable arguments; diagnostic timing does not establish a measured service
speedup.

The replacement is an activation-scoped alias for immutable parameter slots in
the existing checked frame model. It removes payload staging for eligible
synchronous calls while preserving the same checked program, frame stack,
value representation, root maps, and fallback path.

## Boundary and proof

Borrowing is admitted only from an authenticated `NativeCallPlan` whose caller,
target, body owners, frame owners, call site, and parameter map match the active
generation. Every borrowed source and destination must be in range, shape
equivalent, initialized at the call boundary, and free of canonical shared-cell
bindings. The callee body must prove that it never defines a borrowed
parameter slot. Async targets and calls that can retain an activation after
its parent returns are ineligible.

The proof is immutable and generation-bound. The runtime still checks dynamic
source initialization and the active caller/target storage owners before
installing aliases. A failed or stale check takes the existing transactional
owner-copy path; it never guesses from cached offsets.

## Native ABI integration requirement

`ComponentNativeFrame` exposes contiguous owned `words`, an initialized bitmap,
and an optional per-value borrowed-word pointer table. The ARM64 and x86-64
code generators use a non-null table entry as the authenticated read location
and initialized state, while all non-parameter results remain owned. The checked
interpreter uses the same `ComponentValueAccess` contract. Admission proves
borrowed parameter destinations are never instruction results; publication
still rejects any attempted write through a borrowed slot. Calls that fail the
proof retain the ordinary owner-copy path.

An inline small-buffer representation for the dense pointer table was tested
and rejected. The diagnostic profile had shown a per-call vector allocation,
but a five-round-per-lane VJ-only ABBA run did not confirm an end-to-end gain:
mean p95 changed from 2.965 ms to 2.867 ms, with a bootstrap 95% interval for
the candidate-minus-baseline difference of [-0.375, 0.111] ms. p50 was
unchanged within measurement uncertainty and p99 did not improve. The inline
representation was removed; the ordinary vector implementation and all
borrowed-slot semantics remain. This follows LLVM's guidance to select inline
capacity from observed size distributions and benchmark it, rather than
assuming fewer allocations improve the workload.

## Invariants

- A borrowed slot is read-only for the full callee activation. Any checked
  write, capture, canonical binding, or shape mismatch rejects borrowing.
- The caller activation remains below the callee until return, cancellation,
  or failure settlement. Its checked root map keeps the source argument live
  across collection while the child reads the alias.
- Alias metadata is owned by the child frame record and cannot outlive the
  caller frame. Retiring the child drops all aliases before the caller may be
  resumed or retired.
- Borrowed reads use the same typed `ComponentValueAccess` shape and
  initialization checks as owned slots. Writes to borrowed slots fail closed.
- The callee's ordinary destination/result slots remain owned and use the
  existing initialized-bit publication protocol.
- No alias survives an await, an async handoff, a deoptimization boundary, or
  a package-generation change. Such cases use owned transfer and the existing
  checked continuation/fallback behavior.
- Cancellation and shutdown retire the child first, then resume/unwind the
  caller according to the existing scheduler protocol.

## Lifetime and concurrency

The job owner is single-thread-affine. Caller and callee frame storage remains
owned by the same `ComponentJobFrames` instance, and the caller frame cannot be
retired while the child is active. Borrow metadata is only read on that owner
thread. It contains no independently published pointer and is not shared with
background compiler tasks. Native/JIT publication continues to pin immutable
plans through the checked-program generation.

## Failure and fallback

Admission failure, stale generation, storage-owner mismatch, an uninitialized
source, a write to a borrowed slot, or any unsupported lifecycle shape prevents
alias installation. The runtime performs the existing validated transactional
copy. A runtime invariant violation after installation rejects the operation
and deoptimizes to checked execution at the authenticated instruction cursor;
it must not mutate the source slot or publish a partial result.

## Migration and acceptance

Verify reference preservation through forced collection, nested calls, returned
references, mutation attempts, cancellation, and checked fallback. Run the ARM64
component-product correctness suite and the existing source/program
service contract before collecting a matched VJ-only performance cohort. Credit
only changes in ordinary throughput, p95, CPU/validated response, and memory;
diagnostic profile totals are not performance acceptance. No Node comparison
is valid without the current full replacement correctness gate.
