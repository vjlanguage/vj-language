# Coordinated C++ strategy catalogue admission

Status: implemented and reviewed for registered strategy owners. Actual Tiered and Trace
component builds and execution pass. Public
session routing, five-strategy product qualification and current application
performance remain incomplete.

## Owning design

The typed program and its external execution strategy must publish the same
function indices together. Rejecting every external executor prevents persistent
sessions from using the selected compiled strategy. Updating only the typed
program leaves the executor with a stale catalogue and borrowed source tables.

A registered `FunctionCatalogueOwner` now prepares an owned append candidate
before typed publication. Registration verifies dispatch identity, catalogue size,
state layout and an idle owner. Unregistered hooks still reject append. New CFG
records and names are copied into private pinned storage; abandoning preparation
publishes nothing. All fallible preparation and reserves precede the allocation-free
commit. Invocation and nested preparation are excluded while admission is pending.
The product runner keeps the borrowed owner alive through program destruction.

Existing function indices, promotion state, compiled handles and state layout
remain fixed. Worker subsets own their reachable records. Append does not execute
initializers or user functions. A later scheduler submission uses the same accepted
program and globals.

## Graph algorithms

Initial eligibility is computed with reverse call edges and a rejection worklist.
For append, only the new tail is scanned; calls into the immutable prefix consult
its accepted eligibility. Rejection propagates to dependent callers. Eligible
recursive components stay eligible; an unsupported member rejects its callers.
Initial graph work is linear in functions and scanned instructions/call edges;
append graph work excludes rescanning the accepted prefix.

Compiler subsets use an iterative worklist and sparse visited/remapping tables,
copying reachable functions rather than allocating full-catalogue scratch tables
per root. This adopts the explicit worklist principle used in the
[Go linker's reachability processing](https://go.dev/src/cmd/link/internal/ld/deadcode.go).
VJ dispatch eligibility and subset ownership are separate contracts. Algorithmic
cost reasoning is not an application performance result. The cost of owning the
initial CFG copies still needs equivalent product measurement.

## Actual Tiered and Trace validation

Separate Release CMake builds select `cpp-tiered-jit` and `cpp-trace-jit`,
Clang and LLVM 22.1.8. Four executables pass for each strategy: strategy catalogue admission, existing strategy execution,
scheduler submission and checked function append. Each acquisition records its
binary hash, exact command, environment, exit code and process-group retirement.

The admission fixture covers preparation exclusion and abandonment, rejected
invalid references, coordinated publication, new-to-old calls, recursive
eligibility propagation, and owned input tables after caller mutation. It queues
the new entry on the existing scheduler and requires the appended synchronous
function to return through actual compiled dispatch within ten seconds. Permanent
interpreter fallback cannot satisfy that assertion.

[Build result](../plan/evidence/cpp-strategy-catalogue-admission-2026-10-04/tiered-layout-build-result.json) (unavailable)
and [four executed tests](../plan/evidence/cpp-strategy-catalogue-admission-2026-10-04/tiered-execution-result.json) (unavailable)
are component evidence. The separate
[Trace build](../plan/evidence/cpp-strategy-catalogue-admission-2026-10-04/trace-build-result.json) (unavailable)
and [four Trace executions](../plan/evidence/cpp-strategy-catalogue-admission-2026-10-04/trace-execution-result.json) (unavailable)
also pass. The Tiered build records 841 project input hashes; Trace records 839
using its disclosed extension filter. Neither reports changed inputs during its
build. This acquisition remains unsealed; complete dependency closure
and archival authentication are not yet established.

Two failed actual builds are retained. LLVM 22 uses an interned symbol-name handle;
profiling now reads it through the version's declared API, retaining the LLVM 18
branch. The isolated codegen provider also exposed an out-of-line immutable layout
reader dependency. The unchanged read algorithm is now inline in its header,
without linking mutable runtime ownership into the provider. These corrections
are included in the successful build. Earlier syntax/sanitizer diagnostics predate
them and are not acceptance evidence for this generation. LLVM 18 execution of
this generation remains unverified.

## Remaining acceptance

- Actual Native/AOT catalogue owners.
- Allocation failure across coordinated preparation/publication.
- Pending promotions and retained old compiled handles across repeated append.
- Complete source/dependency acquisition and authenticated evidence archive.
- Incremental source/type/literal/global publication and public session routes.
- Fresh five-strategy ordinary-product builds and equivalent Node benchmarks.

Backend/automation benefit: services and interactive automation can admit checked
work without rebuilding runtime ownership. Agent benefit: explicit prepare,
commit, dispatch and lifetime invariants. Placement: compiler/runtime integration,
not language syntax or standard-library APIs. Complexity cost: owned CFG storage
and coordinated catalogue publication. No Rust code or standard-library redesign
is part of this change. Post-build verification finds all 3,399 pinned Rust/Cargo
inputs unchanged; that check does not detect unlisted new files. No startup, throughput or latency improvement is claimed.
