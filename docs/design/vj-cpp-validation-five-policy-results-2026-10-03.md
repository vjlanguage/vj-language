# Semantic Validation Cost Record

This dated report documented a semantic validation cost observer and five-policy workload measurements. The cited acquisition directory is absent, so its numeric results, acceptance totals, and retained-control comparisons are unverified historical claims and are removed.

The semantic analyzer currently has an opt-in `[semantic-validation-cost]` record gated by `VJ_SEMANTIC_PROFILE_DETAIL` and the analyzer profiling setting. It reports pass-level listener, setup, validation-rule, type-checking, diagnostic, definite-initialization, and cleanup durations, plus input counts and completion flags. These are instrumented wall scopes, not process CPU attribution.

Owner: [semantic validation pass](../../src/semantic/semantic_analyzer.cpp), with the profiling setting initialized in [module.cpp](../../src/module/module.cpp). This page does not claim a performance gain or coverage of the full compiler.

Ordinary `vj run entry.vj` can select an adjacent checked artifact when its manifest validates; `VJ_RUN_USE_ADJACENT_ARTIFACT=0` forces source execution. The current owner is [main.cpp](../../src/main.cpp). Therefore the former statement that ordinary artifact selection was absent is stale. Current product selection is `component-runtime` in [build/runtime.zig](../../build/runtime.zig).
