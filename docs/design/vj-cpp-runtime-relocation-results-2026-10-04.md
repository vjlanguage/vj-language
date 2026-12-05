# Selected C++ runtime relocation

Status: native macOS ARM64 relocation evidence. Formal product release acceptance
and the default-owner switch remain pending. Standard-library inventory is
unchanged; its redesign is deferred until engine product integration is complete.

## Implemented owner

`stage_cpp_runtime.py` consumes `cpp_release_content.py` for required CLI, server,
provider and the 21 selected standard-library source files. It requires an
explicit source root, strategy, startup policy, native target and source layout.
It creates a fresh destination, reads the Mach-O dependency closure, copies
non-system dependencies, rewrites loads to loader-relative paths and signs the
resulting images. The two CLI names publish the same finalized image.

The checker validates exact file identities, declared contents, architecture,
signatures, dependency containment and actual CLI strategy/startup identity.
It rejects symbolic links, special filesystem entries, ambiguous source search
paths and conflicting canonical dependency origins. This stage is explicitly a
runtime relocation scope. The formal release checker verifies it and rejects
formal release acceptance until the remaining product gates are satisfied.

This owner currently qualifies native macOS staging only. It does not implement
Linux or cross-architecture relocation, developer signing, notarization,
checked-program artifact loading, interactive execution or debugging.

## Validation and evidence boundaries

Four relocation component tests and four existing content-contract tests pass.
They include independent-signing alias divergence, identical-byte dependencies
with different canonical origins, special filesystem entries, source preservation,
ambiguous rpaths and fresh-destination checks. Generic and Python reviews approve
the final stage owner and tests after both validation findings were fixed.

Actual checks use a fresh native-baseline/eager product. Ordinary source execution
runs a database application that exercises writes, failure-as-null, transactions,
rollback, commit, queries and close. An uncalled invalid function is rejected
before the output effect. A separate loader process resolves the provider ABI
query and a transitive zstd symbol to the staged files using `dladdr`. That smoke
check does not claim the database application's direct baseline loaded LLVM.

The final bounded acquisition stores command identities, PIDs, raw outputs,
terminal status and process-group retirement checks in
[its evidence directory](../plan/evidence/cpp-runtime-relocation-bounded-2026-10-04/) (unavailable).
Both its installed prefix and application working directory are outside the
checkout. The environment excludes repository, standard-library and dynamic
library overrides. External uncatchable termination of the acquisition driver
is outside the cleanup guarantee; this is a bounded smoke acquisition, not a
sustained benchmark harness.

Earlier stages and acquisitions are retained. The first staging failure was
CLI alias signature byte divergence. Subsequent diagnostic assumptions incorrectly
required the database app to load the optional provider, then relied on a loader
log that the system Python process did not emit. The corrected symbol-address
check provides explicit provenance. Earlier smoke captures lack confirmed group
retirement and are supporting raw records only.

No new performance result is claimed. The accepted comparative matrix remains
bound to its original source and products. No percentage of production cutover
completion is assigned.

## Remaining integration

1. Bind each release target root to authenticated build configuration and inputs.
2. Route selected content through actual formal packaging and extraction gates.
3. Replace the remaining public interactive/debug execution owners.
4. Establish applicable artifact admission and representative workload acceptance.
5. Switch the default owner only after the delivered product passes its gates.

Deployment and verification benefit backend and automation users. Ownership is
in build/release tooling; this does not add a language feature or change standard
library semantics.
