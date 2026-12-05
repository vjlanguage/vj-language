# Qualified backend application package contract

## Decision

Build `vj_packages/backendBoot` as an independently consumable source package. Its core is an ordered middleware dispatcher with nested Router and Application scopes. Follow the [Express 5 routing contract](../../../research/express5-routing-contract-2026-12-05.md). Keep application composition separate from the listening server and typed resource acquisition.

The package is experimental version 0.1.0. It is not qualified for commercial release. Verified behavior, proposed contracts, and runtime gaps are separated below. SSR and built-in rate limiting are outside the first release.

The core needs Application, Router, Route, Layer, request Context, and explicit continuation outcomes. Optional authentication, CORS, logging, parsing policies, and storage use the same middleware and resource interfaces. Do not require controllers, a dependency-injection container, decorators, a plugin dependency resolver, or a fixed application directory tree.

## Source and target authority

The selected product is the Zig-built C++ component runtime described in the [current architecture map](../../../design/vj-current-architecture-2026-11-09.md). Rust runtime behavior does not qualify this package.

Runtime API source is pinned at `77acbb6c`; package and pinned build source is `bf279113`. The guarded command is `scripts/maintenance/vj_build.sh install-vj-release -Doptimize=ReleaseFast -Dllvm=true -j2`. Target is native ARM64 macOS, `aarch64-macos.27.2.1...27.2.1-none`, ReleaseFast with LLVM. The [qualification record](../vj-http-server-release-gates-2026-12-05/README.md) and [selected build](../vj-http-server-release-gates-2026-12-05/selected-build.json) distinguish full-matrix inputs, source equality to the pinned commit and pinned-build witnesses.

Upstream sources are pinned separately from VJ:

| Authority | Use |
| --- | --- |
| Express `43fca52d28a422c8be48fd489cbd4f2d6152bab6` | Application identity, route registration, subapplication mounting, server ownership |
| pillarjs/router `d4f4d863778a4db895b71c55aa8c26d45f61cf03` | Ordered layers, continuations, URL and parameter scopes, method behavior |
| Express TCP reference, npm 5.3.0 with router 2.3.0 and path-to-regexp 8.4.2 | Independent executable routing oracle with retained dependency lock |
| Koa Compose `9a2a426b32c614835b812ecb8de5af06c6c87f6f` | Awaited middleware composition and repeated-continuation comparison |
| Fastify `34402707b7743e11e58de0c05f03b455ae7cee41` and Avvio `852ffdd19b69a20eba0394c726c2d49cb46921a9` | Resource scope and reverse dependency cleanup comparison |
| RFC 9110, sections 9.3.2, 9.3.7, and 15.5.6 | HEAD, OPTIONS, and the Allow requirement when a service chooses 405 |
| `std.http`, `std.httpTypes`, and `std.httpRouter` | Public transport values, buffered requests, service-task lifetime, existing indexed dispatch |

The installed package reference and pinned source heads are distinct inputs. Neither is an exact lock of the other. The Express oracle records its actual resolved dependencies. The [selected-build record](selected-build.json) identifies the compiler, input source commits, retained owner snapshots, command, receipts and qualification scope. VJ build receipts are not formal release acceptance records.

## Architecture decision evidence

The [paired VJ prototypes](../vj-backend-boot-architecture-experiments-2026-12-05/README.md) run the same assertions in source and checked-program modes. Both route variants register their late child before listening. Their original source inputs, TCP observations and plugin failure outputs are retained.

| Compared design | Observed result | Decision |
| --- | --- | --- |
| Startup-flattened std.httpRouter vs nested ordered Router | Late child passes both; indexed dispatcher chooses literal over earlier parameter, nested Router preserves registration order | Use nested ordered composition. The result rejects unchanged indexed selection, not flattening in general. |
| Whole-router Middleware vs typed parameter-aware wrapper | Whole-router wrapper has no matched parameter before downstream; typed RouteHandler wrapper observes 42 | Supply matched parameters in typed Context for route/mount middleware; retain ordinary wrappers for request/response concerns. |
| Explicit Plugin<T> vs known-name Resource-typed scoped lookup | Both pass capability flow, reverse cleanup and failed child acquisition | Select explicit typed nesting for the independent storage sample; no registration names or fallback lookup API is needed. |

The scoped registry comparison is bounded to one Resource type and registered names. It establishes no registry performance, heterogeneous resolution or missing-name contract. Optional lookup has a retained compiler failure. This limitation does not qualify that optional interface by substituting the known-name variant.

