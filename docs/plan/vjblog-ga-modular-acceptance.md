# VJBlog GA Module Acceptance

The GA entry point is split into 44 independently selectable acceptance modules:
37 VJBlog product modules plus one module for each Express/Blog workload and
source/program/AOT execution-lane pair, plus one comparison module that consumes
the six accepted service receipts. A lane/workload result earns its own receipt;
it does not claim cross-lane equivalence. The comparison module verifies the
canonical responses and Blog database state without repeating those workloads.
Schema lifecycle now has separate source and program receipts. Publish worker
and host-effects checks each have independent source, program and AOT receipts.
Their owner scripts require one explicit lane before creating scratch state or
running a producer. Each module creates its own runtime root, runtime cache and compiled
program artifacts.
The public API HTTP contract has ten scenario receipts. Each scenario starts its
own server against a private database and exercises only its selected request
path; its scenario implementation is fingerprinted separately from the common
HTTP harness, so a change to one case does not invalidate the other nine. The
HTTP script rejects a missing scenario selector before starting a server.
Package checks fingerprint the tracked path inventory and the file contents they inspect,
so editing an unrelated integration case does not invalidate release or npm
package acceptance.
The API import boundary, operations recovery and checked route boundary are
also independent modules. The route-boundary module builds its API and migration
artifacts under its own scratch root and holds its own leased port; it does not
reuse or overwrite `vjblog/.vjbuild` artifacts.
React client API contract, runtime configuration and build checks have separate
receipts and private dependency installs. JWT HTTP integration and the
source-level token/security contract have separate runtime and source-only
receipts. Publish-worker loop coverage has one receipt per execution lane.
`run_ga_module.py` keeps each module's owner files, source roots or VJ entrypoints,
executor, test lane, Make target, runtime dependency and module-specific contract version
together in one catalog entry. The selected executor runs from that same entry;
there is no second module-ID-to-command table to drift from the acceptance target.
Every lane or case split must also have an owner file that consumes the declared
selector and selected value. The runner rejects a catalog split whose execution
boundary is not connected to a fingerprinted owner, so it cannot earn a receipt
by rerunning an unselected matrix.
Service correctness receipts are scoped to a single workload and execution lane.
The lane runner builds only that workload's program/AOT artifact and skips
cross-lane comparisons when only one lane is present; a single-lane pass cannot
be mistaken for equivalence evidence.
Dependent module fingerprints include their prerequisite fingerprints transitively,
and a dependent receipt is current only while every prerequisite receipt remains
current. The runner checks those prerequisites before reusing a dependent receipt.
Changing a lane workload or losing one of its accepted receipts therefore also
invalidates the cross-lane equivalence result instead of leaving a stale pass counted.
VJ entrypoints are fingerprinted through their transitive
local-import closure, so a source edit invalidates only modules that consume
that file. A shared dependency correctly invalidates each module whose closure
contains it. A catalog invariant rejects duplicate IDs or missing execution targets,
so progress identity cannot silently fall back to a broader source boundary.
JavaScript owner entrypoints include their transitive relative static imports.
Python checker owners include their transitive local imports under the
product-check, release-build, library, maintenance and unit-test roots.
Path-based dynamic loads and shell helpers sourced by a module remain explicit
owners in the module catalog. The npm inventory module fingerprints the package
tree because npm's file selection and forbidden-file checks both depend on its
contents. A module's contract version advances only when its execution or
acceptance contract changes; unrelated receipts remain valid.
Run `make check-vjblog-ga-list` to list them, or run exactly one with
`make check-vjblog-ga MODULE=<id>`. `make check-vjblog-ga-module MODULE=<id>`
is an alias for the same single-module entry point. The runner rejects batch
execution; it never builds a shared producer or runs another module in the same
invocation. `FORCE=1` reruns only the selected module. `make
check-vjblog-ga-status` reports accepted modules for the selected producer.
Each module invocation consumes the selected existing ReleaseFast producer and
never rebuilds it. Set `VJ_ARTIFACT_ROOT` to pin a specific producer; build
explicitly before selecting a runtime module if no producer is available.

