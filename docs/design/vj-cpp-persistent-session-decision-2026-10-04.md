# Persistent C++ Product Session Boundary

<!-- VJ-DOC-SCOPE: partial; reviewed 2026-12-05 -->
> **Applicability:** Current C++ product-session owner and the boundary between
> admitted-program execution and incremental source sessions.

`VjCppProductSession` owns one admitted checked program, its runtime state, and
host services. It can execute the initial entry once and submit later
already-admitted zero-argument entries while retaining globals and services.
Incremental source admission is not part of this API. The public REPL and debug
routing remain separate product boundaries.

The source-session components (`CheckedSourceProgram`, `SessionTypeCatalogue`,
`SessionAggregateLayouts`, and the accepted declaration index) provide pieces
for future admission. Their presence does not establish atomic frontend/runtime
publication or public source-submission support.

Owners and focused fixtures:

- [Product session API](../../engine/cpp/include/vj/cpp_product_runner.h)
- [Product session implementation](../../engine/cpp/src/cpp_product_runner.cpp)
- [Component product session](../../engine/cpp/include/vj/component_product_session.hpp)
- [Product session fixture](../../tests/doctest/engine/component_product_session_test.cpp)
- [Source-program owner](../../engine/cpp/include/vj/checked_source_program.hpp)
- [Session type catalogue](../../engine/cpp/include/vj/session_type_catalogue.hpp)
- [Session aggregate layouts](../../engine/cpp/include/vj/session_aggregate_layouts.hpp)
