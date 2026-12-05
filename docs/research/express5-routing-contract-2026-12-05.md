# Express 5 routing contract for VJ

## Scope and reference sources

The VJ backend package must let an installed-package consumer organize an application with middleware, modular routers, nested routers, and mounted applications. The execution model must preserve Express routing semantics.

This report compares official documentation, implementation, and maintained upstream tests. Source inspection establishes the contracts below. Upstream tests were read, not executed in this research pass.

The retained source snapshots are Express commit `43fca52d28a422c8be48fd489cbd4f2d6152bab6` and pillarjs/router commit `d4f4d863778a4db895b71c55aa8c26d45f61cf03`. Their package manifests identify versions 5.3.0 and 2.3.0. Express declares a router version range, so these independently pinned snapshots are not a dependency lock. Exa also returned a cross-check against tagged Express 5.2.1 and router 2.2.0. The implementation findings below were checked against the retained snapshots.

Primary references:

- [Express application API](https://expressjs.com/en/5x/api/application/)
- [Router API](https://expressjs.com/en/5x/api/router/)
- [Routing guide](https://expressjs.com/en/guide/routing.html)
- [Middleware guide](https://expressjs.com/en/guide/using-middleware.html)
- [Error handling](https://expressjs.com/en/guide/error-handling.html)
- [Express 5 migration guide](https://expressjs.com/en/guide/migrating-5.html)
- [Application implementation](https://github.com/expressjs/express/blob/43fca52d28a422c8be48fd489cbd4f2d6152bab6/lib/application.js)
- [Router dispatcher](https://github.com/pillarjs/router/blob/d4f4d863778a4db895b71c55aa8c26d45f61cf03/index.js)
- [Route implementation](https://github.com/pillarjs/router/blob/d4f4d863778a4db895b71c55aa8c26d45f61cf03/lib/route.js)
- [Layer implementation](https://github.com/pillarjs/router/blob/d4f4d863778a4db895b71c55aa8c26d45f61cf03/lib/layer.js)

Retained inputs and source URLs are under `docs/plan/evidence/vj-backend-boot-build-2026-12-05/express-research/`.

## Core objects and ownership

| Object | Responsibility | Observable consequence |
| --- | --- | --- |
| Application | Callable HTTP handler, application settings and identity, root router, server convenience API | An app can run independently or mount inside another app |
| Router | Ordered stack of middleware and route layers | Routers are reusable middleware with nested execution scopes |
| Route | One path and an ordered method-handler stack | `route(path).get(...).post(...)` shares route identity and position |
| Layer | Path matcher and one dispatcher or middleware handler | Prefix matching and endpoint matching have different rules |
| HTTP server | Listening sockets and connection lifecycle | `app.listen()` returns a server, not an app or a task representing its whole lifetime |

`express()` constructs a function that calls `app.handle`. Express 5 creates the root router through a cached getter. JavaScript callability and prototype inheritance are host mechanisms. VJ can represent their observable behavior with typed dispatch and explicit application context.

## Ordered dispatch

Registration order is part of the public contract. A parameter route registered before a literal route can respond first. Middleware and routes occupy the same ordered stack. A later match remains reachable when an earlier handler continues.

`use('/foo', handler)` matches a prefix at a path-segment boundary. It matches `/foo` and `/foo/bar`, but not `/foobar`. Endpoint routes match the whole pathname subject to their routing options. Query strings do not participate in pathname matching.

The dispatcher reevaluates method and pathname while advancing. Middleware can rewrite them and affect later layers. An index may accelerate candidate lookup only if candidates retain registration order and resumable continuation state.

## Router mounts and subapplications

When a router mounts at `/api` and receives `/api/users/42?active=1`, the child sees `/users/42?active=1`. `baseUrl` contains the concrete matched mount prefix. `originalUrl` retains the incoming URL. Nested mounts accumulate `baseUrl`.

On continuation, the router restores the removed prefix and the caller's routing context. Parameters belong to a layer and router scope. `mergeParams` defaults to false. When enabled, child named parameters override same-named parent parameters. Returning to the parent restores its parameters.

Router options default to case-insensitive matching and non-strict endpoint trailing slashes. Explicit subrouters own their options. Strict endpoint routing does not turn middleware prefix matching into exact endpoint matching.

Mounting an Application through `Application.use` adds behavior beyond a Router:

- Parent and mount-path metadata.
- A mount event.
- Child application identity during child dispatch.
- Settings and request/response prototype fallback to the parent, with child overrides and default-setting rules.
- Restoration of the parent's application context when the child continues, including error continuation.

Path concatenation alone cannot implement these contracts. A child that completes the response does not automatically continue into parent middleware.

`Router.use` treats an application as ordinary callable middleware. It does not install the `Application.use` mount hook. An additional [TCP observation](../plan/evidence/vj-backend-boot-build-2026-12-05/express-research/nestedAppViaRouter.json) confirms that an App mounted through a Router has no inherited custom setting or attached parent, and its application identity remains visible after it continues through the Router and outer App. This distinction must remain explicit in a typed adapter.

## Control flow and errors

| Operation | Effect |
| --- | --- |
| `next()` | Continue from the current handler position |
| `next('route')` inside a Route | Skip the remaining handlers of that Route and search subsequent layers |
| `next('router')` | Exit the current Router to its caller |
| `next(error)` or synchronous throw | Enter error dispatch from the current position |
| Rejected returned promise | Forward the rejection into error dispatch |
| Fulfilled returned promise | Do not automatically continue or send a response |

Normal handlers are skipped while an error is pending. Error handlers can recover with `next()` or propagate with `next(error)`. JavaScript identifies error handlers by four declared arguments. VJ should use an explicit error-handler type.

A VJ endpoint returning `Task<Response>` is a host adaptation. Its returned value can mean a terminal response, but that is not Express promise fulfillment semantics. Middleware must represent continuation, route skipping, router exit, and errors separately.

## Route forms and HTTP defaults

Method APIs accept multiple handlers and nested handler arrays. `all` belongs to an endpoint Route and differs from prefix middleware. `route(path)` inserts a Route immediately. Adding methods to that Route later does not move its stack position.

Express 5 string paths use path-to-regexp v8 grammar:

- `/:id` captures a segment.
- `/*splat` captures one or more segments as an array.
- `/{*splat}` also permits the root path.
- `/:file{.:ext}` uses an optional brace group.
- Arrays provide alternative paths for one layer.
- Explicit regular expressions use a separate matching path.
- Old Express 4 embedded string regex and optional `?` syntax are not the Express 5 grammar.

Captured values are decoded. Malformed encoding is an error rather than an ordinary nonmatch.

HEAD falls back to GET within a Route when that Route has no HEAD handler. A separate later HEAD route does not override an earlier GET route that already responds. The response transport must suppress the HEAD body.

Automatic OPTIONS collects methods from matching routes when execution reaches router completion. It returns 200 with a deduplicated, sorted Allow list and text body, including implied HEAD for GET. Explicit handlers can override the response. Unknown paths fall through.

Ordinary method mismatch falls through to the next layer, then the parent, then the final 404 handler. Express does not add an automatic 405 response. A handler that neither responds nor continues remains pending.

## Startup and shutdown

`app.listen()` creates an HTTP server around the application and returns that server's listen result. Application construction and mounting do not require listening.

Connection draining belongs to the host server. Express does not install an automatic application shutdown manager. VJ needs a distinct server handle and tested stop-accepting, active-request completion, and resource-cleanup behavior. Its handle can follow the Node ownership model without claiming a Node `http.Server` ABI.

Typed resource startup can remain an optional VJ facility. It must not introduce a competing route dispatcher or force a dependency-injection container into ordinary applications.

## Consumer layout

Express prescribes no mandatory directory hierarchy. A small consumer can use this organization:

```text
serverApp/
  vj.json
  server.vj
  app.vj
  routes/
    users.vj
  middleware/
    authentication.vj
```

`app.vj` composes middleware and routers without opening a listener. Route modules export Router values. `server.vj` acquires resources, creates the app, and owns the listening-server lifetime. A child app uses the same composition model and can also have its own executable entry point. Avoid mandatory controller, service, or module frameworks.

## Executable reference observations

A loopback TCP oracle executed 23 cases using Node v26.13.0, Express 5.3.0, router 2.3.0, and path-to-regexp 8.4.2. The resolved dependency lock and [actual results](../plan/evidence/vj-backend-boot-build-2026-12-05/express-reference-results.json) are retained. This is a package-consumer experiment, not execution of the complete upstream test suite.

The cases assert registration order, interleaved continuation, nested URL and parameter restoration, route skipping, subapp identity and inherited custom settings, late child registration, Route creation position, HEAD handler identity, automatic OPTIONS, method-mismatch 404, prefix boundaries, wildcard arrays, optional paths, alternative paths, parent-parameter isolation, child overrides, strict and case-sensitive matching, rewrites, nested callback arrays, and error recovery.

The rerunnable oracle is `vj_packages/backendBoot/tests/expressReference.cjs`. Install its development-only reference under the generated output root and pass that dependency root and an evidence filename. Express is not a runtime dependency of the VJ package.

## Consequences for the VJ prototype

Startup-flattened route groups and middleware wrappers do not satisfy the full Express execution contract. The existing `std.httpRouter` specificity policy and automatic 405 behavior cannot serve unchanged as the Express-compatible dispatcher. The selected package candidate uses an ordered dispatcher and shared registration handles; its executable qualification is recorded separately.

The target data model is Application → ordered Router layers → Route handler stacks, with scoped mount frames and explicit dispatch outcomes. Keep the HTTP transport separate. Reuse path primitives only where their documented semantics match.

The next implementation gates must exercise observable behavior:

1. A parameter route before a literal route wins unless it continues. Multiple matching routes remain reachable.
2. Middleware, routes, and error handlers retain interleaved registration order.
3. Nested mounts trim and restore URL, base URL, parameters, and application identity.
4. Route skip and router exit affect exactly their own scopes.
5. Method mismatch falls through. HEAD and OPTIONS follow Route-local behavior.
6. Path grammar, case sensitivity, strict routing, and merged parameters match the selected contract.
7. An extracted package supports a modular consumer, independent server startup, and child-app mounting.
8. Bind failure, asynchronous handler failure, and shutdown complete the intended resource cleanup exactly once.

## Verification limits

This is a source-backed contract study. It does not establish that the VJ prototype implements these contracts. The full upstream API also includes request/response helpers and rendering facilities outside the current backend-core scope. SSR and built-in rate limiting remain outside this package's requested scope.
