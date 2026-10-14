# VJ owner-local HTTP frame borrow contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Boundary

The fixed native HTTP entry receives one owner-local
`VjHttpRequestFrame*` and one `VjHttpResponseSink*`. Both pointers are
borrowed views: the owner loop retains the frame and sink, and the handler may
use them only during the synchronous entry call. The entry does not transfer,
copy, or retain either object.

The request method, URI, query, body, and header slices are also borrowed from
the owner-local transport record. The response sink borrows header and body
bytes only until its commit callback returns. The sink is terminal and never
retains those bytes for a later callback.

## Materialization rule

The frame/sink route entry is selected before constructing the public managed
`Request` aggregate. A route that needs managed middleware or an unsupported
handler follows the checked aggregate path explicitly; that path is not
counted as frame-entry evidence. A frame handler cannot retain the frame or
sink in a global, heap object, detached task, or post-request callback.

## Escape rule

Every `*any` parameter on a frame/sink handler is an owner-local borrowed root.
The IR builder propagates that root through loads, pointer arithmetic, casts,
and local allocas. It rejects a root or derived pointer stored in global or
aggregate storage, captured by a closure, returned from the handler, or passed
to an unknown, interface, detached-task, or post-request callback call. The
only calls that may consume the root are the path-verified `std/net` frame
accessors and the terminal response operation; their `IRCallEffect` is owned
by the standard-library contract table. This makes an invalid lifetime a
compile-time error on both VM source compilation and native emission.

## Await rule

The raw frame/sink ABI is synchronous and has no suspended-owner state. A
function with a raw borrowed frame or sink parameter therefore cannot be an
`async` activation: the IR builder rejects it at the await-suspension boundary.
Code that needs data after `await` must first read and promote that data into an
owned managed value; retaining the raw frame, sink, or transport slice is not
an implicit lifetime extension.

The same ownership rule currently prevents an async handler from entering the
Express `RouteHandler` surface. `RouteHandler` is
`func(Request, Response) -> void`; an `async func(Request, Response)` returns a
Promise-bearing callable and is rejected at registration rather than being
silently treated as synchronous. This is intentional until the owner-local
continuation state also retains the managed request/response values, request
scope, and transport writer through settlement on both listener lanes. A type
alias, `waitSettled`, or a synchronous wrapper would either discard the
continuation or extend a released request owner and is not a valid fix.

## Fallback and deoptimization rule

The immutable route plan has two entry modes: `managed_aggregate` and
`borrowed_frame`. A handler that is unsupported, unstable, or not covered by
the plan is never forced through the borrowed ABI. The owner reconstructs the
managed `Request` and `Response` lazily through the canonical dispatcher from
the same owner-local pending request record.

If a selected compiler-emitted sidecar fails its validated frame call before a
response is committed, the owner performs one deoptimization: it promotes the
same frame context into the managed aggregates and invokes the retained
ordinary handler identity exactly once. It does not reread the transport or
retry the borrowed entry. A pure frame-only handler has no ordinary aggregate
identity; its failure goes through the managed error response path and is
terminal. The response sink remains exactly-once in every branch.

The fallback boundary is observable in route-plan debug output as
`fallback=unplanned_route` for an unsupported/unplanned request and
`deopt=managed_reconstruct` for a sidecar reconstruction. This is a semantic
fallback boundary, not an alternate handler implementation.

## Owner obligations

The owner must keep all borrowed slices alive through the synchronous handler
return and must perform exactly one terminal response operation. If the route
does not commit, the owner cancels the sink before recycling the request frame.
The frame release callback is the sole transport-record release boundary.

The machine-readable classification is
`vj::runtime::ownership::HttpFrameOwnership`, and the ABI header binds this
classification with compile-time assertions.

## Evidence boundary

`tests/express/nativeFrameRouteServer.vj` is the positive source fixture for a
real native listener using the frame/sink entry. The request-scope escape
fixture remains a negative boundary for values that must be promoted before
surviving the request owner; it does not grant a borrowed frame escape. The
raw frame lane is native-only because the ABI is a C++/native callback boundary;
ordinary VM handlers remain on the checked managed path until a later task
defines their transfer and parity contract.
