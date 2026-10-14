# C++ session global catalogue storage replacement

Status: shared global-state component implemented and verified. Public REPL,
debugging and full selected-product cutover remain incomplete. No new application
benchmark is reported.

## Confirmed root and mature mechanism

The previous `ProgramStateLayout::extend` copied every accepted global type on
each candidate. Repeated single-global submissions therefore copied a quadratic
number of types. Geometric mutable slot growth did not remove this immutable
catalogue cost.

[.NET's immutable list](https://github.com/dotnet/runtime/blob/main/src/libraries/System.Collections.Immutable/src/System/Collections/Immutable/ImmutableList_1.Node.cs)
uses balanced shared nodes rather than whole-list copying.
[Clojure's persistent vector](https://github.com/clojure/clojure/blob/master/src/jvm/clojure/lang/PersistentVector.java)
uses radix-32 indexed storage and path copying. The applicable mechanism is
structural sharing of accepted immutable storage. VJ's append-only global index
contract fits fixed-radix lookup without general insertion/removal or balancing.
These upstream branches were read on 2026-10-04 as design references; they are
not linked dependencies or pinned toolchain inputs. The C++ implementation is
specific to `ProgramStateLayout`, not a new generic collection API.

## Replacement and invariants

- The initial moved type vector is shared and immutable. One-shot indices retain
  flat constant-time lookup. Even the first extension does not copy that prefix.
- Appended types occupy a private immutable radix-32 tree. Each batch copies
  the path to a leaf and fills its available span. Other nodes are shared.
- Global IDs remain their original append-only indices. No accepted prefix is
  renumbered or reclassified.
- With at most `UINT32_MAX` globals, tree depth is bounded to seven nodes.
  Allocation failure during candidate construction leaves all parent nodes
  unchanged. Independent tokens still authenticate direct parent identity.
- Runtime slots cache their scalar storage type when created or appended. Global
  type checks in `type`, `load` and `store` remain constant-time; those operations
  do not traverse the immutable tree.
- Slot publication still reserves geometrically before changing logical state.
  New values remain uninitialized and existing roots and arena identities remain
  intact. Exact execution layout matching remains unchanged.

For a tail containing `n` values, one append copies a bounded leaf and
`O(log32(n))` ancestor nodes. A batch of `k` values validates and copies those
values, with at most one copied path per affected leaf. Retained revisions share
unchanged nodes; storage grows with new paths and pinned revisions rather than
complete prefix snapshots. Shared pointers introduce node allocation and reference
counting costs, and the initial vector now has a shared owner allocation. Actual
source startup and service benchmarks are still required to assess net product
cost. These algorithm statements are not measured Node.js performance claims.

## Verification

Fresh evidence: `docs/plan/evidence/cpp-session-radix-catalogue-2026-10-04/`.
Generated products: `zig-out/performance/cpp-session-radix-catalogue-2026-10-04/`.
The bounded source-bound capture executes 23 commands: compiler identity,
10 translation-unit compilations with distinct dependency files, six links and
six test executions. All commands exit zero, children are reaped and process
groups exit. Actual project dependencies match identities recorded before
compilation; source snapshots and fresh binary hashes are retained. External SDK
hashes are observations, not an archived or qualified toolchain.
All 3,399 pinned Rust/Cargo files match the earlier recorded baseline. This is
byte identity for that set, not discovery of newly added files.

| Test | Ordinary | ASan + UBSan |
|---|---|---|
| Existing program instance and authenticated revisions | Pass | Pass |
| Allocation failure and bounded allocation shape | Pass | Pass |
| Persistent catalogue indices, batches and pinned revisions | Pass | Pass |

The catalogue test checks boundaries at 31/32/33, 1,023/1,024/1,025 and
32,767/32,768/32,769, followed by 65,537 single additions. It validates every
index in pinned older revisions, compares a large batch with the single-addition
result, tests batches starting in a partial leaf, and checks fork isolation and
out-of-range lookup.

The allocation test verifies that extending a 200,000-global flat base and each
of 20,000 successive single additions allocate fewer than 8,192 requested bytes.
This checks allocation shape and rules out complete prefix copying; it is not an
application benchmark. It injects failure at every allocation position until a
candidate spanning a tree-height boundary succeeds, verifying that the parent
remains unchanged. Existing slot-growth failure/retry and root preservation tests
also pass. The maximum 32-bit size guard is source-reviewed; allocating billions
of globals is not part of this capture.

## Remaining work and product disposition

This replaces the previously documented quadratic global-layout construction.
It does not publish executable function/type/literal catalogue revisions or wire
the public CLI. Next, those catalogues must preserve stable accepted IDs, pin
code/views for running tasks and compiler jobs, and admit new bodies without
replaying prior initializers. Scheduler submission admission and retained services
remain prerequisites to interactive execution.

Backend/automation benefit is bounded long-lived session state construction.
Agent benefit is explicit IDs, immutable revision ownership and independently
checkable rejection. Placement is the existing compiler/runtime global-state
owner. Complexity cost is a private bounded radix tree and shared ownership;
ordinary mutable access keeps its constant-time contract. Rust and standard-library
redesign remain outside this implementation scope. The five delivered strategies
and representative workloads still need integration acceptance and fresh scores.
