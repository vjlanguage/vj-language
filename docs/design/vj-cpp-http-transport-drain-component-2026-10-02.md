# HTTP Transport Drain Component

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented and focused-test verified; product shutdown incomplete.

`HttpTransport::drain` stops the listener and admission, retains admitted request entries, and completes on the owner thread only when request entries and socket output buffering have retired. Native open/close filters track socket lifetimes separately from request lifetimes. A persistent HostLoop completion source runs after socket callbacks uncork; it checks the maintained `pendingOutputBytes` interface. Kernel acceptance is not peer acknowledgment.

Socket callbacks publish a flag and wake without allocating deferred storage. Completion exceptions are retained by HostLoop. Repeated drain is idempotent, listening during drain is rejected, and failure/abort `close` remains a separate operation. Abort notifications apply only to an active request, avoiding a spurious abort when a completed bodyless response's socket closes.

Debug and ASan/UBSan transport builds and executables exited 0. New tests cover idle drain, repeated drain, rejected re-listen, a slow reader receiving an 8 MiB body, and slow readers receiving 8 MiB headers for HEAD status 200, 204, and 304. Existing binary/chunked, bodyless, bind/body-limit, client-abort, and slow-response tests also run. Scoped review's exception and buffering blockers were addressed; its re-listen finding was fixed and tested.

[Source identities and checks](../plan/evidence/cpp-http-transport-drain-component-2026-10-02.json).

The component is not yet connected to `HttpService` serve Task settlement or process signals. Complete shutdown must also account for dispatch Tasks and accepted async operations, including client-aborted requests. No normal product exit or performance improvement is claimed. Five-strategy product acceptance and equivalent benchmarks remain pending for this revision. Rust and Cargo were not modified.
