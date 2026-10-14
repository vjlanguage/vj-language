# VJ Network Backend: libhv to libuv Migration Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31  
**Updated:** 2026-09-03  
**Status:** B00-B10 closed for the active macOS arm64/Linux arm64 scope; Windows is deferred
**Reverse schedule:**
[`vj-network-libhv-to-libuv-reverse-schedule-2026-09-02.md`](vj-network-libhv-to-libuv-reverse-schedule-2026-09-02.md)
**Decision scope:** Replace libhv as the VJ HTTP/TCP backend while retaining
the public VJ network API  
**Platform scope (2026-09-03):** macOS arm64 and Linux arm64 are the active
acceptance platforms. Windows implementation and runtime acceptance are
temporarily deferred and do not block the current migration closeout; the
existing Windows cross-build records remain historical evidence only.
**Terminology:** This document assumes “liuv” means `libuv`.

## 1. Decision

Do not replace libhv with a direct API translation. Migrate in layers:

```text
VJ source API
    -> stable VJ network ABI
    -> VJ protocol layer: HTTP, WebSocket, TLS policy
    -> libuv transport and event loop
    -> OS I/O
```

The existing VJ public surface remains the compatibility boundary. libuv owns
transport, timers, DNS, wakeups, and worker operations; VJ owns request
lifecycle, protocol semantics, VM callback dispatch, errors, and resource
ownership. `std.socket`, `std.net`, HTTP, and Express remain separate layers as
defined by the existing network contracts.

This is a staged migration, not a one-commit dependency swap. During the
comparison period, libhv and libuv may coexist behind the same VJ ABI, but no
new public API may expose either vendor's native types.

This program owns the sole active execution lane until B10 closes or a real
external blocker is recorded. The VJ Runtime Superset queue is paused at
P3-04. Batch status changes only after the focused implementation and evidence
gate pass.

## 2. Current baseline and target

| Area | Current baseline | Target | Non-goal |
|---|---|---|---|
| Event loop | VJ libuv loop for task/Promise work; libhv owns HTTP loop/workers | One VJ-owned libuv realm for network and task work | Making every callback run on arbitrary worker threads |
| HTTP server | `src/vm/net_backend_libhv.cpp` and libhv objects | VJ HTTP protocol layer over libuv streams | Replacing `std.net`/Express public semantics |
| HTTP client | libhv request helpers | VJ client state machine over libuv TCP/TLS plus parser | Shelling out to curl |
| Cross-language cancellation design | implicit or forced interruption | Go request-level propagation, Rust explicit state/error ownership, Node-style independent cancellation source at event-loop boundaries | mutate generic task cancellation or add a compatibility shim |
| WebSocket | Separate uWebSockets backend | Remains separate until HTTP upgrade contract is proven | Removing WebSocket support during HTTP migration |
| TLS | Existing backend/vendor policy | Explicit VJ TLS adapter with tested ownership | Assuming libuv provides TLS |
| VM callbacks | libhv thread queues into VM owner thread | libuv callback posts/wakes VM owner thread | Calling VJ user code from I/O threads |
| Native ABI | Stable network plugin/archives | Same ABI and same VJ-visible errors/results | Exposing `uv_*` handles to VJ source |
| Release | libhv in network backend and SBOM | libuv in network backend; libhv removed only after gates | Claiming release completion from a local build only |

## 3. Stable capability registry

This table is the authority for ownership. Batch documents and code changes
must refer to these IDs instead of inventing parallel capability names.

| Capability ID | Capability | Owning layer | libhv today | libuv target | Acceptance owner |
|---|---|---|---|---|---|
| NET-LOOP-01 | Loop create/run/stop/wakeup | Runtime event loop | Indirect/libhv-owned for HTTP | VJ-owned `uv_loop_t` realm | Runtime |
| NET-LOOP-02 | Owner-thread callback dispatch | VJ runtime | Request queue + wakeup pipe | `uv_async_t`/owner pump + VJ queue | Runtime |
| NET-TRN-01 | TCP listen/accept/read/write/close | `std.socket`/transport | libhv or existing socket path | libuv stream handles | Network backend |
| NET-TRN-02 | UDP send/receive | `std.socket`/transport | Existing implementation | libuv UDP handles | Network backend |
| NET-DNS-01 | Async DNS | Network backend | libhv helper path | `uv_getaddrinfo` / explicit result bridge | Runtime |
| NET-HTTP-01 | HTTP/1 parsing and serialization | HTTP protocol layer | libhv | `llhttp` + VJ serializer | Protocol |
| NET-HTTP-02 | HTTP server lifecycle | `std.net` | libhv `HttpServer` | VJ server registry + libuv listener | Protocol |
| NET-HTTP-03 | HTTP client lifecycle | `std.net` | libhv requests | VJ client state + libuv | Protocol |
| NET-HTTP-04 | Headers, body, limits, keep-alive | HTTP contract | libhv behavior | Explicit VJ contract tests | Protocol |
| NET-HTTP-05 | Routing and middleware | Express | Express/VJ layer | unchanged above protocol layer | Express |
| NET-WS-01 | WebSocket server/client | WebSocket backend | uWebSockets/libhv boundaries | unchanged in first cut | WebSocket |
| NET-TLS-01 | TLS handshake/read/write/close | TLS adapter | libhv + TLS backend | separate adapter over libuv | Security |
| NET-LIFE-01 | Cancellation and timeout | Runtime/task contract | mixed ownership | one owner registry and close path | Runtime |
| NET-REL-01 | Bundle, archive, SBOM, clean machine | Release | libhv artifacts | libuv artifacts | Release |

## 4. API compatibility mapping matrix

The target implementation must preserve the left-hand VJ contract. A row is
not complete until success, failure, cancellation, timeout, shutdown, VM, and
native behavior are all covered.

| VJ contract | Existing implementation seam | Target implementation seam | Required invariant |
|---|---|---|---|
| `net.listen` / HTTP server ID | `vj_backend_listen` + `VjHttpServer` | `VjHttpServer` with `uv_tcp_t` listener | HTTP ID is not a `TcpListener` handle |
| `net.poll` | libhv callback queue | owner-thread VJ request queue fed by libuv | User callback executes only on VM owner thread |
| `net.reply` | `HttpContext`/`HttpResponseWriter` | response state + queued libuv writes | exactly one terminal reply |
| `net.stop` | libhv `stop`/delete | close listener, drain connections, complete close callbacks | no use-after-close; idempotent stop |
| `net.http.get/post/request` | libhv `requests::*` | DNS → TCP → optional TLS → HTTP parser → result | same status/body/header/error shape |
| `std.socket` TCP | existing opaque handle contract | uv stream-backed opaque handle | no integer reinterpretation |
| Promise/timer | existing `task_libuv` | same libuv realm or explicit realm boundary | no nested loop and no changed microtask order |
| Express routes | `std.net` transport facade | same facade | no Express API change in migration batch |
| WebSocket | uWebSockets backend | unchanged in first HTTP batch | HTTP migration cannot silently remove WS |

## 5. Execution batch matrix

Execute one batch at a time. Each batch requires its focused tests and a
reviewable commit before the next batch. A failed exit gate leaves the batch
open and blocks downstream batches.

| Batch | Status | Objective | Primary files/outputs | Focused verification | Exit gate |
|---|---|---|---|---|---|
| B00 | [x] | Freeze baseline behavior and measurements | New baseline fixtures, benchmark manifest, dependency report | VM/native HTTP, TCP, Promise, shutdown; record p50/p95/p99, RPS, CPU, RSS | Baseline artifacts are reproducible on macOS and Linux; no behavior claims from mocks |
| B01 | [x] | Define libuv realm and ownership contract | `include/vj/*event_loop*`, `src/runtime/*task_libuv*`, new design contract | Loop owner, cross-thread wakeup, close callback, shutdown race tests | One documented owner for every loop/handle; no callback crosses into VM from I/O thread |
| B02 | [x] | Add transport adapter without HTTP | New `net_backend_libuv*`, transport registry, build option | TCP echo, partial reads/writes, backpressure, close-before-connect, DNS failure | Raw TCP/UDP positive and negative fixtures pass in VM/native |
| B03 | [x] | Add HTTP parser and serializer | HTTP protocol module, parser dependency, request/response state | malformed request, header/body limits, chunked, keep-alive, slow client | Parser rejects invalid input fail-closed; ownership and limits are explicit |
| B04 | [x] | Implement HTTP server on libuv | New server backend; preserve `net.listen/poll/reply/stop` ABI | route dispatch, concurrent requests, delayed reply, duplicate reply, stop race | Existing VJ HTTP contract passes without libhv linkage |
| B05 | [x] | Implement HTTP client on libuv | Client state machine, TLS adapter, and result conversion | GET/POST/custom method, DNS/connect/TLS/read timeout, redirect policy, body limits | Result/error shape matches baseline; cancellation frees all handles |
| B06 | [x] | Reconcile Promise/task/event-loop behavior | Runtime pump integration and lifecycle tests | timer ordering, nextTick/microtask, network completion, task cancellation | Existing async contract and network callbacks share a non-nested owner pump |
| B07 | [x] | Product-shaped, WebSocket, and TLS compatibility | Express, VJBlog, HTTP middleware, WebSocket and TLS paths | real local server/client, auth/cookie/header/body, WebSocket and TLS lifecycle | macOS/Linux product fixtures pass on VM/native; Windows deferred |
| B08 | [x] | Performance and soak comparison | Benchmark scripts, soak harness, reports | concurrency sweep, keep-alive, slow clients, 30–60 min soak | No unexplained correctness regression; performance decision is evidence-based |
| B09 | [x] | Release migration and removal | `build.zig`, release staging, SBOM, vendor manifest | clean-machine staged runtime, native linker, plugin load, dependency scan | libhv absent from target runtime/link path and SBOM; libuv present and licensed |
| B10 | [x] | Remove comparison path | Delete libhv backend/vendor only after approval | full relevant suite plus negative absence checks | No `VJ_USE_LIBHV`, libhv includes, archive, or runtime load path remains |

### B05 progress evidence — project-owned HTTP client lifecycle

- [x] The public client contract is frozen from the actual VJ facade and
  baseline fixtures: `httpGet`/`httpPost`/`httpRequest` return response-body
  strings; `httpStatus` returns the protocol status; checked/Result variants
  distinguish transport failure with `{domain: "net", code: "transport",
  operation, url, message, nativeCode}`. A non-2xx response is not itself a
  transport failure. The old generic-request documentation incorrectly
  promised a status/header JSON envelope and has been corrected without
  changing runtime behavior.
- [x] Request preparation is now project-owned in
  `net_backend_libuv_http_client.cpp`: it copies and bounds method, absolute
  HTTP/HTTPS URL, authority, target, CRLF header block, and body; preserves any
  valid custom method; strips URL fragments; rejects URL credentials,
  malformed ports/header injection, caller-owned framing headers, and bodies
  above 1 MiB; and serializes through the B03 protocol owner. It creates no
  loop or transport handle and contains no libhv/vendor or process fallback.
- [x] The lifecycle seam map is fixed before transport admission:
  `Prepared -> DNS(B02) -> Connecting(B02) -> optional TLS adapter ->
  Writing(B02/B03) -> Reading(B02/B03) -> Completed|Failed|Cancelled`.
  One B01 realm owns all requests, timers, handles, and terminal cleanup;
  redirect creates a bounded successor request in that same owner, never a
  nested loop. TLS, timeout, cancellation, redirect policy, and final result
  conversion are closed by the B05 evidence below.
- [x] `zig build test-libuv-http-client-prepare` passes 31/31 on macOS arm64
  and frozen Linux arm64
  with positive GET/custom-method/HTTPS/header/body wire images, B03 parser
  round-trip, malformed method/scheme/credentials/port/header/body negatives,
  and both VM and native owner entry points. The independent static gate
  `python3 scripts/checks/runtime/check_vj_libuv_http_client_prepare.py`
  rejects libhv/curl/nested-loop ownership, missing bounds/framing ownership,
  or missing VM/native positive and negative evidence on both platforms. The
  B03 request parser regression remains 21/21 and the full macOS debug build
  succeeds with the corrected `std.net`/`std.http` contract documentation.
- [x] The first client lifecycle slice now admits one prepared plaintext request
  into a project-owned client registry, submits DNS through the B02 async seam,
  copies bounded IPv4 results, and submits TCP connect through the same B02
  owner realm. The client stores the transport ID privately; no libuv or vendor
  handle crosses the client header. Native owner (`nullptr`) and VM owner realms
  use the same owner-resource shutdown path.