Each invocation owns a temporary directory, home directory, XDG directories,
`TMPDIR`, Python bytecode cache, npm cache and user/global npm configuration. The runner removes
inherited `VJ_*`, `VJBLOG_*`, npm and XDG overrides, plus shell, Make, Node and
Python startup/control overrides that can change how a module executes. Runtime
modules pin `VJ_ARTIFACT_ROOT`, `VJ_BIN` and `VJ_CANDIDATE_BIN` to the same
selected ReleaseFast producer so a package `.env` cannot switch binaries. Runtime data,
cache, adjacent-artifact policy, evidence directories and HTTP ports are module-scoped.
Client checks copy only
the client tree and install their own dependencies; they do not share
`node_modules`; ambient `VITE_*` build overrides are cleared so the client build
uses its checked-in configuration contract. The checked API and migration artifacts for the startup and
route-boundary modules are built under their module's temporary directory. Package publication and
onboarding checks fingerprint the distributable package; source/program/AOT
server checks fingerprint their explicit entrypoint closures and contract
fixtures; frontend checks fingerprint the client tree; synthetic package
resolution checks fingerprint their check implementation only. The product
runtime is a shared, immutable input identified by its target namespace and
SHA-256. Each module has a separate lock, so duplicate invocations of one module
serialize while different modules can run independently. Result and receipt JSON
are written by atomic rename, so concurrent status readers never see a partial
acceptance receipt. GA producer builds remain guarded by the existing
target/configuration build lock; module checks do not rebuild or mutate that
shared producer.

Modules that bind TCP ports hold cross-process port leases for the complete
module run. Concurrent modules therefore cannot be assigned the same port by
the runner's free-port probe-and-close window; the lease is released when the
module process exits. All six service-correctness lane modules declare the
port variable they lease, and the service checker consumes that assigned value
for its Express or Blog server. The runner rejects an undeclared lease request,
so a service test cannot silently fall back to an uncoordinated port while
running under the GA module harness.

A successful module writes one result and one identity-bound receipt under
`docs/plan/evidence/vjblog-ga-modules/`. Modules that execute VJ use the exact
target namespace and producer SHA-256; source-only package and client modules
use the source-tree identity. The status total combines those module-specific
identities. A source-only pass remains valid across runtime rebuilds when its
module fingerprint is unchanged. Only a new valid receipt increments the
count; unchanged accepted modules are reused instead of rerun. A changed module
input creates a new fingerprint and requires a fresh pass. Previous server
receipts from the broad source-tree boundary remain reusable only while that
entire former input tree and the module's owner files still match their stored
fingerprint; after the first affected source change, the narrower closure
controls re-acceptance. A failed run retains
its command log and failure result.
Runtime-dependent receipts include the exact producer SHA-256. Modules that do
not need a runtime artifact are recorded against the source tree. This module
count is an execution-progress measure; it does not replace the canonical GA
gate ledger or qualify a release candidate by itself.

The runner contract version participates in every module fingerprint. Setup or
execution failures retain a failed result and log and attempt to remove the
module scratch directory; cleanup failures are logged and fail the module.
Failed modules never write an acceptance receipt. Changes
to isolation or execution semantics therefore invalidate prior receipts and
require each affected module to pass again before its individual `+1` is earned.

The separate complete-correctness HTTP drain matrix also accepts `--lane` and
`--case` selectors, so one source/program/AOT scenario can be acquired without
running the other eight. A selected slice records a module-scoped status and
cannot satisfy the complete-correctness gate, which still requires all nine
VJ/Node pairs and the current prerequisite gate and seed. These slices are not
included in the 41 VJBlog GA receipts; that gate has a separate acquisition
manifest and owner.
