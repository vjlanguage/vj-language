# VJ backend application package

## Decision

Build `vj_packages/backendBoot` as an independently consumable source package. Its core is an ordered middleware dispatcher with nested Router and Application scopes. Follow the [Express 5 routing contract](../research/express5-routing-contract-2026-12-05.md). Keep application composition separate from the listening server and typed resource acquisition.

The package is experimental version 0.1.0. It is not qualified for commercial release. Verified behavior, proposed contracts, and runtime gaps are separated below. SSR and built-in rate limiting are outside the first release.

The core needs Application, Router, Route, Layer, request Context, and explicit continuation outcomes. Optional authentication, CORS, logging, parsing policies, and storage use the same middleware and resource interfaces. Do not require controllers, a dependency-injection container, decorators, a plugin dependency resolver, or a fixed application directory tree.

## Source and target authority

The selected product is the Zig-built C++ component runtime described in the [current architecture map](vj-current-architecture-2026-11-09.md). Rust runtime behavior does not qualify this package.

The runtime source is pinned at VJ commit `df0c0173`, including compiler identity support from `67855c9a` and joined synchronous failure cleanup. The guarded build command is `scripts/maintenance/vj_build.sh install-vj-release -Doptimize=ReleaseFast -Dllvm=true -j2`. The exercised target is native ARM64 macOS, `aarch64-macos.27.2.1...27.2.1-none`, ReleaseFast with LLVM. [Build inputs and qualification](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/README.md)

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

The installed package reference and pinned source heads are distinct inputs. Neither is an exact lock of the other. The Express oracle records its actual resolved dependencies. The [selected-build record](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/selected-build.json) names the exact compiler, candidate revision, retained owner-source snapshots, patch, build command, and receipt. VJ build receipts are not formal release acceptance records.

## Module boundaries

| Owner | Responsibility |
| --- | --- |
| Package application module | Create an application, compose middleware and routers, expose application identity and settings |
| Package router and route modules | Shared registration identity, ordered layers, method-handler stacks, scoped continuation |
| Package matcher | Endpoint and prefix modes, parameter decoding, selected path grammar and routing options |
| Package resource module | `Plugin<T>` and explicit nested acquisition/cleanup |
| `std.http` and C++ HTTP coordinator | Request admission, response transport, disconnect cancellation, process-signal drain |
| Semantic checker and checked CFG | Authenticated cross-module method calls and failed-task propagation |
| Consumer entrypoint | Configuration, resource dependency order, server lifetime, process exit policy |

`std.httpRouter` remains the raw comparison baseline. Its specificity selection and automatic 405 policy do not implement Express ordered fallthrough. A conforming package dispatcher cannot flatten executable router scopes into that index. Reuse transport types and serving capabilities without changing the behavior of unrelated `std.httpRouter` consumers.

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
| Server | Proposed transport handle separating bind readiness, stop admission, drain, and completion. Public runtime support is required before exporting it. |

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

The public `std.http.serve(config, handler) -> Task<void>` currently owns the full listener lifetime. It does not expose an application-visible listening-server handle, bind-ready result, programmatic close operation, or configurable drain deadline. The proposed Server contract belongs at that boundary. Do not emulate it by closing dependencies while handlers still run.

Cleanup failure aggregation and preservation of both startup and cleanup errors require separate evidence. The existing successful-cleanup experiments do not establish that contract.

## Proposed public server boundary

The following interface is a proposal for the HTTP owner, not an exported package API:

```vj
struct ServerAddress { host: string, port: int }
enum ShutdownResult { Drained, DeadlineExceeded }
struct Server {
    address: func() -> ServerAddress,
    close: func(int) -> Task<ShutdownResult>,
    closed: func() -> Task<ShutdownResult>,
}
```

The target application `listen` operation returns `Task<Server>`. It resolves only after successful bind and exposes the actual address, including an assigned ephemeral port. Bind failure rejects acquisition before transferring listener ownership. Constructing or mounting an app never opens a listener.

`close(deadlineMilliseconds)` stops admission immediately and waits for request and response completion. At the deadline, the HTTP owner cancels remaining requests and settles their cleanup before returning `DeadlineExceeded`. A completed close means handlers can no longer access plugin resources. Repeated close calls share one result and the first caller's deadline. `closed()` observes completion without requesting a stop.

