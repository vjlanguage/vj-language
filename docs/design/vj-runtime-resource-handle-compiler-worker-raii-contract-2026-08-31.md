# VJ Runtime compiler-worker RAII cleanup contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract records the compiler-worker slice of P3-02 deterministic
cleanup. Compiler worker pools are host compiler owners; the VJ VM has no
public ABI that transfers a compiler pool into VM code, so the native C++
ownership lane is the applicable evidence boundary.

`CompilerWorkerPoolGuard` is the maintained move-only RAII owner for a pool
created by `vj_compiler_worker_pool_create`. Its destructor calls
`vj_compiler_worker_pool_destroy`, which joins workers, destroys queued input,
and releases unpolled result artifacts and their payloads. Moving transfers
the sole pool ownership and leaves the source empty. `CompilerArtifactGuard`
provides the corresponding single-owner result cleanup when a result is
polled.

The pool's explicit destroy path remains the single cleanup owner. This slice
adds no global worker registry, shutdown hook, compatibility alias, or
fallback cleanup path.

## Required evidence

`tests/compiler/test_compiler_worker.cpp` now exercises a pool through
`CompilerWorkerPoolGuard`, moves the guard, drains an active and queued job,
and exits scope without polling the result. The native test observes exact
destruction of both owned inputs and the unpolled payload. The existing
cancellation test remains the negative path for queued-generation cleanup.

The focused native compiler-worker suite passed `3/3`. VM evidence is not
applicable to this host-only compiler pool because no VJ source or VM ABI owns
`VjCompilerWorkerPool`; the source-backed VM resource lanes remain covered by
their own contracts.

The remaining P3-02 cleanup work covers watchers, debug-server resources,
invalid-use diagnostics, and cross-boundary transfer.
