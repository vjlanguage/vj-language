# VJBlog HTTP Composition Replacement

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Product entrypoint cut over to the replacement router with 32 routes; security headers, request IDs, Origin policy, CORS preflight, and bounded fixed-window rate limiting now use replacement middleware/runtime; post/page/media mutations and remaining shared middleware parity remain incomplete
Scope: Replace the VJBlog Express application graph with one VJ-owned HTTP router and the replacement `std.http` runtime

## Current ownership and root cause

`vjblog/api.vj` constructs a mutable `vj-express.App`, applies Express-style
middleware, registers read/auth/mutation routes, then calls
`vj-express/appServer.run`. `appBootstrap.vj` and `routes.vj` share that
application object as the composition mechanism. Most route functions receive
both a legacy `Request` and mutable `Response`; they publish status, headers,
and bodies as side effects. Async handlers return `any` even though the old
server owns their completion.

The replacement HTTP boundary has a different ownership model: one process
owns the transport and one interpreter owner executes VJ callbacks. A handler
has the type `func(Request) -> Task<Response>`, and VJ owns a fixed set of
typed `Route` values compiled by `std.httpRouter`. Adapting `App` or a mutable
legacy response object to that boundary would preserve two incompatible
owners. The product must move as one server composition when the complete
route contract is ready; route families can be migrated and verified before
that cutover, but the final product must not retain a second server or a
permanent compatibility adapter.

The ordinary replacement run now resolves the active product graph and starts
the VJBlog listener through the replacement router. Seven old imports remain
in unreachable legacy Express modules; they are evidence about the retired
graph, not a list of wrappers to recreate. The active entrypoint is exercised
against a file-backed SQLite fixture over TCP. Full route parity remains
incomplete because post/page/media mutations and shared middleware are not yet
migrated.

## Target application composition

The package entrypoint owns startup and process lifetime. It builds one
immutable `ApplicationServices` value from validated configuration and
process-owned capabilities, then creates one route array and awaits one
`std.httpRouter.serve` task. Service state such as the database pool is opened
once and shared by captured route closures; request DTOs and responses remain
owned values. The database and listener close through the server task's
terminal lifecycle path, including failure and cancellation.

The application route-group interface is:

```vj
export struct ApplicationServices {
    database: Database,
    rootDir: string,
    environment: string,
    loginConfig: LoginConfig,
}

export func applicationRoutes(services: ApplicationServices) -> [Route]
```

Route groups are pure constructors: they do not listen, open process-global
resources, mutate a response, or hide errors. Their output is concatenated
once by the application composition owner. The new
`publicApplicationRoutes(database, rootDir, environment) -> [Route]`
constructor assembles all seven migrated public-read groups in one table.
This is an intermediate migration boundary. The new
`applicationRoutes(services) -> [Route]` constructor combines twelve public
routes, four typed authentication routes, nine typed admin-read routes, six
category/tag mutation routes, and the site-settings mutation route under one
table. All route groups share the
process-owned database capability and authentication verifier. `vjblog/api.vj`
now owns typed startup configuration, directory creation, schema validation,
the SQLite pool, key capabilities, and one HTTP listener; it no longer imports
the legacy Express server. Development uses a per-process Ed25519 pair from the
OS random source when deployment keys are absent, while production requires
explicit keys. A real ordinary `vj run vjblog/api.vj` process serves `/health`
and public taxonomy requests over TCP; a repeatable CLI process test exercises
that product entry against an isolated SQLite fixture.
Taxonomy
creation uses SQLite `RETURNING` to obtain its generated identifier from the
same insert operation; deletion removes join rows and the taxonomy row in one
transaction. An ordinary `vj run` TCP test checks public responses, admin reads,
mutation authentication, admin-only settings access, validation order,
conflicts, create/update/delete responses, join cleanup, settings readback, and
author profile persistence. The services value is immutable for the route-
table lifetime and captured by route closures. Post/page/media mutation routes
remain unmigrated. Security headers, request IDs, Origin checks, and configured
CORS preflight, and process-local fixed-window rate limiting now use the new VJ
middleware/runtime owner and are tested over the product TCP path. Request
logging, trusted-proxy deployment behavior, TLS listener support, transport
body-limit error conversion, distributed rate limiting, and JSON
not-found/handler-error mapping remain unmigrated and must be resolved before
whole-app parity. The fixed-window state contract and its capacity trade-off
are recorded in the [rate-limit runtime decision](vj-http-rate-limit-runtime-boundary-2026-09-28.md).
Admin reads and taxonomy lookups use
`std.db.queryOrNull` only where an explicit fallback is defined; strict queries
continue to propagate task failure. `std.db.executeOrNull` and its transaction
counterpart preserve a typed optional result when a handler must translate a
write failure into its established HTTP error response. They are explicit
failure policies; `execute` and `executeTransaction` remain strict.