The consumer owns the Server handle and keeps its resource scopes alive until `closed` or `close` settles. Process-signal shutdown must use the same owner transition. The current service-lifetime `Task<void>` API cannot be relabeled as this interface.

The owning delivery must add a maintained TCP consumer that awaits readiness, verifies the returned port, holds a write in flight, calls close twice, rejects new admission, distinguishes drain from deadline cancellation, and closes storage after handler settlement. This driver cannot pass until the public primitive exists.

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

The ordered package passes the full source HTTP, startup, disconnect/drain, and extracted-payload checks. Ordered routing passes 18 TCP cases in both source and checked-program lanes, including raw HEAD wire bytes. The maintained raw HTTP failure regression proves awaited cleanup completes before 500, runs once, permits another request, and exits 0 in both lanes. Four compiler regressions pass check, source execution, artifact build, and artifact execution, for 16 successful commands. Package failure-matrix coverage is source mode; the checked-program package lifecycle matrix remains separate work.

Evidence roots:

- [Selected native build and source records](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/README.md)
- [Ordered source TCP cases](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/final-ordered-source/results.json) and [checked-program cases](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/final-ordered-program/results.json)
- [Package HTTP and persisted writes](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/final-http/results.json)
- [Plugin and bind failures](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/final-startup/results.json)
- [Lifecycle TCP and SQLite observations](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/final-lifecycle/results.json)
- [Extracted payload consumer](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/final-payload/consumer/results.json)
- [Failed-handler cleanup, source](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/final-failed-handler-source/results.json) and [checked program](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/final-failed-handler-program/results.json)
- [Compiler qualification](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/final-compiler/results.json)
- [Express TCP oracle](../plan/evidence/vj-backend-boot-build-2026-12-05/express-reference-results.json)

## Experiments and selected designs

| Choice | Evidence | Selection |
| --- | --- | --- |
| Flattened route groups or nested dispatcher | Express source, 23 core TCP oracle cases and the nested-App-through-Router observation, executable VJ ordered prototype | Nested ordered dispatcher. Flattening loses continuation, scope, and registration identity. |
| Immutable Router snapshots or shared registration handles | VJ shared-closure experiment and late-registration mount test | Shared boot-time registry. Copies retain Router and Route identity. |
| Global handler wrapper or parameter-aware middleware | Equal decoded parameter outputs and nested-order tests | Typed Context and continuation. Global wrappers alone cannot express route/router control. |
| Explicit typed resources or scoped registry | Separate-package sample and registry comparison | Explicit nested `Plugin<T>` scopes. Registry adds lookup without satisfying an additional sample requirement. |
| Native lifecycle or package imitation | Independent disconnect and SIGTERM write tests | Keep cancellation and drain in the HTTP coordinator. Add missing public lifecycle operations at its owner. |

The equal-work benchmark uses separate consumers. The raw consumer has its own dependency-free manifest and imports only standard-library routing. The package consumer includes one passthrough middleware and a nested mount. Both return exactly `a+b` for the encoded parameter request. Five alternating pairs use one execution worker, one keep-alive connection, 100 warmups and 500 measured requests per process. All 2,500 measured responses per side match, and all ten processes exit 0.

| Measurement | Bare `std.httpRouter` | Ordered package |
| --- | ---: | ---: |
| Median of run median latency, ms | 0.0450 | 0.1498 |
| Median of run p95 latency, ms | 0.0723 | 0.1936 |
| Median process RSS, KiB | 25,872 | 38,016 |
| Measured responses | 2,500 | 2,500 |
| Response errors | 0 | 0 |

On this sequential loopback workload, ordered dispatch adds 0.1048 ms to the median, about 3.33 times the raw latency. It provides ordered continuation, scoped mounts, and guarded middleware beyond direct indexed dispatch. The interactive host and closed-loop driver are part of the measurements. These results do not establish concurrent capacity, worker scaling, or a production budget. [Raw paired samples and process exits](../plan/evidence/vj-backend-boot-shutdown-2026-12-05/final-overhead/results.json)

## Package and consumer organization

The payload contains `vj.json` and `src/`. Consumers declare a package dependency and import the public package entrypoint. Internal files remain package-owned. The storage example is a separate declared dependency. No repository-relative import may be necessary in the consumer.