Authority is separate: Express/pillarjs source and tests define routing expectations; the retained Node TCP oracle supplies independent observations; RFC 9110 supplies HTTP requirements; Koa Compose supplies the repeated-continuation comparison; Fastify/Avvio supply scope/lifecycle source comparisons. The VJ prototypes and native gates establish only their exercised contracts. Upstream test suites were read rather than run in full.

## Module boundaries

| Owner | Responsibility |
| --- | --- |
| Package application module | Create an application, compose middleware and routers, expose application identity and settings |
| Package router and route modules | Shared registration identity, ordered layers, method-handler stacks, scoped continuation |
| Package matcher | Endpoint and prefix modes, parameter decoding, selected path grammar and routing options |
| Package resource module | `Plugin<T>` and explicit nested acquisition/cleanup |
| `std.http` and C++ HTTP coordinator | Bind readiness, request admission, response transport, cancellation, per-listener and replicated-worker shutdown |
| Semantic checker and checked CFG | Authenticated cross-module method calls and failed-task propagation |
| Consumer entrypoint | Configuration, resource dependency order, server lifetime, process exit policy |

`std.httpRouter` remains the raw comparison baseline. Its specificity selection and automatic 405 policy do not implement Express ordered fallthrough. The unchanged index cannot preserve the selected ordered dispatch contract. Startup flattening itself is not rejected by the aligned late-registration experiment. Reuse transport types and serving capabilities without changing the behavior of unrelated `std.httpRouter` consumers.

## Data model

| Type | Contract |
| --- | --- |
| Application | Request-visible identity, settings, and mount metadata. `createApp` returns a Router marked as an application scope. That composition handle can dispatch independently or mount in another app. |
| Router | A handle to one shared ordered Layer registry. Copies preserve identity. Registering a child route after mounting the child remains visible. |
| Route | A handle to one shared ordered method-handler registry. Creation fixes its Layer position. Later method registrations retain that position. |
| Layer, internal | A path matcher and middleware, error middleware, Route dispatcher, or mount dispatcher. It is not exported from the package root. |
| Context | The current request, original URL, current base URL, scoped parameters, and current application identity. Each request owns its routing state. |
| Action | Continue with Context, skip current Route, exit current Router, or forward an explicit failure. |
| Outcome | A terminal Response, Router fallthrough with Context, or unhandled failure. |
| Next | A request-local asynchronous continuation accepting an Action and returning an Outcome. |
| Middleware | A function of Context and Next returning `Task<Outcome>`. A terminal handler returns a response outcome. |
| `Plugin<T>` | A name, `start: func() -> Task<T>`, and `stop: func(T) -> Task<void>`. |
| Server | Public std.http handle separating bind readiness, stop admission, drain, deadline cancellation and completion. Re-exported by the package. |

Shared registration closures are executable in the current VJ runtime. They let fluent methods mutate one boot-time registry and return the same handle. Mutable route registration belongs to application construction. Request-local state and continuation guards must never live in that registry. Live cross-worker route mutation is not qualified by the boot-time experiments.

VJ reserves `use` and `delete` as keywords. The candidate uses `useMiddleware`, `at`, `mount`, and `on(method, path, handler)`. Repeated Route method calls provide an ordered typed callback sequence. JavaScript variadic and nested callback-array overloads are not implemented. This language adaptation must preserve execution semantics. JavaScript callback arity and prototypes become explicit typed values and scopes.

## Request execution

The HTTP adapter constructs the initial Context from the buffered `std.http.Request`. It initializes the original URL once and invokes the root Router.

A Router walks layers in registration order. A matching layer can complete the response or continue from its current cursor. It does not select one winning endpoint in advance. Request method and path changes affect subsequent matching.

A Route owns its method-handler sequence. Route skip consumes only that sequence. Router exit returns to the mounting scope. A guarded Next admits one downstream call. A second call returns a framework failure before entering downstream again. This protects against duplicate effects but cannot undo a write already committed by the first call.

Entering a mount trims the matched prefix, accumulates the concrete base URL, and establishes the child parameter scope. Returning restores the caller's mount state. Preserve intentional method/path rewrites while restoring the removed prefix. Parent parameters are available to a child only when parameter merging is enabled. Child names override parent names. Child parameters do not leak back into subsequent parent layers.

