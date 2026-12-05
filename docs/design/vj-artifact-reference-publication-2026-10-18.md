# One artifact body and reference publication boundary

Status: historical implementation checkpoint. The source links below describe
the retained publication path.

## Evidence and design comparison

The v10 source control returns OLD, but ordinary checked-package construction
fails with `function value has no exact authenticated package reference`.
The preceding lambda-prefix audit retains commands, exact producer and inputs.
The CLI artifact writer first forces source bodies directly, publishing no
supplemental logical reference rows. Normal component demand publication owns
those rows, and the artifact encoder already requests complete component bodies.
The alternate source step is unnecessary and makes valid cross-package code fail.

[LLVM's LTO design](https://llvm.org/docs/LinkTimeOptimization.html) shares symbol
resolution with the linker and preserves externally required symbols across
optimization. Its alternatives discussion identifies duplicated symbol authority
as a maintenance and synchronization cost. VJ adopts that ownership principle:
artifact production consumes its existing checked component publisher. It does
not duplicate reference reconstruction in a package-only pass or waive admission.

## Boundaries and invariants

Freeze the source into the common component first. Ordinary encoding asks that
component to publish complete bodies and logical caller/target proofs. Before
AOT optimization, complete bodies through that same component; optimize the
canonical source, preserving its actual linked metadata exports and stable IDs,
rebuild relocations for rewritten instructions, refreeze, and emit native code.
No second runtime, selector, eligibility cache or fallback is introduced.

Every complete cross-package function constant has an exact checked reference.
Export context/name/overload/target rows survive optimization, including exports
owned by linked dependencies rather than the local source catalog. Physical
rewrites cannot change semantic target IDs. Existing artifact decode, type,
closure, producer and host-effect guards remain strict. Ordinary source run
remains lazy; only explicit package production requests body completeness.

## Lifetimes, concurrency, failure and migration

The synchronous artifact entry borrows the caller's source for its full duration.
The initial component and optimized owner retain their generation/source lifetimes
until replacement component creation succeeds. Existing body-job transactions and
locks publish immutable bodies and proofs; no new concurrent ownership is added.
Preparation failures occur before the artifact writer. The CLI publishes the
artifact and its source manifest in separate steps. A manifest write failure
can therefore leave an artifact file even though the command reports failure.
Adjacent reuse requires a matching manifest on the next launch.
[Artifact writer](../../engine/cpp/src/cpp_product_artifact.cpp) ·
[CLI publication order](../../src/main.cpp)
No format change is required: canonical exports and reference rows already have
wire representations. A changed executable producer invalidates older packages;
retain the old producer/artifacts and all failed acquisitions as historical data.

## Acceptance and product disposition

First retain ordinary source success/package failure and an optimized-export
preservation failure. Then qualify source/program/AOT for a real declared
cross-package graph, canonical export lookup before/after optimization/codec,
semantic executable package pairing, stale-manifest rejection and valid refreshed
packages. Retain before-effects errors, exact inputs and all raw outputs. Run
Fast/Safe product/runtime and representative application gates after changes.

This benefits backend/automation package deployment and agent repair by making
all product modes share one proof-producing boundary. Placement is artifact
orchestration plus immutable optimized metadata publication. Complexity removes
an alternate production step; numeric startup/runtime improvement stays unknown.
No Node comparison may run before complete replacement correctness.

## Retire the alternate source materializer

The ordinary source/program/AOT CLI cases now pass through the component publisher.
The standalone source materialization helper has no remaining product caller;
remove it and move its two owner/lifetime regressions to the common component
boundary. Per-body publication already updates compact storage/root facts, and
the artifact encoder retains full certificate admission. Keep the separate
transactional certificate-refresh primitive used by admission-failure tests; it
publishes no bodies and is not an alternate execution owner.

## Historical application-provider failure

`cli-v1` passes source, ordinary program/AOT construction and execution, then fails
at valid explicit application-interface execution before the manifest mutation.
The checked graph carries `semantic_pack_owner_path` for nonstandard modules,
but `compile_checked_graph` loads only one optional standard artifact and performs
all external registration under that branch. The semantic owner is present;
the executable provider is absent. Do not relabel that declaration as source,
substitute an environment selector, or count manifest-only invalidation as tested.
The retained compiler collects provider paths from graph nodes with authenticated
executable owners, canonicalizes the paths, and rejects conflicting file identities.
The fixture includes stale, refreshed, and nested application providers.
[Provider discovery](../../engine/cpp/src/cpp_product_compile.cpp) ·
[Publication fixture](../../engine/cpp/tests/artifact_reference_publication_test.py)

Scoped review also finds spelling/path-stem fallbacks in execution-instance
external alias lookup. The general provider boundary must register exact canonical
aliases and retire these fallbacks, rather than use them to compensate for a
missing provider. Their presence is a confirmed authority-design risk; no new
wrong-output acquisition for that particular fallback has been established here.
