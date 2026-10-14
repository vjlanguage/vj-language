# VJ Network Resource Index

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-25
**Purpose:** Provide one entry point for research on the VJ network stack, HTTP server, and network performance.
**Scope:** Repository design contracts and migration evidence, plus verifiable upstream primary sources.

## Current findings

The libhv-to-libuv migration is closed for macOS arm64 and Linux arm64 through B00–B10. It is a completed backend migration, not an active performance task. Windows runtime acceptance remains deferred. Future network work must start from a real workload profile or missing product semantics; do not reopen the migration queue or treat old batches as a current plan.

libuv provides event loops, nonblocking TCP/UDP, DNS, and a thread pool. It does not provide TLS or define VJ's HTTP semantics, resource ownership, cancellation, error shape, or VM callback boundary. Keep the layering explicit:

```text
VJ API / Express
    -> VJ HTTP and WebSocket protocols, request lifecycle
    -> VJ owner loop / callback dispatch
    -> libuv transport and OS readiness
```

## Quick links by question

| Question | VJ material | Upstream primary source | Current status |
|---|---|---|---|
| Is the network migration still a bottleneck or active task? | [B10 closure evidence](../plan/evidence/vj-network-libhv-libuv-b10-closure/README.md) | [libuv releases](https://github.com/libuv/libuv/releases) | macOS/Linux arm64 migration is closed. Do not reopen it. Windows deferral is a platform-acceptance item. |
| Which layer parses, copies, and dispatches HTTP requests? | [Migration capability matrix](../plan/vj-network-libhv-to-libuv-migration-matrix-2026-08-31.md) | [Node llhttp binding](https://github.com/nodejs/node/blob/main/src/node_http_parser.cc), [llhttp state machine and generator](https://github.com/nodejs/llhttp) | Study parser and HTTP boundaries. Upstream parser benchmarks do not replace VJ end-to-end measurements. |
| How are socket I/O, worker I/O, and callback ownership divided? | [Network resource lifecycle contract](../plan/vj-language-network-resource-task-contract-2026-07-30.md) | [libuv design](https://docs.libuv.org/en/v1.x/design.html), [thread pool](https://docs.libuv.org/en/v1.x/threadpool.html), [Node event-loop guide](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop) | TCP network I/O runs on the loop thread; blocking file, DNS, or user work uses the shared worker pool; VJ callbacks must resume on their owner. |
| Where are timeout, close, and cancellation semantics defined? | [Timeout and close contract](../plan/vj-language-network-timeout-close-contract-2026-07-30.md) | [libuv handles and requests](https://docs.libuv.org/en/v1.x/design.html) | The VJ contract is normative; libuv lifecycle rules provide only the lower-level boundary. |
| Can libuv provide TLS? | [Migration matrix, NET-TLS-01](../plan/vj-network-libhv-to-libuv-migration-matrix-2026-08-31.md) | [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) | No. TLS adapters, certificate policy, and resource ownership belong to a separate VJ layer. |
| How can we determine whether networking causes the Node performance gap? | [Current root-cause checkpoint](../design/vj-startup-and-request-performance-root-cause-2026-09-25.md) | [Node diagnostics](https://nodejs.org/en/learn/diagnostics), [Go diagnostics](https://go.dev/doc/diagnostics) | Collect CPU and wait evidence for matched VJ/Node workloads. RPS differences alone do not prove a network-layer bottleneck. |

## Version and evidence anchors

Separate fixed evidence from rolling discovery links. Only fixed evidence supports a specific design conclusion; rolling links help locate upstream material.

| Component | Confirmed anchor | Usage boundary |
|---|---|---|
| Vendored libuv | Submodule commit `1157b320b2a66214d31a9db2ea44611f64d68ff6`; repository manifest identifies it as `1.52.2-dev`. | Check the vendored checkout first when reasoning about VJ behavior. Do not assume the `v1.x` docs exactly match it. |
| Node control | The recorded equivalent HTTP calibration uses Node `v24.14.1`. | Use the runtime version in each benchmark JSON. Rerun after Node/V8 updates; do not generalize performance across versions. |
| llhttp | Node binding is in `src/node_http_parser.cc`; upstream `main` is rolling. | Use it to study Node's parser/buffer/callback integration. Pin an llhttp commit and check VJ contracts before adopting a mechanism. |
| Express | VJ is compared with the fixed Express-equivalent application in this repository's benchmark, not arbitrary Express applications. | Match routes/middleware, database, connection reuse, concurrency, response bodies, and client validation. |

The network topic alone provides no evidence that the libuv migration caused or fixed the Node performance gap. Ordinary request-performance claims must use matching VJ/Node benchmark records and CPU/wait profiles.

## Repository authorities

| Purpose | Document | Status and use |
|---|---|---|
| Backend capabilities, API mapping, and B00–B10 acceptance | [`vj-network-libhv-to-libuv-migration-matrix-2026-08-31.md`](../plan/vj-network-libhv-to-libuv-migration-matrix-2026-08-31.md) | Migration decisions and capability matrix. B00–B10 are closed; use as historical architecture and acceptance evidence, not as an open queue. |
| Migration schedule, dependencies, and deferrals | [`vj-network-libhv-to-libuv-reverse-schedule-2026-09-02.md`](../plan/vj-network-libhv-to-libuv-reverse-schedule-2026-09-02.md) | Audit the completed migration scope and Windows deferral; not a new implementation plan. |
| Final libhv removal evidence | [`b10-closure/README.md`](../plan/evidence/vj-network-libhv-libuv-b10-closure/README.md) | Migration endpoint, including maintenance cleanup, focused suites, VM/native checks, packaging, and SBOM evidence. |
| VJ network handles and task/GC/shutdown ownership | [`vj-language-network-resource-task-contract-2026-07-30.md`](../plan/vj-language-network-resource-task-contract-2026-07-30.md) | Consult for handle capture, cancellation, `defer`, and runtime shutdown. |
| Network API layering | [`vj-language-network-http-library-boundary-2026-07-30.md`](../plan/vj-language-network-http-library-boundary-2026-07-30.md) | Responsibilities of `std.net`, `std.http`, and HTTP frameworks. |
| Timeout and close semantics | [`vj-language-network-timeout-close-contract-2026-07-30.md`](../plan/vj-language-network-timeout-close-contract-2026-07-30.md) | Language contracts for timeout, half-close, and close behavior. |
| Public network types | [`vj-language-network-types-contract-2026-07-30.md`](../plan/vj-language-network-types-contract-2026-07-30.md) | Contracts for addresses, connections, and listeners. |
| Runtime startup and request execution | [`vj-startup-and-runtime-competitive-research-2026-09-21.md`](vj-startup-and-runtime-competitive-research-2026-09-21.md) | Network is one layer of end-to-end cost; read alongside startup, artifacts, dispatch, tiering, and request-path work. |

## Reading migration evidence

`docs/plan/evidence/vj-network-libhv-libuv-b*` stores migration evidence by batch; these are not independent design documents. Read the migration matrix and B10 closure first, then follow the relevant capability. Do not read every batch directory from the beginning.

- `b00`: freeze pre-migration behavior and baseline.
- `b01–b02`: loop/thread ownership and TCP/UDP/DNS transport.
- `b03–b05`: HTTP parser/serializer, server, client, TLS, and lifecycle.
- `b06–b07`: Promise/task and product compatibility, WebSocket/TLS.
- `b08`: performance, stress, and soak comparisons.
- `b09–b10`: release dependency switch, libhv removal, and integrity closure.

Performance JSON and traces are raw records of individual runs. Do not treat a number as a general conclusion without checking workload, revision, platform, command, request validation, and control group. Passing migration acceptance does not establish Node.js performance parity.

## Upstream primary sources

### Recommended order: follow one request end to end

Fix one VJ HTTP workload before reading by language. Follow its data through each layer and record the corresponding VJ functions, allocation/copy counts, owner thread, and measurable quantities.

1. **HTTP bytes to request:** Read the [Node llhttp binding](https://github.com/nodejs/node/blob/main/src/node_http_parser.cc) and [llhttp parser](https://github.com/nodejs/llhttp). Inspect incremental parser state, input-buffer lifetime, callback count, header limits, and error handling. The Node binding uses buffer-slice callbacks; determine whether VJ copies extra data instead of inferring behavior from parser-only benchmarks.
2. **Socket readiness to callback:** Read [libuv loop design](https://docs.libuv.org/en/v1.x/design.html), then inspect the target OS implementation: [Linux poller](https://github.com/libuv/libuv/blob/v1.x/src/unix/linux.c), [BSD/macOS kqueue poller](https://github.com/libuv/libuv/blob/v1.x/src/unix/kqueue.c), or [Windows IOCP backend](https://github.com/libuv/libuv/tree/v1.x/src/win). Map accept/read/write/close registration and callbacks to the VJ owner loop. Verify platform code against VJ's vendored commit.
3. **Application callback and response writes:** Read [Node HTTP server](https://github.com/nodejs/node/blob/main/lib/_http_server.js), [Node stream implementation](https://github.com/nodejs/node/tree/main/lib/internal/streams), and the [Node stream backpressure contract](https://nodejs.org/api/stream.html#buffering). Trace request construction, routing, response queues, `write` results, drain/flush, and close cleanup. Nonblocking does not mean queue-free or copy-free.
4. **Alternative scheduling models:** Read [Go net/http](https://github.com/golang/go/tree/master/src/net/http), [Go runtime netpoll](https://github.com/golang/go/blob/master/src/runtime/netpoll.go), and [SwiftNIO EventLoop](https://github.com/apple/swift-nio/blob/main/Sources/NIOCore/EventLoop.swift). Go combines goroutines with an integrated poller; SwiftNIO uses explicit event-loop ownership and channel pipelines. Compare only scheduling/allocation costs observed in the workload; do not transplant abstractions from a different concurrency model.
5. **Transport, security, and measurement:** Follow [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) and the VJ adapter separately. Use [Node diagnostics](https://nodejs.org/en/learn/diagnostics), [Go diagnostics](https://go.dev/doc/diagnostics), and a same-machine system profiler. Separate CPU, poll waits, worker queues, and client limits before considering a parser, poller, or thread-model change.

These source links are discovery points, some on rolling branches, not version-pinned design evidence. Before adopting a mechanism, record the checked-out tag/commit, files, symbols, vendored VJ version, and relevant language contract.

### Event loop and transport

- [libuv design overview](https://docs.libuv.org/en/v1.x/design.html): handle/request lifetimes, loop-thread constraints, network I/O, and worker-pool boundaries.
- [libuv API documentation](https://docs.libuv.org/en/v1.x/): API, close callbacks, TCP/UDP, DNS, and thread-pool contracts. VJ changes must be checked against the vendored version and source.
- [libuv repository](https://github.com/libuv/libuv): implementation, releases, and platform backends; documentation alone is not source confirmation.
- [Node.js Event Loop and Worker Pool](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop): Node's product-level explanation of JS callbacks, nonblocking network I/O, and worker-pool work.
- [Node.js source: libuv integration](https://github.com/nodejs/node/tree/main/src): how libuv completions return to the JS/Isolate owner. Check source revision and documentation against VJ.

### HTTP parser, clients, and servers

- [llhttp source and design README](https://github.com/nodejs/llhttp): Node-maintained HTTP parser generator; inspect incremental parsing, syscall/buffer boundaries, error handling, and security limits. Adopting it is a dependency decision; upstream benchmarks alone are insufficient.
- [Node.js Undici repository](https://github.com/nodejs/undici): Node HTTP client dispatcher, connection pool, backpressure, and benchmark implementation.
- [Undici Client contract](https://github.com/nodejs/undici/blob/main/docs/docs/api/Client.md): single-origin/single-connection behavior and lifecycle.
- [Undici Pool contract](https://github.com/nodejs/undici/blob/main/docs/docs/api/Pool.md): pooling and concurrent dispatch. Match connection count, pipelining, keep-alive, and client behavior in comparisons.
- [uWebSockets source](https://github.com/uNetworking/uWebSockets): upstream reference for the VJ WebSocket backend; review API, lifecycle, and license at a pinned revision.
- [mbed TLS source and documentation](https://github.com/Mbed-TLS/mbedtls): cryptographic library reference for the VJ TLS adapter; libuv does not implement TLS.

### Language-level concurrency semantics

- [Go net/http source](https://github.com/golang/go/tree/master/src/net/http): actual handler, connection-state, server-shutdown, and read/write-deadline implementations.
- [Rust Tokio source](https://github.com/tokio-rs/tokio): executor/reactor, task wakeups, I/O readiness, and cancellation ownership. Tokio is not equivalent to Node's single-owner-loop model.
- [SwiftNIO source](https://github.com/apple/swift-nio): event loops, channel pipelines, buffers, and handler lifecycle.
- [Zig standard-library networking](https://github.com/ziglang/zig/tree/master/lib/std): OS socket wrappers and error/allocator design for a specific version. Zig networking APIs evolve, so pin the source version.

## Rules for connecting research to VJ root causes

Each network study must answer one concrete VJ question and record this chain:

1. **VJ observation:** Describe a reproducible difference and full environment using a real HTTP/TCP workload on the ordinary `vj run app.vj` path.
2. **Local attribution:** Use a profiler, trace, or counters to find the owning frame for CPU, allocations, waits, lock contention, or system calls. Do not infer a cause from aggregate RPS.
3. **Upstream mechanism:** Pin the upstream version/commit; inspect the implementation and contract; state the mechanism and its applicability conditions.
4. **VJ design decision:** State preserved semantics, owner boundaries, data-structure/state-machine changes, and failure/cancellation cleanup. Do not merely copy names or add a side path.
5. **Validation loop:** Run correctness, VM/native parity, ordinary product-path, and equivalent Node-control checks for cold/warm states with enough repetitions. Report raw results, spread, and workload limits; do not claim a gain if the result is not significant.

## Remaining evidence gap

The migration records establish network-backend boundaries and migration correctness, but do not determine the network share of the current VJ request-performance gap. The most valuable new evidence is a production-shape VJ CPU profile that does not alter the measured execution path, paired with a fully equivalent Node profile under the same workload. Map both profiles to their owning components and separate network waits from application/VM CPU before proposing a parser, event-loop, or poller change.
