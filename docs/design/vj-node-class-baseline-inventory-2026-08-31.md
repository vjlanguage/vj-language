# VJ Runtime Node-Class Baseline Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-31

Status: inventory only; this document does not claim Node parity.

The baseline follows the first P0-02 task in
`docs/plan/vj-runtime-node-competitive-batch-tasks-2026-08-26.md`. The Node
reference surface is the current official Node HTTP, Streams, Worker Threads,
Cluster, and Process documentation. The VJ column records repository evidence
that exists today; `partial` means an implementation or narrow fixture exists
but the required capability-wide acceptance gate is still open.

| Node-class capability | Node reference boundary | VJ evidence observed in this repository | Status |
|---|---|---|---|
| HTTP/1.1 | HTTP server/client with streamed messages and headers | `std/net`, libhv backend, `benchmarks/http/README.md`, real HTTP fixtures | partial |
| Keep-alive and connection reuse | Agent/server keep-alive and idle-connection lifecycle | libhv transport ownership and HTTP benchmark socket-reuse assertions | partial |
| Headers | Normalized headers plus raw/duplicate-header policy | request/header accessors and default-header Express fixtures | partial |
| Body limits | Explicit request/header size limits and rejection policy | Existing transport has parser boundaries, but no single capability gate records the public limit contract | open |
| Chunked responses | Incremental transfer without buffering the full response | libhv response path contains chunked/end-header handling; no complete public VJ contract fixture | partial |
| Streaming | Readable/writable stream lifecycle and bounded backpressure | response writes are currently buffered/synchronous at the framework boundary | open |
| Aborts | Request/response abort propagation and abort errors | timeout/close coverage exists; full client-abort propagation is not closed | open |
| Timeouts | Request, headers, socket, and operation timeout ownership | `std.net` polling timeouts and network timeout/close checks exist | partial |
| Routing | Ordered routes, parameters, wildcards, mounted routers | Express route, parameter, nested-router, and native route-plan fixtures | observed narrow surface |
| Middleware | Ordered middleware, `next`, and route middleware | Express middleware and native middleware-plan checks | observed narrow surface |
| Error middleware | Error propagation and terminal response behavior | Express error middleware fixtures and native error-plan checks | observed narrow surface |
| Cookies | Cookie parsing/serialization and response attributes | request cookie accessor tests and Express cookie support modules | partial |
| TLS boundary | TLS listener/client ownership and certificate configuration | No completed VJ TLS acceptance row in the current runtime program | open |
| WebSocket boundary | Upgrade and connection lifecycle separate from HTTP | WebSocket APIs and transport boundary checks exist; lifecycle parity gate is open | partial |
| Async/await | Promise continuation, rejection, and event-loop resumption | Node-aligned VJ async/await contract and VM/native concurrency checks | observed mechanism; broader fairness gate open |
| Worker offload | Worker pool/thread messaging, transfer, cancellation, and failure | `std.net.runNativeWorkers` and process/filesystem primitives exist; general worker contract is open | partial |
| Process signals | Signal handlers, graceful shutdown, and child/worker lifecycle | shared runtime shutdown plus real artifact/server graceful-shutdown checks | partial |
| Logging | Process/runtime logging and error-channel behavior | runtime log bridge and application logging surfaces exist; no unified Node-class logging contract | partial |
| Profiling | Runtime/CPU/heap/trace observability | startup trace, VM stats, DB/HTTP profiles, and benchmark artifacts exist | partial |
| Testing | Unit/integration/e2e runner and deterministic failure reporting | `zig build test`, VJ source fixtures, and product acceptance scripts | observed tooling; capability coverage remains open |
| Package dependencies | Package manifest, resolution, lockfile, install isolation | VJBlog package checks and module-pack admission checks exist; clean-machine closure is P2 | partial |
| Deployment | Reproducible artifact staging, startup, migration, and shutdown | native artifact, `vj-server`, package-root, and real VJBlog gates exist; release matrix remains open | partial |

## Evidence boundary

The current source/native evidence used during this inventory passed:

- `python3 scripts/checks/runtime/check_vj_runtime_execution_modes.py`
  — source VM, bytecode/image artifact startup, native artifact execution,
  cache/invalidation, and fail-closed invalid modes;
- `VJ_ARTIFACT_ROOT=<exact target root> python3 scripts/checks/stages/check_vj_startup_trace.py`
  — cold/warm source cache behavior, content invalidation, listener trace,
  and native startup trace;
- the existing real HTTP and Express checks named in the table above.

These are evidence references, not a denominator for Node parity. In
particular, a successful route or listener fixture does not close body limits,
streaming/backpressure, aborts, TLS, worker failure, clean installation, or
deployment. Those remain explicit future acceptance rows.

## Primary ownership classification

Each baseline item has one primary owner for task selection. Cross-layer
dependencies remain visible in the evidence and acceptance gate; they do not
create duplicate task ownership.

| Capability | Primary owner |
|---|---|
| HTTP/1.1 | runtime |
| Keep-alive and connection reuse | runtime |
| Headers | stdlib |
| Body limits | runtime |
| Chunked responses | runtime |
| Streaming | runtime |
| Aborts | runtime |
| Timeouts | runtime |
| Routing | framework |
| Middleware | framework |
| Error middleware | framework |
| Cookies | framework |
| TLS boundary | deployment |
| WebSocket boundary | stdlib |
| Async/await | language |
| Worker offload | runtime |
| Process signals | runtime |
| Logging | stdlib |
| Profiling | toolchain |
| Testing | toolchain |
| Package dependencies | package |
| Deployment | deployment |

The classification is intentionally primary-owner only: for example, a
framework route uses runtime transport, and a package release uses toolchain
commands, but the next task is selected from the owner of the missing
contract. No item is classified as `language` merely because it is exposed by
VJ syntax.

## Explicit non-goals and boundaries

These are deliberate scope boundaries for the current Runtime Superset
program, not silent incompatibilities:

- VJ is not a drop-in implementation of Node's JavaScript or npm module API;
  Node API names and JavaScript object semantics are reference mechanisms,
  while VJ language and stdlib contracts remain authoritative.
- A route/listener smoke test does not imply HTTP body-limit, streaming,
  backpressure, abort, timeout, TLS, or WebSocket parity. Each remains open or
  partial until its own acceptance row passes.
- VJ does not claim Node `worker_threads` or `cluster` API compatibility. VJ
  worker/process ownership, transfer, cancellation, and restart semantics are
  separate runtime contracts.
- HTTP/2/HTTP/3, TLS certificate automation, and arbitrary Node transport
  extensions are outside the current HTTP/1.1 baseline unless a later task
  explicitly adds them.
- A warm cache, native microbenchmark, or successful VM/native output is not a
  Node-class startup or throughput guarantee. Benchmark truth is deferred to
  P7 with raw artifacts and equivalent workloads.
- Package installation and deployment are not considered closed from a local
  repository run; clean-machine staging, package resolution, and release
  startup remain explicit P2/P7 gates.

## Primary Node references

- [Node HTTP API](https://nodejs.org/api/http.html)
- [Node Streams API](https://nodejs.org/api/stream.html)
- [Node Worker Threads API](https://nodejs.org/api/worker_threads.html)
- [Node Cluster API](https://nodejs.org/api/cluster.html)
- [Node Process API](https://nodejs.org/api/process.html)
