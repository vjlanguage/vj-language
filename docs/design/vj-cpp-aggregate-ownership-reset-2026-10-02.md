# C++ aggregate ownership reset

## Current decision and status

The immutable aggregate candidate replaces the earlier explicit owned-edge/COW
proposal for this investigation. Full ownership SSA and language-edge reference
counts are not required by the selected representation. Do not continue that old
sequence as an active implementation queue. Canonical checked Places and existing
conservative borrow admission remain useful correctness boundaries.

Published Array/Object/Record handles now denote unchanged values. Copying shares
identity; mutation prepares a new version and rebinds canonical storage after
success. Arrays use a 32-way persistent indexed tree, while records and dynamic
objects copy flat containers on update. Tracing continues to own language value
lifetimes; internal node sharing does not replace arena/generation validation,
root publication, suspension spills, or cycle collection.

This is a measured candidate for the short fixed public-read workload. Genuine
application writes, sustained behavior and broader lifecycle coverage remain
required before general adoption. Complete transitive static checking, including
uncalled bodies, remains before effects. Implementation remains C++ only.

## Evidence and root mechanism

The earlier five-product census measured 3,714,078 logical heap entries per
10,000-response process, including startup and qualification. Successful aggregate
reads/copies allocated mutable wrapper entries even though backing data was shared.
The new census records 1,188,534 entries and zero read/copy primitive entries.
Counters are not malloc counts, bytes, exclusive CPU, or proof of a universal root.

Ten retained native version pairs support throughput +9.07%, CPU/response -6.27%
and p95 -8.10% on the fixed equivalent public-read workload. Startup and end RSS
are inconclusive. This identifies a removable runtime representation cost; it does
not close startup attribution or all remaining runtime differences.

## Alternatives and mature mechanisms

Rust MIR's separation of Places and values informs canonical mutable storage and
projection writeback. VJ uses its own source value semantics rather than adopting
Rust's source ownership language. [Rust MIR guide](https://rustc-dev-guide.rust-lang.org/mir/index.html).

Swift ownership/COW demonstrates why a uniqueness observation alone cannot
justify mutation throughout an access scope. The earlier proposal would have
introduced explicit owned edges across slots, closures, tasks and host boundaries.
That remains an alternative to compare if immutable write costs fail acceptance;
it is not an unimplemented prerequisite to the current candidate.
[Swift ownership SIL](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md).

Immutable structurally shared collections provide unchanged prior values without
language ownership counts. VJ's persistent array is a selected implementation
inference with its own GC and failure contract.
[Clojure data structures](https://clojure.org/reference/data_structures).

Returning the same identity while preserving old in-place mutators was rejected.
Eager flat-array copies were rejected because repeated append becomes quadratic.
Additional syntax-specific borrowed reads would leave the root representation
unchanged. Published immutable identities instead require new versions and checked
Place publication together. No permanent adapter or benchmark-only selector exists.

## Remaining acceptance

The implementation passes native 38/38 components, 30 five-configuration component
executions, four native ASan/UBSan checks and 65 ordinary-source checks. Deep array
snapshots and allocation-failure budgets cover branch cloning and root growth.
They do not prove all application failure or pending host-operation lifetimes.

Next compare real application writes and retained snapshots under sustained load,
including failure and resource lifecycle behavior. Track native node allocation
and peak memory separately from logical entries. Continue exclusive current-path
startup attribution. Do not claim full ownership reset or overall goal completion
from public reads alone.

[Candidate contract](vj-cpp-immutable-aggregate-candidate-2026-10-02.md).
[Absolute benchmark values, intervals, limitations and evidence](vj-cpp-immutable-aggregate-result-2026-10-02.md).
