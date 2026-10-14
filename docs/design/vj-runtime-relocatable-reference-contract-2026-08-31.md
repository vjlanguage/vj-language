# VJ relocatable startup-state reference contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Relocatable graph boundary implemented and fail-closed — 2026-09-13

Startup-image state is a wire value graph, not a copy of VM memory. The v4
state codec serializes null, bool, inline integer, double, string, JSON,
bounded arrays/objects, typed objects, and module-owned callable identities
with names and lengths. It never serializes `VjValue` pointer bits or a
process-local address.

The following values are prohibited from a relocatable image: raw VM/GC
pointers, boxed values whose representation contains a heap address, open
upvalues, lazy objects, file descriptors, sockets, mutexes, thread IDs,
event-loop state, worker/request state, credentials, and other live native
resources. Closed callable captures are allowed only when their function
identity can be rebound and every capture is itself relocatable. Prohibited
values must be recreated by the current process owner after restore; they
cannot be silently skipped or converted into a compatibility wrapper.

State capture is explicit. The selected-global API requires a caller-owned
allowlist/selector, and restore can update only names already published by the
canonical module loader. It cannot define an arbitrary global while restoring
an image. Unsupported selected values fail preparation before an image is
published.

The focused
`scripts/checks/stages/check_vj_startup_state_relocation_boundary.py` gate
proves primitive, array, nested graph, typed-object, and closed-callable state
through VM restore and rejects boxed values during preparation. The startup
live-resource gate separately proves active native resources fail before image
publication. The startup-image restore-order gate proves corrupt images fail
before state restore; native executable parity remains a separate artifact lane
because native code does not consume serialized startup state.