A Router itself does not create an application scope. Direct Application-to-Application mounting establishes child identity, settings fallback, and parent/mount metadata. Returning restores the parent app. An App mounted through an ordinary Router follows callable middleware behavior, without the Application mount hook; its child identity remains visible to subsequent handlers, as verified by the Express TCP oracle. The candidate does not expose mount events yet. The candidate implements custom string-setting fallback and child overrides. Built-in Express setting rules remain a conformance gate.

The matcher must distinguish prefix boundaries from endpoint matches. `/foo` middleware must not match `/foobar`. Express 5 wildcard arrays, optional braces, path alternatives, regular expressions, case sensitivity, and strict endpoint trailing slashes need explicit conformance gates. A literal/segment-parameter prototype does not qualify the complete grammar.

## HTTP and error contracts

| Event | Required behavior |
| --- | --- |
| No applicable route or method | Continue through remaining layers and mounts, then return the final 404 response |
| HEAD without a Route-local HEAD handler | Dispatch that Route's GET handlers and suppress the response body in transport |
| OPTIONS without an explicit terminal response | Collect matching Route methods and return 200 with deduplicated sorted Allow and text body, including implied HEAD |
| Middleware short circuit | Return its response without executing later effects |
| Repeated continuation | Reject the second invocation before a second downstream effect |
| Explicit typed failure | Traverse later eligible error middleware. Recovery resumes normal dispatch from that position. |
| Unexpected failed handler Task | Existing transport returns 500. Automatic forwarding into package error middleware remains a runtime gate. |
| Client disconnect during a suspended write | Cancel the request, run request cleanup, preserve service health, and do not perform the later insert |

Expected business failures should return typed application outcomes. Operator diagnostics preserve the owning runtime error. A returned VJ response is terminal by the package contract. Express promise fulfillment alone neither responds nor calls Next, so a `Task<Response>` adapter must document that distinction.

## Resource and shutdown ownership

Use normal module imports and explicit capability arguments. Start dependencies before their consumers by nesting `withPlugin`. Successful acquisition registers cleanup before entering the consumer. Each start function owns partial resources until it returns successfully. Scope exit releases resources in reverse nesting order.

A plugin acquisition failure or bind failure must release previously acquired resources exactly once and preserve the original failure. Do not acquire dependent resources in parallel unless their dependencies are independent. No registry is required for the sample's independent storage package.

The HTTP coordinator owns admitted requests. Process SIGTERM begins drain, stops admission, completes admitted work and output, then allows the service task and outer resource scopes to settle. Storage must remain open until no request can access it. Client disconnect cancellation is separate from process drain.

The public `std.http.listen` returns `Task<Server>` after bind. Server close stops admission, joins accepted work and cleanup, and preserves sibling listeners. Keep typed resources alive until Server completion. The existing service-lifetime `std.http.serve` API remains supported.

Cleanup failure aggregation and preservation of both startup and cleanup errors require separate evidence. The existing successful-cleanup experiments do not establish that contract.

## Public Server boundary

| Public type | Fields or signature |
| --- | --- |
| ServerConfig | host: string, port: int, maxRequestBodyBytes: int |
| ServerAddress | host: string, port: int |
| ShutdownResult | Drained or DeadlineExceeded |
| Application listen | listenOn(ServerConfig) -> Task<Server>; listen(int) -> Task<Server> |
| Server | address() -> ServerAddress?; close() -> Task<ShutdownResult>; closeWithin(int) -> Task<ShutdownResult>; closed() -> Task<ShutdownResult> |


The [application and Server contract](../../../design/vj-backend-boot-public-server-contract.md) defines `address() -> ServerAddress?`, `close() -> Task<ShutdownResult>`, `closeWithin(milliseconds) -> Task<ShutdownResult>` and `closed() -> Task<ShutdownResult>`, plus ownership and request/startup/shutdown flow. Listen resolves after bind; closing one listener preserves siblings and the entrypoint. The first close selects the policy and terminal result. Each observer has independent cancellation.

The maintained TCP/SQLite driver passes ten cases for each execution-worker count 1–4 in source and checked-program modes, plus both default-reactor lanes: 100 cases. Deadlines commit zero writes and join awaited cleanup before observers. Graceful/SIGTERM drain returns 201 with one row. Replicated bind failure preserves its diagnostic, exits positively, closes earlier listeners and releases storage once per worker. Startup failure keeps the event loop available until cleanup barriers finish.

## Failure matrix and verified evidence

