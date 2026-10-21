# SQLite Concurrent-Write Budget Boundary

## Evidence

The relocated ReleaseFast producer `9ef7aa45...b1bf5` failed the ordinary Blog
`category-edit` workload in the checked-program lane at concurrency 16. The
server returned HTTP 500 with `The taxonomy item could not be updated` after a
SQLite busy wait expired. The source lane passed the same workload, so this was
an execution-owner contention boundary rather than an input or route mismatch.
The retained report is
`docs/plan/evidence/release-relocation-owner-identity-fix-20261021T-v28-blog-category-edit-program/report.json`.

## Decision

The shared C++ SQLite owner now defaults to a 5,000 ms busy budget. This matches
the existing workflow persistence owner and gives the admitted writer queue time
to drain under ordinary concurrent product traffic. Explicit storage profiles
may still provide a smaller budget for tests or bounded operations.

Cancellation remains authoritative: the cancellable busy handler checks the
request cancellation flag before every sleep and returns immediately when the
flag is set. The timeout is therefore a wait budget, not a cancellation delay.

## Invariants

- A busy result may be retried only by the owning SQLite connection/queue.
- A cancelled request must stop the busy handler and roll back any active
  transaction before the lease is reused.
- A timeout must remain an observable database failure; handlers must not turn it
  into a successful response.
- Source, checked-program, and AOT lanes use the same storage contract.

## Verification

The rebuilt producer `8605c273...e772af` passed the VJ-only service correctness
suite in source, checked-program, and AOT lanes (8 Express and 94 Blog
responses per lane). A fresh VJ-only `category-edit` program-lane acquisition
then completed all 40 rounds (10 rounds at concurrency 1/4/16/64) without the
previous 500 response. Cross-runtime performance for this new producer remains
unadmitted until its full replacement correctness gate is rebuilt.
