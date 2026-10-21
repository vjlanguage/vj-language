# Node and VJ HTTP baseline

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This document records the current `VJ-ENG-B01` cross-runtime harness. Its VJ
fixture uses the maintained `std.http` and `std.httpRouter` boundary. The
retired `vj-express` transport, integrated native listener, raw-frame lane, and
prepared-image lane are not valid targets for this product comparison.

The current HTTP comparison has four ordinary lanes: `node` (the Node.js
Express control), `source` (ordinary `vj run app.vj` with adjacent artifacts
and run caches disabled), and `program` (a checked program produced once with
`vj build --emit program`, then started with ordinary `vj run artifact.vjp`),
plus `aot` (the same public build command with `--aot`, then ordinary
`vj run artifact.vjp`).
The source, program, and AOT lanes all use the maintained `component-runtime`
owner. They are separate cohorts and must not be merged. A result is valid
only after every status, response body, required header, keep-alive reuse, and
graceful shutdown assertion passes.

Run it from the repository root:

```bash
BENCHMARK_ROUNDS=2 \
BENCHMARK_REQUESTS=400 \
BENCHMARK_CONCURRENCIES=1,4,16 \
BENCHMARK_ONLY=node,source,program,aot \
BENCHMARK_OUTPUT=/tmp/vj-node-express-baseline.json \
./scripts/benchmarks/run_node_vj_http_benchmark.sh
```

`BENCHMARK_CONCURRENCIES` runs every listed concurrency through the same
fixtures and emits per-runtime/per-concurrency mean, minimum, and maximum
throughput plus mean latency and startup fields. The singular
`BENCHMARK_CONCURRENCY` remains supported for one-point runs. The retired
`native`, `vj-raw`, and `node-raw` lane names are rejected by the harness.

For CPU comparisons on macOS, provide the admitted Darwin task-info observer
used by the VJ Blog matrix:

```bash
BENCHMARK_PROCESS_METRICS_OBSERVER=/path/to/process-observer \
BENCHMARK_ONLY=node,source,program,aot \
./scripts/benchmarks/run_node_vj_http_benchmark.sh
```

With this variable set, the harness takes resource snapshots immediately
before and after each measured load and reports cumulative user-plus-system
CPU deltas. Without it, CPU values use the platform `ps` fallback and may be
too coarse for short or high-concurrency runs; those values are diagnostic,
not acceptance evidence.

The real VJBlog product matrix uses the same three concurrency points by
default. Run the mixed application workload for an overall product signal,
then run isolated endpoint lanes so transport, metadata, and database work
are not conflated:

`BENCHMARK_VJBLOG_LANE=default` (the default) measures the real
`vj run app.vj` source path. `BENCHMARK_VJBLOG_LANE=source` is an explicit
source control. `BENCHMARK_VJBLOG_LANE=program` uses a checked-program
artifact, while `BENCHMARK_VJBLOG_LANE=aot` uses an artifact built with
`vj build --aot --emit program`; both are started through ordinary `vj run`
and reported as separate cohorts. These lanes must never be merged.

```bash
for lane in source program aot; do
  BENCHMARK_COMPARE_NODE=1 \
  BENCHMARK_VJBLOG_LANE="$lane" \
  BENCHMARK_CONCURRENCIES=1,4,16 \
  BENCHMARK_WORKLOAD_PATHS=/health,/api/metadata \
  BENCHMARK_OUTPUT="/tmp/vjblog-${lane}-metadata.json" \
  make bench-vjblog-api

  BENCHMARK_COMPARE_NODE=1 \
  BENCHMARK_VJBLOG_LANE="$lane" \
  BENCHMARK_CONCURRENCIES=1,4,16 \
  BENCHMARK_WORKLOAD_PATHS=/api/posts \
  BENCHMARK_OUTPUT="/tmp/vjblog-${lane}-posts.json" \
  make bench-vjblog-api
done
```

`/health` and `/api/metadata` are the non-post control lane; `/api/posts` is
the database/business lane. Each lane still provisions the same isolated
schema, records cold and warm process results, asserts successful HTTP
responses, and verifies graceful shutdown when requested.

`BENCHMARK_WORKLOAD=shape` is the default three-route stable-shape workload.
Use `BENCHMARK_WORKLOAD=middleware` for the equivalent routes behind a real
global `next()` middleware in both Express implementations. The middleware
lane is intentionally reported under distinct runtime names so its results
cannot be merged with the no-middleware shape lane.

