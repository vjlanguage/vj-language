# Promise root ownership (2026-09-26)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Dated runtime design record. The request-leak diagnosis
> below was corrected in the recorded implementation. The global root-walk
> optimization remains a separate, unqualified design question.

## Current source boundary

`src/runtime/js_promise.cpp` owns the Promise registry, reaction ownership,
settlement subscribers, and root enumeration. `for_each_root_locked` is still
called under `promise_lock()` and walks Promise records for GC; for settled
records it visits the result value, and it also visits handlers in stored
reactions and pending reaction jobs. The runtime therefore still has registry
root-walk cost. The historical CPU profile does not measure the current cost.

Pending reactions now retain their derived Promise when stored and transfer
that ownership to the queued reaction job at settlement. Subscriber and job
owners are released at completion or cancellation. The source also removes
zero-reference records from the registry and defers destruction until after
leaving the mutex. This addresses the historical retained-record diagnosis;
it does not eliminate registry enumeration.

## Verification boundary

The repository contains Promise settlement, reaction, thenable, and async/await
fixtures, including `tests/misc/testPromiseThenCatchFinally.vj`,
`tests/misc/testPromiseThenableAdopt.vj`,
`tests/misc/testPromiseReactionMicrotask.vj`, and
`tests/misc/testPendingPromiseKeepsAlive.vj`. The former record reports these
as passing at its dated checkpoint. Their presence here is not evidence that
they were rerun on the current source.

A focused forced-GC regression for collecting a `.then` result wrapper before
the parent Promise settles was listed as outstanding in the original record.
No equivalent maintained case was located during this review. The former HTTP
lifecycle snapshots and profiler acquisition are unavailable; their counts and
timing are not current-source evidence.

## Open design question

Root enumeration remains registry-wide even though records are owner-scoped.
Any change to root representation must preserve Promise result reachability,
pending reaction closures, settlement subscribers, native completion owners,
and VM isolation. Source presence alone does not show that reducing the walk
improves ordinary workloads. The historical profile and proposed benchmark
gates are not current performance qualification.

Implementation owners: [`js_promise.cpp`](../../src/runtime/js_promise.cpp),
[`js_promise_impl.hpp`](../../include/vj/runtime/js_promise_impl.hpp), and
[`js_promise.hpp`](../../include/vj/js_promise.hpp). The separate language
contract is documented by the [Promise API](../reference/vj-promise-api.md)
and [language reference](../reference/language-reference.md).
