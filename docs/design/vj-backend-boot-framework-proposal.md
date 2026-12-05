# VJ backend application package

<!-- VJ-DOC-SCOPE: current package contract and qualification boundary; source-reviewed 2026-12-05 -->

`vj_packages/backendBoot` is an independently consumable source package, version 0.1.0, with an ordered middleware dispatcher and nested Router/Application scopes. It is experimental and is not qualified for commercial release. SSR, built-in rate limiting, and complete Express 5 conformance are outside the verified contract. The [Express 5 routing reference](../research/express5-routing-contract-2026-12-05.md) records the comparison behavior and pinned oracle.

## Runtime and package boundary

The selected runtime is the Zig-built C++ component runtime. Qualification targets native ARM64 macOS, ReleaseFast with LLVM. Runtime API commit is `77acbb6c`; package and pinned build commit is `bf279113`. The [qualification record](../plan/evidence/vj-http-server-release-gates-2026-12-05/README.md) and [selected-build record](../plan/evidence/vj-http-server-release-gates-2026-12-05/selected-build.json) identify compiler, sources, command and receipts. Build receipts do not constitute formal release acceptance.

`backendBoot` owns ordered route registration, middleware continuation, nested Router/Application scopes, and typed resource helpers. `std.http` owns listener admission, response transport, disconnect cancellation, and shutdown. The package re-exports `std.http.Server`; it does not own a second transport implementation. `std.httpRouter` remains an indexed dispatcher and does not provide ordered fallthrough.

The [application and Server contract](vj-backend-boot-public-server-contract.md) defines lifecycle types, request/startup/shutdown data flow, ownership and failure acceptance.

The package exports `Router`, `Route`, `Context`, `Action`, `Outcome`, `Middleware`, `Next`, `ErrorMiddleware`, and `RouterOptions`. Internal `Layer` and registration state are package-owned. `createApp` and `createRouter` return shared registration handles; later child registration remains visible after mounting. Registration is intended for application construction, and live cross-worker mutation is not qualified. `Plugin<T>` acquisition nests resources in dependency order and releases them in reverse order.

With replicated execution workers, each entrypoint constructs its own application and acquires its own plugin capabilities. Plugin values are not shared across worker heaps. Native listener groups coordinate endpoint readiness and shutdown; they do not turn storage connections or application registration into shared mutable state. This follows the ownership of a server application running separately in each worker. Resource lifetime remains explicit in the entrypoint.

## Routing contract

Each request has its own Context. Dispatch visits matching layers in registration order; Route skip advances past that Route, Router exit returns to its mount, and explicit typed failures enter later eligible error middleware. A guarded continuation rejects its second invocation before re-entering downstream code. A terminal Response ends dispatch; a miss falls through to 404.

Mount dispatch trims the matched prefix, extends `baseUrl`, and scopes parameters. Returning restores the caller's mount context while preserving intentional path rewrites. Parameter merging is optional; child names override parent names. Direct Application-to-Application mounts establish child identity and settings fallback. An Application mounted through an ordinary Router follows callable middleware behavior. Built-in Express setting rules and mount events are not implemented.

The current matcher supports literal path segments and named segment parameters, configurable case sensitivity, strict trailing slashes, and parameter merging. It does not implement Express 5 wildcard arrays, optional braces, alternatives, or regular-expression routes. HEAD falls back to GET when the Route has no HEAD handler; automatic OPTIONS returns a sorted, deduplicated Allow value including implied HEAD. These behaviors are covered by the ordered package cases.

Explicit `Action::Fail` values use package error middleware. Unexpected failed handler Tasks are converted by the runtime transport to HTTP 500; automatic forwarding of those failures into package error middleware is not supported. Client disconnect cancellation settles request cleanup and preserves service health in the package source lifecycle case.

## HTTP Server lifecycle

`std.http.listen` resolves after bind and returns a `Server` with `address`, `close`, `closeWithin`, and `closed` methods. The maintained TCP/SQLite driver passes all ten lifecycle cases with 1–4 execution workers and the default reactor in source and checked-program modes: 100 cases. It verifies assigned ports, independent and dynamic listeners, observer cancellation, drain and SIGTERM, deadlines with attached-child cleanup, bind rollback and entrypoint-return liveness.

Deadline cases commit zero writes and complete cleanup before shutdown observers. Graceful and signal drain return 201 and commit one write before storage release. Bind rollback reports the original error with positive exit, closes earlier listeners and releases each worker's storage. [Selected results](../plan/evidence/vj-http-server-release-gates-2026-12-05/selected-build.json) distinguish the full matrix from pinned-build witnesses and verify executable source equality to the pinned commit. [Failure inputs](../plan/evidence/vj-http-server-lifecycle-2026-12-05/README.md) remain retained separately.

Package HTTP, startup failure, disconnect, SIGTERM drain and ordered routing pass in both source and checked-program modes. Clean extracted source consumption also passes. HTTP records preserve measured write counts of 0 after short circuit, 1 after duplicate continuation, still 1 after async failure and 2 after recovery. [Native qualification](../plan/evidence/vj-http-server-release-gates-2026-12-05/README.md)

## Performance evidence

The paired sequential loopback benchmark compares bare `std.httpRouter` with the package and one passthrough middleware plus nested mount. Five alternating pairs used one worker, one keep-alive connection, 100 warmups and 500 measured requests per process; all 2,500 measured responses per side matched and all ten processes exited zero. Median run latency was 0.0545 ms raw and 0.1418 ms package; median p95 was 0.0624 ms and 0.1786 ms; median RSS was 26,256 KiB and 38,512 KiB. Added median latency was 0.0873 ms. This sequential result does not qualify concurrent capacity. [Raw samples](../plan/evidence/vj-http-server-release-gates-2026-12-05/overhead/results.json)

## Distribution and versions

The release payload contains `vj.json` and `src`; applications own their entrypoint, configuration, storage dependencies, and process lifetime. Export `backendBoot` and `backendBoot/plugins` as the stable module boundaries. Source distribution uses the consumer's compiler/runtime; it does not bundle another HTTP engine. The extracted-payload gate validates this boundary independently of the repository layout.

Keep the current 0.1.0 candidate experimental and pin its exact version in consumers. Version 1.0 requires the declared lifecycle and routing contracts to pass on every advertised target. After 1.0, patch versions preserve behavior while fixing defects, minor versions add compatible APIs, and major versions change public types or observable dispatch/lifecycle rules. Qualify dependency upgrades against the same failure and routing cases.

Publish the minimum qualified VJ release and exact qualification revision with each package release. The current manifest parser accepts a fixed field set and has no minimum-compiler constraint; adding an unsupported manifest field would reject the package. Toolchain enforcement is a distribution-layer requirement before general installation. Current `vjpm` supports staged sources and a focused file-backed registry validation lane; authenticated public registry publication is not a shipped release path. Source-payload acceptance does not establish public registry availability.

## Release gates

Commercial release remains unqualified pending complete routing conformance, additional supported-target qualification, registry publication and upgrade evidence, minimum-toolchain enforcement and representative concurrent workload measurements. Cleanup-failure aggregation and combined startup/cleanup error preservation remain unsupported.
