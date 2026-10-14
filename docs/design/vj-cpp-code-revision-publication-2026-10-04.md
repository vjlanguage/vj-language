# C++ code revision and global publication

Status: implemented and component-qualified across five C++ flags and Typed
ASan/UBSan; see the [results](vj-cpp-code-revision-publication-results-2026-10-04.md).
Product qualification and equivalent application performance remain pending.

## Owning defect

The typed program and direct-call strategy currently bind their entire function
catalogue to one initial global layout. Instance expansion alone cannot validate
or execute new functions referencing appended global slots. Updating that pointer
without retaining code bindings would also attribute old compiler completions and
compiled subsets to the wrong revision.

## Selected contract

Each admitted typed function pins its immutable declaration-time layout. Body
validation uses that layout, including later materialization. Baseline completion
and continuation source binding use the function's retained layout. The program's
current layout advances only when a prepared tail commits. Initial-state tables
append zero, uninitialized descriptors for new globals; accepted values are never
copied from a live instance or replayed.

Each direct-call function pins its admission layout. Subset preparation pins the
root's layout; reachable accepted callees may be emitted with that later layout,
while their original function bindings remain unchanged. Every compiled subset
and asynchronous completion therefore retains its actual compilation layout.
Dispatch checks the function's admission authority, then selects the compiled
owner's exact layout before entering that code. Promotion must use the existing
compiled owner's layout rather than the latest catalogue layout. Existing jobs
retain immutable inputs across append.

A candidate layout must be the exact current layout or its direct append-only
successor. A combined `prepare_program_revision` authenticates the supplied live
instance against the current program layout and arena identities, stages global
storage and function/strategy work, and owns both leases. Failure abandons both.
Commit publishes globals followed by function/strategy metadata without allocation,
callbacks or execution. Serialized ownership excludes observation between these
steps. New slots remain uninitialized until ordinary submitted initializer code
runs. Sibling, foreign, skipped revisions and wrong arenas are rejected.

This is runtime catalogue publication, not yet a complete frontend submission:
nominal identity, aggregate descriptors, literals, host bindings, frontend lookup
and scheduler enqueue still require a common preparation owner. No old frontend
or VM fallback is added.

## Lifetime and failures

Program, strategy owner and instance outlive every active preparation. A cached
instance borrow cannot prepare while execution or scheduling is being driven.
Old activations retain stable function objects. Abandonment releases compiler
borrows before provisional functions and keeps current layout and visible counts
unchanged. All publication capacities are reserved before commit. Allocation
failure may grow capacity but cannot publish logical state.

## Mature mechanism

[LLVM ORC resource tracking](https://llvm.org/docs/ORCv2.html) gives compiled code
explicit ownership and retirement boundaries. VJ applies this lifetime principle
by pinning the exact compilation layout to its code owner and pending job. ORC
itself does not authenticate VJ global state; the instance's committed-layout
registry and direct-successor checks provide that separate authority.

## Acceptance

Exercise abandonment and retry, new global access, new-to-old calls, old code after
publication, two successive revisions, wrong arena/foreign/skipped layout, pending
execution rejection and preserved output, input copying and exactly-once effects.
Run across all five C++ strategies and typed ASan/UBSan. Exercise real selected
strategy compilation, including subsets containing old callees. Record exact source
and binary identities; application performance remains unknown until equivalent
ordinary-product measurements are repeated.

Backend/automation benefit: incremental executable state with atomic failure
boundaries. Agent benefit: explicit code, state and publication identities.
Placement: compiler/runtime infrastructure. Complexity cost: one shared layout
reference per admitted function and compiled owner, plus coordinated leases.
Rust and standard-library redesign remain outside this change.
