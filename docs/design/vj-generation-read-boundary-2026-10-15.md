# Checked generation read and refresh boundaries

Status: recorded before implementation, 2026-10-15.

Confirmed source root: component freeze already holds body/type publication
locks, but publish_linked_packages reads borrowed package tables and transfer
facts without them. republish_optimized copies owned tables or links local
owners without protection. materialize_all_bodies_for_artifact reconstructs
facts outside the body lock, commits only transfer facts under a separate lock,
and updates aggregate layouts/scalar storage outside that commit. Concurrent
lazy publication can replace vectors or expose mixed derived facts.

Baseline: previous function-reference cohort is verified current. Add active
regressions holding the existing publication_view while linking or optimizing
on another thread. A tiny checked two-package workload is a synchronization
oracle, not a runtime benchmark or Node comparison. Cost and speed remain unknown.

Compare immutable deep snapshots (more canonical IR copies), versioned optimistic
reads (cannot safely read reallocating C++ vectors), and an ordered owner read
scope. Choose ordered scopes using the existing publisher locks, with no extra
body cache or full-graph snapshot. Multi-owner scopes sort/deduplicate source
addresses using std::less, then take each body's mutex before its facts mutex.
Single-owner refresh follows the same order.

LLVM documents isolation of independent LLVMContexts and synchronized access
when one context's IR is mutable. JVM happens-before rules establish visibility
through lock/unlock. VJ applies shared-owner exclusion, not Java or LLVM ABI:
https://llvm.org/docs/ProgrammersManual.html#achieving-isolation-with-llvmcontext
https://docs.oracle.com/javase/specs/jls/se24/html/jls-17.html#jls-17.4.5

Invariants: tables/facts are borrowed only while source locks are held; package
counts, signatures, identity and checked type graph remain fixed after source
publication. Only matching retained source-owned table pointers gain locks; raw
embedding input remains caller-owned immutable data. Duplicate source pointers
are locked once. No compiler lowerer, host effect or runtime callback runs under
the read scope. Diagnostic profile callbacks stay outside added read scopes.
Snapshot/link outputs remain private until their checked publication completes.
Readers may see a lazy or complete generation, never a partial replacement.

Lifetimes: retained package_sources pin each owner; guards live only during
copy/link and certificate consumption. Linked outputs own their relocated data.
Refresh prepares transfer/layout/scalar facts before a single nonallocating commit
under body and facts locks; failure leaves the old facts intact. Allocation or
lock failure releases already acquired guards through RAII. No fallback adapter,
new selector, duplicate runtime or tier eligibility cache.

Migration: synchronize borrowed linker inputs, source copy/optimized linkage,
and complete admission refresh. Read target async shape from optimized canonical
output rather than an unlocked mutable package row. Release multi-owner scopes
before diagnostic callbacks and output admission. Fixed owner catalog counts
remain safe to inspect after release.

Acceptance: red lock-boundary regression; guarded two-package linking and single/
linked optimized republication; reversed dependency order; duplicate owners;
allocation/retry releases locks; refresh transactional checks; product/GC Fast/
Safe and C++ review; ordinary product/compiler/middleware/invalidation/Blog GA;
fresh Blog source/artifact/AOT five rounds, capture/reference four lanes, JWT/SQL
and worker. Explicitly retain unverified broader lowering concurrency/portable
thread-sanitizer scope. All independent performance metrics and Node ratios
remain unknown; no new Node comparison until the complete replacement gate.

Disposition: core generation correctness for backend/automation and agent repair.
Physical local/linked canonical copies and temporary admission graph allocation
remain separate measured architecture debt.

Implementation status: scoped implementation and verification passed. Final
active tests include nonempty aggregate layout rollback,263 linking/66 refresh
allocation failures, four held-view lanes,16 reverse-order pairs, duplicate
owner rejection and32 publication races. Product/GC Fast/Safe and fresh ordinary
application gates pass; full replacement/performance acceptance remains unknown.
See the continuation ledger and generation-read-boundary evidence for exact
producer/input identities, intermediate failures and concurrency limitations.
