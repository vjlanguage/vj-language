# Retire unused parser DFA cache ownership

Status: implementation proposed after authenticated product-path baseline; complete replacement acceptance remains open.

## Evidence and root

The preceding sealed component diagnostic reports 139 leaked allocations totaling 123,600 bytes, including 67 parser cache context roots. New ordinary Fast and Safe `vj run --no-env vjblog/migrate.vj` executions complete the real schema/bootstrap work and produce valid databases. Instrumented executions of those exact producers report four leaked blocks totaling 3,680 bytes: two parser contexts with one reserved vector buffer each. The acquisition retains exact commands, source/package identities, raw reports and database effects. This is lifetime diagnostic evidence, not an application-memory or Node comparison.

`ErrorContext` stores an arena-allocated `DFACache` pointing to a heap `DFACacheContext`; parser construction reserves 64 vector entries. Parser destruction only retires parse state. Error reset drops the cache pointer. Scoped definitions/caller searches across owned implementation, headers, build files and tests find no execution caller for this cache's lookup/add operations. The private pointer never escapes the translation unit. Public wrappers expose a separately constructible obsolete cache surface. These searches do not constitute a complete interprocedural graph or establish absence of external embedding callers.

Actual adaptive grammar prediction, its active `dfa_predictions`/`dfa_hits` counters and memo-table ownership are distinct and remain required.

## Mature implementation comparison

[V8's memory work](https://v8.dev/blog/v8-lite) measures optional optimization metadata separately and defers allocating metadata until a consumer needs it. Its eager/lazy consistency checks also show why changing allocation policy must preserve compiler output. VJ has no consumer for this particular cache; lazy allocation would create an unused alternative mechanism. The selected design removes it instead. VJ still checks the full transitive static-import graph before effects; V8's lazy parsing policy is not adopted.

[LLVM's allocator implementation](https://www.llvm.org/docs/doxygen/Allocator_8h_source.html) separates slab allocation lifetime from typed destruction (`SpecificBumpPtrAllocator::DestroyAll`). A raw arena cannot reclaim a separately allocated vector buffer by discarding the arena bytes. Giving this obsolete cache another destructor owner would repair the leak but preserve unused architecture. Removing the owner has lower retained state and no unobserved lookup policy.

## Boundary, invariants and failure modes

1. Remove `DFACacheEntry`, `DFACacheContext`, `DFACache`, constructor/lookup/add/getter declarations, implementations, interop wrappers, private cache pointer and cache-only counters.
2. Do not change grammar selection, AST shape, token streams, lookahead, memoization, adaptive prediction, recovery, reset diagnostics, semantic-validation timing or checked-program admission.
3. AST/source arenas retain their existing lifetimes. Immutable shared grammar remains shared; mutable parser state remains session-local. No new global, cache, owner, selector or adapter is introduced.
4. Removing allocations eliminates their OOM and lost-owner branches; it does not claim recoverable process-wide allocation failure. Existing parser allocation failures retain their current contract.
5. Parser sessions remain synchronous and non-shared. Runtime value/GC/host-effect/scheduler/cancellation/shutdown boundaries do not change.
6. There is no runtime fallback for an unused mechanism. Existing grammar prediction still falls back through its existing exhaustive-search path.

## Migration and placement

This is core compiler cleanup benefiting backend and automation source/package compilation and giving agents fewer ownership surfaces to audit. Complexity decreases by deleting the mechanism. Removing public cache symbols/types is an intentional embedding API/ABI retirement, not compatibility preservation; no compatibility adapter is retained. There are no in-tree call sites to migrate. Out-of-tree callers are not classified and must rebuild against the replacement interface.

## Required acceptance

- Retain the exact pre-repair Fast/Safe product identities and authenticated Blog migration baselines, including valid uninstrumented exits and declared schema/seed checks.
- Run existing typed parser-session, LL(*) reset/error/recovery and statistics-enabled tests through guarded shared builds; retain failures and establish their origin before assigning acceptance.
- Rebuild/install ordinary Fast/Safe products and product/database components. Verify obsolete cache symbols and fields have no remaining owned-source references; retain actual adaptive prediction and memoization checks.
- Repeat instrumented real Blog migrations with equivalent source/data/configuration, verify database effects and parser-root disappearance. Run the maintained whole-component heap diagnostic. Any remaining leaks stay open and must not be hidden by exclusions.
- Requalify the fixed 43-case package population, ordinary service/promotion/cancellation lanes and artifact/manifest/reference controls against current producers. No historical result qualifies a changed producer.
- Byte-verify and seal raw evidence; publish exact development movement with G/B/P unchanged unless complete condition-level proof exists. All six performance metrics and Node ratios remain unknown; no Node comparison is permitted yet.

Expected verified improvement: eliminate the unused parser contexts and their reserved buffers. Startup/CPU/process-memory changes remain unmeasured. The separate linked-storage heap root remains open.
