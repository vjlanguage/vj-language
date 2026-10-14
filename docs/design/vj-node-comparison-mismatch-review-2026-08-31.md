# VJ/Node comparison mismatch review

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the current HTTP benchmark scope — 2026-08-31

This review closes the P0-02 evidence gate for the benchmark comparisons that
already exist. It does not claim Node parity for capabilities whose acceptance
rows remain `partial` or `open`.

## Comparison contract

The public-handler comparison has two workload lanes:

| Lane | Node fixture | VJ fixture | Compared shape |
|---|---|---|---|
| `shape` | `benchmarks/http/nodeExpressBenchmarkServer.mjs` | `benchmarks/http/vjExpressBenchmarkServer.vj` | `GET /health`, `GET /api/items/42`, `POST /api/echo` with `{name:"vj"}` |
| `middleware` | `benchmarks/http/nodeExpressMiddlewareBenchmarkServer.mjs` | `benchmarks/http/vjExpressMiddlewareBenchmarkServer.vj` | The same three requests behind one global pass-through middleware |

For both lanes, the harness asserts HTTP 200 and exact response JSON. The
request body, route parameters, methods, and response fields are therefore
part of the workload contract, not assumptions made after a measurement.

The direct `RequestFrame`/`ResponseSink` pair is a separate `raw-frame` lane:
`/native` accepts GET and POST and returns text. It must not be compared with
the public `Request`/`Response` handler lane because the handler ABI and object
materialization are different.

## Runtime lane boundaries

The default `vj-express-native` run uses `BENCHMARK_NATIVE_ROUTE_PLAN=0`, which
keeps the native VJ result on the same generic public-handler boundary as the
Node control and VJ source process. Enabling `BENCHMARK_NATIVE_ROUTE_PLAN=1`
is a specialization experiment; the harness labels the result
`vj-express-native-route-plan` and records
`comparisonLane=specialized-route-plan`. It cannot merge with the generic
handler summary by runtime label.

The benchmark keeps Node, VJ source, and VJ native as separate process lanes.
It also keeps process-to-port readiness, application readiness, first request,
steady-state throughput/latency, RSS, keep-alive reuse, and shutdown as
separate observations. A native or warm result is not silently substituted for
source-process startup.

## Executable review

Run:

```bash
python3 scripts/checks/runtime/check_vj_node_comparison_mismatch_review.py --self-test
```

The checker audits both public fixture pairs, the direct raw-frame fixture
pair, the runner's lane labels and startup fields, and the default route-plan
boundary. Its self-test mutates a route and the route-plan default in memory;
both mutations must be rejected. This prevents an unreviewed workload or
specialization mismatch from passing as a comparison merely because the
benchmark process completed.

The actual VM/native execution evidence remains owned by the focused runtime
checker:
`scripts/checks/runtime/check_vj_runtime_execution_modes.py` proves source VM,
artifact VM, startup-image, direct native, and server startup traces and
semantic output. This review checker only closes comparison-shape integrity;
it does not replace those execution gates or create capability evidence for
streaming, aborts, body limits, TLS, WebSocket, workers, or logging.

## Explicit remaining boundaries

The review does not compare the public handler lane against Node's raw
`http.createServer`, does not credit the route-plan specialization as generic
handler performance, and does not turn a local Express dependency into a clean
package/deployment result. The open and partial rows in
`docs/design/vj-node-class-acceptance-matrix-2026-08-31.md` remain open.
