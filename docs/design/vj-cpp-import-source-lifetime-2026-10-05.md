# C++ imported source lifetime

## Status and scope

Design for the current C++ compiler module loader. This is a correctness gate
for incremental product integration, not a performance result or a Rust change.

## Observed root cause

`module_loader_load_source` creates an independent arena for each source module.
`module_loader_free` destroys cache indexes and worker-loader arenas, but never
retires those independent source arenas. Successful analyzers are published on
modules; failed analyzers are not recorded for destruction. Cache replacement
and shallow-interface promotion can also hide previously created objects.
Consequently cache membership cannot represent allocation ownership.

## Mature mechanism and alternatives

[Clang ASTContext](https://clang.llvm.org/doxygen/classASTContext.html) retains
AST/type storage in a context allocator and separately registers destruction
for nontrivial objects. VJ can use the same separation without introducing
per-node reference counting. Freeing cache entries is rejected: cache entries
can borrow CLI objects, be replaced, or point into another worker's arena.
Sharing every AST node individually would add ownership complexity and cost
without changing the required source-generation lifetime.

## Ownership and invariants

- Each mutable loader records every module it constructs before cache publication.
  A source record owns its module arena. A CLI record owns only its module's
  export table; its analyzer, AST and loader arena remain borrowed.
- Source parsing uses ParserSessionGuard so the LLStar parser destructor runs
  on parse failure and success before its storage disappears.
- Every successfully constructed source analyzer is registered immediately,
  including analyzers that later fail checking or are superseded by promotion.
  Destructor registration storage is allocated before analyzer construction.
- Records are linked bump allocations in the loader arena. Registration is
  constant time, checks allocation failure, and does not clone cache history.
- Read-only views borrow records and never retire them. A view must be destroyed
  before its mutable loader. Existing compilation workers must be joined before
  loader retirement; destruction is not concurrent with checking or publication.
- Source references pin CheckedSourceOwner, which owns the root analyzer/loader.
  Checked graph borrowers retire first, then loader-owned analysis and storage,
  then the root type context and arena. No language effects precede checking.

## Retirement algorithm

Retirement has two passes across the loader's hydration-owner tree. First run
all registered analyzer destructors and release each constructed module's export
table while all source arenas are still live. Then retire indexes, worker loader
storage and owned source arenas. The generic `module_free` continues to release
only the module export table; it cannot destroy a borrowed analyzer or arena.
TypeContext currently owns only arena allocations; analyzer destruction precedes
bulk storage release. Cache list growth must use its owning arena rather than
untracked heap arrays.

## Failure and migration

Allocation failure before ownership publication releases the just-created table
and arena. Parse/semantic failures retain diagnostics until loader destruction,
with registered resources still owned. Loader creation must reject incomplete
cache/maps/loading-stack allocation and release partially created heap owners.
No Rust files, language semantics, execution selectors or standard-library APIs
change. The loader owner is replaced directly; no compatibility adapter remains.

## Acceptance

Use the normal C++ frontend suite to check real imports, transitive static
checking, accepted-reference survival after index closure, cache replacement,
parse and semantic failures, borrowed CLI entries, read-only views and repeated
retirement. Rebuild the owning compiler source, review the destruction order,
and record exact commands and results in compact evidence. Source correctness
is not proof of Node startup/throughput improvement or full product cutover.

## Product disposition

This belongs in the compiler core. Backend and automation sessions need bounded
source-generation lifetime and reliable error cleanup. Explicit ownership makes
agent diagnosis and repair local to one boundary. Cost is two small linked
records per checked module plus linear retirement; normal request execution
performs no new ownership bookkeeping.

## Implemented and qualified scope

The loader now uses independent arena-backed module/analyzer ownership records,
two-pass source retirement, ParserSessionGuard and arena-owned cache list growth.
Final-source qualification passed the normal frontend executable and five actual
selected-library executables. Regressions cover cache replacement/expansion,
parse/semantic failures, views, repeat retirement, borrowed CLI registration and
retained checked-source references. Source review found the missing parser
destructor; it was repaired and re-reviewed. No performance claim is made.

Evidence: [final-source acquisition](../plan/evidence/cpp-import-source-lifetime-v3-2026-10-05/README.md) (unavailable).
Hydration-worker retirement order is source-reviewed here; this new fixture does
not separately exercise parallel hydration. Allocation-failure injection and
whole-process leak profiling are not part of this qualification.
