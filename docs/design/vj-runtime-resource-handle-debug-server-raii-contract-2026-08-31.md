# VJ Runtime debug-server RAII cleanup contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract records the debug-server slice of P3-02 deterministic cleanup.
A debug server owns its diagnostics session, listener registration, optional
VM execution thread, breakpoint storage, and TCP descriptors when operating
in TCP mode. A diagnostics session may also own hot-reload state, whose
callback relationship must be released before the session is closed.

`DebugServerGuard` is the maintained move-only RAII owner for a server created
by `vj_debug_server_create`. Its destructor calls the existing C ABI destroy
function. That destroy path cancels runtime control, joins the VM execution
thread, closes the diagnostics session, unregisters the listener, releases
breakpoint storage, and closes owned TCP descriptors. Moving transfers the
sole server ownership and leaves the source empty.

The explicit C destroy function remains the single cleanup implementation.
This slice adds no global debug-server registry, compatibility alias, or
fallback cleanup path.

## Required evidence

`tests/debug/test_diagnostics_abi.cpp` now creates a real debug backend server
over temporary FILE streams, moves it through `DebugServerGuard`, and relies
on scope exit for cancellation, session close, listener unregister, and
storage cleanup. The existing diagnostics ABI suite retains unsupported and
invalid-request negative paths. The focused `test-diagnostics-abi` target
passed with the installed `libvj_debug_backend.dylib` loaded.

The build root cause was also fixed: `runtime_layout.cpp` now honors an
explicit `VJ_ARTIFACT_ROOT`, while the diagnostics ABI test depends on the
formal install step so the backend is available beside the configured root.

The remaining P3-02 work covers invalid-use diagnostics, cross-boundary
ownership transfer, and the aggregate double-close/use-after-close/leak,
cancellation, shutdown, and forced-worker-termination evidence gate.
