# AOT compilation phase attribution

This report describes an October 2026 instrumented LLVM object-compilation
cohort. Its phase names and measurements belong to that producer and workload;
the current `AotPreparationProfile` emits schema 5 with different phase owners.
The linked raw acquisition is not identified here, so its medians and phase shares
are not current CPU evidence.

Current diagnostic fields are defined by
`engine/cpp/src/aot_preparation_profile.hpp`; the registered profile test checks
its schema, phases, clocks and owner-thread restriction. No present codegen cost
or AOT performance conclusion follows from this historical table.
