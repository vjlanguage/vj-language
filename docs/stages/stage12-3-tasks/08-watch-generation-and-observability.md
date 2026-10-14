# Stage12.3 Task 08: Watch Generation And Observability

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

Status: complete

## Objective

Make watch reload cancellation-safe and expose enough timings to prove the
worker path is faster and correct.

## Output

- Monotonic watch generation IDs
- Cancellation of stale worker jobs
- Parse, semantic, IR, bytecode, queue wait, and relink timings
- Worker utilization and cache statistics

## Acceptance

- Rapid edits cannot publish stale artifacts.
- Logs distinguish compile failure from reload failure.
- A watch reload reports whether the server and VM were preserved.

## Implemented So Far

- Watch logs include worker count, dependency levels, changed/rebuilt/reused
  counts, hot-swap duration, and VM/server preservation.
- Duplicate source events with no dirty artifacts are ignored without VM
  publication.
- Each watch compile batch receives a monotonic generation ID; returned worker
  artifacts must match that generation before cache publication.
- Compilation now runs in a background generation while the owning VM/network
  thread continues polling; completed artifacts are published from the network
  poll hook, and queued fingerprints are coalesced before the next generation.
- A newer queued generation marks the active generation cancelled; cancelled
  worker inputs fail closed and the owning thread rejects cancelled artifacts
  again immediately before VM publication.

Cold entry runs report parse and semantic wall time; worker artifacts report
queue wait, worker execution, IR, and bytecode time. Publish and full generation
wall time are reported by the main-thread materializer.
