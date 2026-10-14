# VJ libhv to libuv migration audit and reverse schedule

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Audit date:** 2026-09-03

**Status:** Closed for the active macOS arm64/Linux arm64 scope; Windows is deferred

**Priority:** Highest active repository execution program

**Baseline commit:** `2a6312a9015378827126a09737dc6e31b600e861`

**Core migration target:** 2026-10-07

**Committed completion target:** 2026-11-04

## Authority and execution lane

The migration matrix remains the capability and batch authority:
[`vj-network-libhv-to-libuv-migration-matrix-2026-08-31.md`](vj-network-libhv-to-libuv-migration-matrix-2026-08-31.md).
This document owns only dates, dependency order, risk reserve, and schedule
control.

The migration owns the sole active execution lane from B00 through B10. The
VJ Runtime Superset program is paused at P3-04 and may resume only after B10 or
a recorded external blocker. Work completed here may be credited to Runtime
Superset P5-P7 only after its own acceptance mapping is audited.

## Audit result

| Audit dimension | Observed state | Scheduling consequence |
|---|---|---|
| Batch status | B00-B10 closed on 2026-09-03 for active macOS/Linux scope | No migration batch remains active; Windows remains deferred and is not a current gate |
| Stable capability registry | 14 NET-* capabilities already define ownership | Do not invent a second API or capability namespace |
| Existing libuv foundation | Vendored libuv `v1.x` at `1157b32`; per-VM `UvRealm`, `uv_async_t`, timers, worker work, and TCP/UDP loopback probes exist | B01/B02 reuse the realm and lifecycle code instead of adding another loop |
| Existing libhv HTTP owner | The old server/client monolith is excluded; the B05 client adapter is now closed on the libuv path | Client migration preserves the facade ABI and structured errors; B09/B10 remove residual libhv paths |
| Build ownership | libhv HTTP server objects are absent from macOS/Linux `libnet_backend.a`; client-required base/event/parser/client objects remain | B05 owns the libuv client behavior; B09/B10 remove residual include, archive, native-codegen, and release paths |
| Protocol parser | No maintained non-libhv HTTP parser such as llhttp is vendored | B03 includes dependency selection, license/build integration, parser state, limits, and fuzz/negative evidence |
| HTTP client | Current facade is a project-owned libuv DNS/TCP/TLS/read state machine; public timeout, GET/POST/custom/status cancellation admission and owner-loop in-flight cancellation are wired | B05 body limits, redirect acceptance, terminal conversion, and cleanup audit are closed; B07 is next |
| VM callback ownership | libhv currently queues work back toward the VM owner; libuv task realm now has an owner-scoped non-nested pump for Promise/task/network callbacks | B01/B06 architecture gates are closed; B07 product compatibility is next |
| Public facade | `src/vm/net_backend.hpp` already isolates listen/poll/reply/stop and client calls | Preserve this seam; no `uv_*` type may escape it; B07 is next |
| WebSocket conflict | Windows WebSocket still uses `net_backend_libhv_ws.cpp`, while B10 forbids remaining libhv paths | B07/B09 must preserve WebSocket behavior or obtain a separate explicit product decision; deletion is not migration completion |
| TLS boundary | libuv provides transport but not TLS; B05 owns a project mbedTLS TLS 1.2 provider and adapter handshake | B05 encrypted application IO, failure/close mapping, and real-peer evidence are closed |
| Existing verification surface | B00 froze the maintained HTTP/TCP/UDP/Promise/Express/VJBlog subset in a machine-readable manifest | Every later batch extends this baseline without weakening its negative gates |
| B00 defect yield | Baseline closure exposed six owning-layer defects across bytecode, loop ownership, dependency declaration, native layout, provider ownership, and linker process I/O | Increase reserve from 16 to 20 effective days; do not extrapolate a zero-defect migration path |
| Public HTTP timeout/cancellation contract | Additive `std.net`/`std.http` timeout entrypoints use the libuv owner deadline; zero disables, negative is `invalidArgument`, and terminal timeout is structured as `code="timeout"`. GC-managed cancellation tokens prevent public GET, POST, custom-method request, and status transport admission and support owner-loop timer triggers for admitted requests, all mapping to structured `code="cancelled"`; native executable paths use opaque registry handles | Timeout, cancellation, body-limit, redirect, result conversion, cleanup, and B06 ordering acceptance are closed with fresh macOS/Linux VM/native evidence; B07 is next; no undocumented default or ABI mutation |
| Release evidence | SBOM and compile-command tooling still identify libhv; libuv archive is already staged | B09 has concrete removal and positive-presence gates |
| Host resources | About 212 GiB free; no stale build is active | Resource pressure is not a current blocker |

