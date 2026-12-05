# Mature Runtime Mechanism Map

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical design reference.

The 2026-10-12 mechanism comparison and implementation sequence is historical;
it does not describe current acceptance or establish performance outcomes.

Current product routing and the separate Rust implementation scope are in the
[architecture map](vj-current-architecture-2026-11-09.md). Current package
semantic ownership is declared by [`PackageSemanticOwner`](../../include/vj/package_compilation.hpp)
and implemented in [`package_compilation.cpp`](../../src/module/package_compilation.cpp).
Checked source bodies expose their admission state through
[`CheckedSourceProgram`](../../engine/cpp/include/vj/checked_source_program.hpp).
Semantic-pack reload and rejection fixtures live in
[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).

Use the [runtime backend validation record](../plan/vj-runtime-backend-validation-reset-2026-11-23.md)
for measured qualification. Source ownership and focused fixtures do not prove
the former startup-cost hypothesis or whole-language acceptance.
