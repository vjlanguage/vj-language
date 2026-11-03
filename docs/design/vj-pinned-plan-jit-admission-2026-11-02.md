# Pinned-plan JIT admission

Status: evaluated and reverted. The candidate passed both component suites,
but the larger same-source, same-seed VJ-only diagnostic did not establish a
performance improvement. The production path retains the prior scheduler.

## Evidence and decision

Matched-seed ARM64 Blog public-read screens found lower current throughput
and higher source p95 than the earlier producer; the screens were consecutive,
not interleaved, so their intervals do not account for time-dependent host
effects. Independent source-lane CPU sampling with the same program and seed
observed `ComponentExecutionTiers::schedule_jit` in the current producer but
not the earlier producer. The current scheduler acquires a shared plan owner
before recognizing an already published JIT version. The samples establish a
hot admission cost, not the entire cause of the measured difference.

Pass the already pinned activation or authenticated callee plan to JIT
admission as a non-owning synchronous hint. If that exact plan is already
published, return without another atomic shared-owner acquisition. Otherwise
retain the existing current-plan acquisition, background compilation and
publication checks. This does not introduce another runtime or plan owner.

V8 keeps execution feedback separate from reusable code, while LLVM's atomic
guidance requires an acquire operation to pair with the publisher's release:
https://v8.dev/blog/improved-code-caching and https://llvm.org/docs/Atomics.html.
Here the existing acquire on the published JIT plan remains; the hint is only
compared for identity and is never dereferenced or stored.

## Boundaries and failure modes

- The caller retains the hint's plan throughout the synchronous admission call;
  activation cursors and authenticated native call plans already hold it.
- Published JIT plan pointers remain owned by retained catalog versions until
  their runtime generation is drained. Their addresses cannot be recycled
  while admission compares against them.
- A hint for an old activation may only recognize its own retained old code.
  A new activation supplies its own plan and takes the normal slow admission
  path if that differs. Stale and failed compilation still use checked fallback.
- Native entry continues to authenticate the active plan; this hint does not
  authenticate code, authorize effects, alter GC roots, consume budget, or
  bypass cancellation, retirement or deoptimization.
- Missing hints take the existing path. Invalidated or stale hints are never
  used to construct, publish or reclaim a plan.

Verify old and replacement activations, concurrent invalidation, background
publication, retirement, both Linux target suites, full current correctness,
and a fresh equivalent workload comparison. The expected improvement is one
avoided shared-owner load on matching hot admission; its actual effect remains
unknown until measured.

## Evaluation

The candidate producer `6427bd138df5cd6774917891e43468d260b4333af57531f3e08c76efbd145b33`
and current producer `4ff99d6687082977f1dee9a14a66b1df78391239f4ed177276d75d1dd48f7bd7`
were measured in three ABBA cycles using the same Blog source and database
seed, with 12 rounds per producer and 196,608 validated responses. Candidate
throughput divided by current throughput was 1.0054 with a pointwise bootstrap
95% interval of [0.9891, 1.0207]; p95 and CPU comparisons were also
inconclusive. See
`docs/plan/evidence/aarch64-linux-pinned-plan-abba-expanded-20261102-local/summary.json`.
This diagnostic did not include a candidate full correctness gate or Node
comparison. Revert the hint rather than attribute the earlier regression to a
cost whose measured removal did not establish an improvement.