## Scope correction

The original proposal said WebSocket remains unchanged in the first HTTP cut,
while B10 requires no libhv backend, include, archive, or runtime load path.
Those statements are compatible on macOS/Linux only because uWebSockets owns
that path; they conflict with the current Windows libhv WebSocket backend.

The executable interpretation is therefore:

1. B03-B06 migrate HTTP and shared event-loop ownership.
2. B07 proves Express/VJBlog and WebSocket behavior on every currently shipped
   backend path. A Windows libhv dependency must be replaced before B10, unless
   a separate accepted product contract removes that platform capability.
3. B09 verifies TLS, WebSocket, package, linker, SBOM, and platform staging.
4. B10 removes libhv only after no maintained product path depends on it.

No compatibility shim, curl process, hidden libhv fallback, or duplicate
public network API is permitted.

## Estimation model

One effective engineering day includes owning-layer implementation, focused
positive/negative tests, VM/native evidence, macOS/Linux evidence where the
batch requires it, matrix update, and an independent commit. Historical commit
count is not used as velocity.

| Batch | Effective days | Primary uncertainty |
|---|---:|---|
| B00 | Complete | Closed 2026-09-02; frozen commit and dual-platform evidence recorded |
| B01 | Complete | Closed 2026-09-02; owner, admission, ledger, and leased shutdown-race evidence recorded |
| B02 | Complete | Closed 2026-09-02; TCP/UDP/DNS, backpressure, cancellation, VM/native dual-platform matrix |
| B03 | Complete | Closed 2026-09-02; streaming request/body/response/reset corpus passed on both platforms |
| B04 | Complete | Closed 2026-09-02; public facade, bounded owner wait, semantic-pack VM/native, and no-server-linkage evidence |
| B05 | Complete | Closed 2026-09-02; client DNS/connect/TLS/read/redirect/timeout/cancellation state machine and public result cleanup audit passed |
| B06 | Complete | Closed 2026-09-02; Promise/task/network ordering and lifecycle evidence passed |
| B07 | 10 | Express, VJBlog, WebSocket, TLS, VM/native product compatibility |
| B08 | 5 | Controlled comparison, concurrency sweep, slow clients, 30-60 minute soak |
| B09 | 6 | Build, package, linker, SBOM, clean-machine and platform staging |
| B10 | 4 | Complete absence proof and full relevant regression suite |
| Risk reserve | 20 | Parser/TLS/WebSocket design repair, race/sanitizer failures, Linux release reruns |
| **Remaining** | **45** | **25 planned B07-B10 execution days plus 20 reserve days** |

### B07 slice ledger

| Slice | Status/date | Evidence and scheduling effect |
|---|---|---|
| B07-01 | Complete — 2026-09-02 | Native product HTTP owner gate and 204 preflight framing pass on fresh macOS/Linux VM/native process evidence; recorded in the migration Matrix and task evidence file |
| B07-02 | Complete — 2026-09-02 | uWebSockets listen admission and terminal close pass fresh macOS/Linux VM/native evidence; provider-result and lifecycle negatives are recorded in the migration Matrix and task evidence file |
| B07-03 | Complete — 2026-09-02 | WebSocket message event payload, active-connection send admission, provider echo, and clean close pass fresh macOS/Linux VM/native evidence; recorded in the migration Matrix and task evidence file |
| B07-04 | Complete — 2026-09-02 | Native `wss://` admission now fails closed with VM/native parity; fresh macOS/Linux VM/native evidence proves the TLS negative and plaintext WebSocket regression contract; recorded in the migration Matrix and task evidence file |
| B07-05 | Complete — 2026-09-03 for active macOS/Linux scope | Provider, HTTP server/client, TLS, WebSocket, VM/native, native HTTP product, VJBlog GA, and stale-checker correction all pass; Windows implementation/runtime acceptance is deferred |
| B08-01 | Complete — 2026-09-03 on macOS/Linux arm64 | Two-round 400-request sweep at concurrency 1/4/16/64 passed across Node, VJ VM/native, and raw-frame lanes on both active platforms; workload-end RSS evidence and positive/mutated-negative contract checker committed; slow-client and soak remain |
| B08-02 | Complete — 2026-09-03 on macOS/Linux arm64 | Real delayed valid and malformed bare-LF HTTP requests passed in VM/native modes on both platforms; BrokenPipe/reset negative terminal handling fixed in the harness; comparison decision and soak remain |
| B08-03 | Complete — 2026-09-03 for active macOS/Linux scope | Linux 1802-second / 254-iteration and macOS 1803-second / 376-iteration soaks are green; report/native artifact ownership defects were fixed and evidenced |
| B08-04 | Complete — 2026-09-03 for active macOS/Linux scope | Matching native c=4 B00/B08 comparison shows higher throughput and lower p95 in both active platforms; CPU delta excluded where Linux samples are invalid |