- [x] Loopback success, reserved-domain DNS failure, refused TCP connect, DNS
  cancellation, connected cancellation, repeated terminal observation,
  duplicate cancellation rejection, VM shutdown, and native cleanup pass in
  `zig build test-libuv-http-client-connect`: 64/64 on macOS arm64 and frozen
  Linux arm64. The Linux run also exposed and fixed a duplicate build ownership
  defect: the client implementation is supplied by `libnet_backend.a` for VM
  stdlib executables, while direct-only libuv submodule targets retain their
  source ownership; the Linux linker now has one definition. The focused
  `check_vj_native_link_http_client_ownership.py` gate proves the positive
  static/archive ownership and rejects an unconditional native-link duplicate.
  A complete `zig build` passes on macOS arm64 and frozen Linux arm64 after the
  fix, and `check_vj_net_http_get_result_vm_native.sh` passes real loopback
  success, non-2xx, and transport-error cases in both VM and native modes on
  both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_http_client_connect.py`
  passes on macOS and frozen Linux, and rejects libhv/curl/vendor HTTP calls,
  second-loop or nested-loop ownership, missing B01/B02 seams, missing
  structured failure/cancellation mappings, or missing VM/native lifecycle
  evidence. The request-preparation checker and B02 TCP-connect checker remain
  green in the same run.
- [x] The Connected client slice now submits the already serialized request wire
  once through the B02 bounded TCP write seam. The client owns only the opaque
  write ID and exposes `Writing -> Written`; a wire image above the B02
  high-water fails before admission with `WriteTooLarge`, while transport
  rejection maps to `WriteFailed`. No response parser or public-facade cutover
  is claimed by this slice.
- [x] Real loopback wire delivery, write completion, duplicate submission
  rejection, pre-Connected submission rejection, over-limit failure, write
  cancellation, duplicate cancellation, VM shutdown, and native cleanup pass
  in `zig build test-libuv-http-client-write`: 62/62 on macOS arm64 and frozen
  Linux arm64. The focused run preserves exact B03 serialization bytes at the
  receiving transport and keeps the owner ledger balanced through cleanup.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_http_client_write.py`
  passes on macOS and frozen Linux, and rejects libhv/curl/vendor HTTP calls,
  second-loop or nested-loop ownership, missing B02 write/high-water seams,
  missing failure/limit/cancellation mappings, or missing VM/native evidence.
- [x] The `Written` client now admits one response read through the private B02
  TCP read seam and feeds copied bytes into the B03 response-head parser. A
  complete head transitions to `ResponseHeadComplete` and copies both the
  structured head and any already-received remainder; malformed input fails
  closed as `ResponseMalformed`, while remote EOF before a complete head maps
  to `ResponseEof`. The client exposes neither transport/vendor handles nor a
  body-decoder claim; body aggregation remains the next B05 slice.
- [x] Real loopback VM/native cases prove exact 201/status/content-length/header
  copying, binary remainder preservation, malformed-head rejection, remote EOF
  terminal behavior, duplicate response-read rejection, and owner cleanup in
  `zig build test-libuv-http-client-response`: 64/64 on macOS arm64 and frozen
  Linux arm64. The independent
  `python3 scripts/checks/runtime/check_vj_libuv_http_client_response.py` gate
  and the earlier preparation/connect/write/TCP gates pass on both platforms.
- [x] The `ResponseHeadComplete` client now admits the B03 body decoder and
  consumes the saved head remainder before continuing bounded B02 reads. Fixed
  length and no-body responses complete only after exact payload/remainder
  capture; declared body overflow, malformed chunk framing, and EOF before the
  declared length fail closed as structured client errors. The decoder and all
  copied payloads remain private to the owner realm.
- [x] Real loopback VM/native cases prove fixed-body need-more and completion,
  binary body plus next-message remainder, 204 no-body behavior, declared-size
  overflow, malformed chunk framing, body EOF, duplicate body admission, and
  owner cleanup in `zig build test-libuv-http-client-response`: 164/164 on
  macOS arm64 and frozen Linux arm64. The response head/body checker and all
  earlier B05/B02 gates pass on both platforms.
- [x] The closure-audit request-preparation and response head/body checkers are
  aligned with the current project-owned symbols and focused-test assertions:
  the audit found stale matcher literals, corrected those literals without
  changing implementation behavior, and then passed the checkers plus
  `zig build test-libuv-http-client-prepare` at 31/31 and
  `zig build test-libuv-http-client-response` at 180/180 on fresh macOS arm64
  and Linux arm64 builds. No compatibility path or evidence substitution was
  introduced; the complete B05 closure audit is recorded below and has passed.
- [x] The TLS provider build substrate is now project-owned: the vendored
  mbedTLS configuration enables bounded TLS 1.2 client ciphers, ECDH/ECDHE,
  X509 certificate parsing, entropy/CTR-DRBG, and GCM, and the corresponding
  source units are included in the shared runtime/native build owner. Existing
  HTTP client behavior remains unchanged until the adapter handshake is wired;
  no insecure verification bypass or transport fallback is introduced.
- [x] The rebuilt macOS and frozen Linux arm64 runtime/native dependency graphs
  compile the TLS provider units while the focused HTTP client regression
  remains 164/164 on both platforms; the independent provider-ownership
  checker records the required configuration and source closure. The adapter
  handshake and trust-store loading were the next B05 task and are recorded in
  the following evidence entries.
- [x] The project-owned TLS adapter now admits HTTPS after B02 TCP connect,
  loads the explicit `VJ_NET_TLS_CA_FILE` trust source, verifies the requested
  hostname with mbedTLS TLS 1.2, and keeps all TLS state private to the client
  owner realm. Its callbacks use only the bounded B02 read/write seams; a
  successful handshake cannot fall back to plaintext application writes.
- [x] The focused TLS target covers missing trust source, valid certificate and
  hostname success, untrusted certificate rejection, handshake failure mapping,
  and VM/native owner cleanup. The real-peer harness
  `python3 scripts/checks/runtime/run_vj_libuv_http_client_tls.py` passes on
  macOS arm64 and frozen Linux arm64: missing trust `15/15`, valid OpenSSL TLS
  1.2 peer `16/16`, and untrusted OpenSSL TLS 1.2 peer `14/14`; the independent
  TLS adapter checker also passes on both platforms. Encrypted HTTP application
  read/write, timeout/cancellation during TLS, and final failure cleanup remain
  open B05 work.
- [x] HTTPS application IO now routes the serialized request through
  `mbedtls_ssl_write`, waits for the bounded B02 pending write to complete, and
  feeds decrypted bytes from `mbedtls_ssl_read` into the existing B03 response
  head/body parsers. A real OpenSSL TLS 1.2 peer with a fixed-length response
  passes the VM/native request-write, response-head, and response-body path in
  `zig build test-libuv-http-client-tls`: `26/26` on macOS arm64 and frozen
  Linux arm64. The real-peer harness also keeps missing-trust `15/15`, valid
  handshake `16/16`, and untrusted rejection `14/14` green. TLS application
  EOF/failure mapping, cancellation of pending encrypted IO, and final failure
  cleanup remain open B05 work.
- [x] TLS cancellation now covers both sides of the asynchronous boundary:
  `TlsHandshaking` cancellation closes the B02 transport before handshake
  completion, and `Writing` cancellation closes a pending mbedTLS application
  write without exposing its transport handle. Real OpenSSL peer cases pass
  `18/18` for handshake cancellation and `20/20` for encrypted-IO cancellation
  on macOS arm64 and frozen Linux arm64, with VM/native terminal-state and
  owner-realm cleanup assertions. TLS application EOF/failure mapping and
  cleanup after a non-cancellation failure remain open B05 work.
- [x] TLS application EOF is now mapped at the decrypted-read boundary: a real
  TLS peer completes the handshake, consumes the encrypted request, sends no
  HTTP response, and closes; the client publishes `Failed + ResponseEof`
  without treating EOF as an empty successful response. The Python/OpenSSL
  peer harness passes `22/22` on macOS arm64 and frozen Linux arm64, including
  VM/native request-write, response-read, terminal-error, and owner cleanup
  assertions. Non-EOF TLS read/write failure mapping and cleanup after that
  failure remain open B05 work.
- [x] Non-EOF TLS application read failure is mapped at the same boundary: a
  real TLS 1.2 peer completes the handshake, consumes the request, and injects
  an invalid encrypted application record; the client publishes
  `Failed + TlsApplicationReadFailed` and does not return a partial HTTP
  response. The real-peer harness passes `22/22` on macOS arm64 and frozen
  Linux arm64, including VM/native failure and owner cleanup assertions. TLS
  application write failure and its pending-write cleanup remain open B05
  work.
- [x] TLS application write failure is mapped through the B02 pending-write
  seam: a real TLS 1.2 peer completes the handshake and then closes with RST
  before application data is accepted; the client publishes
  `Failed + TlsApplicationWriteFailed` without plaintext retry. The real-peer
  harness passes `18/18` on macOS arm64 and frozen Linux arm64, including
  VM/native write-failure and owner cleanup assertions. TLS failure mapping and
  pending-write cleanup are closed for this adapter slice.
- [x] The client now owns one positive `timeout_ms` deadline from request
  admission through DNS, TCP connect, TLS handshake, encrypted request write,
  and decrypted response read/body; the deadline callback cancels DNS or closes
  the current transport, and terminal cleanup cancels the timer through the
  shared exactly-once handle ledger. A real Python TLS 1.2 peer that consumes
  the request and stalls the response reaches `Failed + Timeout`; the focused
  timeout case passes `32/32` on macOS arm64 and frozen Linux arm64, including
  VM/native cleanup, while the no-timeout encrypted HTTP path remains `26/26`.
  The negative `timeout_ms < 0` case fails with `InvalidArgument` before DNS or
  transport admission, and duplicate cancellation is rejected. The independent
  deadline checker and the complete real-peer TLS harness are green; final B05
  result conversion remains open.
- [x] Terminal libuv client states now convert through one project-owned result
  value: completed responses copy status, reason, headers, and body without
  exposing transport/parser handles; failed and cancelled states publish a
  structured transport error while non-2xx responses remain ordinary results.
  Real loopback response conversion passes `180/180` on macOS arm64 and frozen
  Linux arm64; TLS timeout conversion passes `34/34` on both platforms, and
  connect cancellation conversion is covered by `66/66` macOS and the matching
  frozen-Linux target. The independent result checker is green.
- [x] The stable public body/status facade now prepares and executes GET, POST,
  custom-method, and redirect requests through the libuv client result, with
  no `libhv::...http` or `requests::*` route remaining in the public interop.
  Real loopback fixtures prove 200/201 bodies and statuses, POST header
  normalization, a two-hop redirect, and request-body-limit rejection in both
  VM-owner and native-owner modes: `20/20` on macOS arm64. The focused
  owner-loop execute slice is `22/22`; the independent result/facade checker
  is green. VM/native process acceptance for the checked/Result entry points,
  transport failures, timeout, cancellation, and Linux evidence remains open.
- [x] The existing checked/Result public entrypoints now have a verified
  VM/native baseline through the public facade: GET, POST, custom request, and
  status each prove a real loopback success plus a transport/URL error in both
  modes on macOS arm64. The four independent process runners all passed, and
  their fixture ownership is enforced by the focused result checker. This does
  not close the B05 entrypoint task: non-2xx, malformed response, timeout,
  cancellation, body-limit, redirect, and Linux process evidence remain open.
- [x] The GET checked/Result entrypoint now proves the non-2xx contract: a real
  loopback `404` is returned as `Result::Ok("network-non2xx-body")` in both VM
  and native modes. The existing transport `Result::Err` negative remains in
  the same runner and the focused checker pins the fixture and peer status;
  non-2xx evidence for POST/custom request, plus malformed response, timeout,
  cancellation, body-limit, redirect, and the remaining process cases remain
  open.
- [x] The POST checked/Result entrypoint now proves the same non-2xx contract:
  a real loopback `422` is returned as `Result::Ok("post-non2xx-body")` in VM
  and native modes on macOS arm64 and frozen Linux arm64. Its transport
  `Result::Err` negative remains in the same runner; malformed response,
  timeout, cancellation, body-limit, redirect, and custom-request process
  evidence remain open.
- [x] The custom-method checked/Result entrypoint now proves the same non-2xx
  contract: a real loopback `PUT` with status `409` is returned as
  `Result::Ok("request-non2xx-body")` in VM and native modes on macOS arm64
  and frozen Linux arm64. Its existing request-body/transport negatives remain
  covered; malformed response, timeout, cancellation, body-limit, and redirect
  process evidence remain open.
- [x] The checked GET entrypoint now maps a real malformed response to the
  structured transport `Result::Err`: a loopback peer sends an invalid
  `Content-Length`, and both VM and native modes preserve the `httpGet` URL and
  `response head is malformed` message on macOS arm64 and frozen Linux arm64.
  Timeout, cancellation, body-limit, redirect, and malformed coverage for the
  remaining public entrypoints remain open.
- [x] The checked POST entrypoint now maps the same real malformed response to
  the structured transport `Result::Err`: a loopback POST peer sends an invalid
  `Content-Length`, and both VM and native modes preserve the `httpPost` URL and
  `response head is malformed` message on macOS arm64 and frozen Linux arm64.
  Timeout, cancellation, body-limit, redirect, and malformed coverage for the
  remaining public entrypoints remain open.
- [x] The checked custom-method entrypoint now maps the same real malformed
  response to the structured transport `Result::Err`: a loopback PUT peer sends
  an invalid `Content-Length`, and both VM and native modes preserve the
  `httpRequest` URL and `response head is malformed` message on macOS arm64 and
  frozen Linux arm64. Timeout, cancellation, body-limit, redirect, and
  malformed coverage for the remaining public entrypoints remain open.
- [x] The checked status entrypoint now maps the same real malformed response to
  the structured transport `Result::Err`: a loopback HEAD peer sends an invalid
  `Content-Length`, and both VM and native modes preserve the `httpStatus` URL
  and `response head is malformed` message on macOS arm64 and frozen Linux
  arm64. Timeout, cancellation, body-limit, redirect, and the remaining
  entrypoint evidence remain open.