A consumer can use `server.vj` for configuration and server lifetime, `app.vj` for composition, `routes/` for Router constructors, and `middleware/` for reusable handlers. Express imposes no required directory tree. An app module must be usable without opening a socket, so another app can mount it or tests can dispatch it directly.

The package requires the compiler/runtime capabilities pinned above. The manifest does not enforce a minimum VJ release version, so distribution must ship a qualified compiler requirement alongside the package.

Local path-dependency installation is verified by extracting the payload outside this repository. Registry publication, dependency-lock behavior, platform artifacts, and upgrade behavior remain distribution gates. Do not equate a source archive with a published package.

Version 0.1.0 is experimental. Before 1.0, minor releases can change the API with migration notes. A stable release requires a declared supported-target matrix, successful consumer installation, complete routing/lifecycle gates, and measured workload results. After 1.0, patch versions preserve observable behavior and minor versions add compatible APIs. Make semantic changes explicit rather than silently changing existing routes.

## Executable gates

Set `vj` to the native compiler path and `output` to a new evidence directory. Select the current source standard library and disable installed or adjacent providers when qualifying source changes.

```sh
export VJ_DISABLE_INSTALLED_PACKAGES=1
export VJ_RUN_USE_ADJACENT_ARTIFACT=0
export VJ_STDLIB_PATH="$PWD/engine/stdlib/std"
scripts/maintenance/vj_build.sh install-vj-release -Doptimize=ReleaseFast -Dllvm=true -j2
python3 vj_packages/backendBoot/tests/check_ordered.py "$vj" --evidence "$output/orderedSource"
python3 vj_packages/backendBoot/tests/check_ordered.py "$vj" --program --evidence "$output/orderedProgram"
python3 vj_packages/backendBoot/tests/check_http.py "$vj" --evidence "$output/http"
python3 vj_packages/backendBoot/tests/check_startup.py "$vj" --evidence "$output/startup"
python3 vj_packages/backendBoot/tests/check_lifecycle.py "$vj" --evidence "$output/lifecycle"
python3 vj_packages/backendBoot/tests/check_payload.py "$vj" --evidence "$output/payload"
python3 scripts/checks/product/check_vj_http_failed_handler_cleanup.py "$vj" --evidence "$output/failedHandlerSource"
python3 scripts/checks/product/check_vj_http_failed_handler_cleanup.py "$vj" --program --evidence "$output/failedHandlerProgram"
python3 scripts/checks/product/check_vj_http_bind_cleanup.py "$vj" --evidence "$output/bindSource"
python3 scripts/checks/product/check_vj_http_bind_cleanup.py "$vj" --program --evidence "$output/bindProgram"
python3 vj_packages/backendBoot/tests/benchmark.py "$vj" --evidence "$output/overhead"
```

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
| Public lifecycle | The HTTP owner must deliver a Server API and an independent consumer driver for bind-ready, close, repeated close, drain deadline, and forced cancellation. That driver is not implemented. No command currently passes this phase. Process-signal tests remain a separate verified scope. |
| Commercial release | Run the listed consumer, payload, failure, conformance, and benchmark commands on every claimed target/mode. Add publication and lifecycle drivers before release. This phase has no passing aggregate command yet. |

## Current runtime and release gaps

- Public listener readiness and stop/drain/deadline handles are absent from `std.http`. The owning implementation is the HTTP coordinator and intrinsic/public HTTP boundary.
- A minimal `try/catch` source parses and checks but execution rejects the unimplemented checked-CFG statement. Automatic failed Task recovery into package error middleware needs compiler/runtime support. Explicit failure outcomes and transport-generated 500 responses are separate verified mechanisms.
- Complete Express 5 path grammar, callback-array overloads, built-in Application setting rules, mount hooks, and every HTTP default require conformance gates. Custom string-setting inheritance and scoped identity are implemented in the candidate and still require its executable checks.
- Cleanup failure aggregation, multi-worker lifecycle behavior, non-macOS targets, checked-artifact package failure matrices, registry publication, and production-load capacity are not qualified by these experiments.

Commercial release requires closing the public lifecycle, conformance, distribution, and workload gates above.
