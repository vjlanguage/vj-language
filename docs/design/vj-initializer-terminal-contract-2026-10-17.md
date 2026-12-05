# Initializer terminal contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-06 -->
> **Applicability:** Current product lifecycle behavior and regression map. Historical qualification claims remain scoped to their dated acquisitions.

A product session runs its admitted initializer roots before the entry. Each initializer completes only when its own submitted root reaches a successful terminal state. A failed root faults the session, preserves its diagnostic, and prevents later initializers or entry execution. Earlier side effects are not rolled back. Allocation failure during initialization also faults the session before propagating the exception, so retries cannot re-run initialization.

`ComponentProductSession::ensure_initializers` owns root submission, terminal observation and diagnostic attribution. `drive` transitions the session to `Faulted`; session admission rejects later submissions in that state. The contract applies to source, checked artifact and AOT inputs after they reach this shared product owner.

Maintained regressions in `tests/doctest/engine/component_product_session_test.cpp` cover root failure before entry, rejected retries, diagnostic-allocation failure, normal initialization ordering and retained results. `test-component-product` and its isolated module runner are registered in `build/runtime.zig`. The archived CLI and service counts in the original 2026-10 qualification are historical and do not establish current broad product acceptance.
