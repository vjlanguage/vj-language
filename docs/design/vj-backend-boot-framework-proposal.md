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

Keep automatic behavior explicit. A route mismatch returns 404. A method mismatch returns 405 with an accurate `Allow` field on the wire under RFC 9110 §15.5.6. The current VJ router constructs a 405 with only a content-type field, and its public API does not expose the matched method set. Confirm the wire result. If `Allow` is missing, extend the owning matcher or transport contract before claiming conformance. Do not duplicate method matching in the package. Test explicit HEAD and the runtime behavior for GET-only resources. Any automatic HEAD or OPTIONS support must have a recorded policy and preserve explicit handlers. Use RFC 9110 §9.3.2 for response content rules on HEAD.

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
