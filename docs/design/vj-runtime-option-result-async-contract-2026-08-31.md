# VJ Runtime `Option` / `Result` async contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the P3-01 async slice

## Scope

An `async` VJ function exposes a Promise. Its body remains the owner of the
canonical VJ value it returns; resolving that Promise must preserve the exact
NaN-boxed value representation. `await` observes the Promise and returns that
same VJ value to the suspended VM or native frame. It must not return the task
registry handle or a second compatibility representation.

The canonical `Result<T, E>` value is still the tagged enum owned by
`stdlib/std/result.vj`. `Ok(T)` and `Err(E)` are data values after `await`:
`Err(E)` is a retryable or otherwise caller-observed outcome, not a rejected
Promise. A thrown exception remains a rejected Promise and is not converted to
`Result` implicitly.

## Native boundaries

The native task bridge has two different handle representations and converts
between them only at the owning boundary:

1. `std.task` returns its registered task handle.
2. `promise.fromAsyncBody` creates a Promise whose settlement callback carries
   the boxed VJ result word.
3. `promise.awaitValue` unwraps that boxed Promise value exactly once before
   looking up the raw Promise handle, then returns the settled boxed VJ value.

libuv completion callbacks detach their Promise from the realm state while
holding the realm mutex, release the mutex, and only then resolve the Promise
and notify awaiters. This prevents a synchronous microtask/VM resume from
re-entering the same realm mutex. Timer and worker completion use the same
settlement rule as socket completion.

Native variant matching unboxes the stored tag for comparison while keeping the
pattern discriminant as the language-level raw integer. Payload extraction
continues through the canonical variant object fields and the normal VJ value
ABI.

## Evidence

Positive fixture:
`tests/misc/testStdResultAsyncContract.vj`

Negative fixture:
`tests/misc/testStdResultAsyncInvalid.vj`

Observed on 2026-08-31:

- VM positive execution passed with `STD_RESULT_ASYNC_OK`.
- Native pipeline positive execution passed.
- Native pipeline negative execution passed and rejected both the invalid
  constructor payload and the resulting return-type mismatch.
- The native path exercised a timer await, `Result::Ok(1)`, `Result::Err("retry")`,
  and both variant-match payload checks.

This closes only the async behavior slice of P3-01. Ignored-`Result` policy,
filesystem/network/database/process/package boundary migration, cancellation
and fatal-error matrix expansion, and the aggregate P3-01 evidence gate remain
open.
