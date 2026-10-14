# VJ Runtime async handle RAII cleanup contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract records the async/task RAII slice of P3-02 deterministic
cleanup. Shared futures and move-only promises/executors retain their existing
ownership rules; this slice does not add a global task release API.

`FutureGuard` owns one retained future reference and releases it at scope exit;
copying retains and moving transfers that reference. `PromiseGuard` and
`ExecutorGuard` are move-only owners whose destructors call
`vj_promise_destroy` and `vj_executor_destroy`. Moving empties the source, and
`reset` releases the previous owner before accepting a replacement.

The native task registry remains a separate owner: task acquisition registers
runtime shutdown, and its cleanup path drains task records and cancellation
state. A FutureGuard does not close a task or executor it does not own.

## Required evidence

The source-backed async runtime test covers FutureGuard result/wait behavior
and now exercises PromiseGuard and ExecutorGuard move transfer plus scope
cleanup. The full focused async suite passed `62/62`, including cancellation,
executor shutdown, queued-task release, and worker completion cases.

The remaining P3-02 cleanup work covers workers, watchers, and debug-server
resources separately.
