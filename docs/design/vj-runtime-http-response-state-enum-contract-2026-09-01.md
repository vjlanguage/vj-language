# VJ Runtime HTTP response state enum contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This document records the HTTP lifecycle slice of the first `P3-05` checkbox in
`docs/plan/vj-runtime-node-competitive-batch-tasks-2026-08-26.md`. It does not
close task, compiler, startup-restore, or workflow state domains, and it does
not close exhaustive handling or persisted-state compatibility.

## Public contract

`std.net.responseState(serverId, connId)` returns the closed
`HttpResponseState` enum:

| Variant | Discriminant | Meaning |
| --- | ---: | --- |
| `Ready` | 0 | The response owner has admitted a response and has not started the commit. |
| `Committing` | 1 | Exactly one response commit is in progress. |
| `Committed` | 2 | The transport or owner sink accepted the response. |
| `Cancelled` | 3 | The owner-local response sink was cancelled before commit. |
| `Failed` | 4 | Validation, transport, or sink commit failed after admission. |
| `Invalid` | 5 | No response state exists for the server/connection identity. |

The declaration order is the public discriminant ABI. New variants must be
appended; existing variants must not be reordered or removed. An unknown native
discriminant is normalized to `Invalid` by the VJ facade.

## Ownership and transitions

The VM response owner and the native HTTP worker response owner both store the
same `VjHttpResponseState` vocabulary. A response admission enters `Ready` and
then `Committing`; successful transport or sink completion enters `Committed`.
Content-length validation failures, transport failures, and sink rejection
enter terminal `Failed`. The owner-local `VjHttpResponseSink` retains its
existing terminal `Cancelled` path.

`responseSent` is a compatibility projection of exactly one state:
`Committed`. `responseReset` releases the connection's response record and
payload, so a subsequent `responseState` query returns `Invalid` until a new
response is admitted. A connection identifier reused for a newly polled HTTP
request follows the same reset boundary.

The native implementation keeps the response record in the active HTTP worker
state; the VM implementation keeps it under the request-state mutex. Neither
path uses a second string or boolean lifecycle authority.

## ABI surface

The private `_net_response_state(serverId, connId)` builtin returns the signed
64-bit discriminant. Its semantic contract, VM network binding, native C ABI,
and LLVM declaration all use two integer parameters and one integer result.
The public `std.net` module is the only VJ source owner of the enum mapping.

## Evidence

- `tests/misc/testNetHttpResponseState.vj` observes unknown, failed, reset,
  committed, duplicate-commit, and all six discriminants.
- `tests/bugs/testNetHttpResponseStateStringAssignmentInvalid.vj` proves the
  enum cannot be assigned to `string`.
- `scripts/checks/runtime/check_vj_net_http_response_state_vm_native.sh` passes
  the positive fixture in VM and separately built native lanes, and rejects the
  typed-string negative in both compiler lanes.
- The W15 midend contract test verifies the imported enum declaration,
  discriminant order, and `net::responseState` return type.
- The C++20 runtime test verifies the shared native enum ABI values and the
  existing response-sink committed/cancelled/failed transitions.
