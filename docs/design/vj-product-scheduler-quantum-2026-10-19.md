# Product Scheduler Quantum Decision

## Evidence

The checked HTTP computation fixture used the same source, package identity,
runtime, and workload before and after the change. With a product quantum of
4096, the 10,000,000-iteration drain case produced 14,976 yield boundaries and
61,341,696 boundary steps, reached 5.52 seconds, and was aborted by the
five-second response window. The source, checked-program, and AOT cancellation
gate then passed with a product quantum of 65,536. The source drain case ended
at approximately 0.95 seconds with 1,983 yield boundaries. Evidence is retained
under `docs/plan/evidence/http-computation-cancellation-65536-20261019T/`.

## Boundary and invariants

- `ComponentJobRuntime::product_quantum` is the product default only. Tests,
  embedders, and fairness-sensitive callers retain explicit quantum control.
- A quantum limits ordinary checked instruction work; it cannot cross an
  authenticated `Await`, host effect, cleanup cursor transition, or terminal
  frame boundary.
- Cancellation remains observable at the next scheduler boundary and does not
  rely on the quantum reaching zero.
- The five execution tiers continue to enter the same scheduler and checked
  frame contract; this change alters batching, not value, ownership, or
  fallback semantics.
- The quantitative performance board remains unknown until an admitted
  Node.js comparison is allowed by the replacement correctness gate.

## Acceptance

The current VJ-only HTTP computation cancellation gate passes all three lanes
(`source`, `program`, and `aot`) across `cancel`, `drainAbort`, and
`drainComplete`, with 42 validated responses. This is a focused scheduler
qualification, not full runtime or Node.js performance acceptance.
