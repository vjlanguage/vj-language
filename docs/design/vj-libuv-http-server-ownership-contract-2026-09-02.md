# VJ libuv HTTP Server Ownership Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: B04 connection/request assembly baseline, 2026-09-02.

## Ownership

Each VM or native host owns one HTTP server realm registered with the shared
libuv owner realm. An HTTP server record owns one opaque transport listener,
accepted opaque connection handles, B03 request/body state machines, and a
bounded completed-request queue. No libuv or HTTP parser callback invokes VJ
code, and no transport/vendor object crosses the module boundary.

The shared task loop remains the only event-loop owner. HTTP
`process_ready` consumes readiness already delivered by that loop and never
runs or nests the loop itself. Non-owner threads cannot inspect or mutate an
HTTP server because every operation resolves through the current owner realm.

## Bounds and failure

One server admits at most 128 accepted connections and queues at most 64
completed requests. Request lines, headers, bodies, chunk framing, and trailers
retain the B03 limits. A malformed head/body, read failure, EOF before complete,
connection overflow, or pending-queue overflow closes that connection through
the central transport close path and never exposes a partial request.

Explicit server close closes every accepted connection and the listener before
removing the server record. VM/native realm shutdown drops HTTP protocol state;
the registered transport realm remains the sole owner responsible for draining
its libuv handles and callbacks.

## Reply ownership

Only a connection in WaitingReply may admit exactly one final reply. Final
status is restricted to 200–599; informational responses require a future
separate API and cannot consume the final-reply slot. Caller-supplied
Content-Length/Transfer-Encoding, header injection, non-empty 204/304 payloads,
unknown/aborted connections, duplicates, and a wire image above the B02 TCP
write high water fail before transport submission.

The B03 response serializer creates the head and the B02 write ledger copies
the complete bounded wire image. The connection remains ReplyPending until the
write reaches Completed, Failed, or Aborted. Completed keep-alive requests
reset the same B03 parser instances and consume preserved pipelined bytes;
non-persistent, failed, or aborted connections enter the central close path.
HEAD responses emit Content-Length metadata but no body bytes.

## Current B04 boundary

The current slices assemble owner-local requests and write exactly-once bounded
responses over real libuv TCP streams. They do not yet claim
`net.listen/poll/reply/stop` facade cutover, callback dispatch, or complete stop
race parity. Those remain ordered B04 tasks.
