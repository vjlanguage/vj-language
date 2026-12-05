# Product prelude ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-06 -->
> **Applicability:** Current source map for product builtin publication. Historical acquisition counts do not establish current application acceptance.

The compiler host contract in `include/vj/compiler_host_contract.hpp` owns builtin identity, signature and publication role (`CompilerPrivate`, `SourceIntrinsic`, or `CorePrelude`). Semantic registration publishes only `CorePrelude` as implicit global functions; `SourceIntrinsic` declarations are available through checked module imports, and compiler-private helpers do not become source names. The current public core prelude contains the typed `assert(bool, string) -> void` capability. Primitive and generic type names are handled separately by semantic registration.

`src/semantic/semantic_analyzer.cpp` owns core and source intrinsic declaration publication. `src/module/module.cpp` resolves imported source intrinsics. Runtime dispatch validates against the same host descriptors rather than a separate name-based ABI.

`tests/doctest/engine/component_prelude_test.cpp` checks the core function count and descriptor/signature agreement, absence of 39 retired VM-only names, absence of compiler-private helpers, and retained primitive/generic types. The target `test-component-prelude` and isolated module runner are registered in `build/runtime.zig`. These checks establish registration boundaries; they do not establish full language, application or performance acceptance. The historical CLI and service totals in the original acquisition remain dated results.
