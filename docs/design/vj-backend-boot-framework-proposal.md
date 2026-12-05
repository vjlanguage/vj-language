# VJ backend boot framework

Status is proposed. The design uses the checked VJ language and currently maintained HTTP runtime. Framework release claims require the gates below.

## Decision

Build a standalone VJ source package for API services. It adds route groups, middleware composition, and typed plugin startup and cleanup to the existing HTTP stack. The service imports the package, declares its components, and owns its entrypoint. The package owns the lifecycle of resources acquired through its plugin contract. `std.http` owns the listener and transport, and `std.httpRouter` owns dispatch. The first application is a small JSON service with one public group, one protected group, and one storage plugin shared through explicit typed arguments.

Keep the initial package small enough to read in one sitting. SSR, templates, static asset serving, built-in rate limiting, authentication, CORS policy, ORM, dependency injection containers, hot reload, and dynamic plugin discovery are outside the first release. A test plugin can demonstrate authentication or request metrics without making either a core feature. Fixed transport body limits and shutdown behavior are HTTP runtime contracts.

## Evidence and constraints

| Authority | Design consequence |
| --- | --- |
| [Express 5 Router](https://expressjs.com/en/5x/api/router/) and [Pillar Router source and tests](https://github.com/pillarjs/router) | Use mountable route groups and observable middleware order as the usability benchmark. Record intentional differences in dispatch, HEAD, OPTIONS, and [asynchronous error handling](https://expressjs.com/en/guide/error-handling.html). |
| [Koa Compose source](https://raw.githubusercontent.com/koajs/compose/master/index.js) | Compare nested ordering and continuation behavior. The inspected source uses different production and development paths, so exercise production behavior directly. |
| [Fastify encapsulation](https://fastify.dev/docs/latest/Reference/Encapsulation/) and [Avvio boot implementation](https://github.com/fastify/avvio) | Scope middleware and resources explicitly. Establish a readiness boundary and release dependent resources before their dependencies. |
| [Fastify shutdown](https://fastify.dev/docs/latest/Reference/Server/#close) and [Node HTTP server close](https://nodejs.org/api/http.html#serverclosecallback) | Exercise persistent connections, in-flight requests, and cleanup over TCP. |
| [RFC 9110](https://www.rfc-editor.org/rfc/rfc9110.html) | Use protocol assertions for status, headers, and message content. Express behavior is an ergonomics and differential-test reference. |
| [Current VJ HTTP types](../../engine/stdlib/std/httpTypes.vj), [HTTP service](../../engine/stdlib/std/http.vj), and [router](../../engine/stdlib/std/httpRouter.vj) | Handlers return `Task<Response>`. Requests are buffered. Route registration accepts an array and the listener returns a task. The public router exposes whole-router middleware and delegates matching to a native index. |
| [VJBlog entrypoint](../../vjblog/api.vj) and [package manifest](../../vjblog/vj.json) | Reuse the application-as-composition-root pattern. Consult the checked package boundary before selecting an installation layout. |

HTTP interfaces were inspected at VJ revision `15ea97c8`. Compiler and runtime release status does not qualify this package or every runtime mode. Record the actual target, binary build information, release or commit, compiler flags, and execution mode for each result. Pin upstream dependency revisions before any executable comparison.

## Ownership and data flow

Use the nominal request and response types from `std.http`. A route group holds a prefix and a list of routes with optional route middleware. Application assembly produces one immutable route table. The uncompiled declaration model is available during boot. Compiled dispatch state is published once, after validation and resource acquisition succeed. Each request has its own parameters and any request-local values it needs, supplied through explicit arguments or local captures. Service-wide state belongs to the plugin or caller that created it.

Use normal VJ modules for reusable route constructors. Prefix static route patterns during assembly. Do not add a second URL parser. Keep a trailing-slash and duplicate-route policy explicit and test it against both the public matcher contract and the target host. Prefer rejecting duplicate method and equivalent path shapes at assembly, with diagnostics that identify both declarations. Run overlap and route-registration tests before expanding the route grammar.

Use the existing `Middleware = func(Handler) -> Handler` for global middleware. For route-group middleware that requires parameters, compare a route-handler wrapper with an adapter around a normal handler. The compiled chain preserves global, group, and route nesting. A short circuit skips the inner handler. The outer layer resumes after an awaited response. Specify a single continuation well enough to prove that an invalid second invocation cannot repeat a write. If VJ cannot enforce that efficiently, keep continuation misuse outside the public API by exposing bounded before and after operations, then prove that real middleware still composes. Choose the API on the evidence.

Start with explicit typed imports and closures for dependencies. A storage plugin returns a capability and its cleanup action. Pass that capability to the route constructor. Keep the startup list explicit and serial. The application owns the order, so dependencies start before consumers. This model needs neither a global service registry nor dependency graph traversal. Register cleanup as each acquisition succeeds. A partially initialized plugin cleans up acquisitions it has not transferred to the framework. One proof application must load a plugin as a separate package and compose two sibling groups without leaking middleware or request state.

## Lifecycle and HTTP behavior

1. Validate declarations before opening a listener. Check route conflicts, invalid prefixes, and the selected plugin configuration.
2. Initialize plugins in declared order. On failure, release acquired resources in reverse order, preserve the original failure, and report cleanup failures separately. A bind failure follows the same cleanup path.
3. Start the listener. Publish readiness only after the runtime confirms the bind. Keep startup readiness distinct from request completion.
4. On shutdown, stop admission, allow admitted requests to settle until the configured deadline, and perform runtime-supported cancellation for timed-out work. Release plugin resources after no handler can still access them. Reverse dependency order applies during normal shutdown as well.
5. Share one shutdown result across repeated stop requests. Report a deadline failure distinctly from a completed drain. A forced process exit cannot qualify in-process cleanup.

The current HTTP API exposes `serve(config, handler) -> Task<void>`. Inspect and test the owning runtime before promising a separate stop handle, bind notification, deadline control, or application-visible cancellation. If the public runtime cannot implement the contract, qualify only the behavior it can prove and file the smallest runtime change at the owning boundary. Do not simulate cleanup by closing resources while requests still run.

Keep automatic behavior explicit. A route mismatch returns 404. A method mismatch returns 405 with an accurate `Allow` field on the wire under RFC 9110 §15.5.6. The first contract probe found that the router omitted `Allow`; the later route-index candidate now derives it from registered methods. The maintained middleware contract check asserts the source and checked-program lanes return 405 with the expected `Allow` value. Do not duplicate method matching in the package. Test explicit HEAD and the runtime behavior for GET-only resources. Any automatic HEAD or OPTIONS support must have a recorded policy and preserve explicit handlers. Use RFC 9110 §9.3.2 for response content rules on HEAD.

Map expected application failures to typed responses at the point of ownership. Define how an unexpected handler failure becomes a safe 500, with a diagnostic available to the process operator. Do not assume that a VJ middleware wrapper can recover failed tasks. Prove that boundary with a suspended failure and a subsequent successful request over the same server. Preserve cancellation as its own outcome. Keep raw transport parsing, body limits, and connection behavior in the existing runtime.

## Experiments that choose the implementation

| Decision | Comparison | Decision rule |
| --- | --- | --- |
| Route groups | Startup flattening over `std.httpRouter` and a thin nested composition prototype using existing public APIs | Keep the smaller design that preserves prefix, sibling isolation, precedence, and HTTP behavior. An alternative matcher needs a demonstrated requirement the existing index cannot meet. |
| Middleware | Existing handler wrapper and a route-parameter-aware wrapper. Probe single-use continuation behavior and short circuits. | Select the API that passes order, isolation, duplicate-invocation, and error tests with the least new public machinery. |
| Plugin loading | Explicit ordered typed setup and a scoped registry only if the two-package fixture exposes a concrete dependency problem | Prefer explicit setup while composition, startup failure, and cleanup remain clear. Add registry semantics only for a demonstrated requirement. |
| Lifecycle | Runtime-native shutdown under keep-alive and a suspended request, with a shutdown deadline | A design that releases a live dependency or binds before successful startup fails. Escalate missing primitives to the runtime owner. |
| Overhead | Raw `std.httpRouter`, proposed package, and Express 5 reference service | Require correctness first. Compare raw and packaged VJ on identical work. Use Express to compare caller effort and report runtime performance separately. |

Run protocol and lifecycle probes before setting performance budgets. Use an independent Python TCP driver for status, headers, response bytes, disconnect, and port-occupancy assertions. Use sequential event IDs and synchronization points for startup and cleanup traces. Avoid sleep-only assertions. Use isolated temporary service roots, ports, and state for each case. For performance, record local baselines before setting regression thresholds, then fix thresholds before candidate runs. On native ARM64, capture startup to readiness, successful throughput, p50 and p95 latency, and steady RSS with paired repeated runs. Hold payloads, keep-alive, concurrency, load, and warmup constant. Report failures and dispersion. Use a small JSON read, a middleware chain, and a persistent write with a verified effect. Measure an external latency budget under shared inputs. A mismatch in request work disqualifies the comparison.

## Delivery and release gates

Each phase may land after its own observable gate. The next phase uses its accepted output.

| Phase | Work | Gate |
| --- | --- | --- |
| 1 | Pin the HTTP and task contract and write small runnable probes. Record which lifecycle affordances actually exist. | The real listener passes the target contract, or each missing runtime capability has a minimized failing probe and an owner. |
| 2 | Implement the package entry, route groups, and middleware. Keep dispatch in `std.httpRouter`. | Corpus covers mounts, literal and dynamic paths, status and `Allow`, decode failures, short circuit, failure, and order. Tests prove equivalent scopes stay isolated. |
| 3 | Implement typed plugin startup and cleanup. | Separate consumer package composes independent plugins. A failed second plugin leaves the port free and releases preceding resources exactly once. Bind conflict and shutdown during an admitted write leave consistent state. |
| 4 | Package a signed-off release candidate and run the service acceptance suite. | A clean consumer installs or resolves from published package inputs, starts through the declared VJ entrypoint, and completes the TCP suite without repository-private imports. Publish the tested target matrix, raw benchmark data, and versioned compatibility notes. |

Keep the starter service small. The review should be able to trace route registration, plugin dependencies, and cleanup from its entrypoint. Provide exposed API documentation, changelog and breaking-change policy, and a support matrix that names only verified runtime modes. Keep a pure matcher test for deterministic cases, a live HTTP test for effects, and a clean consumer test for packaging. Product acceptance requires all three. This design provides proposals and acceptance conditions. It reports no framework implementation or measured framework performance.

## First contract observations

The first acquisition used an installed native macOS ARM64 ReleaseFast C++ component-runtime executable in source mode. Its public HTTP and task modules match the reviewed source. The installed executable has no accepted source-provenance claim. The raw records name the executable and its build inputs. These observations qualify this lane only. [Acquisition and commands](../plan/evidence/vj-backend-boot-contract-2026-12-05/README.md)

| Area | Observation and design implication |
| --- | --- |
| Dispatch | Nine loopback checks covered literal and overlapping routes, decoded parameters, and 400, 404, and 405 responses. The transport rejected an invalid percent escape before middleware. The method mismatch had no `Allow` field on the wire. Assign this gap to the HTTP route-index and dispatch owners. |
| Continuation | A short circuit returned 403 and inserted zero rows. Two unguarded continuations inserted two rows. The request-local guard prevented a second insert and returned 500 for the attempted repeat. Continue with a single-use continuation contract. A response-level guard cannot undo the first write. |
| Failure and cleanup | A strict SQLite failure after suspension returned 500, and the next health request returned 200. The maintained client-disconnect probe passed nested cleanup in source mode. An admitted write during SIGTERM returned 201, committed once, and released storage. |
| Boot | An explicitly rejected startup branch returned exit 7, released the previously acquired database once, and left the port free. This branch used an ordinary return and did not qualify failed-task propagation from plugin acquisition. This behavior also passed with a separate storage package in a clean local consumer. An exclusive bind conflict exited promptly in the plain router fixture. The boot fixture exited promptly without a deferred action. With either an asynchronous database release or a synchronous print in `defer`, it exceeded the deadline and emitted no cleanup event. Assign the bind-error settlement and defer interaction to the runtime task-settlement owner. Require deterministic rollback before supporting production boot. |
| Group and middleware overhead | A startup-flattened group produced the same responses as the raw route. Both tested wrapper forms returned the same decoded parameter. Three rounds were too variable to select a wrapper on latency. Prefer a typed route wrapper for the next prototype because it passes parameters directly. The public router offers no mountable dispatcher. A source-provider probe rejects imports of both `compileRoutes` and `dispatch`. Startup flattening is implementable without a private import or second matcher. Defer a nested dispatcher until a workload demonstrates a requirement that flattening cannot satisfy. |

## Follow-up decisions

The scoped registry and explicit typed setup produced the same request, ordinary early-return cleanup, and termination observations on the tested runtime. Both timed out during bind-failure rollback. The registry adds a runtime scope lookup and a missing-binding path, while the existing explicit capability satisfies the sample's separation needs. Retain explicit ordered setup for the initial public API. The optional capability variant also exposed an admission failure in the tested runtime. [Plugin comparison](../plan/evidence/vj-backend-boot-contract-2026-12-05/plugin-comparison/boot-observations.json)

The router now derives the Allow field from registered methods using the existing route index on the 405 path. Successful dispatch still uses one lookup. The source and checked program gates passed with the source provider selected. The wire probe verified `GET, POST` for an overlapping literal and parameter path, and `GET` for a GET-only path. Applications that replace the router response must preserve the protocol header. In particular, VJBlog currently reconstructs 405 as JSON and requires a separate application-level fix. [Wire results](../plan/evidence/vj-backend-boot-contract-2026-12-05/allow-candidate/route-observations.json)

The bind failure is reproducible with direct `std.http.serve`, an occupied exclusive port, and one synchronous defer. The plain variant exits with the transport bind diagnostic. The defer variant exceeds its deadline without executing the action. The HTTP coordinator returns failure before publishing the service task. The scheduler owns pending cleanup and its terminal transition. Use the minimal fixture to qualify the eventual fix at that boundary. This experiment does not establish the exact scheduler transition that fails. [Minimal reproduction](../plan/evidence/vj-backend-boot-contract-2026-12-05/bind-minimal/results.json)

A clean consumer resolved an independent storage package through a declared local manifest, served a public 200 and a protected 403, then returned 201 for an admitted write. The database contained one row. SIGTERM exited successfully after storage cleanup. This validates local package composition and live behavior, and leaves distribution and release qualification open. [Clean consumer results](../plan/evidence/vj-backend-boot-contract-2026-12-05/clean-http-results.json)

Package release qualification and production performance gates remain open.

The next runtime investigation follows the service-effect failure through scheduler requeue and checks whether a failed await retains its notification before pending cleanup. This is a source-level hypothesis pending instrumentation on a source-matched build. [Settlement inspection](../plan/evidence/vj-backend-boot-contract-2026-12-05/settlement-inspection.md)

## Package API candidate

The prototype is located at `vj_packages/backendBoot`. Its manifest exports the route module at `backendBoot` and the resource module at `backendBoot/plugins`. Version 0.1.0 is pre-release. The package TCP consumer resolves it through an explicit manifest dependency.

| Public name | Type and responsibility |
| --- | --- |
| `RouteMiddleware` | `func(RouteHandler) -> RouteHandler`. Receives typed request and path parameters through its continuation. |
| `group` | `(string, [Route], [RouteMiddleware]) -> [Route]`. Prefixes patterns during startup and wraps each route in outermost-first order. |
| `serve` | `(ServerConfig, [Route], [Middleware]) -> Task<void>`. Delegates the listener to the public router. |
| `Plugin<T>` | A name, `start` function returning `Task<T>`, and `stop` function returning `Task<void>`. The type parameter preserves the capability identity. |
| `withPlugin<T>` | Acquires one capability, registers its cleanup, and invokes its consumer. Nested resource scopes establish reverse cleanup order. |

The route wrapper creates a request-local single-use continuation. Its state exists for one invocation and is independent of other requests. The second call returns a diagnostic 500 before entering the downstream handler. A failed downstream task is handled by the existing HTTP runtime. The first write can already have committed when a later call is rejected. Applications that require atomicity must use a transaction within their operation.

Resource scope composition keeps capabilities explicit. The example instantiates `Plugin<Database>` and passes the database to the service constructor. Start functions own partial acquisitions until they return successfully. An expected configuration or plugin-start rejection must be represented by a typed result in its own API, while unexpected task failure follows runtime propagation. The current prototype does not implement generic recovery or error aggregation. Bind failure with deferred cleanup remains an upstream release blocker.

Run `python3 vj_packages/backendBoot/tests/check_http.py "$vj" --evidence "$output"` for the package TCP check. It verifies public response, protected short circuit with zero writes, duplicate continuation with exactly one write, suspended handler failure, successful recovery, and one storage cleanup after shutdown. Evidence must name the compiler and source provider used for that run.

For independent release, ship the manifest and `src` directory as the package payload. Test the extracted payload in a fresh consumer outside the repository with an explicit dependency and isolated data root. Record supported target and mode only after that consumer passes. Patch versions preserve API and observable protocol behavior. A pre-1.0 minor version may change an API with a documented migration. A 1.0 release requires stable lifecycle behavior, a reproducible installation path, and the complete failure suite on each claimed target. Package naming is provisional and reversible.

The package consumer now includes a genuine nested storage plugin whose startup opens an invalid SQLite target. This exercises failed-task propagation during acquisition. Its expected cleanup behavior remains a gate until the runtime failure-unwind defect is resolved. Parameter forwarding and nested wrapper order are checked with repeated distinct requests through `/api/objects/:id`.

The package payload check now archives only `vj.json` and `src`, extracts outside the repository, and composes an independent storage package through declared dependencies. The extracted consumer passes the same TCP and persisted-write assertions as the repository consumer. This qualifies source-payload consumption on the tested installed artifact, while runtime provenance and release gates remain open.

## Source-matched prototype checks

The guarded baseline build completed from revision `1c1252de5579c4c69e27536afa78e53f0fbd95c9` with the recorded router-source delta and no runtime C++ delta. Native target is `aarch64-macos.27.2.1...27.2.1-none`, ReleaseFast with LLVM. The matched baseline reproduces the direct occupied-port/defer hang and the real nested plugin acquisition hang. Build receipts remain runtime-input receipts and have no formal release acceptance flag. The retained build command and original failing inputs establish this investigation's build scope. [Build acquisition](../plan/evidence/vj-backend-boot-build-2026-12-05/README.md)

The package overhead probe alternated five raw and five package processes. Both paths decoded the same parameter and returned exactly `a+b`. Each process warmed 100 requests before 500 sequential keep-alive requests. All measured responses succeeded. The median of per-run request medians was 0.047 ms for raw dispatch and 0.051 ms for the package. Raw run medians ranged from 0.046 to 0.066 ms, and package medians ranged from 0.051 to 0.053 ms. The host had other interactive work, and the closed-loop Python driver was part of every latency sample. The difference is inconclusive for selecting an architecture or setting a production overhead budget. This test establishes measured work and a reproducible light-path baseline, while capacity and production-load tests remain open. [Raw paired observations](../plan/evidence/vj-backend-boot-build-2026-12-05/overhead-source-baseline/results.json)
