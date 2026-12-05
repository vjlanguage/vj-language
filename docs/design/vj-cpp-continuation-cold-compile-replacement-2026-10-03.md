# C++ Continuation Cold Compilation Replacement

Status: dated 2026-10-03 decision and reported result. The linked raw acquisitions are absent from this checkout, so its qualification cannot be independently verified here. Current routing is described by [the architecture map](vj-current-architecture-2026-11-09.md); current baseline preparation and admission owners are `component_execution_tiers.hpp` and `native_continuation.hpp`. The predecessor compiler class is absent from current source.

## Measured owner and root mechanism

The cited combined compilation timeline (unavailable: `../plan/evidence/cpp-continuation-compile-timeline-2026-10-03/README.md`) is absent from this checkout. The historical report records ten synchronous runtime-thread continuation compilations per ordinary process: 27.222–29.939 ms total wall and 5.521–6.135 ms maximum individual call. These figures cannot be independently checked here and do not quantify replacement benefit.

The predecessor source owner was `NativeContinuationCompiler::compile`, as recorded in the dated investigation. That class is absent from current source. Its compiler pipeline and AOT distinction are historical claims; no current implementation claim is based on them.

[V8 Sparkplug](https://v8.dev/blog/sparkplug) is a reference for direct baseline emission from an already analyzed execution representation. VJ's existing direct emitter already handles the same checked continuation instructions and storage contract; the selected change unifies the production owner instead of creating a benchmark selector.

## Decision and invariants

The recorded decision was to replace the single-function LLVM continuation emission method with the direct object-catalog emitter for one checked function. The implementation and parity statements are retained only as dated report claims because their source/acquisition snapshot is unavailable here.

The ownership, target support, rollback, and qualification details below are the recorded design contract and acquisition scope, not current source guarantees. See the historical results page for the evidence limitation.

## Historical acceptance record

The linked results page retains the recorded test and workload tables. Its raw acquisitions are absent from this checkout, so those reports are not current acceptance evidence or instructions for new work.
