# VJ Runtime HTTP async-route blocker — 2026-08-31

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Observed contract

The existing `getRoute` API still requires
`RouteHandler = func(Request, Response) -> void`; compiling an async callable
through that sync API returns the concrete semantic diagnostic
`expected RouteHandler`. The new `getAsyncRoute` registration surface accepts
`AsyncRouteHandler = func(Request, Response) -> any` and stores it in a
dedicated route table. The negative fixture
`tests/express/asyncRouteHandlerContractInvalid.vj` continues to reproduce the
sync-API rejection in both native `build` and VM `run`.

## Owning root cause

Async lowering already returns a Promise and parks/resumes its VM activation,
but the HTTP owners are synchronous:

* the canonical dispatcher ends its request scope when the callback returns;
* the legacy poll lane must retain the transport writer after dispatch;
* the integrated native lane currently uses stack-local response-owner and
  borrowed backend callback state;
* Promise settlement must resume on the original VM owner and route rejection
  through the existing error middleware without a second response commit.

Admitting the callable by changing the type, synchronously waiting for it, or
wrapping it in a second handler would be a compatibility shim and would not
establish these ownership guarantees. P3-03 therefore remains open until the
owner/continuation implementation and real VJBlog VM/native listener evidence
exist. The required implementation boundary is the P5 async-continuation
contract, but task selection must not skip the open P3-03 gate.

## Resolved prerequisite: async route registration and owning value dispatch

Registration now records `asyncIndex` separately from `directIndex`, including
mounted-router offset preservation. The native synchronous route plan rejects
records with an async index, so a Promise-returning handler cannot be claimed
by the frame/sink ABI before its owner continuation exists.

The framework now has `std.dispatch.call2Value`, backed by the native
`_call_fn2_value` contract and the VM/native `RET_ANY` ABI. Native dispatch
reboxes the callable's typed ABI result at the `any` boundary, so an `int`,
string, or aggregate result is observable by the owner instead of being
returned as an unboxed native word. This primitive is only the call-result
transport needed by the future continuation; it does not admit async routes,
extend request lifetime, or close the P3-03 evidence gate.

Evidence: `tests/express/dispatchCall2Value.vj` passes through both VM `run`
and native `build` plus execution on a fresh ReleaseFast artifact; the C++20
runtime suite passes `8000/8000`.

## Verification

Run:

```sh
scripts/checks/runtime/check_vj_runtime_http_async_route_contract.sh
```

Expected result:

```text
VJ HTTP async route handler contract: VM/native negatives PASS
```