Cross-cutting request behavior uses `std.httpRouter.Middleware =
func(Handler) -> Handler`. Middleware is composed once around the terminal
route handler, not installed through mutable App registration calls. Error
conversion is explicit at handler boundaries: expected validation and
not-found outcomes produce the established HTTP status and JSON contract;
database, filesystem, crypto, or transport failures remain distinguishable
until the application maps them to the established public error response.
No failure may become an empty success response.

## Invariants

- One process has one HTTP listener owner and one route table.
- Route handlers return exactly one typed response or a task failure; they do
  not retain a response writer or mutate a shared response handle.
- The interpreter alone reads or mutates VJ values. The transport receives
  only owned request/response data and stable callback identifiers.
- Process resources have one owner and explicit startup/shutdown order. A
  request cannot outlive the resource scope promised by its handler.
- Static checking covers every reachable route and service before any module
  initializer, database mutation, or listener startup.
- The new route groups are temporary migration components until connected to
  the single product composition. A route is not considered migrated while
  the old App still owns its product path.
- The final cutover deletes `vj-express` from VJBlog dependencies, removes the
  old app/server/composition modules and mutable response APIs, and removes
  obsolete standard-library imports. It does not ship both servers.

## Migration and acceptance order

1. **Public read groups:** move health, taxonomy, archive/feed, page/post
   detail, and search routes to typed `Request -> Task<Response>` handlers. Reuse the
   Node response oracle and identical SQLite fixture. Preserve query parsing,
   status, headers, ordering, visibility, and error behavior.
2. **Authentication:** the package-exported login, session, refresh, and logout
   routes use the typed HTTP/SQLite boundaries, bounded asynchronous bcrypt, and
   process-owned Ed25519 signing and verification capabilities. The ordinary TCP
   process test checks malformed and wrong credentials, public user shape, signed
   access-token claims and verification, refresh-token digest persistence and
   rotation, replay-family revocation, logout revocation, and rejection after
   logout. Middleware integration, storage-failure parity, and broader lifecycle
   failure/concurrency cases remain.
3. **Admin reads and mutations:** the nine admin-read endpoints now use the
   typed database and shared session-verification boundaries. Remaining work is
   to migrate mutations by domain and preserve transaction, file-cleanup,
   request-validation, and failure-ordering behavior.
4. **Composition:** (partially implemented for public reads, auth, and admin
   reads) assemble the migrated groups under one route constructor; add the
   remaining mutation groups, shared services, and middleware to that owner.
   Compare the full registered route inventory and run the shared request and
   error oracle over the complete graph.
5. **Finish product parity:** migrate post/page/media mutations and shared
   middleware, remove the Express dependency and old route/server owners, then
   run ordinary `vj run vjblog/api.vj` through initialization, readiness, and
   the complete response oracle. No per-family compatibility server remains.
6. **Qualify performance:** only after full semantic parity, run at least ten
   interleaved Node/VJ pairs on cold source and ordinary validated artifacts.
   Report every startup and sustained metric independently under the active
   benchmark contract. This design and its route tests claim no performance
   improvement.

## Workload inventory and evidence

The Node control currently covers 12 public reads, four authentication
handlers, nine admin reads, and 17 mutations. The initial VJ route composition
registers these families through three owners: `registerReadApiRoutes`,
`registerAuthApiRoutes`, and `registerMutationApiRoutes`. The migration order
above groups behavior by resource requirements; it does not reduce the route
inventory or authorize dropping an endpoint.

The health group implements `/health` using filesystem metadata and one
SQLite schema/count probe; the
taxonomy route group implements `/api/categories` and `/api/tags`; the
archive group implements its index, year, and year/month reads; the public
content group implements `/api/feed` and `/api/metadata`; the post-list
group implements `/api/posts` with page-size limits and out-of-range page
clamping; and the detail group implements `/api/posts/:slug` and
`/api/pages/:slug`. The search group implements `/api/search`, including
Node-compatible query string conversion, public-post filtering across title,
excerpt, source, and HTML, page-size limits, page clamping, and invalid-query
responses. The groups use one process-owned database pool,
parameterized SQL, typed JSON values, and the replacement router. Process-level
tests import the groups through VJBlog's declared package self-reference
exports, send real TCP requests, and compare status, content type, and response
body against Node handler contracts for visibility filtering, ordering,
pagination, path validation, metadata selection, detail shapes, related
taxonomy, search behavior, schema readiness, directory state, and error
responses. The combined route constructor is also exercised through ordinary
`vj run` over real TCP: taxonomy requests reach the correct handlers and an
unmatched path returns the router's 404. This verifies the current public
route composition, not the full product listener or application service
lifecycle. It covers the twelve public-read handlers only. The
taxonomy group uses a closed `TaxonomyKind` enum and both query branches return
the same five-column row shape, so unsupported kinds and branch-specific
column offsets are excluded by the type and data contracts. The
complete VJBlog application, startup, and performance remain `Incomplete` or
`Unknown` as recorded in the [performance scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md).