The 2026-10-07 date is the no-known-rework core target after B06 closed ahead
of its scheduled window. The 2026-11-04 date is the evidence-backed committed
date for external planning. Dates assume one serial execution lane and standard
Monday-Friday engineering days; external
approval delays or newly accepted scope require a date revision.

## Forward execution calendar

| Batch | Start | Required finish | Budget | Exit gate |
|---|---|---|---:|---|
| B00 | 2026-09-02 | 2026-09-02 | Complete | Frozen macOS/Linux baseline manifest, fixture registry, metrics and dependency report |
| B01 | 2026-09-02 | 2026-09-02 | Complete | Owner, admission, close ledger, and deterministic shutdown-race matrix passed |
| B02 | 2026-09-02 | 2026-09-02 | Complete | Raw TCP/UDP/DNS positive and negative VM/native matrix |
| B03 | 2026-09-02 | 2026-09-02 | Complete | Fail-closed HTTP parser/serializer with limits, chunking, keep-alive and slow input |
| B04 | 2026-09-02 | 2026-09-02 | Complete | Public listen/poll/callback/reply/stop and no-libhv-server linkage passed on both platforms |
| B05 | Complete | 2026-09-02 | Complete | Client result/error parity with complete timeout/cancellation/TLS cleanup |
| B06 | Complete | 2026-09-02 | Complete | Promise, timer, microtask, network completion, cancellation and shutdown share a non-nested owner pump |
| B07 | Complete — 2026-09-03 | 2026-09-03 | Complete | Express/VJBlog/WebSocket/TLS product fixtures pass with no maintained active libhv type dependency; Windows deferred |
| B08 | 2026-09-04 | 2026-09-10 | Complete | Active macOS/Linux sweep, slow-client, comparison, and 30-minute soak evidence closed 2026-09-03 |
| B09 | 2026-09-11 | 2026-09-18 | 6 days | Clean staged package, linker and SBOM contain libuv and no target libhv path; B09-01 SBOM identity closed 2026-09-03 |
| B10 | 2026-09-19 | 2026-09-24 | 4 days | Source/build/runtime absence gates pass after libhv backend/vendor removal |
| Risk reserve | 2026-10-08 | 2026-11-04 | 20 days | Only root-cause repairs, sanitizer/platform reruns and release evidence recovery |

## Reverse milestones from the committed date

| Must be true by | Milestone |
|---|---|
| 2026-11-04 | B00-B10 and all capability/release gates are closed, including reserve recovery |
| 2026-10-07 | libhv source, build, archive, SBOM and runtime paths are absent |
| 2026-10-01 | Clean package/linker/platform staging proves libuv ownership |
| 2026-09-23 | Benchmark and soak evidence support the cutover decision |
| 2026-09-16 | Express, VJBlog, WebSocket and TLS product compatibility is green |
| 2026-09-02 | Network and Promise/task callbacks share one owner pump |
| 2026-09-02 | Server and client HTTP lifecycles are complete on libuv |
| 2026-09-02 | Protocol parser/serializer and public libuv server are closed; additive public GET/POST/custom/status plus all four `std.http` timeout slices pass macOS/Linux VM/native process evidence |
| 2026-09-02 | Raw libuv TCP/UDP/DNS transport contract is complete |
| 2026-09-02 | One libuv realm and callback ownership contract is complete |
| 2026-09-02 | Reproducible libhv/libuv baseline is committed |

## Schedule control rules

1. Execute B00 through B10 serially; the earliest unchecked batch is the only
   active batch.
2. A batch is the minimum scheduling unit. It may contain multiple related
   code commits only when each commit independently passes its focused gate;
   per-symbol micro-tasks do not become schedule items.
