# VJ Optimized Tier Redesign

## Finding

The current optimized tier creates another `ComponentBaselineCode` for the
same checked program. It does not change the checked CFG, call ABI, frame
layout, or native lowering. It is therefore a second baseline code owner, not
an optimized tier.

The ordinary VJ Blog diagnostic measured 5,085 native entries averaging 28.33
budgeted instructions. A second baseline owner cannot remove that fine-grained
entry pattern.

## Design decision

The optimized tier must be a distinct lowering over the same immutable checked
program contract. It may change representation and inline authenticated direct
calls, but it must preserve:

- canonical function and package identities;
- typed value and ownership rules;
- precise root maps at calls and safepoints;
- explicit host, allocation, cancellation, failure, and shutdown exits;
- a baseline reconstruction point for every guard and deoptimization exit;
- one invalidation key covering the checked program, dependencies, target ABI,
  and optimization assumptions.

The baseline tier remains the semantic fallback. Optimized code is published
only after its frame descriptors and deoptimization metadata are complete.

## Mature-runtime mechanisms adopted

- HotSpot and V8: profile-guided inlining with explicit deoptimization frames.
- LLVM: one canonical CFG and summary-driven lowering rather than a second
  semantic interpreter.
- LuaJIT: guarded trace regions with side exits to the baseline frame.
- Rust and Swift: ownership and borrow boundaries remain explicit across
  optimized calls; representation changes cannot create hidden copies.

## Implementation order

1. Add an immutable optimized-lowering artifact containing direct-call inline
   plans, frame maps, root maps, and deoptimization records.
2. Inline only authenticated synchronous calls whose effects and ownership are
   proven; keep async, blocking, allocation-sensitive, and indirect calls as
   explicit exits.
3. Execute the artifact through the same checked value and host boundary ABI.
4. Verify baseline reconstruction, GC roots, cancellation, failure, and
   shutdown before enabling promotion.
5. Compare native-entry count, total admitted instruction budget, exclusive
   native CPU, and response equivalence on the fixed VJ-only diagnostic.

No Node.js comparison is valid until this correctness gate passes and the
optimized tier is no longer an alias of the baseline implementation.
