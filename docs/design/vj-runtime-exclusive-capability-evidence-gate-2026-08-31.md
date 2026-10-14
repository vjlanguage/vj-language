# VJ exclusive-capability evidence gate

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted and executable — 2026-08-31

This is the P0-03 aggregate evidence contract. It closes only when every
exclusive capability has a positive product-path check and a failure or
recovery check. The aggregate runner is
`scripts/checks/runtime/check_vj_exclusive_capability_evidence.py`; it invokes
each owning contract checker and the real VJBlog native-artifact startup gate.

| Exclusive capability | Positive product-path evidence | Failure/recovery evidence | VM/native evidence |
|---|---|---|---|
| Startup image | `check_vj_startup_image_restore_order.py` runs the `vj` product executable through prepared-image restore | Corrupt image and missing preparation policy fail before restore; native lane is kept separate | Prepared VM restore plus native AOT separation |
| Native artifact and `vjapp` boundary | `check_vjblog_native_artifact_startup.sh` reaches VJBlog `/health` and shuts down cleanly without compiler phases | Corrupt bytecode and unsupported `vjapp` commands fail closed | Relocated bytecode and source-free native startup |
| GC, allocation, and external resources | `check_native_request_scope_global_escape.sh` exercises the real native HTTP request path | Non-escaping cleanup, escaped promotion, invalid resource and GC fail-soft paths | GC/request/resource fixtures run in VM and native lanes |
| Task and actor supervision | Task owner-pump and CAF mailbox APIs run through the real VJ runtime/native entry paths | Cancellation, timeout, close, send-after-close, and explicit recovery paths are asserted | Task parity and CAF mailbox gates cover VM and native |
| Durable Workflow state | Native compensation snapshot gate executes a compiled Workflow artifact and host | Artifact mismatch, corrupt identity, duplicate/live claim, cancellation, and recovery paths fail or retry explicitly | Workflow state suite plus native compensation snapshot |
| C ABI, C++ embedding, and foreign host | C++ public API host links the exported runtime/VM/Workflow bridges | Null handles, invalid bytecode, unloaded VM execution, and native-host failures fail closed | Unmangled bridge scan, C++20 host suite, and native-tier runtime host |

The table names product entry paths rather than treating source-only unit
fixtures as release evidence. The specialized gates retain the focused
fixtures because each failure/recovery assertion belongs to its owning layer;
the aggregate gate prevents one capability from silently disappearing from
the P0-03 closure set.

Observed boundary: the current evidence is macOS arm64 Debug. It proves the
listed behavior on this target only; it does not claim clean-machine package
closure, cross-target ABI portability, VJBlog prepared-image startup, or
Node-class parity.
