# VJ Runtime process-channel `Option` boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the P3-01 process-channel slice

## Policy

`std.process.receiveFrame(process, timeoutMs, maxBytes)` returns the canonical
`Option<string>` type. `Option::Some(payload)` means one complete bounded frame
was received. `Option::None` means that this call did not produce a frame:
timeout, EOF, invalid framing, invalid arguments, an unsupported platform, or a
closed/wrong-kind process handle.

The public module performs the conversion at the existing process-channel
boundary. The private VM/native builtin remains an internal raw-value transport
and is not exposed as a second public API. No null alias or compatibility
wrapper is added.

This slice intentionally does not claim to classify timeout, EOF, framing, and
invalid-handle failures separately. A later process `Result` slice must add
that distinction at the owning process implementation rather than infer it
from `Option::None`.

## Ownership

`receiveFrame` does not transfer or close the process handle. The caller still
owns the process and must use the existing explicit `process.close` lifecycle.
Returning `Option::None` never reopens, replaces, or releases a process.

## Evidence

`tests/misc/testProcessChannel.vj` covers a successful `Some` frame and a
zero-timeout `None` result from an idle channel. `tests/misc/testProcessNegative.vj`
covers an invalid-handle `None` result. Both fixtures are run through the VM
and native pipeline.

This closes only the process-channel `Option` conversion slice. Filesystem,
network, database, package boundaries, process error classification, and the
aggregate P3-01 evidence gate remain open.