- [x] The additive public GET timeout entrypoint now has an explicit contract:
  `std.net.httpGetResultWithTimeout(url, timeoutMs)` uses one whole-request
  deadline in milliseconds; zero disables it and negative values fail as
  `invalidArgument` before transport admission. The owning libuv facade passes
  the deadline directly into `VjNetLibuvHttpClientRequest.timeout_ms`, and maps
  the terminal `Timeout` state to `Result::Err(code="timeout")` without a
  second loop or compatibility path. A real loopback VM/native process matrix
  passes timeout=0 success, negative-timeout rejection, and a stalled-peer
  timeout on macOS arm64; the focused C++ public-facade target remains 20/20.
  The same real loopback VM/native process matrix passes on Linux arm64 in the
  `vj-network-b00-linux:2026-09-02` container; the host-only cross-link failure
  is not used as Linux evidence.
- [x] The additive public POST timeout entrypoint now uses the same explicit
  whole-request deadline contract through `std.net.httpPostResultWithTimeout`.
  A real loopback VM/native process matrix proves timeout=0 body success,
  negative-timeout rejection before transport admission, and a stalled POST
  peer mapping to `Result::Err(code="timeout", operation="httpPost")` on macOS
  arm64. The implementation passes the request deadline directly to the
  existing libuv client and preserves the POST content-type/body path. The
  same real loopback VM/native process matrix passes on Linux arm64 in the
  `vj-network-b00-linux:2026-09-02` container.
- [x] The additive public custom-method timeout entrypoint now uses the same
  explicit whole-request deadline through
  `std.net.httpRequestResultWithTimeout(method, url, headers, body, timeoutMs)`.
  A real loopback VM/native process matrix proves timeout=0 `PUT` body success,
  negative-timeout rejection before transport admission, and a stalled PUT
  peer mapping to `Result::Err(code="timeout", operation="httpRequest")` on
  macOS arm64. The request method, headers, body, and deadline all stay on the
  project-owned libuv facade path. The same real loopback VM/native process
  matrix passes on Linux arm64 in the `vj-network-b00-linux:2026-09-02`
  container.
- [x] The additive public status timeout entrypoint now uses the same explicit
  whole-request deadline through
  `std.net.httpStatusResultWithTimeout(url, timeoutMs)`. A real loopback
  VM/native process matrix proves timeout=0 status success, negative-timeout
  rejection before transport admission, and a stalled HEAD peer mapping to
  `Result::Err(code="timeout", operation="httpStatus")` on macOS arm64. The
  status facade consumes the same libuv client result and releases the empty
  HEAD response without changing the status-returning contract. The same real
  loopback VM/native process matrix passes on Linux arm64 in the
  `vj-network-b00-linux:2026-09-02` container.
- [x] The thin `std.http` facade now exposes
  `getResultWithTimeout(url, timeoutMs)` and delegates directly to the
  canonical `std.net.httpGetResultWithTimeout` Result/deadline contract. A
  real loopback VM/native process matrix proves body success, negative-timeout
  `invalidArgument`, and stalled-peer `timeout` mapping on macOS arm64; no
  second transport or default timeout was introduced. Linux arm64 passes in the
  `vj-network-b00-linux:2026-09-02` container.
- [x] The thin `std.http` facade now exposes
  `postResultWithTimeout(url, body, content_type, timeoutMs)` and delegates
  directly to the canonical `std.net.httpPostResultWithTimeout` contract. A
  real loopback VM/native process matrix proves body success, negative-timeout
  `invalidArgument`, and stalled-peer `timeout` mapping on macOS arm64; the
  POST body/content-type path remains project-owned. Linux arm64 passes in the
  `vj-network-b00-linux:2026-09-02` container.
- [x] The thin `std.http` facade now exposes
  `requestResultWithTimeout(method, url, headers, body, timeoutMs)` and
  delegates directly to the canonical `std.net.httpRequestResultWithTimeout`
  contract. A real loopback VM/native process matrix proves PUT body success,
  negative-timeout `invalidArgument`, and stalled-peer `timeout` mapping on
  macOS arm64 and Linux arm64 in the `vj-network-b00-linux:2026-09-02`
  container; method, headers, body, and deadline remain on the project-owned
  libuv path.
- [x] The thin `std.http` facade now exposes
  `statusResultWithTimeout(url, timeoutMs)` and delegates directly to the
  canonical `std.net.httpStatusResultWithTimeout` contract. A real loopback
  VM/native process matrix proves status success, negative-timeout
  `invalidArgument`, and stalled HEAD peer `timeout` mapping on macOS arm64 and
  Linux arm64 in the `vj-network-b00-linux:2026-09-02` container; the existing
  status-returning contract remains unchanged.
- [x] Public checked/Result timeout acceptance is closed for the current
  timeout scope: GET, POST, custom-method, and status, plus all four thin
  `std.http` wrappers, pass real loopback success, negative-timeout rejection,
  and stalled-peer timeout cases in both VM and native process modes on macOS
  arm64 and Linux arm64. Linux evidence was produced by a fresh build and the
  same `check_vj_net_http_get_result_vm_native.sh` runner inside
  `vj-network-b00-linux:2026-09-02`, ending with
  `VJ net HTTP GET Result VM-native matrix passed`. No default timeout,
  compatibility shim, or process-level workaround was used. Public
  cancellation, body-limit, and redirect acceptance remain the next B05
  residuals.
- [x] The public GET Result cancellation admission slice now owns an explicit
  GC-managed cancellation token, separate from `std.task.cancel`. A pre-cancelled
  token prevents libuv transport admission and returns structured
  `Result::Err({domain: "net", code: "cancelled", operation: "httpGet"})`;
  duplicate token cancellation returns `false`, wrong-type detection remains
  side-effect-free, and closing the token invalidates it. The same source
  contract is mapped to a native registry handle rather than a pointer ABI.
  `check_vj_net_http_get_result_vm_native.sh` passes the real loopback fixture
  in VM and native process modes on macOS arm64 and in a fresh Linux arm64
  build inside `vj-network-b00-linux:2026-09-02`; `test-libuv-http-client-public-facade`
  remains 20/20 and both independent static result/deadline checkers pass.
  This closes GET cancellation before admission; the existing
  `std.task.cancel` running-task contract is unchanged. Owner-loop in-flight
  trigger timing is recorded in the next evidence row; POST/custom/status
  cancellation, body-limit, and redirect acceptance remain open.
- [x] The public GET Result in-flight cancellation slice now exposes
  `std.task.createCancellationTokenAfter(delayMs)`. The timer is owned by the
  current libuv realm, retains the token future independently of the GC object,
  and performs the single cancellation transition from the owner-loop callback.
  Explicit cancellation, close, GC reclamation, and native registry cleanup
  cancel the timer before releasing the retained future; the callback cannot
  enter VM code or forcibly interrupt a running VJ task. A real stalled
  loopback peer returns structured `Result::Err({domain: "net", code:
  "cancelled", operation: "httpGet"})` after admission in VM and native
  process modes on macOS arm64 and in a fresh Linux arm64 build. The fixture
  also proves timer cancellation wins duplicate explicit cancellation and
  token close invalidation. The next B05 residual is public POST cancellation;
  custom/status cancellation, body-limit, and redirect acceptance remain
  separate tasks.
- [x] The public POST Result in-flight cancellation slice now exposes
  `std.net.httpPostResultWithCancellation` over the same owner-loop source as
  GET. A real stalled loopback POST is admitted, then cancelled by
  `createCancellationTokenAfter(25)` and returned as structured
  `Result::Err({domain: "net", code: "cancelled", operation: "httpPost"})`.
  VM and native executable modes both prove the live token transition and
  duplicate cancellation rejection; the POST runner also keeps the existing
  success, non-2xx, and invalid-transport cases green. macOS arm64 evidence
  passes with fresh public-facade builds on macOS arm64 and Linux arm64. The
  next B05 residual is custom/status cancellation; body-limit and redirect
  acceptance remain separate tasks.
- [x] The public custom-method Result in-flight cancellation slice now exposes
  `std.net.httpRequestResultWithCancellation` over the same owner-loop source.
  A real stalled loopback PUT is admitted, then cancelled by
  `createCancellationTokenAfter(25)` and returned as structured
  `Result::Err({domain: "net", code: "cancelled", operation: "httpRequest"})`.
  VM and native executable modes both prove the live token transition and
  duplicate cancellation rejection; the request runner also keeps success,
  non-2xx, and invalid-transport cases green. Fresh macOS arm64 and Linux
  arm64 builds pass. The next B05 residual is status cancellation; body-limit
  and redirect acceptance remain separate tasks.
- [x] The public status Result in-flight cancellation slice now exposes
  `std.net.httpStatusResultWithCancellation` over the same owner-loop source.
  A real stalled loopback HEAD is admitted, then cancelled by
  `createCancellationTokenAfter(25)` and returned as structured
  `Result::Err({domain: "net", code: "cancelled", operation: "httpStatus"})`.
  VM and native executable modes both prove the live token transition and
  duplicate cancellation rejection; the status runner keeps the existing
  success and invalid-transport cases green. Fresh macOS arm64 and Linux
  arm64 builds pass. The next B05 residuals are body-limit and redirect
  acceptance, which remain separate tasks.
- [x] The public body-returning Result entrypoints now reject a real oversized
  response before body allocation: a loopback peer sends `Content-Length` of
  1 MiB plus one byte to GET, POST, and custom PUT, and each maps to the
  structured transport error with the exact operation, URL, and
  `response body is too large` message. The focused VM/native runner passes on
  fresh macOS arm64 and Linux arm64 builds, including the positive peer
  responses and the negative size-limit cases; status and redirect remain
  independent acceptance slices.
- [x] The public GET Result entrypoint now proves bounded same-scheme redirect
  handling against a real loopback peer in VM and native modes on fresh macOS
  arm64 and Linux arm64 builds. The success path follows `/redirect-start` to
  `/redirect-final` and preserves the final body; missing `Location`, malformed
  `Location`, cross-scheme targets, and a self-loop beyond the five-hop limit
  all fail closed as structured transport errors preserving `httpGet`, the
  original URL, and the exact redirect error message. The remaining public
  POST/custom/status redirect process evidence is a separate task.
- [x] The public POST Result entrypoint now proves bounded same-scheme redirect
  handling against a real loopback peer in VM and native modes on fresh macOS
  arm64 and Linux arm64 builds. A 302 successor preserves the POST method and
  request body and reaches the final response; missing or malformed `Location`,
  cross-scheme targets, and a self-loop beyond the five-hop limit all fail
  closed as structured transport errors preserving `httpPost`, the original
  URL, and the exact redirect error message. Custom-method and status redirect
  process evidence remains a separate task.
- [x] The public custom-method Result entrypoint now proves bounded same-scheme
  redirect handling against a real loopback peer in VM and native modes on
  fresh macOS arm64 and Linux arm64 builds. A 302 successor preserves the PUT
  method and request body and reaches the final response; missing or malformed
  `Location`, cross-scheme targets, and a self-loop beyond the five-hop limit
  all fail closed as structured transport errors preserving `httpRequest`, the
  original URL, and the exact redirect error message.
- [x] The public status Result entrypoint now proves bounded same-scheme
  redirect handling against a real loopback peer in VM and native modes on
  fresh macOS arm64 and Linux arm64 builds. A HEAD 302 successor reaches the
  final 204 status; missing or malformed `Location`, cross-scheme targets, and
  a self-loop beyond the five-hop limit all fail closed as structured transport
  errors preserving `httpStatus`, the original URL, and the exact redirect
  error message. Public redirect process evidence is complete for GET, POST,
  custom-method, and status.
- [x] B05 closure audit passed on 2026-09-02: all eight focused client targets
  (prepare, execute, public facade, redirect, connect, write, response, and
  TLS) passed on fresh macOS arm64 and Linux arm64 builds; the independent
  ownership, preparation, response, TLS, timeout, result, redirect, and HTTP
  boundary gates passed; the four public VM/native process runners and the
  real OpenSSL TLS peer harness passed on both platforms. The tested terminal
  paths include success, non-2xx, malformed response, body-limit, timeout,
  cancellation, redirect, TLS EOF/read/write failure, and shutdown cleanup;
  focused cleanup assertions kept the owner handle ledger balanced. B05 is
  closed; B06 then passed its owner-pump, ordering, cancellation, and
  shutdown audit, so B07 is now the earliest open batch.
  The existing
  `VjHttpRequest.timeout_ms` object has no public execute/send operation and is
  not used by these entrypoints. The `RequestOptions.timeout` snippet in
  `docs/reference/api-reference.md` remains explicitly `vj,pseudocode` and is
  not an implementation contract for this migration.

### B06 progress evidence — B06-01 task Promise/microtask interleaving

- [x] B06-01 closed on 2026-09-02: a libuv task completion now carries its
  explicit owner VM through settlement and enters the shared event-loop
  `event_loop_pump_owner_once_impl` boundary. That boundary drains
  nextTick/microtasks, runs one owner host-pump unit, and drains reactions
  again before libuv dispatches the next callback. VM-only task symbols are
  not linked from the shared libuv bridge; the VM and native hosts provide the
  owner pump through the existing registration boundary. The positive fixture
  `tests/misc/testTaskTimerMicrotaskInterleaving.vj` proves two same-turn
  libuv timers observe `TIMER_A_CONT`, `THEN_A`, `TIMER_B_CONT`, `THEN_B` in
  that order. Its negative cancellation branch proves a pending timer's first
  cancellation wins, the state is observable, duplicate cancellation returns
  false, and close succeeds. The dedicated checker
  `scripts/checks/language/concurrency/check_vj_task_timer_microtask_interleaving.sh`
  passes in VM and native process modes on a fresh macOS arm64 build and inside
  a fresh Linux arm64 build in
  `vj-network-b00-linux:2026-09-02`. Node's independent two-timer oracle
  produces the same continuation/reaction interleaving. B06 network-completion
  ordering, shutdown, and the remaining batch gates stay open.