3. Preserve the VJ facade and structured error/result contracts. Fix backend,
   protocol, lifecycle, or build ownership directly.
4. Do not credit compilation, mocks, loopback probes, or vendor tests as VM,
   native, product, soak, or release evidence.
5. If a batch misses by more than two effective days, re-estimate the complete
   critical path. Never recover the date by skipping Linux/macOS, failure,
   sanitizer, shutdown, or clean-machine gates.
6. Do not consume risk reserve for scope additions. New capability scope
   requires an explicit date revision.
7. A true external blocker is recorded only after local, container, vendored,
   and clean temporary installation alternatives are exhausted.

## Immediate next action

B00-B10 are closed for the active macOS/Linux scope with their recorded
evidence. There is no migration implementation batch to start. The next
action belongs to the Runtime Superset program: map reusable B07-B10 evidence
to its P5-P7 rows, record rejected or missing evidence explicitly, and then
resume P3-04. Windows implementation and runtime acceptance remains deferred
and does not block this transition.

B07-01 and
B07-03 now also closes the native product HTTP, uWebSockets lifecycle, and
WebSocket message exchange residuals with fresh macOS/Linux VM/native process
evidence; their detailed
evidence is recorded in the migration Matrix and task evidence files. B04
closes: request and reply slices remain 42/42 and 41/41, the stable public
facade passes 38/38, bounded owner-loop semantics pass 23/23, default
semantic-pack VJ execution and the focused native process-contract group pass
on macOS/Linux, and both rebuilt network archives contain no libhv HTTP server
object. B05 request preparation now freezes the actual body/status/structured
error contract and owns bounded URL, custom method, header, body, and B03 wire
serialization without vendor code. Its 31/31 VM/native gate and independent
ownership checker pass on macOS arm64 and frozen Linux arm64. The DNS-to-connect
client lifecycle slice now also passes 64/64 on both platforms with explicit
success, DNS/refused-connect failure, cancellation, repeated-terminal, and
VM/native cleanup evidence; the Linux-only duplicate archive/direct-source
ownership defect was fixed at the build owner, with a complete `zig build`
passing on both platforms, the focused positive/negative ownership gate green,
and the real public GET Result VM/native process runner green on both platforms.
Request writing passes 62/62 on
both platforms with exact loopback wire delivery, duplicate/pre-Connected and
over-limit negatives, cancellation, and VM/native cleanup. Response-head parsing
now passes 64/64 on both platforms with exact head/remainder copying, malformed
head and remote-EOF negatives, duplicate-read rejection, and VM/native cleanup;
the independent response checker is green. Response-body aggregation now passes
164/164 on both platforms with fixed-length need-more/completion, no-body and
binary remainder handling, declared-size overflow, malformed chunk framing,
body EOF, duplicate admission, and VM/native cleanup; its independent checker
and all earlier B05 gates are green. The TLS provider substrate and adapter
handshake now pass the provider/adapter checkers plus the real OpenSSL peer
matrix on macOS and frozen Linux: missing trust `15/15`, valid TLS 1.2 peer
`16/16`, and untrusted TLS 1.2 peer `14/14`, with VM/native cleanup and no
plaintext fallback. Encrypted HTTP application IO now passes the real OpenSSL
TLS 1.2 peer matrix on macOS and frozen Linux: VM/native request encryption,
decrypted response head/body, and fixed-length body completion are `26/26`;
the missing-trust, valid-handshake, and untrusted-rejection cases remain
`15/15`, `16/16`, and `14/14`. TLS cancellation now also passes real OpenSSL
peer cases `18/18` for handshake cancellation and `20/20` for encrypted-IO
cancellation on macOS and frozen Linux, with VM/native cleanup. TLS peer EOF
mapping also passes `22/22` on macOS and frozen Linux with `Failed +
ResponseEof` and VM/native cleanup. The next B05 slice is TLS application
read/write failure mapping and final cleanup. TLS peer encrypted-read failure
also passes `22/22` on macOS and frozen Linux with `Failed +
TlsApplicationReadFailed` and VM/native cleanup. The next B05 slice is TLS
application write failure and pending cleanup. TLS peer write failure passes
`18/18` on macOS and frozen Linux with `Failed + TlsApplicationWriteFailed`
and VM/native cleanup. Client timeout/deadline cancellation now passes `32/32`
on macOS and frozen Linux against a real stalled TLS peer, with the negative
deadline input, no-timeout success, and VM/native cleanup evidence. The next
B05 slice is final result conversion; B05 remains open until the public body,
status, checked/Result, and redirect outcomes are routed through the libuv
client and proven. The public body/status facade now routes through the libuv
client result and passes `20/20` on macOS in VM-owner and native-owner modes;
the owner-loop execute slice is `22/22`, and the interop route has no libhv
HTTP call. The checked/Result public entrypoint acceptance baseline now passes
all four existing VM/native process runners on macOS arm64 and Linux arm64:
GET, POST, custom request, and status each
cover real loopback success plus transport/URL error, with the focused checker
pinning the fixture ownership. The required non-2xx and malformed response
cases are covered; cancellation, body-limit, and redirect cases remain
open except GET non-2xx, which now passes a real loopback 404 as
`Result::Ok(body)` in both macOS/Linux VM/native modes. POST non-2xx now also
passes a real loopback 422 in both modes; malformed response, cancellation,
body-limit, and redirect remain open. Custom request non-2xx now
also passes a real loopback PUT with status 409 in both modes; the core target
remains unchanged. GET malformed-response mapping now also passes a real raw
loopback peer in both modes, followed by the same POST malformed-response
mapping and then custom-method malformed-response mapping; cancellation,
body-limit, redirect, and remaining malformed-entrypoint evidence
remain open; status malformed-response mapping is now also proven in both
modes. The additive public GET/POST/custom/status timeout entrypoints now also
pass real loopback success, invalid-deadline, and stalled-peer timeout cases in
VM/native mode on macOS; `std.http.getResultWithTimeout` and
`std.http.postResultWithTimeout`, `std.http.requestResultWithTimeout`, and
`std.http.statusResultWithTimeout` also pass the same three cases in both
macOS/Linux VM/native modes. The Linux run used a fresh build and the same
process runner inside `vj-network-b00-linux:2026-09-02`, ending with
`VJ net HTTP GET Result VM-native matrix passed`. The new GET cancellation
admission fixture and owner-loop in-flight fixture also pass in both modes on
macOS/Linux, with duplicate cancellation and token-liveness negatives.
The new body-limit fixture also passes in both modes on fresh macOS arm64 and
Linux arm64 builds: real oversized `Content-Length` responses are rejected by
GET, POST, and custom PUT with structured transport errors preserving the
operation, URL, and `response body is too large` message. Redirect acceptance
for the public GET Result entrypoint now also passes in both modes on fresh
macOS arm64 and Linux arm64 builds: same-scheme success reaches the final body,
while missing/invalid Location, cross-scheme, and redirect-limit loopback peers
map to structured transport errors preserving the original URL and operation.
POST redirect process evidence now also passes in both modes on fresh macOS
arm64 and Linux arm64 builds: a real 302 preserves the POST body and reaches
the final response, while missing/invalid Location, cross-scheme, and redirect
limit loopback peers map to structured transport errors. Custom/status redirect
process evidence remains the next B05 residual. Custom-method redirect process
evidence now also passes in both modes on fresh macOS arm64 and Linux arm64
builds: a real PUT 302 preserves the request body and reaches the final
response, while missing/invalid Location, cross-scheme, and redirect-limit
loopback peers map to structured transport errors preserving the original URL
and operation. Status redirect process evidence now also passes in both modes
on fresh macOS arm64 and Linux arm64 builds: a real HEAD 302 reaches the final
204 status, while missing/invalid Location, cross-scheme, and redirect-limit
loopback peers map to structured transport errors preserving the original URL
and operation. The complete B05 closure audit then passed on 2026-09-02:
all eight focused client targets, independent ownership/result/TLS/timeout/
redirect gates, four public VM/native process runners, and the real OpenSSL
TLS peer harness passed on fresh macOS arm64 and Linux arm64 builds, including
terminal cleanup assertions. B05 is closed. B06-01 task Promise/microtask
interleaving, B06-02 network-completion ordering, B06-03 cancellation and
shutdown ordering, and the complete B06 regression gates are closed. B07
product-shaped, WebSocket, and TLS compatibility is now the earliest open
batch. The core target is 2026-10-07; the 20-effective-day reserve-backed
committed target is 2026-11-04. The `std.net` and `std.http` public timeout contracts are now
executable with macOS/Linux VM/native evidence. No date credit is assigned to
an unexercisable or cross-platform unverified process row.