The JSON service uses public and protected route groups and a storage capability from an independently declared package. TCP assertions and SQLite queries are external to the VJ service.

| Scenario | Observed output and persistence | Ownership and cleanup |
| --- | --- | --- |
| Nested plugin start fails after suspension | Positive failure exit, original SQLite diagnostic, zero writes | Failed acquisition owns its partial work. Previously acquired storage closes once. |
| Occupied listener address | Positive failure exit, original bind diagnostic, zero writes | Runtime settles failed service task, then storage closes once. |
| Protected middleware short circuit | HTTP 403, zero writes | No downstream handler starts. Storage remains service-owned. |
| Repeated continuation | HTTP 500, exactly one committed write | Per-invocation continuation guard blocks the second downstream call. |
| Handler fails after suspension | HTTP 500, no extra write, next normal request succeeds | Request failure settles without closing service storage. |
| Client resets admitted suspended request | No client response, zero writes, health remains HTTP 200 | Request cleanup settles before service storage closes on later shutdown. |
| SIGTERM with admitted suspended write | HTTP 201 and saved JSON, exactly one row, exit 0 | Commit precedes request settlement, which precedes one storage close. |

HTTP, startup failure, disconnect and drain pass in source and checked-program modes. Ordered routing passes 18 TCP cases and 27 pure branches per lane. The raw failed-handler regression joins awaited cleanup before 500, runs once, permits another request and exits zero in both lanes. Imported nullable-record checking, source execution, artifact build and execution pass. HTTP records retain measured write counts 0, 1, 1 and 2 for short circuit, duplicate continuation, async failure and recovery; exit retains two rows and one storage cleanup.

Current [selected build and result index](../vj-http-server-release-gates-2026-12-05/selected-build.json) records source provenance and qualification scope. Earlier retained baseline inputs follow.

Evidence roots:

- [Selected native build and source records](../vj-backend-boot-shutdown-2026-12-05/README.md)
- [Ordered source TCP cases](../vj-backend-boot-shutdown-2026-12-05/final-ordered-source/results.json) and [checked-program cases](../vj-backend-boot-shutdown-2026-12-05/final-ordered-program/results.json)
- [Package HTTP and persisted writes](../vj-backend-boot-shutdown-2026-12-05/final-http/results.json)
- [Plugin and bind failures](../vj-backend-boot-shutdown-2026-12-05/final-startup/results.json)
- [Lifecycle TCP and SQLite observations](../vj-backend-boot-shutdown-2026-12-05/final-lifecycle/results.json)
- [Extracted payload consumer](../vj-backend-boot-shutdown-2026-12-05/final-payload/consumer/results.json)
- [Failed-handler cleanup, source](../vj-backend-boot-shutdown-2026-12-05/final-failed-handler-source/results.json) and [checked program](../vj-backend-boot-shutdown-2026-12-05/final-failed-handler-program/results.json)
- [Compiler qualification](../vj-backend-boot-shutdown-2026-12-05/final-compiler/results.json)
- [Express TCP oracle](../vj-backend-boot-build-2026-12-05/express-reference-results.json)

## Experiments and selected designs

| Choice | Evidence | Selection |
| --- | --- | --- |
| Indexed startup flattening or nested dispatcher | Aligned source/program VJ prototypes and Express TCP oracle | Existing indexed selection fails registration order; both startup variants preserve the late child. Select nested ordered composition. |
| Immutable Router snapshots or shared registration handles | VJ shared-closure experiment and late-registration mount test | Shared boot-time registry. Copies retain Router and Route identity. |
| Global handler wrapper or parameter-aware middleware | Paired source/program TCP observations and source signatures | General wrappers retain request/response uses; route-aware Context supplies matched parameters before downstream. |
| Explicit typed resources or scoped registry | Source/program capability flow, reverse cleanup and failed child acquisition | Both bounded variants pass. Select explicit `Plugin<T>` capabilities; this sample needs no registration names or fallback lookup. Optional lookup remains unqualified. |
| Native lifecycle or package imitation | Independent Server matrix and package TCP/SQLite tests | Public lifecycle operations belong to std.http; the package re-exports Server and awaits its completion. |

The equal-work benchmark uses separate consumers. The raw consumer has its own dependency-free manifest and imports only standard-library routing. The package consumer includes one passthrough middleware and a nested mount. Both return exactly `a+b` for the encoded parameter request. Five alternating pairs use one execution worker, one keep-alive connection, 100 warmups and 500 measured requests per process. All 2,500 measured responses per side match, and all ten processes exit 0.

