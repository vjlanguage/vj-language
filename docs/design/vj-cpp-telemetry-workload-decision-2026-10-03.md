# C++ Telemetry Aggregation Workload

Status: workload selected; application correctness and performance unmeasured. No compiler/runtime, Rust or Cargo change is selected before measurement.

## Need and placement

The qualified VJBlog read/edit contracts include database work. They do not establish comparable behavior for CPU-heavy application data transformation. A stateless batch-aggregation service is a representative backend/automation task: accept a JSON event batch, validate its schema, compute per-service counts, duration totals and failure counts, and return an acknowledgement. This belongs in benchmark applications and their independent contract harness, not language core or standard library. It supplies inspectable input/output evidence and a reproducible path for agents to diagnose and repair. Complexity is two small applications and a shared independent workload oracle.

## Application contract

GET /health returns an exact JSON readiness acknowledgement. POST /v1/aggregate accepts application/json, a nonempty ASCII batchId of at most 64 characters and an events array containing 1–256 events. Each event contains service (api, worker or scheduler), durationMs as a canonical decimal string from 0 to 1,000,000 inclusive, and failed as a boolean. Unknown properties are ignored. Last duplicate occurrence of a recognized property wins. Both applications parse the complete body once and reject malformed, non-object or schema-invalid requests with a fixed 400 response. Wrong media type returns 415; wrong method/path returns a fixed 404. Responses include matching JSON content type, no-store cache control and nosniff headers. Every successful response echoes batchId and reports all three service summaries in fixed order, including zero-count services. No state, cache, prepared response or database is involved.

The measured corpus contains valid UTF-8 scalar strings and finite JSON numbers; unknown fields exercise escaping and nested values. Qualification includes simple duplicate-property, malformed-document, missing-field, wrong-type, bound and routing/media errors. This scoped differential corpus does not establish arbitrary JSON/protocol parity: invalid UTF-8, unpaired surrogates, duplicate properties containing hidden invalid values, pathological nesting, body-limit transport responses and client-abort behavior remain outside this first acquisition. These limits must be reported, not inferred from passing sampled cases.

## Ownership and execution

The ordinary C++ command performs complete static checking, then runs the application through its configured normal execution strategy. Its request owns a fully buffered body; one typed JSON tree lives through validation/aggregation, and the response owns serialized output. The Node comparator uses its ordinary HTTP server, buffers and parses the same body, checks the same application schema and computes the same output. There are no application effects before readiness other than normal listener setup. SIGTERM must close each server normally; forced termination invalidates lifecycle qualification.

Both applications use their normal built-in HTTP APIs. The comparison does not add Express to one application without corresponding application requirements. No score from this new workload transfers to the VJBlog generation.

## Work order and measurement

First freeze an independent corpus with literal expected summaries. Qualify both applications and all five unchanged C++ products via ordinary commands. Validate status, required response headers and complete JSON content, including batch identifiers, on every response. Begin with a small diagnostic acquisition to reveal unsupported semantics and order-of-magnitude costs; its short load is not a sustained score. Then select sufficient steady-state duration and retain ten alternating pairs, exact products/source/environment, absolute values/ranges, matched ratios and intervals. Record startup, throughput, p95, CPU per valid response and peak RSS with explicit observer scope. Profile the current real workload before selecting a new engine rewrite. Failed qualification must be fixed at its owner before performance is admitted.
