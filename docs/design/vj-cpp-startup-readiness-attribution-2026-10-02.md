# C++ startup readiness attribution (2026-10-02)

This report described instrumented startup rounds, dyld samples, and a proposed
LLVM loading experiment for one frozen product revision. Its cited evidence
directory and retained performance workspace are absent from this checkout.
The timing tables, profiler classifications, source/build identities, and
conclusions about loader cost are not reproducible here and are removed.

The current ordinary source compiler enters through `src/main.cpp` and
`engine/cpp/src/cpp_product_compile.cpp`; checked lowering and publication are
owned by `CheckedSourceProgram`. The compiler still exposes startup trace hooks,
but their presence does not establish current phase costs.

This historical record does not establish the cause of startup latency or
justify a compiler/backend ownership change. Revisit those decisions with a
fresh ordinary-command trace and retained workload/build identities.
