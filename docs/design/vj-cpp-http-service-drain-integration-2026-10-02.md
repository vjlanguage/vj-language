# HTTP Service Drain Integration

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented under acceptance; direct service lifecycle tests pending.

`HttpService::drain` retains native loop work and requests transport drain. The completion callback records output retirement and pumps the scheduler/dispatch owner. Service completion requires both transport completion and zero retained requests, including client-aborted handlers. It settles the serve Task, releases drain work, and immediately runs the resumed source while the native loop can still accept asynchronous cleanup I/O.

Abort close, failure, and destruction release retained drain work. The transport completion callback catches exceptions and invokes service failure handling; otherwise an allocation failure could leave an unarmed keepalive preventing HostLoop from returning to report its retained exception. Scoped review identified this issue and the implementation was corrected.

CMake compiled the service owner through the product runner. Existing request-value and transport test executables passed after the initial integration. They validate supporting components, not the new service API or complete source continuation. The exception-path correction was rebuilt successfully. Direct normal/failing service drain, client-aborted asynchronous work, resumed database close, repeated drain, and standalone process signals remain required acceptance.

No product signal handler, performance improvement, five-strategy lifecycle acceptance, or mainstream-language completion is claimed. Rust and Cargo were not modified.

## Direct service acceptance update

The real-listener fixture now invokes service drain twice from its owner timer after the client consumed the response. Both asynchronous Response and synchronous Task<Response> handler forms pass: the native loop finishes, serve Task reports success/null, and scheduler resumed completion succeeds. Debug and ASan/UBSan builds and executables exited 0. Scoped review approved the exception correction and test scope.

This validates idle service drain, not in-flight service drain, aborted nested-task shutdown, cleanup submitting new native I/O, or standalone signal handling. [Source identities and results](../plan/evidence/cpp-http-service-idle-drain-2026-10-02.json).

## Evidence correction and named acceptance

The preceding direct-idle acceptance claim relied on no-argument execution, which actually selects dispatch only. That evidence did not prove service drain and has been marked superseded. Current acceptance runs named CTest cases with explicit arguments; both Debug and ASan/UBSan passed all seven request/dispatch/service cases. Explicit async selection now permits the asynchronous Response handler as well as the existing wrapper handler.

The slow-drain case sends an 8 MiB response, delays client reads for 50 ms, and starts owner-thread service drain on a 10 ms timer. The entire response is verified. This covers in-flight output, not a pending asynchronous handler. The timer remains scheduling-based; an explicit admission barrier would strengthen the test. Bind failure and destruction before completion are also included. Standalone signals and cleanup submitting new I/O remain unverified.

[Named scenario identities and limits](../plan/evidence/cpp-http-service-named-acceptance-2026-10-02.json).