| Measurement | Bare `std.httpRouter` | Ordered package |
| --- | ---: | ---: |
| Median of run median latency, ms | 0.0545 | 0.1418 |
| Median of run p95 latency, ms | 0.0624 | 0.1786 |
| Median process RSS, KiB | 26,256 | 38,512 |
| Measured responses | 2,500 | 2,500 |
| Response errors | 0 | 0 |

On this sequential loopback workload, ordered dispatch adds 0.0873 ms to the median, about 2.60 times the raw latency. It provides ordered continuation, scoped mounts, and guarded middleware beyond direct indexed dispatch. The interactive host and closed-loop driver are part of the measurements. These results do not establish concurrent capacity, worker scaling, or a production budget. [Raw paired samples and process exits](../vj-http-server-release-gates-2026-12-05/overhead/results.json)

## Package and consumer organization

The payload contains `vj.json` and `src/`. Consumers declare a package dependency and import the public package entrypoint. Internal files remain package-owned. The storage example is a separate declared dependency. No repository-relative import may be necessary in the consumer.

A consumer can use `server.vj` for configuration and server lifetime, `app.vj` for composition, `routes/` for Router constructors, and `middleware/` for reusable handlers. Express imposes no required directory tree. An app module must be usable without opening a socket, so another app can mount it or tests can dispatch it directly.

The package requires the compiler/runtime capabilities pinned above. The manifest does not enforce a minimum VJ release version, so distribution must ship a qualified compiler requirement alongside the package.

Local path-dependency installation is verified by extracting the payload outside this repository. Registry publication, dependency-lock behavior, platform artifacts, and upgrade behavior remain distribution gates. Do not equate a source archive with a published package.

Version 0.1.0 is experimental. Before 1.0, minor releases can change the API with migration notes. A stable release requires a declared supported-target matrix, successful consumer installation, complete routing/lifecycle gates, and measured workload results. After 1.0, patch versions preserve observable behavior and minor versions add compatible APIs. Make semantic changes explicit rather than silently changing existing routes.

## Executable gates

Set `vj` to the native compiler path and `output` to a new evidence directory. Repeat the two `--workers 4` commands with counts 1, 2 and 3 and distinct output directories. Select the current source standard library and disable installed or adjacent providers when qualifying source changes.

```sh
export VJ_DISABLE_INSTALLED_PACKAGES=1
export VJ_RUN_USE_ADJACENT_ARTIFACT=0
export VJ_STDLIB_PATH="$PWD/engine/stdlib/std"
export VJ_ENV_FILE=/dev/null
scripts/maintenance/vj_build.sh install-vj-release -Doptimize=ReleaseFast -Dllvm=true -j2
python3 scripts/checks/product/check_vj_http_server_lifecycle.py "$vj" --workers 4 --evidence "$output/serverSource4"
python3 scripts/checks/product/check_vj_http_server_lifecycle.py "$vj" --workers 4 --program --evidence "$output/serverProgram4"
python3 scripts/checks/product/check_vj_http_server_lifecycle.py "$vj" --default-reactor --evidence "$output/serverDefaultSource"
python3 scripts/checks/product/check_vj_http_server_lifecycle.py "$vj" --default-reactor --program --evidence "$output/serverDefaultProgram"
python3 vj_packages/backendBoot/tests/check_ordered.py "$vj" --evidence "$output/orderedSource"
python3 vj_packages/backendBoot/tests/check_ordered.py "$vj" --program --evidence "$output/orderedProgram"
python3 vj_packages/backendBoot/tests/check_http.py "$vj" --evidence "$output/http"
python3 vj_packages/backendBoot/tests/check_startup.py "$vj" --evidence "$output/startup"
python3 vj_packages/backendBoot/tests/check_lifecycle.py "$vj" --evidence "$output/lifecycle"
"$vj" build vj_packages/backendBoot/tests/service.vj --emit program -o "$output/packageService.vjp"
python3 vj_packages/backendBoot/tests/check_http.py "$vj" --entry "$output/packageService.vjp" --evidence "$output/httpProgram"
python3 vj_packages/backendBoot/tests/check_startup.py "$vj" --entry "$output/packageService.vjp" --evidence "$output/startupProgram"
python3 vj_packages/backendBoot/tests/check_lifecycle.py "$vj" --entry "$output/packageService.vjp" --evidence "$output/lifecycleProgram"
python3 vj_packages/backendBoot/tests/check_payload.py "$vj" --evidence "$output/payload"
python3 scripts/checks/product/check_vj_http_failed_handler_cleanup.py "$vj" --evidence "$output/failedHandlerSource"
python3 scripts/checks/product/check_vj_http_failed_handler_cleanup.py "$vj" --program --evidence "$output/failedHandlerProgram"
python3 scripts/checks/product/check_vj_http_bind_cleanup.py "$vj" --evidence "$output/bindSource"
python3 scripts/checks/product/check_vj_http_bind_cleanup.py "$vj" --program --evidence "$output/bindProgram"
python3 vj_packages/backendBoot/tests/benchmark.py "$vj" --evidence "$output/overhead"
```

