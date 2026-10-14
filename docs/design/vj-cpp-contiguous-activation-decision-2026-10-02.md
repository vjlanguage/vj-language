# Contiguous C++ Activation Storage

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: selected for implementation; performance unmeasured.

A five-second sample during 120,000 qualified ordinary public-read requests identifies typed execution as the largest main-thread branch. Collapsed top-of-stack samples include 702 in execute_program_step, 64 pool deallocations and 61 pool allocations. Counts include sampling uncertainty and do not establish additive CPU percentages or an expected end-to-end gain. Current activations construct five separate PMR vectors for values, locals, shared-cell identities and initialization flags.

[CPython frame design](https://github.com/python/cpython/blob/main/InternalDocs/frames.md) uses contiguous frame storage and distinguishes suspended coroutine ownership. VJ adopts contiguous storage locality, retaining its typed slots and existing suspension/collector contracts. It does not adopt Python object semantics or place suspended frames on a C stack.

One activation owns one zero-initialized PMR vector of uint64_t words. Non-owning spans expose the unchanged value, local, cell, and byte-flag regions. Flags occupy the trailing rounded word region. Word alignment and unsigned-character aliasing are explicit. Storage cannot be copied or move-assigned; noexcept move construction transfers its allocation without changing addresses. Activation-vector growth therefore preserves spans. The existing execution-global pool outlives all sibling executions and their frames. No frame storage is shared between activations. Return/pop destroys one storage owner; suspension retains it and all root/initialization metadata. Zero-sized frames remain legal.

Allocation and byte-count arithmetic must not wrap. The supported product targets are 64-bit. Initialization semantics remain exactly equivalent; all region bytes begin at zero. No liveness compaction, delayed checking, frame reuse selector, or benchmark-specific path is introduced. Allocation failure follows the existing vector allocation behavior.

Unit checks cover exactly one allocation, non-overlapping views, zero initialization, zero counts, and pointer preservation through vector growth. Existing typed backend tests cover direct/indirect calls, closures, GC roots, suspension/resume and nested tasks. Build and compare all five product flags, then alternate retained previous/current typed-slot binaries against the same workload. CPU and throughput improvement remain unproven until equivalent repetition. Direct CFG production and register/liveness compaction remain open work.

## Measurement outcome

Implemented and validated. See [verified results](vj-cpp-contiguous-activation-result-2026-10-02.md). Controlled throughput improves 4.97%; startup has no established improvement.