- [x] B06-02 closed on 2026-09-02: two concurrently admitted libuv TCP
  loopback completions now expose each suspended await continuation and its
  Promise reaction before the following network callback. The positive
  fixture `tests/misc/testTaskNetworkMicrotaskInterleaving.vj` observes
  `NETWORK_A_CONT`, `NETWORK_THEN_A`, `NETWORK_B_CONT`,
  `NETWORK_THEN_B` in that order. The dedicated VM/native process checker
  passes on fresh macOS arm64 and Linux arm64 builds in
  `vj-network-b00-linux:2026-09-02`; the existing cancellation/close
  assertions remain green through the shared owner pump. B06-03 task
  cancellation and shutdown ordering, plus the remaining batch gates, stay
  open.

- [x] B06-03 closed on 2026-09-02: the existing direct lifecycle tests prove
  cancellation and shutdown ordering at the libuv realm boundary. Fresh
  macOS arm64 and Linux arm64 focused runs pass realm shutdown admission
  `17/17`, exactly-once close ledger `19/19`, and wakeup/shutdown lease race
  `13/13`. They cover first-winner cancellation, duplicate-cancel rejection,
  no callback entry after shutdown, idempotent cleanup, balanced handles and
  requests, and safe leased wakeup failure after realm closure. The complete
  Node async mechanism gate and libuv timer/pool/TCP/UDP bridge gate also pass
  in VM/native modes on both platforms. B06 is closed; B07 product-shaped,
  WebSocket, and TLS compatibility is now the earliest open batch.

- [x] B06 closure audit passed on 2026-09-02: B06-01 timer ordering, B06-02
  network-completion ordering, B06-03 cancellation/shutdown lifecycle, the
  existing nextTick/microtask contract, Node async mechanism gate, libuv task
  bridge, and fresh macOS/Linux VM/native evidence all passed. The shared
  owner pump remains non-nested and no VM-only symbol is linked by the native
  libuv bridge.

### B07 progress evidence — B07-01 native product HTTP owner and preflight framing

- [x] B07-01 closed on 2026-09-02: the native product HTTP/runtime gate now
  uses the maintained `VJ_HAS_LIBUV` capability and libuv include boundary;
  the legacy `VJ_USE_LIBHV` native-link/codegen gate and stale VJBlog/Express
  ownership wording were removed. The stable `vj_backend_*` route remains
  `net_backend_libuv_http_facade` through `net_backend_libhv_interop`, while
  the legacy libhv HTTP server object remains excluded from the maintained
  network archive. The implementation and evidence are recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b07-01/README.md`.
- [x] The Express CORS preflight root cause is fixed at the protocol call site:
  `204` replies no longer send `Content-Length: 0`, which the libuv reply
  owner correctly rejects for no-body statuses. The focused VJ contract now
  asserts absence of `Content-Length:` as a negative case; the real VJBlog
  request-scope process runner asserts CORS status/origin and the same framing
  negative in both VM and native lanes.
- [x] Fresh macOS arm64 and frozen Linux arm64 evidence passed: debug builds,
  the static positive/negative owner checker, source-only preflight contract,
  independent real GET/HEAD/POST/OPTIONS transport contract, and the VJBlog
  request-scope VM/native process contract. B07-05 is the final active-scope
  product/provider slice and is now closed below.

- [x] B07-02 closed on 2026-09-02: the uWebSockets provider now has an
  explicit listen-result boundary. A server id is admitted only after the
  provider bind/listen callback succeeds; failed/timeout admission returns
  `-1`, and `active`/loop state is synchronized. `serverStop` now closes the
  owned listen socket on the provider loop before joining, so the terminal
  state reaches `Closed` and the process does not hang. The detailed evidence
  is recorded in `docs/plan/evidence/vj-network-libhv-libuv-b07-02/README.md`.
- [x] The real fixture
  `tests/misc/testWebSocketListenAdmission.vj` and its VM/native runner prove
  eight successful admissions, bounded-capacity overflow failure with backend
  error text, all successful stops, and duplicate-stop rejection. The static
  checker also rejects a provider-result mutation. Fresh macOS arm64 and
  frozen Linux arm64 debug builds and VM/native runs pass; B07-wide WebSocket
  message, TLS, and product compatibility remain open.

### B07 progress evidence — B07-03 WebSocket message exchange

- [x] B07-03 closed on 2026-09-02: the WebSocket event serializer now emits
  the contract-defined `data` payload for `ws_msg`; HTTP events retain their
  `body` field. The uWebSockets send owner now rejects unknown/inactive
  connection ids before scheduling provider work, while open/close lifecycle
  updates a synchronized active-connection registry. The stop path closes
  provider sockets through a copied pointer list, avoiding callback-driven map
  iterator invalidation. Detailed RED/GREEN evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b07-03/README.md`.
- [x] Fresh macOS arm64 and frozen Linux arm64 Debug builds passed. The static
  positive/negative checker and real VM/native process runner passed on both
  platforms with HTTP Upgrade, masked client text, `ws_open`/`ws_msg`, `data`
  payload preservation, echo, invalid-connection rejection, and clean close.
  B07-05 is the final active-scope product/provider slice and is now closed
  below.

### B07 progress evidence — B07-04 WebSocket TLS scheme ownership

- [x] B07-04 closed on 2026-09-02: the native `std.net` listen owner now
  rejects `wss://` before WebSocket backend admission with the same explicit
  error as the VM entry. Only plaintext `ws://` reaches the WebSocket backend;
  the native URL copy is released on the rejection path. This fixes the
  VM/native parity root cause without a downgrade or compatibility shim.
  Detailed RED/GREEN evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b07-04/README.md`.
- [x] Fresh macOS arm64 and frozen Linux arm64 Debug builds passed. The static
  positive/negative checker and real VM/native process runner passed on both
  platforms, proving `wss://` fail-closed plus the existing real `ws://`
  handshake, message, invalid-connection, and shutdown contract. B07-05 is
  the final active-scope product/provider slice and is now closed below.

### B07 progress evidence — B07-05 cross-platform WebSocket provider ownership

#### Current platform scope

Windows-specific B07-05 portability and runtime items below are retained as
historical implementation evidence but are deferred by the 2026-09-03 scope
decision. They are not current acceptance gates. The active B07-05 gate is the
macOS/Linux product, WebSocket, TLS, VM/native, and libhv-absence evidence.

- [x] B07-05 closed on 2026-09-03 for the active macOS/Linux scope:
  `build/dependencies.zig` selects `net_backend_uws.cpp`, the project-owned
  libuv HTTP server/client paths, and the explicit TLS adapter. Provider,
  WebSocket, HTTP product, VJBlog, and VM/native positive/negative evidence
  passes; the stale server-facade ownership assertion was corrected to require
  the actual libuv client owner. No maintained active product path depends on
  libhv types. Windows remains deferred by the current platform-scope
  decision.
- [deferred] B07-05 historical Windows implementation evidence:
  `build/dependencies.zig` now selects
  `net_backend_uws.cpp` on Windows as well as macOS/Linux, adds the vendored
  libuv include boundary and Windows uSockets `libuv.c` eventing sources, and
  `net_backend_uws.cpp` selects the correct platform eventing macro. The
  provider ownership checker passes its positive, libhv-selection negative, and
  libuv-dependency-removal negative cases on macOS/Linux. The final network DLL
  owner now links the repository-built `vj_libuv` archive and target platform
  libraries. Detailed evidence and the open gates are recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b07-05/README.md`.
- [ ] historical Windows B07-05 gate remains deferred: the changed network source and native-link Windows
  portability surfaces now compile, and the cross-target build no longer links
  a host CAF archive. The full Windows build still fails in unrelated optional
  raylib/Abseil target surfaces, higher-level network-backend ABI ownership,
  and parser/header portability; the `uv_*`/Winsock closure is resolved, but no
  Windows runtime lane is available on this host. Do not mark this task
  complete until the shipped Windows path has compile/runtime evidence or the
  blocker is resolved.
- [ ] B07-05 ABI-boundary slice: the public Value/string/array/object entry
  points used by the network backend are now exported consistently from the
  runtime DLL, including the debug-header redeclaration. macOS Debug build and
  real VM/native exchange remain green; the Windows network-backend residual
  decreased from 120 to 113 higher-level ABI symbols, while the complete
  Windows build remains blocked by those symbols plus independent
  raylib/debug/parser/server failures. This is progress evidence only; B07-05
  stays open until the complete host/plugin ABI boundary and Windows runtime
  lane are green.
- [ ] B07-05 host-owner slice: Windows now compiles `vm_stdlib_net.cpp`, its
  ABI entry, the vendored libuv sources, and `net_backend_lib` into
  `vj_application_runtime`; the optional network DLL is static-only on
  Windows and cannot become a second VM/Value/Task/JSON owner. The Windows
  network backend no longer emits any of the former 113 ABI link errors, and
  the provider checker now positively and negatively enforces this owner
  boundary. The complete Windows product build still has independent
  raylib/debug/parser/server failures and no Windows runtime lane, so B07-05
  remains open.
- [ ] B07-05 Windows product-build residual: the optional raylib host DLL now
  owns its GLFW/raylib system libraries (`opengl32`, `gdi32`, `winmm`, `user32`,
  `shell32`), with a positive/negative ownership checker. The Windows
  cross-build no longer reports the 15 raylib linker errors. VM raylib host
  execution remains green; the native raylib runner is still open because the
  current artifact has an unaligned libsodium archive and missing native
  `std.host` symbols. This does not close B07-05.
- [ ] B07-05 debug-server Windows compile residual: `debug_server.cpp` now
  maps `VJ_CLOSESOCKET` to Winsock `closesocket`, with focused positive and
  mutated-negative checker evidence. The cross-build no longer reports the
  prior socket-close compile failure; the debug DLL still fails independently
  at the VM export closure, so this slice and B07-05 remain open.
- [ ] B07-05 CLI parser Windows macro residual: `src/main.cpp` clears the
  Windows SDK `ERROR` and `OPTIONAL` macros before VJ grammar headers. The
  cross-build removes both macro errors, with focused positive/mutated-negative
  checker evidence; independent wchar/format errors remain, so B07-05 stays
  open.
- [ ] B07-05 CLI filesystem-path diagnostic residual: path diagnostics and
  prepared-image lookup now use explicit narrow `std::string` text on Windows.
  The cross-build removes the five path-related errors, with focused
  positive/mutated-negative checker evidence. Regex owner duplicates remain;
  B07-05 stays open.
- [ ] B07-05 native regex owner residual: `compile/error` now use internal
  engine entrypoints in the native-link path, eliminating the duplicate public
  regex owner. Cross-build output no longer reports those two duplicates, and
  positive/mutated-negative ownership checks pass. Broader native-link closure
  failures remain, so B07-05 stays open.
- [ ] B07-05 server native-link closure residual: `vj-server` now links the
  target-matched libuv archive and static native dependency closure required
  by `vj_native_link`; Windows linker failures fell from 97 to 24. Positive
  and missing-libuv mutated-negative checks pass. The remaining VM/startup ABI
  closure is separate, so B07-05 stays open.
- [ ] B07-05 startup-image export residual: runtime-owned startup-image
  read/free declarations and definitions now carry `VJ_API`; Windows server
  linker failures fell from 24 to 21. Positive/mutated-negative export checks
  pass. The remaining VM/startup closure is still open, so B07-05 stays open.
- [ ] B07-05 server runtime ABI residual: the server runner now resolves module
  initializers through the public `vj_vm_call` contract instead of importing
  VM-internal C++ symbols. The required VM/bytecode/GC entrypoints carry
  `VJ_API`; the Windows server link reached 0 errors. Separate `vj`/debug
  duplicate-symbol failures remain, so B07-05 stays open.
- [ ] B07-05 bytecode facade ownership residual: `vj_core_codegen` now retains
  the internal bytecode implementation but suppresses the three public facade
  definitions owned by `vj_application_runtime`. The Windows CLI duplicate
  errors for `bc_module_destroy`, `bc_read_file`, and
  `bc_bytecode_last_error` are gone; the focused owner checker passes. The
  remaining Value/runtime ownership failure keeps B07-05 open.
- [ ] B07-05 macOS WebSocket runtime evidence: on 2026-09-02, the provider,
  listen-admission, and message-exchange checkers passed positive and negative
  cases; macOS arm64 VM/native real-peer runners passed listen admission and
  masked `ws://` handshake/echo/close/shutdown. This is additional platform
  evidence only. The Windows runtime lane and remaining Windows product/DLL
  ownership failures are still open, so historical Windows item remains deferred.
