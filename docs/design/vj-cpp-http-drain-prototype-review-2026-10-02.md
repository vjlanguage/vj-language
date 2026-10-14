# HTTP Drain Prototype: Rejected Pending Output Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: experimental prototype removed from production source.

The prototype closed the listener, retained admitted request entries, and notified completion after their map became empty. A Debug transport test passed an 8 MiB response with a delayed reader, in addition to the existing transport tests. This is a focused correctness observation, not benchmark or product lifecycle acceptance.

Review found that bodyless responses can be marked complete while response headers remain buffered in uWebSockets. Closing all sockets when the request map becomes empty can truncate those headers. Therefore request-map emptiness is not sufficient to establish transport drain completion. The implementation was withdrawn before product integration or benchmark publication.

An earlier callback scheduling defect was fixed inside the prototype: socket callbacks publish a flag and wake an already registered HostLoop source instead of allocating deferred callback storage. That fix does not resolve buffered bodyless output ownership.

The next transport design must own socket lifecycle and pending output independently of request dispatch lifecycle, including bodyless responses, keepalive reuse, client abort, and automatic uWebSockets close. Drain completion requires no admitted dispatch work and no pending output. Registering a process signal handler remains premature until that contract is correct.

[Experimental patch](../plan/evidence/cpp-http-drain-rejected-prototype-2026-10-02.patch). The patch is diagnostic history only and must not be applied as a production solution. Rust and Cargo were not modified. The current five-strategy lifecycle failure remains unresolved.

## Socket-buffer interface experiment

A follow-up attempted to retain socket identities with `App::filter` and query output buffering separately from admitted request entries. Compilation rejected `HttpResponse::getBufferedAmount`: in the current vendored uWebSockets revision it is protected in `AsyncSocket`. The follow-up was removed; no vendored files were modified and no new runtime behavior was validated.

A maintained dependency interface must expose either a read-only pending-output query or an authoritative drain-completion event before implementing this approach. Do not use access-control macros, object-layout casts, or request completion as a proxy for socket output retirement.
