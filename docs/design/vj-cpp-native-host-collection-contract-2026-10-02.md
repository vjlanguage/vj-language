# Native Host Collection Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: selected C++ implementation boundary; benefit unmeasured.

## Confirmed mismatch

The product scheduler sets host_calls_may_collect to false and collects between
execution turns. ValueStore allocation does not trigger collection. Product
host dispatch delegates value, record, optional, string, JSON, database,
filesystem, HTTP, and task operations without invoking the collector. Nevertheless
StrategyCallExecutor flattens interpreter roots before every compiled call and
native root dispatch flattens parent frames before every host call. Current
request samples observe those operations. Their full CPU contribution has not
been isolated; no speedup estimate is asserted.

## General ABI contract

Execution-context ABI v3 adds host_effects and a zero reserved word. Zero effects
is the safe default: host callbacks may collect, and roots remain published.
VJ_CPP_HOST_EFFECT_NO_COLLECTION explicitly guarantees that the complete callback
and all synchronous reentrant work cannot initiate collection until native
execution returns. Allocation is allowed. The promise applies to every callback
reachable through this execution context, not to a benchmark route or chosen
function name. Embeddings that cannot guarantee it must keep zero effects.

Native frames inherit the same effect contract and callback dispatcher. The
initializer validates ABI size, effects and reserved fields and selects the
appropriate dispatcher. Collecting dispatch retains existing parent-chain root
materialization; noncollecting dispatch supplies no roots. StrategyCallExecutor
materializes interpreter roots only when collection is possible. Safepoint metadata
and scheduler collection between turns remain intact. Unknown effects and old
context layouts fail, rather than selecting a compatibility path.

The C ABI cannot enforce arbitrary external callback code; falsely declaring a
collecting or collector-reentering callback noncollecting violates the embedding
contract just as retaining a borrowed root span does. The ordinary product must
prove its declaration from owned host implementations and lifecycle tests. A
future allocation-triggered or reentrant collector must change this owner contract
before becoming reachable from these callbacks.

## Mature implementation comparison

[Go's marking implementation](https://go.dev/src/runtime/mgcmark.go) defines
stopped/scannable stack conditions for root scanning. [LLVM GC documentation](https://llvm.org/docs/GarbageCollection.html)
describes root reporting and safepoints; a root chain has a scanning contract,
not a requirement to flatten it at every foreign call. VJ borrows explicit
collection boundaries, not Go's concurrency algorithm or LLVM's complete GC
strategy. VJ currently collects on its single scheduler owner between turns.

## Verification

Check default collecting root publication through nested native calls, explicit
noncollecting root omission, missing-root-source avoidance only for the declared
effect, malformed ABI/effects rejection, unchanged failure/result encoding,
standalone AOT context initialization, and all five product flags. Retain current
products for controlled old/new comparisons. Run ordinary source correctness,
lifecycle and equivalent 19-path load gates, then publish separate startup,
throughput, p95, CPU and RSS results. Microbenchmarks and profile counts are not
end-to-end performance evidence. Full application and long-run acceptance remain
required beyond this stage.