- [ ] B07-05 Windows Abseil portability residual: the directly compiled
  Abseil slice now has the MinGW intrinsic include, warning-clean benchmark
  parameter, and WinRT globalization-header platform guard. Its dedicated
  positive/mutated-negative checker passes, and the Windows cross-build no
  longer reports those three errors. The build now exposes only the remaining
  `vj_object_set_field_name` duplicate between `vj_core_vm` and
  `vj_application_runtime`; historical Windows item remains deferred.
- [ ] B07-05 Windows VM/value owner residual: the application runtime is now
  the sole public value-object interop owner; the compiler-side Windows VM
  archive excludes that public source and imports the runtime DLL ABI. The
  focused `check_vj_windows_vm_runtime_owner.py` passes its positive contract
  and duplicate-owner/DLL-import negative mutations. Fresh Windows and macOS
  complete builds pass, and the existing macOS VM/native WebSocket runners
  remain green. This removes the recorded full-build duplicate-symbol failure;
  Windows runtime WebSocket execution and the remaining product-wide B07 gate
  are still unverified, so historical Windows item remains deferred.
- [ ] B07-05 vjblog clean-machine lifecycle residual: the onboarding gate now
  executes the package-owned `migrate.vj` before `api.vj` and asserts the real
  schema-ready marker, fixing the missing-initialization ordering exposed by
  the GA audit. The remaining B07 product/runtime gate is still open; this
  slice does not claim Windows runtime evidence.
- [ ] B07-05 vjblog public HTTP lifecycle residual: the real API integration
  gate now runs `migrate.vj` before `api.vj`; macOS arm64 VM/native HTTP
  evidence passes health, success, 404/400/405, request-ID/header, and CORS
  checks. historical Windows B07-05 gate remains deferred for Windows runtime evidence and the remaining
  complete product gate.
- [ ] B07-05 vjblog JWT migration rehearsal residual: the clean runtime
  rehearsal now runs the package-owned `migrate.vj` before its first API
  process, asserts the real schema-ready marker, and then exercises the
  retired migration endpoint, login/refresh/logout, backup/restore, and
  post-restore login. The focused macOS arm64 VM/native-backed HTTP rehearsal
  passes; the pre-fix API-first run failed with the schema-readiness exit, so
  this closes only the lifecycle-ordering defect and does not close B07-05.
- [ ] B07-05 vjblog GA aggregate evidence: after the lifecycle fixes, the
  complete `check_vjblog_ga.sh` passes native build, release boundary, React
  client, clean-machine/API HTTP, JWT migration/security, VM contract tests,
  and the Linux container substitute. The Linux gate was reproduced with an
  isolated Docker CLI config because the host `desktop` credential helper was
  broken; macOS/Linux client distribution hashes are identical. Windows
  runtime WebSocket evidence and the complete Windows product target remain
  open, so historical Windows item remains deferred.
- [ ] B07-05 Windows network facade declaration residual: the project-owned
  `set_last_error_impl` declaration is now part of the committed facade header,
  matching the implementation used by `net_backend_libuv_interop.cpp`. The
  focused declaration gate passes its positive and missing-declaration
  negative cases; clean-HEAD Windows network compilation advances past this
  symbol. Windows runtime evidence and the remaining full product gate are
  still open, so historical Windows item remains deferred.
- [ ] B07-05 Windows network compile evidence: clean-HEAD
  `zig build -Dtarget=x86_64-windows-gnu -Dl5_sanitizer_minimal=false` now
  compiles `net_backend` successfully after the facade declaration fix. The
  command later fails in the unrelated `vj_core` target with 80 workflow,
  SQLite, JSON, VM, and debug-link symbols; this is not attributed to the
  libuv provider and does not provide Windows runtime evidence.
- [ ] B07-05 Windows VM JSON facade export residual: the runtime-owned JSON
  registration and value-conversion entry points now carry `VJ_API`, including
  float-array coercion used by Workflow VM evaluation. The focused positive and
  missing-export negative checker passes; macOS `zig build` passes, and the
  clean-HEAD Windows `vj_core` link drops the first four JSON facade errors
  (80 to 76). The remaining product link errors and Windows runtime evidence
  are still open.
- [ ] B07-05 Windows vj_core SQLite ownership residual: Workflow persistence is
  compiled directly into the Windows `vj_core` DLL, so its vendored SQLite
  implementation is now compiled into that same owner rather than left as raw
  cross-DLL `sqlite3_*` references. The positive/missing-source checker passes;
  clean-HEAD Windows linking removes the complete SQLite error family (76 to
  55). Later VM/runtime/stdlib ownership errors and Windows runtime evidence
  remain open.
- [ ] B07-05 Windows optional-backend loader export residual: the runtime-owned
  library-path resolver and optional-backend integrity verifier now carry
  `VJ_API`, matching the debug/profiler loader boundary. The focused
  positive/missing-export checker and macOS `zig build` pass; clean-HEAD Windows
  linking removes both loader errors (55 to 53). Later VM/runtime/stdlib
  ownership errors and Windows runtime evidence remain open.
- [ ] B07-05 Windows VM collections facade export residual: the runtime-owned
  typed-map and typed-set resolvers now carry `VJ_API` for debugger/reflection
  calls across the Windows DLL boundary. The focused positive/missing-export
  checker and macOS `zig build` pass; clean-HEAD Windows linking removes both
  resolver errors (53 to 51). Later VM/runtime/stdlib ownership errors and
  Windows runtime evidence remain open.
- [ ] B07-05 Windows runtime shutdown export residual: the runtime-owned
  shutdown install, query, clear, and wakeup declarations now carry `VJ_API`
  and include their platform contract directly. The focused positive/
  missing-export checker and macOS `zig build` pass; clean-HEAD Windows linking
  removes the shutdown-query error (51 to 50). Later VM/runtime/stdlib
  ownership errors and Windows runtime evidence remain open.
- [ ] B07-05 Windows VM interface/vtable facade export residual: the
  runtime-owned interface and vtable create, mutate, destroy, and lookup
  entry points now carry `VJ_API`. The focused positive/missing-export checker
  and macOS `zig build` pass; clean-HEAD Windows linking removes the five
  interface/vtable errors (50 to 45). Later VM/runtime/stdlib ownership errors
  and Windows runtime evidence remain open.
- [ ] B07-05 Windows `vj_core_stdlib` yyjson ownership residual: the Windows
  stdlib archive directly compiling `json.cpp` now also owns vendored
  `yyjson.c`. The positive/missing-source checker and macOS `zig build` pass;
  clean-HEAD Windows linking removes the complete yyjson error family (45 to
  36). Later VM/runtime/stdlib ownership errors and Windows runtime evidence
  remain open.

### B04 progress evidence — owner-realm libuv HTTP server

- [x] `net_backend_libuv_http_server.cpp` owns a protocol-layer server realm
  above the B02 transport registry. Each listener/accepted connection remains
  an opaque transport handle; B03 request/body parsers assemble copied request
  models without libhv, raw libuv, transport, or vendor types escaping.
- [x] Server admission is bounded at 128 connections and 64 queued requests.
  Partial body privacy, exact method/target/header/body assembly, malformed
  input, client close, queue saturation, non-owner access, explicit close, VM
  shutdown, and native cleanup pass via
  `zig build test-libuv-http-server-request`: 42/42 on macOS arm64 and frozen
  Linux arm64.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_http_server_request.py`
  passes on both platforms and rejects libhv/raw-libuv coupling, a nested owner
  pump, missing bounds, missing central close ownership, or missing VM/native
  positive and negative lifecycle evidence.
- [x] Final replies now use the B03 response serializer and B02 copied TCP write
  ledger. WaitingReply admits exactly one 200–599 response; pending/completed/
  failed/aborted states retain connection ownership through write completion,
  and completed keep-alive writes reset the same parser for the next request.
- [x] Delayed reply, unknown/duplicate/invalid/informational status, caller
  framing, injection, 204/304 hidden body, write high water, exact wire bytes,
  HEAD metadata without body, keep-alive continuation, client abort, close,
  and VM/native cleanup pass via `zig build test-libuv-http-server-reply`:
  41/41 on macOS arm64 and frozen Linux arm64. Request assembly remains 42/42.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_http_server_reply.py`
  passes on both platforms and rejects libhv/raw-write coupling, nested loop
  ownership, missing B03/B02 ownership, unbounded wire images, or missing
  positive/negative VM/native evidence.
- [x] The stable `vj_backend_*` server ABI now selects the project-owned libuv
  facade for listen, bounded poll, callback dispatch, reply, header lookup,
  stop, and lifecycle. `VjPendingRequest` remains ABI version 1 with copied
  fields; the separate HTTP client remains on its B05-owned libhv path.
- [x] The shared owner loop now provides a ledger-owned bounded wait instead
  of ignoring `timeout_ms` or introducing a nested loop. Positive finite wait,
  negative timeout, non-owner rejection, and exact handle registration/close
  pass 23/23 on macOS arm64 and frozen Linux arm64.
- [x] Public facade tests pass 38/38 on both platforms with two concurrent real
  clients, poll and callback dispatch, delayed/exactly-once replies, canonical
  wire bytes, invalid scheme/ID, callback unregister, active stop race, VM
  destruction, and native cleanup. Request/reply regressions remain 42/42 and
  41/41 on both platforms.
- [x] Default installed semantic-pack VM execution of
  `tests/misc/testNetServerPollOption.vj` passes on macOS and Linux. The audit
  found and fixed the owning pack reconstruction defect: applied return types
  such as `Option<string>` now retain their type arguments instead of becoming
  `Option<any>`. The focused native process-contract group also passes on both
  platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_http_server_facade.py`
  passes, full debug builds succeed, and rebuilt macOS/Linux
  `libnet_backend.a` archives contain no libhv HTTP server object. B04 is
  closed; B06 Promise/task/network ordering is also closed, so B07 product
  compatibility is now the earliest open batch.

### B03 progress evidence — project-owned HTTP/1 protocol

- [x] The parser dependency decision is explicit: VJ owns one C++20 HTTP/1
  protocol module in `src/vm/net_http_protocol.cpp`. It imports neither
  libhv's removal-bound `http_parser 2.9.1` nor the socket-coupled uWebSockets
  parser, adds no third-party license, and exposes no transport/vendor type.
- [x] The first streaming request-head slice has explicit NeedMore/Complete/
  Failed states; strict CRLF, method/target/version, Host, header grammar,
  Content-Length/Transfer-Encoding conflict, keep-alive, and body-prefix
  remainder semantics; and 8 KiB request-line, 32 KiB head, 100-header,
  256-byte name, and 8 KiB value limits.
- [x] Canonical request-head serialization rejects injection and reparses its
  own output through the same strict parser. One-byte slow input, body-prefix
  preservation, valid HTTP/1.0/1.1, malformed line/version/method/header/body
  framing, and every declared head limit pass via
  `zig build test-network-http-parser`: 21/21 on macOS arm64 and frozen Linux
  arm64. The preceding DNS gate remained 25/25 on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_network_http_parser.py` passes on
  macOS and Linux and rejects libhv/uWebSockets/legacy-parser dependencies,
  NUL-terminated boundary guesses, missing limits, missing malformed cases,
  or missing VM/native evidence.
- [x] One `VjHttpBodyDecoder` now handles exact Content-Length and chunked
  framing across arbitrary feed boundaries. Decoded data remains private until
  Complete, `finish()` distinguishes truncation, and completion preserves the
  next keep-alive message remainder.
- [x] Body, chunk framing, trailer bytes, and trailer count are capped at
  1 MiB, 64 KiB, 8 KiB, and 32. One-byte chunked input, chunk extensions,
  trailers, empty chunks, fixed/chunked remainder, malformed size/terminator,
  forbidden trailers, body/trailer limits, conflicting framing, and fixed/
  chunked EOF and aggregate terminator-framing overflow pass via
  `zig build test-network-http-body`: 18/18 on macOS
  arm64 and frozen Linux arm64. Request-head and DNS regressions remained
  21/21 and 25/25 on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_network_http_body.py` passes on
  macOS and Linux and rejects libhv fallback, NUL-terminated scans, missing
  body/framing/trailer bounds, partial data exposure, or missing malformed and
  VM/native evidence.
- [x] `VjHttpResponseHeadParser` and canonical serialization now share request
  header/framing validation rather than owning a second header parser. HTTP/1.0
  and 1.1 status/reason grammar, normalized headers, combined Connection
  precedence, and exact binary body-prefix handoff are explicit.
- [x] Informational/204 framing is rejected, 304 metadata remains bodyless,
  HTTP/1.0 chunking and CL/TE conflicts fail closed, and status/header limits,
  slow one-byte input, malformed line endings/control bytes, serializer
  injection, VM/native behavior, and request/body regressions pass via
  `zig build test-network-http-response`: 27/27 on macOS arm64 and frozen Linux
  arm64; request-head and body remained 21/21 and 18/18 on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_network_http_response.py` passes
  on macOS and Linux and rejects libhv/legacy parser dependencies, duplicated
  header ownership, NUL-terminated scans, missing bounds/no-body semantics, or
  missing VM/native evidence.
- [x] Request, response, and body state machines now reset in place only from
  Complete or Failed. Reset clears models, diagnostics, payload/trailers,
  framing counters, and remainder; incomplete reset is rejected without state
  loss. Pipelined request/response heads and fixed/chunked bodies pass via
  `zig build test-network-http-multi-message`: 18/18 on macOS arm64 and frozen
  Linux arm64, including VM/native and failed-state recovery.
