# Greenfield HTTP Workload Behavior Inventory

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Evidence inventory for one server diagnostic workload; not a language architecture decision
Scope: The existing VJBlog startup and the `/health`, `/api/posts`, and
`/api/metadata` benchmark workload

## Decision

Use the VJBlog HTTP workload as one server behavior target in the replacement
workload portfolio. It does not define the general language feature set or
select the compiler, execution engine, collector, scheduler, or runtime
architecture. This inventory records observable behavior and the capabilities
needed for this workload only. It does not adopt the current VJ compiler, VM,
standard-library architecture, prepared image path, or module-loader design.

Earlier narrow parser/name-resolution and integer-only compiler prototypes
were removed because they made an implementation subset look like an
architecture. This inventory specifies product behavior independently of
those prototypes. No runtime or performance claim can be based on their tests.

## Evidence Sources

- `vjblog/api.vj`: ordinary application startup, configuration lookup,
  schema validation, listener startup, and current main entry pattern.
- `vjblog/src/api/appBootstrap.vj`: middleware and complete route graph
  construction.
- `vjblog/src/api/routes.vj`: direct and asynchronous handler registration,
  arrays of methods/paths/functions, and imported handler composition.
- `vjblog/src/api/handlers.vj`: async public handlers and their call chain.
- `vjblog/src/api/authHandlers.vj`, `vjblog/src/api/mutationHandlers.vj`, and
  the corresponding support modules: authentication, authorization,
  validation, CRUD, and media lifecycle behavior.
- `vjblog/tests/integration/testApiAuthContract.vj` and
  `vjblog/tests/integration/testApiPostMutations.vj`: executable examples of
  authentication, token rotation/replay, authorization, CRUD, settings, and
  media request/response contracts.
- `benchmarks/http/nodeVjblogExpressEquivalentServer.mjs`: Node control's
  configuration, SQLite setup, route registration, middleware, and handlers.
- `scripts/benchmarks/run_vjblog_api_baseline.mjs`: startup and load protocol.
- `scripts/benchmarks/vjblog_response_contract.mjs`: independent status,
  response-header, and JSON-body oracle.

The corresponding historical architecture is evidence about required
behavior only. Its representations and implementation boundaries are not
constraints on the replacement.

## Measured Scenario

The default load uses these three paths:

1. `GET /health`
2. `GET /api/posts`
3. `GET /api/metadata`

With the populated fixture enabled, the benchmark validates response status,
headers, and every response body against fixed expectations. The fixture
includes two published posts, an absent/hidden post behavior, paging edge
cases, metadata escaping, relation data, and health predicates over required
tables, schema version, administrator presence, published-post count, and site
title. The benchmark measures process spawn to a validated health response,
readiness across all three paths, and sustained concurrent requests. It
reports server CPU during load, throughput, p95, and RSS separately.

Startup work includes resolving runtime configuration, checking the SQLite
schema and required content/media directories, constructing middleware and
route state, then opening the listener. A replacement comparison must use the
same fixture state, environment, and route response oracle. Compilation and
artifact restore are separate measured startup components; neither may be
silently omitted from ordinary `vj run` results.

## Scope and Equivalence Limits

The VJ route graph registers 42 HTTP method/path handlers: 12 public read
routes, 9 additional admin read routes, 4 auth routes, and 17 mutation routes.
The Node control implements all 12 public reads, including detail, archive,
feed, search, and taxonomy behavior, against SQLite. The four Node
authentication handlers have local lifecycle tests, and all nine admin-read
handlers have SQLite-backed response-shape, authorization, and missing-resource
tests. Cross-runtime differential coverage for those routes is still
incomplete. All 17 mutation routes now have Node handlers: category/tag CRUD,
settings, page CRUD, post CRUD, and media upload/update/delete/bulk operations.
The media control uses Busboy to parse multipart input as a stream with a
10 MiB per-file limit and validates type signatures before writing files.
Focused local tests cover representative JSON and multipart mutations; full
cross-runtime differential coverage is still incomplete.
The populated response fixture is version 2 and includes a published page used
by the public page route. Public-read request validation remains separate from
admin/auth validation. Startup and full-application ratios remain invalid
while implemented admin/auth/mutation behavior has not been differentially
checked against VJ. The Node control no longer has mutation placeholders, but
route coverage alone does not establish full-application equivalence. Overall
VJBlog performance remains **unknown** until the full registered application
behavior is equivalent.

One later one-pair ReleaseFast smoke validated all 12 public-read paths through
the same status/body/header oracle during warmup in both lanes. Only one
measured request followed, and auth/admin/mutation routes were not included.
This is oracle-path evidence only, not full route parity or performance data;
the raw record is retained under
`docs/research/evidence/vjblog-public-read-equivalence-smoke-2026-09-28/`.

The Node control now uses the `cmark-gfm` 0.9.0 binding with the same five
extensions as the VJ native renderer. Eight representative raw-render fixtures
match the VJ renderer byte for byte. A Node implementation of VJBlog's common
Markdown preprocessing and HTML contract also matches one composite fixture
against the current VJ renderer, including paragraph breaks, task lists,
heading IDs, external links, image attributes, and uploaded video links. Ordered
list-boundary preprocessing and excerpt generation still lack automated
differential coverage; one manually executed VJ probe confirmed the tested
excerpt example. This does not establish full Markdown equivalence or full-app
performance.

