# Historical C++ migration decisions

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical migration record; not a current implementation contract.

This record collected early C++ migration decisions about error propagation,
allocation ownership, namespaces, build integration, testing, and the C ABI. Its
examples and implementation links describe an earlier source generation and are
not current API guidance.

For active product routing, use the [current architecture map](vj-current-architecture-2026-11-09.md).
Verify current interfaces in source and maintained tests. The ordinary product
uses the selected Zig-built C++ component runtime; the Rust/Cargo package is a
separate implementation scope.