- [x] `python3 scripts/checks/runtime/check_vj_network_http_multi_message.py`
  passes on both platforms and rejects libhv fallback, hidden parser
  recreation, incomplete-reset admission, stale terminal storage, missing
  fixed/chunked pipelines, or missing VM/native evidence.
- [x] B03 closure reran all four protocol targets and static gates on macOS
  arm64 and frozen Linux arm64: request 21/21, body 18/18, response 27/27, and
  multi-message 18/18 (84/84 per platform). The project-owned module has no
  libhv, uWebSockets, legacy-parser, transport, or vendor type dependency.
  B03 is closed; B04 is now the earliest open batch.

### B02 progress evidence — shared transport registry

- [x] `src/vm/net_backend_libuv_transport.cpp` now owns one leased transport
  registry per VM/native realm and registers it as a resource of the existing
  task libuv realm. It contains no second loop, POSIX socket bypass, vendor
  type in the VJ ABI, or libhv fallback.
- [x] Realm resources admit only on the immutable owner thread while `Open`.
  VM non-owner access and VM/native admission after `Closing` are rejected;
  owner cleanup removes each transport registry exactly once outside the realm
  mutex so later handle shutdown can use the existing close ledger.
- [x] `zig build test-libuv-transport-registry` passed 22/22 on macOS arm64
  and in the frozen B00 Linux arm64 container. B01 owner, shutdown, shutdown
  race, and close-ledger regressions remained 13/13, 17/17, 13/13, and 19/19
  on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_transport_registry.py`
  passed on macOS and Linux and rejects a second loop, direct POSIX socket
  bypass, unleased registry ownership, missing native-link wiring, or missing
  VM/native positive and negative assertions.
- [x] Owner-only TCP listener bind/listen/local-port/close now uses `uv_tcp_t`
  behind monotonic opaque IDs. The adapter visits the shared realm loop under
  its mutex, registers every initialized listener in the central handle
  ledger, and retires records only after the close callback completes.
- [x] Invalid address/port, VM non-owner access, duplicate close before and
  after callback, VM shutdown with a live listener, native-host shutdown, and
  handle-ledger balance pass via `zig build test-libuv-tcp-listener`: 21/21 on
  macOS arm64 and in the frozen B00 Linux arm64 container. All prior B01/B02
  focused tests remained green on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_tcp_listener.py` passes on
  macOS and Linux and rejects a second loop initializer, direct POSIX socket/
  bind, raw `uv_close`, pointer-shaped public handles, missing listener
  primitives, or missing negative lifecycle assertions.
- [x] Owner-only asynchronous TCP connect now has explicit `Pending`,
  `Connected`, `Failed`, and `Closed` states behind the same opaque registry.
  Each submitted `uv_connect_t` and initialized `uv_tcp_t` enters the shared
  realm ledgers, and its record remains alive until both callbacks retire.
- [x] Invalid address/port, VM non-owner admission, success, refused port,
  close-before-connect, duplicate close, VM shutdown with a pending request,
  native-host shutdown, and request/handle-ledger balance pass via
  `zig build test-libuv-tcp-connect`: 30/30 on macOS arm64 and in the frozen
  B00 Linux arm64 container. All prior B01/B02 focused tests remained green on
  both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_tcp_connect.py` passes on
  macOS and Linux and rejects a second loop, POSIX connect bypass, raw
  `uv_close`, pointer-shaped handles, missing shared request ownership, early
  post-submit record release, or missing positive/negative lifecycle evidence.
- [x] Owner-only TCP accept treats the libuv listener callback as a readiness
  hint, neither an arrival count nor a one-connection permit. The owner drains
  queued peers until `uv_accept` reports empty. Accepted `uv_tcp_t` handles
  receive fresh opaque IDs and enter the same connection map, handle ledger,
  close callback, tombstone, and shutdown path as client connections.
- [x] Empty/unknown/wrong-kind accept, VM non-owner access, two queued peers,
  unique IDs, readiness drain/re-arm, duplicate close, VM shutdown, native-host
  accept/shutdown, and handle/request-ledger balance pass via
  `zig build test-libuv-tcp-accept`: 27/27 on macOS arm64 and in the frozen B00
  Linux arm64 container. All prior B01/B02 focused tests remained green on
  both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_tcp_accept.py` passes on
  macOS and Linux and rejects a second loop, POSIX accept bypass, raw
  `uv_close`, callback-count approximation, pointer-shaped handles, missing
  readiness drain/re-arm, shared-registry ownership, or lifecycle evidence.
- [x] Owner-only TCP reads now use one lifecycle per connected opaque handle,
  a record-owned 4 KiB scratch buffer, and a bounded 64 KiB receive buffer.
  Prefix copies preserve unread data; EOF, reset/error, explicit close, and
  shutdown have distinct state and cleanup paths without exposing libuv
  buffers or invoking VJ from the read callback.
- [x] Pending/listener/unknown/non-owner/duplicate-start rejection, invalid
  output, two partial frames, prefix consumption, EOF, real peer reset,
  close-during-read, VM accepted-side shutdown, native client-side read/EOF,
  and ledger balance pass via `zig build test-libuv-tcp-read`: 49/49 on macOS
  arm64 and in the frozen B00 Linux arm64 container. All prior B01/B02 focused
  tests remained green on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_tcp_read.py` passes on
  macOS and Linux and rejects a second loop, POSIX receive bypass, raw
  `uv_close`, pointer-shaped handles, unbounded/missing record storage,
  missing EOF/error/owner transitions, or mock-only lifecycle evidence.
- [x] Owner-only TCP writes now copy each payload into a realm-request-owned
  record, cap aggregate queued payload at 64 KiB per connection, preserve
  submission order, and release capacity only from the `uv_write_t` callback.
  Accepted and client connections share the same request, failure, close, and
  shutdown lifecycle without borrowed buffers or a POSIX write path.
- [x] Wrong-kind/unknown/null/empty/over-limit/non-owner rejection, real
  same-connection TCP echo, caller-buffer mutation, ordered partial writes,
  high-water rejection and release, close cancellation, peer reset, VM/native
  shutdown, and ledger balance pass via `zig build test-libuv-tcp-write`:
  39/39 on macOS arm64 and in the frozen B00 Linux arm64 container. All prior
  B01/B02 focused tests remained green on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_tcp_write.py` passes on
  macOS and Linux and rejects a second loop, POSIX send bypass, raw `uv_close`,
  borrowed payloads, missing high-water/request-ledger ownership, incomplete
  echo evidence, or mock-only failure/shutdown coverage.
- [x] `NET-TRN-02` UDP endpoints now begin with owner-only IPv4 bind behind
  opaque IDs on the shared realm. Initialized `uv_udp_t` handles enter the
  central handle ledger; bind failure, explicit/duplicate close, VM shutdown,
  and native shutdown all use the same exactly-once close callback.
- [x] Null/invalid address, port bounds, occupied address without exposed ID,
  wrong-kind, unknown-handle, non-owner access, duplicate close before/after
  callback, VM/native shutdown, and ledger balance pass via
  `zig build test-libuv-udp-bind`: 28/28 on macOS arm64 and in the frozen B00
  Linux arm64 container. TCP write, close-ledger, and registry regressions
  remained 39/39, 19/19, and 22/22 on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_udp_bind.py` passes on
  macOS and Linux and scopes its evidence to the UDP constructor/test bodies;
  it rejects a second loop, POSIX bind, raw `uv_close`, pointer-shaped IDs,
  missing shared-ledger admission, or VM/native lifecycle gaps.
- [x] Owner-only UDP send now copies payloads into `uv_udp_send_t` records,
  caps queued datagram bytes at a portable 8 KiB per endpoint, validates IPv4
  destinations before exposure, and retains endpoint/request ownership in the
  shared ledger through completion, close cancellation, and shutdown.
- [x] Unknown/wrong-kind handle, null/invalid destination, invalid port,
  null/empty/over-limit payload, non-owner access, caller mutation, exact
  high-water backpressure, close-with-send cancellation, VM shutdown, native
  real-peer send, and request/handle balance pass via
  `zig build test-libuv-udp-send`: 33/33 on macOS arm64 and in the frozen B00
  Linux arm64 container. UDP bind, TCP write, registry, and close-ledger
  regressions remained 28/28, 39/39, 22/22, and 19/19 on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_udp_send.py` passes on
  macOS and Linux and rejects a second loop, POSIX send bypass, raw `uv_close`,
  borrowed payloads, missing request-ledger/backpressure ownership, or missing
  VM/native real-peer and cancellation evidence.
- [x] Owner-only UDP receive now uses an endpoint-owned 8 KiB scratch buffer
  and a 64 KiB boundary-preserving datagram queue. Whole-datagram copy-out
  carries normalized sender IPv4/port, insufficient output never consumes the
  front record, queue saturation pauses input, and released capacity re-arms
  the same owner loop.
- [x] Unknown/wrong-kind/non-owner/duplicate-start rejection, null/short
  output, two-datagram ordering, sender metadata, exact 8×8 KiB high-water and
  resume, real over-limit `UV_UDP_PARTIAL` failure, close-during-receive,
  VM/native shutdown, and ledger balance pass via
  `zig build test-libuv-udp-receive`: 40/40 on macOS arm64 and in the frozen
  B00 Linux arm64 container. UDP send/bind, close-ledger, and registry
  regressions remained 33/33, 28/28, 19/19, and 22/22 on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_udp_receive.py` passes on
  macOS and Linux and rejects a second loop, POSIX receive bypass, raw
  `uv_close`, unbounded/non-datagram storage, missing sender metadata,
  truncation acceptance, or missing VM/native lifecycle evidence.
- [x] Owner-only asynchronous DNS now copies bounded hostnames into opaque
  `uv_getaddrinfo_t` request records, registers each admitted request in the
  shared ledger, normalizes unique IPv4/IPv6 results, releases `addrinfo`
  exactly once, and retains Completed/Failed/Cancelled tombstones.
- [x] Null/empty/over-limit hostname, numeric and localhost success, short
  output, reserved `.invalid` failure, non-owner access, explicit cancellation,
  VM shutdown with pending work, native resolution, and request-ledger balance
  pass via `zig build test-libuv-dns`: 25/25 on macOS arm64 and in the frozen
  B00 Linux arm64 container.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_dns.py` passes on macOS and
  Linux and rejects a second loop, synchronous resolver bypass, raw `uv_close`,
  borrowed hostname input, missing request-ledger/freeaddrinfo ownership, or
  missing success/failure/cancellation/shutdown evidence.
- [x] B02 closure audit passed all 12 static ownership gates and all 14 focused
  B01/B02 targets on macOS arm64 and frozen Linux arm64: realm 13/13, shutdown
  17/17, close ledger 19/19, shutdown race 13/13, registry 22/22, TCP listener
  21/21, connect 30/30, accept 27/27, read 49/49, write 39/39, UDP bind 28/28,
  send 33/33, receive 40/40, and DNS 25/25. B02 is closed.

### B01 progress evidence — immutable realm owner

- [x] The owning runtime now binds every `UvRealm` to its creating thread and
  rejects VM-realm creation from a non-owner thread.
- [x] Loop execution, handle creation/mutation, cancellation, and cleanup are
  owner-only; cross-thread access is limited to `uv_async_send` wakeup.
- [x] Focused C++ runtime coverage proves owner callback execution, negative
  cross-thread handle/loop access, permitted wakeup, rejected non-owner
  cleanup, and owner reclamation for both the VM realm and native host bridge:
  `zig build test-libuv-realm-owner` passed 13/13 on macOS arm64 and in the
  frozen B00 Linux arm64 container.
- [x] `Open -> Closing -> Closed` is now an explicit owner-thread state
  machine. VM destruction closes admission before owner unregistration;
  closing realms reject Promise/callback timers, immediates, public pumps, and
  wakeups while cleanup can still cancel already-admitted work.
- [x] `zig build test-libuv-realm-shutdown` passed 17/17 on macOS arm64 and in
  the frozen B00 Linux arm64 container; the owner regression remained 13/13
  on both platforms.
- [x] Every initialized handle and admitted worker/connect/send request now
  enters a realm ledger. Close/completion callbacks retire it exactly once,
  request counts keep TCP/UDP records alive after early handle close, and the
  loop cannot close while either ledger is non-empty.
