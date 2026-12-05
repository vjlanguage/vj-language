# Incremental submission publication proposals

<!-- VJ-DOC-SCOPE: candidate; reviewed 2026-12-05 -->

Public incremental source admission and REPL integration are absent from this
checkout. `ComponentProductSession` executes an already checked program; it has
no cross-catalogue `PreparedSubmission` transaction. See the [current owner
map](vj-cpp-incremental-frontend-owner-design-2026-10-04.md).

The aggregate-layout lease described below is implemented independently and
has a registered focused test. The combined code/global/Task/literal-root
transaction remains a proposal. Queue, REPL, frontend, and scheduler steps below
are not implementation requirements or acceptance results.

## Aggregate registration publication boundary

The checked aggregate-layout binder now exposes preparation and commit through `CheckedAggregateLayouts::prepare`; one-shot `bind` uses the same lease. A product-wide code/root publication transaction is still absent. No application hotspot or performance gain is claimed.

The lease stages descriptors and identities privately, reserves capacity, and publishes them on commit without allocation or callbacks. Existing one-shot binding uses the same transaction.

A ValueStore owns an append-only immutable aggregate catalogue. One pending layout lease excludes every other layout registration; existing heap values and accepted layouts remain usable. Candidate IDs cannot construct runtime values before commit. The store outlives its lease. A committed lease releases exclusion and may outlive a later pending lease without unlocking it. Preparation validates recursive and cross-kind edges against the accepted prefix plus the exact private tail, stages descriptor storage and returned IDs, then geometrically reserves catalogue capacity. Commit moves only staged descriptors into reserved storage. Failure preserves accepted count/IDs/values; private capacity growth is allowed.

This component does not freeze general heap allocation or collection, and it does not coordinate code revisions, scheduler state or literal roots. Session type remapping and accepted frontend scopes remain separate boundaries.

The registered focused test covers recursive Record/Array/Variant references, wrong-kind and duplicate-tag rejection, invisible candidate IDs, abandonment, nested registration rejection, scalar allocation failure, allocation-free repeated commit, old values, checked-layout binding, and committed-lease lifetime. Combined scheduler/product publication has no acceptance evidence.

## Literal roots in combined submission publication

The scheduler's accepted persistent roots are populated only at initial heap attachment. New STRING_CONSTANT instructions hold heap handles, but a newly prepared activation has not loaded them into live slots. Collection between commit and first execution therefore needs the candidate literal pool in the persistent root catalogue. Registering roots later is unsafe, and the existing host-root setter is correctly excluded while a scheduler lease is pending.

The combined lease will validate owned String roots, privately copy the candidate root tail, and reserve persistent-root storage and an owned-handle index. Materialized candidate string constants must name a supplied root or an already accepted persistent heap root; otherwise admission is rejected. The accepted index avoids scanning the complete literal prefix per new constant. Preparation may increase capacity but publishes neither roots nor index membership. Commit appends the reserved root tail and merges preallocated index nodes alongside code/global/Task publication, without allocation, callbacks or execution. Abandonment removes the private root tail and code revision; unreferenced preparation-created strings remain ordinary tracing-heap garbage, reclaimable at the next owner collection. Layout IDs are permanent catalogue entries and require their separate explicit transaction.

Literal pool binding allocates immutable strings before this synchronous lease. The enclosing product owner performs no collection or user callback during preparation and retains the bound instruction buffers until code preparation has consumed them. Accepted roots remain pinned for accepted code lifetime, including constants in currently inactive functions. General host roots retain their separate lifecycle. The existing immutable initial constant pool remains valid; old roots are not copied per submission. Source-pool ownership and session type/function/global remapping remain subsequent product integration boundaries.

Acceptance must reject foreign/non-String roots and missing constant coverage, preserve the old root catalogue on rejection/abandonment, forbid collection during a pending lease, demonstrate successful collection before the first instruction executes, and retain accepted inactive-code constants after the root result changes. Scalar allocation failure and no-allocation commit remain required. These are correctness gates, not performance results.
