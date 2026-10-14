# VJBlog Replacement Standard Library Blockers

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Core crypto and bounded bcrypt host primitives, nominal JSON object materialization, async closure-capture liveness, and typed SQLite boundaries are fixed; application migration remains incomplete
Scope: The replacement Rust CLI's attempt to load and check `vjblog/api.vj`

## Evidence

The repository workspace now declares VJBlog and Express as schema-v1 package
members. VJBlog's local dependency and both packages' explicit exports resolve
through the replacement resolver.

An earlier import inventory found 18 distinct `std.*` modules across
production VJBlog/Express source files, including legacy files no longer
reachable from the current product entry. The replacement tree now contains
fourteen modules:
`std.db`, `std.http`, `std.httpRouter`, `std.io`, `std.json`,
`std.jsonValue`, `std.string`, `std.env`, `std.clock`, `std.datetime`,
`std.fs`, `std.url`, `std.crypto`, and `std.markdown`. Six modules in the
broader production source inventory remain absent: `std.dispatch`, `std.net`,
`std.object`, `std.process`, `std.promise`, and `std.task`. The new
`std.crypto` wrapper provides validated Ed25519 capabilities, SHA-256,
base64url, random tokens, and UUID v4 through ordinary host calls; it does not
yet provide the legacy JWT surface or asynchronous password verification.
`std.array` is no longer directly imported by production VJBlog/Express source.
The current `vjblog/api.vj` product entry passes full graph checking, starts
through ordinary `vj run`, and serves its migrated route table through the
replacement router. Its TCP integration test checks health, taxonomy,
security headers, CORS, preflight, and rate-limit behavior. The six absent
modules above remain references in the broader legacy source inventory, not
blockers for that current entry graph.

To separate missing module files from the runtime contract behind them, the
same replacement executable was run against the existing source tree:

```sh
engine/target/debug/vj run vjblog/api.vj --stdlib stdlib/std
```

This legacy-overlay experiment predates migration of Express and VJBlog to
`std.clock` and `std.datetime`; its counts remain a historical snapshot rather
than a current dependency inventory. At the time, the frontend loaded the
source closure and reported 465 unresolved names across 27 source files. An
independently traversed static-import closure contains 85 source files. The
diagnostic counts were:

| Owner | Unresolved runtime-prefixed calls | Other unresolved names |
| --- | ---: | ---: |
| Existing `stdlib/std` | 428 | 4 |
| Existing Express source | 7 | 11 |
| VJBlog source | 0 | 15 |
| Total | 435 | 30 |

Those 465 diagnostics contain 394 distinct unresolved names. The 30
non-prefixed names include source globals such as `print` and `assert`; the
other 435 are underscore-prefixed references to the legacy runtime. The
existing `std.*` source files therefore expose useful workload behavior, but
their wrappers depend on runtime owners that do not exist in the replacement.

The diagnostic references by source owner are:

| Source owner | Unresolved references |
| --- | ---: |
| `std.fs` | 78 |
| `std.net` | 67 |
| `std.json` | 65 |
| `std.db` | 51 |
| `std.dispatch` | 39 |
| `std.crypto` | 23 |
| `std.task` | 21 |
| `std.promise` | 20 |
| `std.string` | 19 |
| `std.process` | 13 |
| `std.time` | 13 |
| `std.array` | 11 |
| `std.object` | 8 |
| `std.env` | 3 |
| `std.markdown` | 1 |
| Express source | 18 |
| VJBlog source | 15 |

These are compile-time unresolved-reference counts in the legacy source
overlay, not runtime call frequency, execution cost, or benchmark workload
weight. `std.array` remains in this overlay because its legacy `std.json`
imports it; the replacement VJBlog/Express sources no longer depend on it.
The high-level system boundaries most represented are filesystem, networking,
JSON, and database access; choosing an implementation order still requires
tracing each public operation to its observable application behavior.

## Root cause

The default-run failure is not solved by adding empty module files. Pointing
the replacement at the existing standard library resolves the imports, then
exposes 435 missing legacy runtime operations and 30 other unresolved names.
Copying old module files would carry their old intrinsic surface into the new
runtime and conceal the actual design work.

The remaining module list is an import-resolution symptom, not the primary
integration boundary. The replacement `std.http` contract is
`Handler = func(Request) -> Task<Response>`; its router selects a compiled
method/path pattern and calls that handler. The current
`vjblog/src/api/routes.vj` imports `vj-express/app`, `appRoutes`, the legacy
`Request`/`Response` types, and registers mostly two-argument handlers that
mutate a response handle. The entrypoint in `vjblog/api.vj` then passes that
legacy `App` to `vj-express/appServer.run`. This ownership and result-shape
mismatch is why implementing legacy `std.net`, `std.dispatch`, or
`std.promise` would be the wrong next step: it would restore the replaced
server rather than move the application onto the new HTTP service.

The route workload and response oracle already exist, but the VJ business
handlers and route composition have not been migrated to the new ownership
model. The next integration unit must convert application handlers to return
typed `Response` values, compose them through `std.httpRouter`, and retain the
same request validation, database work, headers, errors, and output checked by
the shared oracle. It must not keep the Express `App` or mutable response
object as a second permanent application API.

