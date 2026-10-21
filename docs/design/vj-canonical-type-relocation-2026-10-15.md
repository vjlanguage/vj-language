# Canonical type identity relocation

## Baseline, cost and architecture boundary

Previous turn is verified progress; its manifest and producer were checked.
The full Blog ordinary source route (65 validated health/posts responses, SQL
unchanged, SIGTERM exit0) makes 7,362 relocation queries and 510,619 node probes.
Temporary counters are diagnostic only, and were removed before implementation.
Net startup time attributable to these probes is not yet measured independently.

Package-owner records must remain relinkable. Do not delete their local type data
as though it were byte-identical to the flattened graph. The current repeated
linear search is unnecessary at the very identity boundary needed by future
canonical owner views: identity(node) is representative(node)+1, and admission
chooses the minimum node in each equivalence class. Host merges also choose the
minimum representative. Thus canonical identities point to validated fixed-point
nodes in the existing immutable graph. No second identity/cache owner is needed.

## Comparison and mature sources

Compare a hash reverse index, a dense reverse table and checked inversion of the
existing identity word. Hash/dense indexes add allocation and synchronized state
for facts the canonical graph already owns. Choose checked inversion at the graph
API, analogous to bounded typed index access in rustc IndexVec. LLVM DenseMap is
appropriate for sparse keys, not necessary for this already dense identity space.
Sources consulted:

- https://doc.rust-lang.org/stable/nightly-rustc/rustc_index/vec/struct.IndexVec.html
- https://llvm.org/docs/ProgrammersManual.html

## Invariants, lifetime, concurrency and failures

- Zero means absent at the ABI; graph canonical-node lookup rejects it, while
  linker preserves the existing zero-to-zero absent metadata rule.
- Subtract one only after proving nonzero. Check node bounds and representative
  fixed point before exposing the canonical node. Arbitrary noncanonical raw-node
  words are not identities, even if they are numerically in range.
- Lookup is noexcept, allocation-free and tied to the existing graph lifetime.
  It does not authorize a foreign graph word or bypass semantic admission.
- Host representative merges occur under existing publication ownership before
  immutable readers; lookup observes the current representative state and retains
  no stale cache. No new concurrency policy or mutating reader is introduced.
- Linker validates remap bounds, then obtains the destination's canonical identity.
  Invalid identities/remaps fail through the existing optional/error path; no
  fallback reinterpretation, compatibility adapter or alternate selector.
- Replace the shared relocation helper's linear scan in both raw closure tables
  and relocated certificates. Keep graph, local/linked owner semantics, wire
  format and runtime contract unchanged. Physical package canonicalization remains
  unimplemented; this is its identity boundary foundation, not its completion.

## Acceptance and expected benefit

Test exact equivalence to the previous linear-scan oracle over every node and
canonical identity, zero/alias/unknown/extreme words, duplicate primitives, cyclic
structural equivalence, copied graphs and representative merge invalidation.
Budget-zero lookups must survive and remain noexcept. Run guarded Fast/Safe product
suite and C++ review. Rebuild ordinary producer, check product ownership and
invalidation, then reacquire unchanged full Blog source and fresh normal/AOT
packages with complete read-only responses, SQL, native/fallback and shutdown.
Keep startup modes and diagnostic counters separate; no Node comparisons.
Expected algorithmic benefit: each nonzero relocation uses bounded index checks
instead of up to graph-size probes. Net startup, CPU, memory and acceptance ratios
remain unknown until equivalent acquisitions. No new cache or duplicated runtime.

Backend/automation benefit is ordinary package-link scalability. Agent benefit is
one explicit validated identity operation rather than repeated inferred searches.
Placement is the existing checked graph and linker core. Complexity cost is one
small query API and its boundary regression, with no new owner/data structure.
