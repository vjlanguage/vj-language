# Backend application and Server boundary

`backendBoot` is an experimental VJ source package, version 0.1.0. It composes
ordered Router/Application middleware and typed plugin scopes; `std.http` owns
listener and request lifetimes. This is the qualified native ARM64 macOS scope,
not a commercial release or full Express conformance claim.

## Owners

- Public listener types and methods: `engine/stdlib/std/http.vj` and
  `engine/stdlib/std/httpTypes.vj`.
- Router, Context, continuation and mount behavior:
  `vj_packages/backendBoot/src/types.vj`, `application.vj`, and `dispatch.vj`.
- Plugin acquisition and reverse cleanup:
  `vj_packages/backendBoot/src/plugins.vj`.
- Package metadata and public module exports: `vj_packages/backendBoot/vj.json`.

## Verified scope

The [release gate record](../plan/evidence/vj-http-server-release-gates-2026-12-05/README.md)
reports 80 Server lifecycle cases across workers 1–4 in source and checked
program modes, plus 20 default-reactor cases, ordered TCP routing, dispatch,
package HTTP/startup failures, disconnect/drain, and a clean extracted-source
consumer. The records retain the target, selected build, input snapshots, and
runtime outputs. The package source and checked-program gates are distinct
from the native Server matrix.

The [package acceptance plan](vj-backend-boot-framework-proposal.md) describes
the Router/Application surface, measured sequential overhead, and remaining
distribution and conformance work. Full Express route grammar, automatic
failed-Task forwarding to package error middleware, cleanup-failure aggregation,
other targets, public registry publication, minimum-toolchain enforcement, and
representative concurrent capacity remain outside the verified scope.

The [qualified package contract](../plan/evidence/vj-http-server-release-gates-2026-12-05/backend-package-contract.md)
retains public types, ownership and data flow, failure behavior, version strategy
and executable phase commands for the pinned sources. The
[architecture experiments](../plan/evidence/vj-backend-boot-architecture-experiments-2026-12-05/README.md)
also retain an optional-Resource lookup closure that passes checking but fails
checked-CFG result-root admission. The bounded registry comparison does not
qualify that optional lookup interface.