The broader legacy-source inventory still includes six absent modules, down
from the earlier inventory that included `std.array` and `std.fs`. This source
inventory does not establish which legacy operations the current product needs.
Some may be replaced by language semantics, some by new typed standard-library
APIs, and others by runtime services with explicit async, failure, resource,
and ownership contracts. The diagnostic names are an inventory to classify,
not a host ABI specification.

The replacement engine now has an ordinary-process integration test that
creates a file-backed SQLite database, starts the typed HTTP router, awaits a
database query from a request handler, and returns the row in the HTTP response.
Its first run exposed that CFG async liveness omitted the local bindings listed
by a later `MakeClosure` capture. The CFG liveness pass now treats those
bindings as uses, and a focused analysis test plus the end-to-end process test
pass. This closes an async-frame correctness defect in the selected new
service boundary; it does not resolve the remaining VJBlog imports or establish
application compatibility or performance.

Two production-shaped handlers have since been migrated as an isolated
vertical slice: `vjblog/src/api/publicTaxonomyRoutes.vj` implements public
category and tag listing against the replacement `std.http`, `std.db`,
`std.jsonValue`, and `std.string` contracts. An ordinary `vj run` process test
exercises the real HTTP and SQLite paths and checks Node-equivalent JSON
responses, including published and due-scheduled visibility, category
descriptions, and string-valued identifiers and counts. Matching Node tests
check both contracts. The module is a declared VJBlog package export.
The process test now imports this public export through VJBlog package
self-reference, so it exercises the real exported source module without
copying its implementation into a temporary application package.

This route exposed two general host-boundary defects. SQLite expression
columns such as `COUNT(*)` may lack declared type metadata, so row decoding
now uses each non-NULL value's runtime SQLite storage class. Typed JSON object
fields are nominal VJ `JsonField` structs, not dynamic objects; JSON
materialization now constructs that declared nominal layout. A parsed-object
enum-match defect was found when the new login route read request credentials
and fixed at the JSON host boundary. The login process test now covers parsing,
nominal field access, and enum payload checking through an ordinary TCP request. These two migrated handlers do not make
the legacy app entrypoint load; its module imports and server ownership still
need deliberate graph migration.

The replacement clock boundary separates Unix wall time from a
process-relative monotonic duration clock and routes sleep through the existing
asynchronous service owner. UTC parsing uses an optional result for invalid
input, and calendar conversion uses Chrono. VJBlog and Express production
sources now use these APIs; VJBlog elapsed-time probes no longer subtract
wall-clock readings. The new ordinary `vj run` process test covers epoch
conversion, invalid-date rejection, wall-clock values, monotonic elapsed time,
and asynchronous sleep. This removes one shared dependency family from the
broader source inventory; it does not establish full VJBlog compatibility or
performance.

The new `std.markdown` module is a wrapper over the replacement Rust Markdown
owner. Its ordinary process test checks a selected CommonMark/GFM profile,
line-break behavior, raw HTML omission, and executable-scheme filtering. The
old VJBlog helper graph still depends on legacy `std.object` exports, so the
page/post mutation routes require a new blog-content renderer before they can
meet the Node response contract. Do not solve this by restoring the old
dynamic-object helper graph as a permanent compatibility layer.

The replacement `std.fs` receives the resolver's canonical entry source path
and distinguishes its directory from the process working directory. Its
initial APIs cover lexical absolute paths, existing-path canonicalization,
symlink-following metadata, existence/type checks, and one-level directory
creation. A process-level `vj run` test invokes the source from a different
working directory and verifies path bases and metadata. This removes the
filesystem import-resolution blocker but not all VJBlog filesystem behavior;
async file contents and media upload migration remain unimplemented.

`std.url` now parses raw query strings into ordered typed name/value records.
An ordinary `vj run` test covers duplicate keys, form-style plus decoding,
percent-decoded UTF-8, empty values, malformed percent escapes, and invalid
UTF-8. This provides a shared query boundary for route migration; path
parameter decoding and application integration remain incomplete.

## Next work

1. Replace the VJBlog route composition and handler result contract with the
   selected `std.http`/`std.httpRouter` boundary. Migrate related handler
   families together so no route depends on mutable Express response state.
2. Trace each remaining operation in the reachable application graph to
   observable behavior and a new owner: language operation, pure library,
   typed OS capability, HTTP service, database service, or test/debug behavior.
3. Add only the services required by the migrated graph, each end-to-end from
   source API through static types, host declaration, runtime owner, resource
   lifetime, failure behavior, and behavioral tests. Do not copy a legacy
   intrinsic merely because its wrapper imports it.
4. Re-run ordinary `vj run vjblog/api.vj` and update this inventory from new
   diagnostics. Do not claim application support until full static checking,
   initialization, listener readiness, and the complete response oracle pass.

No startup, throughput, latency, CPU, or memory measurement was made. All
VJ/Node application performance metrics remain `Unknown`.
