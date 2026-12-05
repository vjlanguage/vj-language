# VJ Execution Root Cause and Backend Decision

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

Historical Rust backend and VJBlog workload investigation through 2026-09-29.
The proposal and measurements below are not current product acceptance.

The detailed experiment sequence remains in the
[benchmark-stage record](../plan/vj-execution-solution-benchmark-stages-2026-09-28.md).
The raw September route, concurrency, and profile acquisitions cited by this
decision are absent from this checkout, so its numeric results and causal
attributions cannot be independently rechecked here. Treat them as dated
historical reports, not as current performance facts.

Current ownership and qualification:

- The ordinary product path is the C++ component runtime described in the
  [current architecture map](vj-current-architecture-2026-11-09.md).
- The Rust engine remains a separate backend. Its native typed-frame
  performance gate is tracked in the
  [typed-frame refactor record](vj-rust-native-typed-frame-refactor-2026-11-28.md).
- Source ownership does not establish cross-backend parity, whole-app
  acceptance, or comparative performance.