- [x] Injected TCP/UDP/immediate partial-init failures, repeated cancellation,
  repeated cleanup, VM/native cleanup, and ledger-balance assertions pass via
  `zig build test-libuv-close-ledger`: 19/19 on macOS arm64 and in the frozen
  B00 Linux arm64 container. Owner and shutdown regressions remain 13/13 and
  17/17 on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_close_ledger.py` passes on
  macOS and Linux and rejects any second raw `uv_close` owner, `uv_is_closing`
  bypass, missing handle/request ledger, or missing negative assertion.
- [x] Realm registry lookups now return shared lifetime leases. A deterministic
  barrier pauses wakeup after lease acquisition while the VM/native owner
  closes and erases the registry entry; the resumed wakeup observes `Closed`,
  returns false, and never dispatches the cancelled callback.
- [x] `zig build test-libuv-shutdown-race` passed 13/13 on macOS arm64 and in
  the frozen B00 Linux arm64 container. Owner, shutdown-admission, and close
  ledger regressions remained 13/13, 17/17, and 19/19 on both platforms.
- [x] `python3 scripts/checks/runtime/check_vj_libuv_realm_lifetime.py` passed
  on macOS and Linux; it rejects unique registry ownership, raw lookup
  results, missing wakeup leases, or missing VM/native positive and negative
  race assertions.
- Contract: [VJ libuv Realm Ownership Contract](../design/vj-libuv-realm-ownership-contract-2026-09-02.md).

### B00 closure evidence — 2026-09-02

- Frozen source commit: `2a6312a9015378827126a09737dc6e31b600e861`.
- Machine-readable authority:
  `docs/plan/evidence/vj-network-libhv-libuv-b00/manifest.json`.
- Independent clean-tree results:
  `docs/plan/evidence/vj-network-libhv-libuv-b00/macos-aarch64.json` and
  `docs/plan/evidence/vj-network-libhv-libuv-b00/linux-aarch64.json`.
- Independent checker:
  `python3 scripts/checks/runtime/check_vj_network_libhv_libuv_b00.py` passed
  manifest/gitlink inventory, Darwin/Linux command coverage, benchmark metric
  coverage, missing-metric rejection, and failed-status rejection.
- Both platforms passed ReleaseFast, target vendor archives, bytecode positive
  and truncated-negative relocation, HTTP/socket boundary, libuv timer/worker/
  TCP/UDP, Promise/event-loop, Express source/native, VJBlog source/native,
  shutdown, and CPU/RSS/p50/p95/p99/RPS collection. These measurements are
  host observations, not portable performance claims.
- The baseline audit fixed owning-layer defects encountered while producing
  evidence: aggregate bytecode relocation, CLI/runtime event-loop ownership,
  benchmark dependency declaration, native Router layout, duplicate WebSocket
  providers, and bounded native-linker output draining. No compatibility shim
  or hidden fallback was added.

## 6. Verification matrix

| Dimension | Cases | VM | Native | Linux | macOS | Required evidence |
|---|---|---:|---:|---:|---:|---|
| TCP transport | connect, accept, partial read, partial write, close | ✓ | ✓ | ✓ | ✓ | fixture output + trace |
| UDP transport | send/receive, empty/error, close | ✓ | ✓ | ✓ | ✓ | fixture output |
| HTTP syntax | valid, malformed, oversized header/body, chunked | ✓ | ✓ | ✓ | ✓ | parser test report |
| HTTP lifecycle | delayed reply, duplicate reply, client abort, stop race | ✓ | ✓ | ✓ | ✓ | lifecycle trace |
| Async ordering | timer, nextTick, microtask, network completion | ✓ | ✓ | ✓ | ✓ | ordering assertions |
| Failure | DNS, refused port, timeout, parser failure, TLS failure | ✓ | ✓ | ✓ | ✓ | structured error assertions |
| Ownership | handle close, cancellation, shutdown, GC fallback | ✓ | ✓ | ✓ | ✓ | live-handle count / sanitizer report |
| Product | Express, VJBlog local API, middleware, cookie/header/body | ✓ | ✓ | ✓ | ✓ | real process HTTP transcript |
| Release | staged plugin/archive/native linker/clean PATH | N/A | ✓ | ✓ | ✓ | stage manifest + dependency inspection |

## 7. Benchmark matrix

Benchmarks compare libhv and libuv behind the same VJ-facing contract. The
payload, routes, compiler mode, CPU affinity, connection reuse, and tool
versions must be recorded in the result file.

| Scenario | Concurrency | Payload | Metrics | Decision use |
|---|---:|---|---|---|
| HTTP hello | 1/100/1k/10k | fixed 200 response | RPS, p50/p95/p99, CPU, RSS | event-loop overhead |
| JSON API | 1/100/1k | fixed JSON request/response | latency, allocations, CPU | VJ serialization cost |
| Large body | 1/32/256 | 1 KiB/1 MiB/10 MiB | throughput, peak RSS, errors | buffering/backpressure |
| Keep-alive | 100/1k | 100 requests/connection | reconnects, tail latency | connection lifecycle |
| Slow client | 10/100 | delayed headers/body | loop responsiveness, open handles | starvation and limits |
| Delayed VJ handler | 1/100/1k | controlled timer delay | queue depth, tail latency | owner-thread bridge |
| HTTP client | 1/100/1k | local upstream | DNS/connect/read timing | client state machine |
| Raw TCP echo | 1/100/1k/10k | 64 B/64 KiB | throughput, p99, RSS | transport-only cost |

The benchmark result is an observation of the tested host. It is not a
portable performance guarantee.

## 8. Risk and stop matrix

| Risk | Detection | Stop condition | Required response |
|---|---|---|---|
| VM callback runs on libuv thread | thread ID assertion and race sanitizer | any VJ user callback outside owner thread | fix dispatch ownership before proceeding |
| Nested or competing event loops | loop trace and active-loop count | more than one implicit owner loop per VM realm | consolidate the owner pump |
| HTTP semantic drift | differential fixture against frozen baseline | status/header/body/error mismatch without accepted contract change | fix protocol layer; do not patch Express symptoms |
| Handle leak/use-after-close | close ledger, sanitizer, soak | live handles after stop or invalid callback access | fix lifecycle root cause |
| Thread-pool starvation | queue latency under DNS/file/CPU load | network completion delayed by unrelated work | separate capacity or document bounded behavior |
| TLS regression | real local TLS fixture | handshake/read/close failure or secret misuse | block release; review TLS adapter |
| Release dependency leak | staged `otool`/`ldd`, archive and SBOM checks | libhv remains in shipped runtime path | correct build/staging ownership |
| Performance regression | benchmark matrix | agreed threshold exceeded in two reproducible runs | profile before accepting or reverting |

## 9. Cutover criteria

Cut over the default backend only when all conditions hold:

1. B00 baseline and B01 ownership evidence are complete.
2. B02–B07 pass the full VM/native and Linux/macOS matrix.
3. The public VJ ABI and existing network-layer contracts are unchanged, or
   each intentional change has a separate contract update and negative test.
4. HTTP, TCP, Promise, cancellation, shutdown, and WebSocket behavior have
   real process evidence; compilation alone is insufficient.
5. B08 records a side-by-side result with no unexplained correctness
   regression and an explicitly accepted performance tradeoff.
6. B09 proves the clean staged runtime and native linker path.
7. Only then may B10 remove libhv and the comparison backend.

## 10. Next executable task

The next implementation task is **B10**, the earliest remaining batch after
B09 closure for the active macOS/Linux scope. The historical Windows
residuals below remain deferred and do not reopen B07-05:

### B08 progress evidence — B08-01 controlled concurrency sweep

- [x] B08-01 completed on 2026-09-03 for macOS arm64 and Linux arm64. The existing public HTTP
  comparison harness ran two rounds of 400 requests at concurrency `1,4,16,64`
  across Node, VJ VM, VJ native, and the separate raw-frame lanes. Exact status/
  body assertions, Keep-Alive reuse, process exit, and graceful shutdown passed
  for all 40 rounds. The harness now records workload-end RSS and its delta from
  the readiness sample; the focused positive/mutated-negative checker proves
  that field is required and arithmetically consistent. The report is recorded
  in `docs/plan/evidence/vj-network-libhv-libuv-b08-01/macos-aarch64.json` and
  `linux-aarch64.json`.
- [x] B08-01 through B08-04 close the active B08 performance/soak scope on
  macOS/Linux arm64: controlled sweep, slow-client positive/negative cases,
  dual-platform 30-minute soak, and evidence-backed comparison interpretation.

### B08 progress evidence — B08-02 real slow client

- [x] B08-02 completed on 2026-09-03 on macOS arm64 and Linux arm64. A real
  listener was exercised in both VM and native modes with a valid request sent
  one byte at a time and a malformed bare-LF request sent under the same delay.
  All four positive cases returned the exact 200 health response; all four
  negative cases failed closed without a successful response. The evidence is
  recorded in `docs/plan/evidence/vj-network-libhv-libuv-b08-02/README.md`.
- [x] B08 is complete for active macOS/Linux scope; B09 is now the earliest
  open batch. Windows remains deferred and is not an acceptance gate.
- [x] B08-03 soak completed on 2026-09-03 for active macOS/Linux scope:
  Linux arm64 ran 1802 seconds / 254 green iterations and macOS arm64 ran
  1803 seconds / 376 green iterations. Every iteration produced 20 results,
  had 0 forced shutdowns, Keep-Alive reuse minimum 337, complete RSS samples,
  and zero non-zero child exits. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b08-03/README.md`.
- [x] B08-04 controlled comparison completed on 2026-09-03 for active
  macOS/Linux scope. Matching native c=4 B00/B08 measurements show 1.873x and
  4.396x throughput on macOS, 2.007x and 3.463x on Linux, with lower p95 in
  every lane; exact correctness/Keep-Alive/shutdown/soak gates are green. CPU
  deltas are intentionally excluded because Linux process samples are zero.
  The positive/negative decision checker and full interpretation are recorded
  in `docs/plan/evidence/vj-network-libhv-libuv-b08-04-comparison.md`.

1. Freeze the B08 comparison and soak evidence as the release-migration input.
2. Execute B10's comparison-path removal and absence gates.
3. Update this Matrix plus one independent commit before moving to the next task.

### B10 progress evidence — B10-01 Debug optional network owner

- [x] B10-01 completed on 2026-09-03 for macOS arm64 Debug/plugin mode. The
  optional POSIX network module now links to the owning
  `vj_application_runtime` when it is dynamically loaded; POSIX single-file
  Release mode keeps the `vj_core` owner. Clean `zig build`, VM/native socket
  loopback execution, dependency-boundary checks, and libuv ownership checks
  pass. The rejected owner configuration is recorded with its 121-symbol
  linker failure in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-01/README.md`.
- Historical checkpoint before final B10 closure:
  the libhv source tree, stale build/runtime references, and runtime-load
  paths are removed and the full active macOS/Linux absence gates pass.

### B10 progress evidence — B10-02 crypto build-graph residue

- [x] B10-02 completed on 2026-09-03 for the active macOS arm64 path. The
  crypto consumer graph no longer receives `HV_STATICLIB` or libhv include
  roots; clean `zig build`, VM/native socket loopback, and the positive/negative
  libuv ownership checks pass. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-02/README.md`.
- Historical checkpoint before final B10 closure: the legacy backend/vendor tree and remaining stale
  source/runtime references still require direct removal and absence proof.

### B10 progress evidence — B10-04 release staging header ownership

- [x] B10-04 completed on 2026-09-03 for the active macOS arm64 staging path.
  The release header-copy loop no longer contains a dead libhv-specific
  exclusion; the staged content contract passes. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-04/README.md`.
- Historical checkpoint before final B10 closure: the legacy backend/vendor tree, compile-command
  generator inputs, and remaining stale runtime references still require
  direct removal and absence proof.

### B10 progress evidence — B10-05 obsolete libhv client adapter

- [x] B10-05 completed on 2026-09-03 for the active source/build path. The
  unreferenced `src/vm/net_backend_libhv_client.cpp` adapter was deleted;
  clean `zig build` and archive/native-owner positive/negative checks pass.
  Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-05/README.md`.
- Historical checkpoint before final B10 closure: the legacy HTTP server implementation/header, vendor
  tree, and remaining stale runtime/tooling references still require direct
  removal and absence proof.

### B10 progress evidence — B10-06 legacy HTTP server comparison path

- [x] B10-06 completed on 2026-09-03 for the active macOS arm64 path. The
  unreferenced libhv HTTP server implementation and private header were
  deleted; build, HTTP facade, native-owner, WebSocket-owner, archive, and
  staged-content positive/negative checks pass. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-06/README.md`.
- Historical checkpoint before final B10 closure: the vendor tree, Windows-deferred legacy WebSocket
  source, compile-command inputs, stale runtime/metadata references, and
  final whole-tree absence gates remain.

### B10 progress evidence — B10-07 runtime ownership wording

- [x] B10-07 completed on 2026-09-03 for the active macOS arm64 runtime path.
  VM network runtime comments now identify libuv as the socket-I/O/poll owner;
  build and relevant positive/negative owner gates pass. Evidence is recorded
  in `docs/plan/evidence/vj-network-libhv-libuv-b10-07/README.md`.
- Historical checkpoint before final B10 closure: remaining stale runtime/metadata/tooling references,
  vendor contents, and final absence gates remain.

### B10 progress evidence — B10-08 active ownership metadata

- [x] B10-08 completed on 2026-09-03 for the active macOS arm64 source/build
  path. Maintained compiler/runtime/crypto/allocator/network comments now
  describe libuv and mbedTLS ownership; build and relevant positive/negative
  gates pass. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-08/README.md`.
- Historical checkpoint before final B10 closure: the vendor tree, compile-command generator, deferred
  legacy WebSocket source, and final absence gates remain.

### B10 progress evidence — B10-10 deferred Windows libhv WebSocket path

- [x] B10-10 completed on 2026-09-03. The Windows-only legacy libhv WebSocket
  source was deleted because Windows is outside the active acceptance scope;
  the provider checker now tests libuv/uWebSockets ownership and negative
  mutations without requiring the retired file. macOS build, archive, and SCA
  gates pass. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-10/README.md`.
- Historical checkpoint before final B10 closure: compile-command generator contamination and final
  active-tree absence checks remain.

### B10 progress evidence — B10-11 compile-command legacy inputs

- [x] B10-11 completed on 2026-09-03 for the active macOS arm64 compile
  database path. The generator now resolves the repository root correctly,
  has no libhv fallback flags, and rejects nonexistent source paths. Fresh
  generation produced 2027 entries with zero legacy entries; owner and archive
  positive/negative checks also pass. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-11/README.md`.
