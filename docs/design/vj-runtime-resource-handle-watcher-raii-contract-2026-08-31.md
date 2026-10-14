# VJ Runtime watcher and hot-reload RAII cleanup contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract records the file-watcher and hot-reload slice of P3-02
deterministic cleanup. A `VjFileWatcher` owns platform watch descriptors,
path/filter storage, pending changes, synchronization state, and its worker
thread. A `VjHotReload` owns the watcher, compilation arena, pending and
reported paths, and callback state associated with one VM.

`FileWatcherGuard` and `HotReloadGuard` are the maintained move-only RAII
owners. Their destructors call the existing C ABI destroy functions; those
destroy paths stop and join the watcher before releasing platform handles and
dependent storage. Moving transfers the sole owner and leaves the source
empty. The hot-reload owner destroys its watcher before its callback context
and compilation arena, so the watcher cannot call back into released state.

The explicit C destroy functions remain the single cleanup implementation.
This slice adds no global watcher registry, shutdown hook, compatibility
alias, or fallback cleanup path.

## Required evidence

`tests/runtime/test_hot_reload.cpp` exercises both guards with real platform
watcher and VM creation, move transfer, and scope exit. The full focused
hot-reload suite passed `19/19`, including existing positive file-change and
compile-failure paths plus null-safety negatives.

The standalone test target now links the runtime support it actually uses:
process shutdown, yyjson, memory-profile ABI/implementation and diagnostic
profile events, and optional-backend integrity. This closes the target's
missing-linkage root cause instead of weakening the test or bypassing the
runtime path.

The remaining P3-02 cleanup work covers debug-server resources, invalid-use
diagnostics, cross-boundary transfer, and the aggregate evidence gate.
