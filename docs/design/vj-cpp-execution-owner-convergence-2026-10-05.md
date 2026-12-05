# C++ source and artifact execution owner

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-05 -->

The active source and checked-artifact paths converge on
`VjCppProductSession`, which creates one `ComponentProductSession` and executes
through the same scheduler, host services, and close boundary. Source is frozen
to a checked component; artifacts are authenticated and decoded before that
component is passed to the runner.

Owners and probes:

- [CLI routing](../../src/main.cpp)
- [Product runner](../../engine/cpp/src/cpp_product_runner.cpp)
- [Checked artifact reader](../../engine/cpp/src/cpp_product_artifact_reader.cpp)
- [Product session](../../engine/cpp/include/vj/component_product_session.hpp)
- [Source/artifact ownership tests](../../tests/doctest/engine/component_product_session_test.cpp)

This shared C++ boundary does not cover the Rust/Cargo implementation, REPL,
debugger, or complete language/product parity. The October extraction journals
and their cited acquisition directories are historical and are not current
architecture evidence. See the [current architecture map](vj-current-architecture-2026-11-09.md)
for routing context.
