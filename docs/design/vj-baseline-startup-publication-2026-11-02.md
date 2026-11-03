# Baseline publication at runtime admission

Status: candidate restored provisionally after independent confirmation; full qualification outstanding.

The source Express diagnostic in
`docs/plan/evidence/aarch64-linux-express-tier-order-20261102-local/summary.json`
observed `benchmarkPort` before native baseline publication. Subsequent route
initialization entered after publication and used native code. The diagnostic
producer changes timing; the exact original producer's publication event was
lost to bounded phase overflow. This is a candidate opportunity, not proof of
startup improvement.

Compare the existing feedback-triggered publisher with an asynchronous request
immediately after the checked-program tier owner is constructed. Reuse the
existing compiler slot, immutable catalog, publication atomics, generation
retirement, and checked fallback. Do not wait for compilation on the request
or initialization thread, alter JIT/trace feedback, add another runtime, or
enable machine code before admission. Packaged native catalogs should not be
rebuilt. Failure, allocation exhaustion, compiler contention, retirement, and
shutdown must leave checked execution usable and owned tasks joined. An
in-flight publication must not outlive its program generation.

The candidate may spend CPU on programs that exit before becoming hot and may
compete with source startup and early requests. Acceptance therefore requires
the relevant frame and tier ownership tests, source/program/AOT lifecycle and
invalidation checks, followed by matched ordinary Express and Blog source
workloads with validated responses, startup, p95, CPU and variation reported
separately. Reject a change that regresses those workloads or cannot establish
an improvement. Node comparisons require the complete candidate correctness
gate first. ARM64 and x86 products and caches remain isolated; x86 is
correctness-only.

The candidate reduced source Express typed instructions from 793 to 3 in one
instrumented correctness acquisition. A matched short Express source
comparison found no conclusive first-response improvement and a p95 increase;
a separately paired Blog source acquisition showed a p95 improvement signal.
The Express result is a small, short-run diagnostic, but the product change is
reverted pending a design that improves the real workloads without that
regression. See `docs/plan/evidence/aarch64-linux-early-baseline-20261102-local/`.

An independent 32-round-per-variant follow-up did not replicate the Express
p95 increase: the ratio was 0.976 with a descriptive 95% interval of
[0.908, 1.051]. It also did not establish a first-response improvement. Both
observations use short sequential request batches, so neither establishes
steady-state latency or proves the candidate safe to restore. See
`docs/plan/evidence/aarch64-linux-early-baseline-express-confirm-20261102-local/summary.json`.

An additional concurrent source Express acquisition with 16 rounds per variant
and 2,048 measured requests per round found p95 ratio 0.999 [0.973, 1.025]
and first-valid ratio 0.995 [0.972, 1.017], with descriptive paired-block
intervals. The initial p95 regression signal is not reproduced in either
follow-up; the candidate is restored provisionally to test lifecycle and x86
correctness. It is not yet accepted or qualified for Node comparison. See
`docs/plan/evidence/aarch64-linux-early-baseline-express-concurrent-20261102-local/summary.json`.
