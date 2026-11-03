# Checked-body ownership of CFG feedback facts

## Baseline and scope

Current ARM program/c16 stack evidence contains 35 memset instruction-pointer observations among 128 stops. Recovered ancestor frames include call admission, frame creation and advance. The raw observation does not identify every immediate caller or an exclusive CPU share. Source inspection independently establishes that every Execution initializes two 64-word arrays (1,024 bytes) and derives immutable CFG dominance facts per activation.

This change moves those facts to the existing checked FunctionPlan. It benefits backend/automation calls by removing activation scratch and repeated graph analysis, and gives agents one immutable, body-bound proof to inspect. It belongs in checked runtime metadata, with no new public language API, package mode, execution selector or compatibility owner.

## Design comparison and mature references

Keeping activation-local arrays repeats both storage and work. Retaining a full dominator matrix per plan removes duplication but retains data the branch consumer does not need. Deriving two successor feedback bits per checked block retains only the actual query result. Choose successor bits, computed during existing plan construction before publication.

LLVM treats dominators as [function CFG analysis](https://llvm.org/docs/Passes.html#domtree-dominator-tree-construction) and [invalidates analyses when their IR changes](https://llvm.org/docs/NewPassManager.html#using-analyses). VJ uses the same lifetime principle, implemented through its existing immutable body snapshot and FunctionPlan publication rather than a new analysis manager or runtime cache. This change retains the current bounded, at-most-64-block advisory analysis and its larger-CFG no-observation behavior; changing that coverage is outside this optimization.

## Boundaries, invariants and failure modes

- Build predecessor/dominator scratch only on the plan builder's stack. Publish only successor bits in the already-owned plan. No per-activation arrays, locks, allocations or graph walks remain for this query.
- Use the exact body snapshot, entry block and block-ID-to-index mapping used to construct that plan. Sparse IDs, shuffled block order, self loops and conditional successors must retain dominance semantics. Numeric block ordering never identifies a backedge.
- Compute facts on both ordinary construction and image hydration. Do not serialize or restore unauthenticated feedback bits from old artifacts.
- The existing plan publication mutex/release boundary makes the completed bits visible. Readers retain cursor.plan and cursor.body_owner. Body replacement builds a new plan; a live activation retains its old plan and facts. No in-place updates or cross-generation sharing.
- Runtime validates source and target indices before querying bits, as today. Only the matching actual branch successor can report feedback. Duplicate conditional targets produce one observation per executed branch.
- Feedback remains advisory. It changes no roots, payload initialization, host effects, cancellation checks, instruction budgets, fallback/deoptimization cursor, cleanup or scheduler ownership. Keep all existing frame payload clearing.
- Unsupported CFG size yields no advisory observation, as before; execution still follows checked/native paths. Invalid map entries cannot create observations or index scratch out of range. Allocation failure follows existing plan-construction failure handling and cannot publish partial facts.

## Migration and acceptance

Introduce a pure derived-facts helper and independent graph tests first, then wire it into the existing FunctionPlan builder and remove activation-owned scratch/analysis. Add the regression to the guarded Zig graph. Test shuffled/sparse IDs, true and false dominance edges, self loops, duplicate targets, boundary sizes and unsupported sizes; compare all reachable branch edges with a path-removal oracle independent of the production algorithm.

Run the owner regression natively in isolated Linux ARM64 using existing guarded caches. Review the source changes, then build and qualify the actual replacement producer before any new Node performance conclusion. Preserve the previous producer/evidence. Rerun the same full public-read workload and report startup separately from execution, with before/after absolute metrics and uncertainty. No speedup, Node ratio or completed optimization is claimed until that evidence exists.

The existing emitted-native backedge callbacks use their own current index-order heuristics. This change preserves those callbacks and changes only the checked dispatcher's existing dominance-based feedback ownership. It does not claim that all native feedback definitions have been unified. The shared plan facts can be evaluated for those consumers in a separate semantic change.
