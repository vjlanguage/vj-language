# Canonical control-flow topology for checked bodies

Status: recorded before implementation, 2026-10-15.

Confirmed architecture: PHI/scalar admission builds per-block hash predecessor
sets, dominance rebuilds pointer/edge/predecessor vectors, and root liveness
rebuilds raw block positions/predecessors. These overlapping owners can disagree
on duplicate conditional edges and invalid block identities. Real ordinary Blog
source acquisition with temporary removed-after-diagnosis counters establishes
the exact duplicate constructions in diagnostic-counts.json; its65 validated
responses/SQL digest/SIGTERM exit0 are correctness evidence, not timings.

Compare keeping hash sets, adding a topology cache, or one validated topology
constructor with dense node records and contiguous compressed predecessor rows.
Choose the last: one factory for raw and semantic block spans, node IDs/entry/
terminator/target validation, ID-to-storage position and forward/reverse edges.
PHI and LT dominance share the same temporary snapshot. Root liveness uses the
same factory for its pinned complete raw body. No persistent cache or new runtime
owner. Runtime body/physical local-linked table storage remains separate debt.

Research: LLVM GraphTraits provides dense node traversal/inverse views without
requiring another graph copy; Go compiler SSA blocks store explicit forward/
reverse edge invariants and couple CFG changes with PHI updates.
https://llvm.org/doxygen/GraphTraits_8h_source.html
https://go.dev/src/cmd/compile/internal/ssa/block.go
Go preserves parallel-edge identity; VJ's accepted SSA rule is one PHI input per
predecessor block, so duplicate conditional targets collapse to one topology edge.
Do not adopt Go's distinct phi argument selection for parallel edges.

Boundaries/invariants: dense unique block IDs below block count; valid entry and
terminators/targets; sorted unique predecessor IDs; successors preserve meaningful
branch order but collapse duplicate targets; snapshot storage positions match
the body at use. Dominance retains iterative LT/reachable-only policy. PHI input
uniqueness/membership checked by dense transient marks rather than hash nodes.
Root dataflow maps topology IDs back to original source storage positions, including
shuffled block catalogs; duplicate edges produce one incoming root map.

Lifetime/concurrency: topology owns indices, never pointers to caller memory. It
lives only during an analysis; spans cannot outlive it. No shared mutable state,
GC root lifetime, scheduler/cancellation/effect or native cursor contract change.
A changed block order/entry/edges fails topology-body match instead of using stale
indices. New snapshots are constructed after transformations, without fallback.

Failures: invalid graph fails before indexing; overflow/invalid targets reject;
allocation failure publishes no function/root map and existing caller behavior
is preserved. Lazy source declarations keep their prior semantic admission gate
and never instantiate complete-body topology. No legacy graph or selector retained.

Acceptance: exhaustive supported three-node graphs against independent edge sets
and reachability-removal dominance oracle; reversed block catalogs; cycles, self
edges, duplicate conditional targets, suspension, unreachable blocks, invalid IDs/
entry/targets/kinds and stale snapshots; PHI duplicates/nonmembers; allocation
failure sweep; root-map equivalence/permutation/duplicate-edge and GC collection
checks. Active product and root-liveness Fast/Safe suites; C++ review; ordinary
product/GA/compiler/invalidation; five fresh Blog source/artifact/AOT rounds; four
multi-package capture lanes; AOT JWT and worker/SQL/shutdown. All source/artifact
identities and raw failures retained. Quantified speed/RAM improvement, Node ratios
and independent thresholds remain unknown until applicable equivalent evidence.

Disposition: core admission and GC analysis, useful to backend/automation safety
and agent-verifiable repair. One O(B+E) structural construction replaces multiple
edge authorities; no source-only or benchmark path. Broader lifecycle/type/tier
and quantitative acceptance remain unfinished.

## Failure-value dominance addendum (before implementation)

Inspection found that Failure checks scalar identity/type during admission but
dominance checks only conditional, suspend and non-void return terminator uses.
A diamond can therefore name a failure value defined in only one predecessor.
Reproduce through raw product admission before changing the verifier. Require
every reachable Failure operand to dominate its use, just like other consumed
terminator values. This changes no value type, control edge, lifetime, effect or
fallback contract; it closes acceptance of an uninitialized SSA read. Verify
rejection of the diamond and acceptance of entry/parameter definitions, then
repeat product and GC Fast/Safe and representative workload checks.