The original gap covered 9 admin reads, 4 authentication routes, and 17
mutations. The mutations include database CRUD and media upload/replacement,
preview, and bulk operations. No pre-existing Node backend implementation was
available. Node admin reads, authentication, category/tag CRUD, and settings
update were implemented from the VJ handler/repository behavior and local
integration fixtures. The Node page/post/media mutation handlers also have
local SQLite or filesystem tests. Those tests verify Node behavior in
isolation but do not establish cross-runtime parity; route-count parity alone
does not validate startup equivalence.

`vjblog/api.vj` also contains a prepared-startup hook and process-local global
state for an historical startup-image path. The replacement workload must be
specified around ordinary source execution and process-local initialization.
Prepared hooks, hidden caches, and serializer-specific state are excluded from
the new source contract unless an ordinary-path requirement independently
proves their need.

## Scenario Capabilities (Behavior Evidence Only)

The workload demonstrates these capabilities in the source or in the code
called by its entry point:

| Capability exercised | Observed in this scenario | Behavior needed to reproduce this scenario |
|---|---|---|
| Modules and imports | Named imports, default imports, transitive application modules | Deterministic module identity, explicit exports, cycle policy, interface validation, side-effect-free compile analysis |
| Entry and initialization | `main` and application startup calls; configuration and data validation before readiness | One ordinary `vj run app.vj` entry rule; process effects occur at runtime; deterministic module initialization order |
| Functions as values | Route tables contain handler functions; registration passes handler arrays | Function type identity, callable values, arity/type checks, stable handler references |
| Records and collections | App/request/response/config/result records and arrays of methods, paths, and handlers | Value types with a defined layout/value semantics, typed collection behavior, iteration costs |
| Dynamic data | HTTP query values, SQLite rows, JSON payloads, optional fields, and `any` return values | Explicit dynamic/JSON boundary representation, checked field/index/conversion failures, predictable boxing and allocation costs |
| Async functions | Public handlers and database-backed operations use `async`/`await` | A specified task/result model, suspension state ownership, cancellation, failure propagation, and scheduler resumption |
| Effects and I/O | Filesystem checks, environment, SQLite, HTTP listener, clocks, process exit | Explicit blocking/async effects, latency-sensitive progress guarantees, resource lifecycle, deterministic shutdown |
| Errors | Schema-not-ready startup failure, HTTP 404/429/5xx, handler/database failures | Distinct startup, request, and cancellation errors; observable status/body/header parity |
| Mutation and state | Middleware request counters, rate buckets, configured application state | Explicit mutability and concurrency rules; no shared-state data race; ownership/lifetime of listener state |
| Serialization | Escaped strings, stable field names, identifiers encoded as strings | Canonical JSON semantics, Unicode and escaping rules, exact number/string behavior |

This list is based on the measured route closure. It is not a general feature
wish list. Generics, macros, reflection, pattern matching, and legacy workflow
syntax are not required by this scenario unless another selected product
workload supplies evidence.

## Workload-Specific Constraints

1. The semantic model must resolve modules and function values, not only local
   identifiers. The local binding pass is one component of a module-aware
   resolver and cannot be the final semantic boundary.
2. Execution strategy is not specified by this workload inventory. Direct
   interpretation, eager compilation, lazy compilation, and persisted
   executables remain candidates. Measure all work on the ordinary
   `vj run app.vj` path, including any cost shifted to the first request. A
   candidate is rejected only when its observable behavior or measured
   application-level tradeoffs fail the declared gates.
3. Application construction and runtime initialization need a clean boundary:
   compiler analysis is pure; module initialization and resource acquisition
   occur in a process instance; listener readiness is an explicit event.
4. SQLite and HTTP operations must not block latency-sensitive request
   progress. The scheduler topology is open; the workload's database mode must
   be fixed and disclosed for both runtimes.
5. JSON and database values cross dynamic boundaries, but the whole language
   need not become dynamically typed. A statically checked core with explicit
   `JsonValue` boundaries is a candidate contract; its runtime costs still
   require measurement on the equivalent route closure.
6. The current Node adapter has an explicit route set and fixed contract. Its
   async worker database option is a separate benchmark configuration; do not
   combine results from sync and worker modes into a single ratio.

## Next Design and Acceptance Work

1. Expand this diagnostic route sample into a full-equivalence VJBlog/Node
   scenario, or explicitly define a smaller independently equivalent server
   application. The full VJBlog option now has Node handlers for every route;
   it requires cross-runtime response oracles and differential integration
   coverage for the complete route set. Do not use this three-route sample as a
   startup architecture selector.
2. Select a compact portfolio of real applications that exercises distinct
   runtime costs. Record actual source, dependency/data fixtures, output
   oracles, lifecycle, ordinary launch command, and comparable Node controls.
   Keep unsupported workload domains explicitly unvalidated.
3. For each unresolved semantic or implementation decision, state the
   competing designs, the exact workload that distinguishes them, and the
   falsifiable correctness/performance gate. Implement only after that record
   selects a design; benchmark through ordinary product commands.

## Replacement Status at Inventory Creation (2026-09-27)

The former lexer/parser/HIR prototype and the later integer-only LLVM compiler
slice were removed because their narrow implementation boundaries were
defining the replacement architecture. The greenfield design drafts were
withdrawn before implementation decisions were selected. At the time this
inventory was created, no replacement compiler or runtime had been selected
by ordinary `vj run` or benchmarked; all replacement startup and steady-state
performance metrics were **unknown**.

As of 2026-09-28, a Rust replacement engine and an early `vj` binary target
exist. The target supports synchronous zero-argument programs, stdout, and
dynamic JSON parsing/serialization, but it is not wired into the repository's
current launcher. HTTP, SQLite, async host I/O, nominal `JsonValue` conversion,
VJBlog equivalence, and all replacement performance measurements remain
incomplete or **unknown**. See the [current performance scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md).
