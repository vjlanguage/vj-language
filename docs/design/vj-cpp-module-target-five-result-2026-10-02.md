# C++ module declaration workload record

This is a historical five-strategy workload record from 2026-10-02. The
referenced paired results and raw evidence are absent from this checkout; the
ratios and before/after change do not establish current performance.

Current declaration and import ownership is implemented by the semantic
checker and package compilation owners in `src/semantic/type_checker.cpp` and
`src/module/package_compilation.cpp`. The maintained product-session regression
module is registered in [`runtime.zig`](../../build/runtime.zig).
