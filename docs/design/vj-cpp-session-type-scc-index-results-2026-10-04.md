# Dependency-ordered session type interning

Status: C++ type-catalogue algorithm replaced and reviewed; component diagnostics
pass. Source lowering and public product session admission still do not use this
catalogue. No new application benchmark or five-product qualification is claimed.

## Confirmed cost and mature mechanism

The previous catalogue put every structural type in a coarse label bucket, then
compared a candidate against individual accepted graphs. Even acyclic task, array
or callable chains could repeatedly walk the accepted same-label prefix. Reusing
local capture partitions alone did not remove cross-capture bucket scanning.
This is an algorithmic cost found in source, not a measured application bottleneck.

V8's
[Wasm type canonicalizer](https://chromium.googlesource.com/v8/v8/+/20d9a7f760c018183c836283017a321638b66810/src/wasm/canonical-types.cc)
separates recursive-group references from already canonical external references.
VJ borrows stable referenced identities for exact structural keys. V8's explicit
isorecursive group ordering is not adopted; VJ retains its checked structural
bisimulation and nominal declaration-instantiation rules.

## Replacement algorithm

Nominal tokens receive their private or accepted session IDs first. Their fields
are excluded from structural dependency traversal: a declaration instantiation is
an identity anchor, while its immutable executable schema is checked separately.
The capture's proved structural representatives form a quotient graph. Iterative
Kosaraju traversal splits that graph into strongly connected components, avoiding
native recursion. Dependency components are processed before dependent components.

An acyclic component uses an exact key consisting of the full structural label
and ordered stable child/nominal-argument IDs. Accepted and private exact-key maps
resolve equality without scanning the accepted same-label bucket. A recursive
component retains exact coinductive pair comparison. Only recursive components
enter coarse search buckets; their exact keys are cached after every member has
an assigned ID. Finite acyclic unrollings can then reuse those keys bottom-up.

After all structural IDs exist, nominal schema validation compares translated
edges, field names and variant names/tags. Accepted IDs and node addresses stay
fixed. All new records/index nodes are private, capacities are reserved before
publication, and commit transfers already prepared storage without executing code.
Failure abandons preparation and preserves logical accepted state.

Quotient/SCC construction visits candidate nodes and edges. Exact-map lookup cost
also depends on key length and catalogue size. Remaining recursive bucket matching
can still be superlinear and allocate traversal storage. The replacement does not
establish bounded cost for every recursive graph or a cold-start speedup.

## Verification

[Reviewed acquisition](../plan/evidence/cpp-session-type-scc-index-reviewed-2026-10-04/commands.json) (unavailable)
contains eight successful ordinary/ASan/UBSan compile/run commands. Sixteen explicit
compiler-reported non-system dependencies match pre-acquisition hashes; project
bytes are retained and external SDK metadata is hash-identified. Process receipts
confirm child reaping and group retirement. The acquisition is unsealed and does
not pin the complete compiler/toolchain/system-header closure.

The expanded fixture covers:

- A 2,049-node nested task DAG, dependency ordering and complete stored-edge walk.
- Reordered recapture with the same root IDs, old node address and catalogue size.
- Twelve deterministic 48-node mixed task/pointer/array/scalar graphs. Every pair
  of roots agrees with the independent checked graph's equivalence partition.
- Reversed discovery across later admissions, preserving every mapped root ID
  without growing the catalogue.
- Existing recursion, nominal schema rejection, preparation abandonment and
  stable address/ID checks.

The allocation fixture now traverses 35 preparation allocation positions before
its first successful uninjected path. Every failure preserves accepted count and
pinned address, and subsequent retry succeeds. Current commit allocation through
ordinary scalar `operator new` is forbidden during repeated commit. Array/aligned
allocation operators are not intercepted; no broader allocator guarantee is made.
The earlier 27-position result belongs to its earlier implementation generation.

C++ and general code reviews found no actionable correctness issue. Reviewers did
not execute tests. Earlier CMake Typed test evidence predates this algorithm and
is not applied to the current binaries. All 3,399 pinned Rust/Cargo inputs remain
unchanged; unlisted new files are outside that hash check.

## Remaining product work

Implement authenticated nominal issuance and immutable accepted frontend objects,
then coordinated type/literal/layout/global/function preparation and the retained
product session owner. Qualify actual source submissions for all five build flags,
public CLI/REPL/debug routes and fresh equivalent Node application measurements.
A hand-built type graph fixture cannot qualify source admission or performance.

Backend/automation benefit: persistent type metadata can grow without repeatedly
searching ordinary structural prefixes. Agent benefit: explicit graph dependency,
identity and publication contracts. Placement: compiler/runtime infrastructure.
Complexity cost: SCC work tables and an exact index alongside recursive matching.
No syntax or standard-library expansion is introduced.
