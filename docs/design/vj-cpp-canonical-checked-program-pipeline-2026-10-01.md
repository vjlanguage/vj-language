# C++ Checked-Program Pipeline

<!-- VJ-DOC-SCOPE: reviewed; historical proposals and acceptance chronology removed 2026-12-05 -->
> Current source map for the ordinary C++ `run` path. Dated phase timings and
> product measurements are omitted where their linked acquisition files are
> absent from this checkout.

`vj run` first completes frontend/package admission. It then publishes a
`CheckedSourceProgram`, freezes a `CheckedComponentProgram`, and executes that
program through `ComponentProductSession` and `ComponentJobRuntime`. Checked
artifacts enter the same product session through the artifact runner.

The semantic/package owner supplies admitted types, declarations, and source
identity to product lowering. The runtime consumes that checked representation;
it does not reconstruct semantic facts from generic IR. The frontend, checked
program, and product-session APIs below are the implementation authority for
this boundary.

Owners and focused fixtures:

- [C++ command dispatch](../../src/main.cpp)
- [Product compilation](../../engine/cpp/src/cpp_product_compile.cpp)
- [Checked source program](../../engine/cpp/include/vj/checked_source_program.hpp)
- [Checked component program](../../engine/cpp/include/vj/checked_component_program.hpp)
- [Product runner](../../engine/cpp/src/cpp_product_runner.cpp)
- [Product session](../../engine/cpp/include/vj/component_product_session.hpp)
- [Product runtime](../../engine/cpp/include/vj/component_job_runtime.hpp)
- [Checked-program tests](../../tests/doctest/engine/checked_component_program_test.cpp)
- [Product-session tests](../../tests/doctest/engine/component_product_session_test.cpp)
- [Current architecture map](vj-current-architecture-2026-11-09.md)

This source map does not certify every Host contract, complete application
behavior, or comparative performance. For an implementation behavior, use the
owning source and its focused fixture; do not treat the removed proposal and
checkpoint history as a current requirement.