Use `BENCHMARK_WORKLOAD=middleware-stateful` to qualify middleware effects as
well as response behavior. Both fixtures increment a process-owned request
counter for every ordinary route request and expose `GET /middleware/count` as
an excluded read-only snapshot. The maintained benchmark records the counter
before and after each measured load and requires the delta to equal the number
of status/body/header-validated responses. This lane remains separate from the
stateless middleware lane and is available for source, checked-program, and
AOT runs.

The Node server resolves Express from the checked-in `website/node_modules`
installation. The dependency source and version must be recorded with each
benchmark artifact; this lane does not install packages during measurement.

The current harness measures process-to-readiness, first successful request,
fixed-concurrency wall-clock throughput, latency percentiles, RSS, and
shutdown. Response-body correctness and actual client socket reuse are also
asserted. Its cold-process definition intentionally does not clear compiler or
filesystem caches; cold filesystem/cache and packaged-artifact lanes remain
separate tasks in the runtime Matrix.

The Node and VJ shape fixtures are reviewed as one request contract: the same
three paths, methods, request body, status, and response JSON are asserted for
both runtimes. The raw `RequestFrame`/`ResponseSink` pair is historical
evidence and must not be compared with the public handler lane.

The VJ fixture uses the maintained `std.httpRouter` listener, which is
signal-aware through the shared runtime shutdown state. Set
`BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN=1` to turn the real-listener shutdown
check into a failing regression gate.

The real VJBlog API startup lanes are separate:

```bash
BENCHMARK_OUTPUT=/tmp/vjblog-api-baseline.json make bench-vjblog-api
```

The default lane measures the actual database/schema bootstrap and public API
paths under `vjblog/api.vj`; its first round uses an empty temporary run-cache
directory and its later round reuses that directory. Prepared startup images
are historical evidence only and are not part of the current ordinary-product
comparison.

Startup tracing is disabled for timing runs because phase tracing writes many
events and changes process cost. To prove artifact selection or inspect phase
boundaries, collect a separate diagnostic run with
`BENCHMARK_STARTUP_TRACE=1`; do not mix its readiness or throughput with
uninstrumented timing medians. The default Node control keeps synchronous
SQLite on Node's event loop as the product-level comparison. To isolate runtime
cost from VJ's asynchronous database execution model, run the separate Node
worker-thread control. It uses the same SQL, fixture, response contract, and
an eight-worker/4096-pending-job bound as VJ. Worker threads remain in the same
process, so process CPU and RSS include their resources.

The following prepared-image commands are retained only to reproduce sealed
historical evidence; they must not be presented as current VJ/Node parity:

```bash
BENCHMARK_VJBLOG_LANE=node-equivalent \
BENCHMARK_NODE_DB_AB=1 \
BENCHMARK_ROUNDS=5 \
BENCHMARK_CONCURRENCIES=16 \
BENCHMARK_OUTPUT=/tmp/vjblog-node-db-model-ab.json \
make bench-vjblog-api
```

The harness counterbalances sync-first and worker-first pairs. Keep the
synchronous product control and async worker control as separate results; do
not merge their medians. Profile the Node event loop and DB worker threads
separately when using the async control.

```bash
BENCHMARK_VJBLOG_LANE=prepared \
BENCHMARK_ROUNDS=2 \
BENCHMARK_CONCURRENCIES=1,4,16,64 \
BENCHMARK_OUTPUT=/tmp/vjblog-prepared.json \
make bench-vjblog-api
```

When `VJBLOG_PREPARED_IMAGE` is omitted, the lane builds a fresh prepared image
from the current source and compiler once per benchmark run. The preparation
time is reported separately and excluded from process `timeToReadyMs`. A
caller-supplied image is also supported for artifact-specific validation. The
prepared lane starts the selected image directly, disables adjacent-image
selection and the ordinary run cache, and records
`executionMode=prepared-image`. It must show no source or compiler startup
phases; its result is not merged with source, linked-bytecode, or
native-executable results.

The lane may use `VJ_RUN_CACHE=0` for a source cold-start measurement. The
source linker now publishes the authenticated dependency metadata closure even
when entry-cache reuse is disabled, so the typed HTTP request boundary is
available before the first HTTP frame. An explicitly scoped
`VJ_RUN_CACHE_DIR` remains useful when measuring cache creation and warm
reuse, but it is no longer required merely to make this application correct.