- Historical checkpoint before final B10 closure: final active-tree absence and runtime/package
  verification gates.

### B10 progress evidence — B10-09 libhv vendor registration

- [x] B10-09 completed on 2026-09-03 for the active macOS arm64 source/build
  path. The unused `src/vendor/libhv` submodule registration and pointer were
  removed; `zig build`, SCA license verification, and archive positive/negative
  checks pass. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-09/README.md`.
- Historical checkpoint before final B10 closure: stale compile-command inputs, deferred legacy
  WebSocket source, runtime/build metadata, and final absence gates remain.

### B10 progress evidence — B10-12 dependency governance metadata

- [x] B10-12 completed on 2026-09-03 for the active macOS arm64/Linux arm64
  release metadata path. Third-party manifest/license policy and SBOM ownership
  text no longer register libhv; build, SCA, active candidate SBOM, and archive
  positive/negative checks pass. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-12/README.md`.
- Historical checkpoint before final B10 closure: the final active-tree absence audit and full
  runtime/package verification.

### B10 progress evidence — B10-13 active-scope baseline contract

- [x] B10-13 completed on 2026-09-03. B00's current link inventory and report
  hashes now match the active macOS/Linux scope after removal of the Windows
  libhv owner; positive evidence and missing-metric/failed-status negatives
  pass. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-13/README.md`.
- Historical checkpoint before final B10 closure: final active-tree absence and full runtime/package
  verification.

### B10 progress evidence — B10-14 libuv close ledger

- [x] B10-14 completed on 2026-09-03. The bounded timer path now reserves
  handle ownership before initialization and rolls back safely on init failure,
  removing its raw close-ledger bypass. Close-ledger, build, TCP/transport,
  and VM/native task bridge checks pass. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-14/README.md`.
- Historical checkpoint before final B10 closure: final active-tree absence and
  full runtime/package verification remained.

### B10 progress evidence — B10-03 libuv interop owner naming

- [x] B10-03 completed on 2026-09-03 for the active source/build path. The
  maintained HTTP interop implementation is now named
  `src/vm/net_backend_libuv_interop.cpp`; build and active contract checkers
  no longer identify it as a libhv implementation. Build, client/server facade,
  owner, Windows declaration, and archive positive/negative checks pass.
  Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-03/README.md`.
- Historical checkpoint before final B10 closure: separate historical libhv backend/vendor sources and
  stale runtime/comment/packaging references still require removal.

### B10 closure evidence — active comparison path removed

- [x] B10 closed on 2026-09-03 for the active macOS arm64/Linux arm64 scope.
  The final audit is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b10-closure/README.md`.
- [x] The maintained `build`, `src`, `include`, `stdlib`, release-build, and
  third-party metadata surfaces have no active `libhv`, `HV_STATICLIB`,
  `VJ_USE_LIBHV`, or `net_backend_libhv` references. Historical evidence and
  negative-regression assertions remain explicitly scoped and are not runtime
  ownership paths.
- [x] The complete 32-check libuv/network suite passes, including positive and
  negative ownership, archive, close-ledger, HTTP, TCP/UDP, DNS, TLS, and
  transport checks. VM/native socket and task-bridge fixtures pass.
- [x] Fresh macOS arm64 and Linux arm64 staged bundles pass content, plugin
  load, dependency-boundary, checksum, and SPDX/SBOM gates. The candidate
  contains 732 macOS files and 763 Linux files, with libuv present and libhv
  absent. License/SCA verification passes.
- [x] The deleted legacy backend files, private header, vendor registration,
  vendor pointer, and Windows-only legacy WebSocket source are absent. Windows
  remains deferred and is not an acceptance gate.

### B09 progress evidence — B09-01 SBOM component identity

- [x] B09-01 completed on 2026-09-03. Release SBOM generation now identifies
  the bundled `libvj_libuv.a` as the SPDX `libuv` component with MIT licensing
  and upstream provenance. The candidate SBOM checker has a positive gate for
  that component and a negative mutation that rejects its removal. Evidence is
  recorded in `docs/plan/evidence/vj-network-libhv-libuv-b09-01/README.md`.
- Historical B09-01 observation: existing candidate archives still contained
  the retained `net_backend_libhv_impl.hpp` header and `libnet_backend.a`
  private linker archive; the later B09 gates below removed and verified those
  release-surface defects before B10.
- [x] B09-02 completed on 2026-09-03. Release staging no longer copies the
  internal `net_backend_libhv_impl.hpp` header, and the stage content contract
  rejects a bundle that contains it. Positive and negative staging evidence is
  recorded in `docs/plan/evidence/vj-network-libhv-libuv-b09-02/README.md`.
- [x] B09-03 completed on 2026-09-03. The network archive no longer compiles
  the obsolete project `net_backend_libhv_client.cpp` adapter, and the stable
  interop unit no longer includes its declaration header. macOS arm64 build,
  ownership, server-facade, result-conversion, and native archive evidence is
  recorded in `docs/plan/evidence/vj-network-libhv-libuv-b09-03/README.md`.
- [x] The pre-B09-04 archive audit identified vendor `HttpClient.o` and
  `AsyncHttpClient.o` as stale build outputs; their source ownership was then
  removed at the build root by B09-04.
- [x] B09-04 completed on 2026-09-03. The network archive build graph no longer
  compiles libhv vendor sources, include paths, or feature flags. The positive
  libuv ownership checker, its negative mutation, macOS arm64 rebuild, and
  archive-member inspection pass; evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b09-04/README.md`.
- [x] B09-05 completed on 2026-09-03. The run-cache owner now creates nested
  release-install cache paths recursively, and invalid regular-file paths fail
  closed before prewarm-lock acquisition. Positive/negative native CLI
  evidence, `zig build`, and macOS arm64 `install-vj-release` evidence are
  recorded in `docs/plan/evidence/vj-network-libhv-libuv-b09-05/README.md`.
- [x] B09-06 completed on 2026-09-03. Linux arm64 `vjfmt` no longer receives
  duplicate arena source ownership from the release graph; the fresh
  container rerun removes the duplicate `arena_*` linker errors. Evidence is
  recorded in `docs/plan/evidence/vj-network-libhv-libuv-b09-06/README.md`.
- [x] B09-07 completed on 2026-09-03. POSIX release CLI tools and the optional
  network module now consume one shared `vj_core`; CAF/libsodium archives stay
  at a final link boundary, and the POSIX network module is a real shared
  plugin. Native macOS arm64 and Linux arm64 container release builds, stages,
  dependency closure/inventory, server-core ownership, and staged CLI startup
  pass. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b09-07/README.md`.
- [x] B09-08 completed on 2026-09-03. The candidate package now selects only
  active Linux arm64 and macOS arm64 bundles, and the generated SPDX SBOMs
  identify libuv without falsely declaring the retired libhv provider. Both
  archive checksums and complete file coverage pass; the negative checker
  rejects the historical candidate's libhv declaration. Evidence is recorded
  in `docs/plan/evidence/vj-network-libhv-libuv-b09-08/README.md`.
- [x] B09-09 completed on 2026-09-03. The active macOS arm64 and Linux arm64
  staged network plugins load in an independent process against the shared VJ
  core and return the expected ABI pointer. The rebuilt two-archive candidate
  package passes checksum and SPDX acceptance. Evidence is recorded in
  `docs/plan/evidence/vj-network-libhv-libuv-b09-09/README.md`.
- [x] B09 is closed for the active macOS arm64/Linux arm64 scope. Windows is
  deferred and is not an acceptance gate. B10 subsequently closed after its
  final active-scope audit.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred): the VM database cleanup facade now
exports its runtime-owned declaration with `VJ_API`; the focused positive and
missing-export negative checker and macOS `zig build` pass. A clean-HEAD
Windows link removes that first database-cleanup error, reducing the `vj_core`
failure from 36 to 35 errors. Later native-JIT/stdlib symbols and Windows
runtime execution evidence remain open.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred): the VM stdlib public and internal
implementation declarations now carry the Windows DLL ABI attribute at their
actual owner boundary. The focused positive/missing-export checker and macOS
`zig build` pass; clean-HEAD Windows linking now passes `vj_core` and advances
to the later `vj_debug_backend` JSON/native-link dependency family.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred): the Windows `vj_core_vm` target now
directly owns `native_codegen_backend_loader.cpp`, matching its
`VJ_NATIVE_TIER_LINKED` configuration. The focused positive/missing-source
checker and macOS `zig build` pass; clean-HEAD Windows linking removes the
native-JIT loader errors, reducing the `vj_core` failure from 35 to 29 errors.
Later stdlib registration/mark-root symbols and Windows runtime execution
evidence remain open.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred): VM execution and globals interop
wrappers now include their public ABI declarations; the focused negative
facade checks and macOS `zig build` pass. In clean-HEAD Windows compilation,
`vj_core` reaches success and the first remaining failure is now the later
`vj_debug_backend` JSON/native-link family.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred): the public `vj_json_*` declarations
now include the platform ABI contract and are exported from their single
runtime owner. The focused positive/missing-export checker and macOS `zig
build` pass. A clean-HEAD Windows cross-build no longer reports the prior JSON
facade symbols; it reaches `vj_core` success and advances `vj_debug_backend`
to the Winsock import family (`closesocket`, `WSAStartup`, `socket`, and
related calls) plus `vj_hot_reload_check`. The later `vj` native-link errors
and Windows runtime lane remain open; this is not completion evidence.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred): the `vj_debug_backend` Windows
target now links its direct Winsock dependency `ws2_32` under the Windows
target condition. The focused positive/missing-link checker and macOS `zig
build` pass. Clean-HEAD Windows linking removes the entire Winsock error
family from `vj_debug_backend`; that target now stops at the single
`vj_hot_reload_check` ABI symbol. The main `vj` target still has independent
native-link failures and the Windows runtime lane is unavailable, so B07-05
remains open.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred): the public hot-reload check facade now
includes the platform ABI contract and exports `vj_hot_reload_check` from its
runtime owner. The focused positive/missing-export checker and macOS `zig
build` pass. Clean-HEAD Windows cross-build removes the final
`vj_debug_backend` linker error; that target now succeeds, while the main
`vj` target still has independent 216-error native-link failures. Windows
runtime evidence remains unavailable, so historical Windows B07-05 gate remains deferred.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred): the Windows CLI now links the
compiler-facing `vj_core` as a static owner, while the application runtime
remains the single VM/Value/Task/JSON/network runtime owner; the CLI no longer
defines the DLL-import mode for those static compiler symbols. The focused
positive/mutated-negative topology checker and macOS `zig build` pass. A clean-
HEAD Windows cross-build reduces the main `vj` link from 216 to 42 errors and
keeps `vj_debug_backend` successful. The remaining VM event-loop and
libsodium/native-link families, plus Windows runtime evidence, remain open.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred): the VM event-loop host facade now
exports `vj_vm_drain_event_loop_until_idle` through the public platform ABI,
matching its application-runtime owner. The focused positive/mutated-negative
checker and macOS `zig build` pass. The clean-HEAD Windows CLI topology build
now removes this VM event-loop symbol; the remaining main-CLI residual is the
libsodium/native-link family. Windows runtime evidence remains unavailable.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred): the Windows `vj` executable now
passes the target-matched static native-link dependency closure to its final
link, including the vendored libsodium archive used by `vj_native_link`. The
related GC diagnostics owner/export boundary is now also closed at its ABI
owner, avoiding duplicate static-core symbols while preserving the application
runtime provider. The focused positive/mutated-negative closure checker and
macOS `zig build` pass. Clean-HEAD Windows cross-build reaches 59/61 steps;
all compile/link steps pass and only the host-side attempt to execute the
Windows `vj.exe` for module-cache generation fails because this macOS host
cannot execute Windows binaries. Windows runtime execution evidence remains
unavailable, so B07-05 is not closed.

 Historical Windows progress evidence (active-scope B07-05 closed; Windows deferred, 2026-09-03 re-audit): the provider
ownership positive check and libhv/libuv negative checks pass. The real macOS
arm64 WebSocket listen-admission and message-exchange runners pass in both VM
and native modes, including handshake, echo, close, and shutdown behavior.
This confirms no regression from the Windows static-link ownership fixes, but
does not replace the unavailable Windows runtime lane.

 Historical Windows blocker evidence (active-scope B07-05 closed; Windows deferred, 2026-09-03): the repository
workflow `.github/workflows/ci.yml` explicitly excludes `windows-latest` from
the build matrices and keeps the Windows L5 runtime job commented out under a
hosted-Windows validation policy. This host has no Windows runtime executor;
the clean cross-build therefore proves compile/link only. No Windows runtime
completion claim is made until a project-authorized Windows CI or real machine
executes the shipped artifact.

## 11. Existing contracts that remain authoritative

- [VJ Network HTTP Library Boundary](vj-language-network-http-library-boundary-2026-07-30.md)
- [VJ Network Resource and Task Integration Contract](vj-language-network-resource-task-contract-2026-07-30.md)
- [VJ Release Network Backend Evidence](vj-release-network-backend-evidence-2026-07-20.md)
- [VJ Async/Await Contract](vj-language-async-await-contract-2026-07-31.md)

This document adds migration sequencing and evidence requirements. It does
not override the public network, task, resource, or release contracts above.
