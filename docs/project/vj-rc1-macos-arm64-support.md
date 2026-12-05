# VJ v1.0.0-rc.1 macOS ARM64 support

This declaration applies to the local macOS ARM64 release candidate built for the
macOS 11.0 deployment target. The [conformance replay](../plan/evidence/ga-modules/release-gates/L02/macos-arm64-rc1-clean-conformance-20261119/conformance-index.json) (unavailable)
identifies the exact archive, executable and fixtures.

## Language and package behavior

- Admission checks reachable imported bodies, including uncalled bodies, before
  entry effects and checked-program publication. It rejects duplicate match
  bindings and non-exhaustive matches.
- Packages resolve declared public exports and private relative imports from the
  same package. They reject undeclared dependencies, unexported subpaths and
  relative imports that escape the package.
- The installed standard-library interface pack supports the Task.close control.
  Explicit semantic-pack admission rejects the unresolved-import control.
- Typed integer arrays support append and indexed reads. Local record copies
  can change independently. Immutable parameters reject field mutation.
- Hot shared tasks start at creation. Repeated awaits observe the same settlement
  and one durable update.
- The checked SQLite paths cover query, close, commit, rollback, optional
  failure results and reuse after transaction retirement. A failed awaited query
  stops the tested continuation.

The case index gives the source, checked-program and AOT result for each language
behavior. Package discovery and interface-pack controls use the installed CLI.

## Public standard-library surface

The [export catalog](../plan/evidence/ga-modules/release-gates/L03/arm64-cad31dd-public-export-coverage-20261119.json)
enumerates the 174 names in 23 modules. Candidate probes verify that each name
imports from the installed package and that the missing-export control is rejected.

The runtime matrix covers bytes, monotonic clocks and suspension, UTC date-time,
environment mutation, filesystem operations, GC diagnostics, HTTP type identity,
Task.close, task ordering, JSON ingress and object lookup, cryptographic ingress,
database execution, Markdown rendering and URL query decoding. The matrix records
the specific operations exercised and the installed package-source isolation check.

## Qualification boundary

This is a correctness declaration for the identified local candidate. Formal
release identity and source provenance are tracked by the release inventory.
