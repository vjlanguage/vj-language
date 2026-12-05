# C++ frontend and runtime cost diagnostics

This dated report described startup tracing and running-only CPU profiles for
one 2026-10-02 product/workload. The referenced raw archive and local profile
directory are absent from this checkout, so its timing tables, sample counts,
classifier results, source identities, and reproduction commands are not
independently verifiable here. They are removed rather than treated as current
performance evidence.

The current source compilation route is owned by `src/main.cpp` and
`engine/cpp/src/cpp_product_compile.cpp`. The latter admits a checked graph,
plans construction units, lowers them to `CheckedSourceProgram`, and publishes
the linked program. These source locations establish ownership only; they do
not identify a dominant startup or runtime cost.

No current performance conclusion or optimization priority follows from this
record. Use fresh retained traces and workload-qualified measurements before
making either claim.
