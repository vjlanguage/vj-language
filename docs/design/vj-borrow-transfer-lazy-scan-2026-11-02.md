# Deferred borrowed-argument scan

Status: rejected. The component product suite and scoped GC-stress service
checks passed, but four matched Linux ARM64 VM ABBA blocks did not establish a
throughput, p95, or CPU improvement. The production header was restored
byte-for-byte. See the [results](../plan/evidence/aarch64-linux-borrow-lazy-scan-20261102-local/abba-summary-4blocks.json) (unavailable).

## Evidence and decision

The Linux ARM64 Blog source diagnostic on producer `a512f73cc96004d1ad0cce99215d835ea7e92fec2ee505da5f02490dc03f509b` recorded 40,454 and 40,453 successfully borrowed parameter slots in two rounds. The transfer owner currently scans source arguments for existing aliases before attempting borrowing, although that result is only used by the scalar-copy path after borrowing fails. The aggregate does not measure scan CPU or the number of successful borrow calls; a runtime gain is a hypothesis.

Move this read-only scan after the borrow attempt. This applies the same principle as [MLIR control-flow sinking](https://mlir.llvm.org/docs/Passes/#-control-flow-sink-sink-operations-into-conditional-blocks): perform a computation only on paths that use its result. No generated-code or selector change is involved.

## Invariants and failure boundaries

The authenticated plan, shape, initialized flags, source and destination storage, reference validation, alias lifetime, GC roots, scheduler ownership, cancellation, and checked fallback are unchanged. Successful borrowing returns before the scan. On allocation failure or unsuccessful borrowing, source aliases must be unchanged before evaluating the original scan; existing transactional copy and error behavior then apply. No scan is moved across a mutation of the source record. Concurrency is unchanged: this job remains owned by its scheduler thread. Publication, invalidation, and deoptimization remain owned by the existing checked and native boundaries.

Verify focused component tests for borrowed roots, write rejection, fallback, and scheduler ownership; then source, program, and AOT service correctness under GC stress. Rebuild the isolated Linux ARM64 candidate and compare ordinary Blog source against the exact baseline with identical source, database, path, target, client, and request validation. Preserve separate p95, p99, throughput, CPU, and RSS and uncertainty. If correctness fails or matched performance does not improve, do not retain the candidate. Node comparison remains prohibited until the current producer's full correctness gate passes.
