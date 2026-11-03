# Job storage capacity accounting

Status: implementation in progress. This addresses an observed ownership defect,
not a demonstrated throughput improvement.

`ComponentJobStorage` owns segments for one scheduler thread. Its retained-word
counter must equal the sum of the capacities of all segments, including idle
segments, after every successful mutation. A frame borrow keeps its segment
stable; allocation and metadata reservation finish before existing segments are
discarded. A failed allocation leaves existing records and accounting intact.

When `push` replaces an undersized segment, it discards that segment and every
following segment. The existing counter incorrectly adds the replacement to the
old total, so later admission can falsely report that the storage limit has been
reached. The new total must be the retained prefix capacity plus the replacement
capacity. Other growth, overflow, pop and reuse rules remain unchanged.

The correction does not change checked execution, roots, safepoints, native
fallback, cancellation or deoptimization. Overflow and admission failures retain
their existing handling. Tests must exercise replacement, further reservation,
allocation failure and storage reuse; full runtime correctness and equivalent
performance measurements remain necessary before attributing a benefit.

Go's runtime similarly treats stack allocation and release as owned capacity,
and retains ordinary stacks for reuse while releasing oversized ones. See the
[runtime stack implementation](https://go.dev/src/runtime/stack.go) and
[runtime ownership notes](https://go.dev/src/runtime/HACKING). This comparison
informs the ownership invariant, not a claim that VJ uses Go's stack design.