Run the retained paired prototypes with `python3 docs/plan/evidence/vj-backend-boot-architecture-experiments-2026-12-05/runComparisons.py "$vj" --output "$output/architecture"`. Run paired timing after correctness processes finish.

The Express reference is optional development tooling. It is not a VJ package dependency.

```sh
npm install --prefix zig-out/backendBootExpressReference --no-audit --no-fund --ignore-scripts --save-exact express@5.3.0
node vj_packages/backendBoot/tests/expressReference.cjs zig-out/backendBootExpressReference "$output/express.json"
```

| Phase | Pass condition |
| --- | --- |
| Runtime foundation | Imported methods execute in source and checked artifacts. Direct and package bind failure preserve diagnostics and cleanup. |
| Ordered routing | `check_ordered.py` passes in source and program modes, including registration order, Route identity, nested mounts, scoped parameters, and explicit error recovery. |
| Consumer failure behavior | HTTP, startup, lifecycle, and extracted-payload scripts pass against the same selected compiler and package payload. |
| Express routing conformance | Run `expressReference.cjs` and `check_ordered.py` against the same declared cases. Extend the VJ driver for path grammar and routing-option cases before claiming the full contract. Unimplemented cases prevent this phase passing. |
| Public lifecycle | Maintained Server driver passes ten cases per lane with workers 1–4 and default reactor. Repeat worker-parameterized commands for each count; retain separate evidence directories. |
| Commercial release | Run the listed consumer, payload, failure, conformance, and benchmark commands on every claimed target/mode. Complete publication, conformance and representative workload gates before release. This phase has no passing aggregate command yet. |

## Current runtime and release gaps

- The evidence-only typed registry's optional Resource lookup passes checking but fails checked-CFG result-root admission in source execution and program construction. The [architecture experiment record](../vj-backend-boot-architecture-experiments-2026-12-05/README.md) retains the minimal reproduction. Imported nullable records and Server.address have separate passing source/program gates.

- A minimal `try/catch` source parses and checks but execution rejects the unimplemented checked-CFG statement. Automatic failed Task recovery into package error middleware needs compiler/runtime support. Explicit failure outcomes and transport-generated 500 responses are separate verified mechanisms.
- Complete Express 5 path grammar, callback-array overloads, built-in Application setting rules, mount hooks, and every HTTP default require conformance gates. Custom string-setting inheritance and scoped identity pass the source/program ordered checks.
- Cleanup-failure aggregation, non-macOS targets, public registry publication, minimum-toolchain enforcement and representative concurrent capacity remain unqualified.

Commercial release requires closing the remaining conformance, distribution, target and workload gates above.

## Native lifecycle ownership

The consumer owns configuration and successful Plugin<T> capabilities. Each plugin owns its partial acquisition until start returns. Native registry capabilities retain listener identity and terminal results; the coordinator owns transports, handler captures and request membership. Request scheduler scopes own admitted frames and attached Tasks. Transport owns output completion.

Startup is typed acquisition → application construction → native bind → Server readiness → wait for shutdown → reverse resource release. Request flow is TCP admission → Context → ordered layers and mounts → Response → transport output. Shutdown is Listening → Draining → Cancelling on deadline → Closed. A deadline closes remaining connections and joins cancellation cleanup, including async helper calls and attached child Tasks, before observers complete. Completed writes remain committed.

Replicated entrypoints acquire separate plugin capabilities. Native metadata coordinates readiness, first-close policy and bound-owner cleanup acknowledgements without sharing VJ values across workers. Request-created listeners have one owner. Worker startup failure retains the original diagnostic and keeps event loops available until listener and source cleanup barriers settle.
