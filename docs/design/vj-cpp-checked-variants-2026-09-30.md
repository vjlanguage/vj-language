# Checked C++ variant values

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-06 -->
> **Applicability:** Current implementation map for checked C++ variant values. This record does not establish whole-application or performance qualification.

## Current boundary

The IR builder publishes checked enum alternatives with their tags and payload types (`src/ir/ir_builder.cpp`). `CheckedTypeGraph` captures and validates that schema, and CFG lowering binds variant construction, tag inspection, and expected-tag payload extraction to it (`engine/cpp/include/vj/checked_type_graph.hpp`, `checked_expression_cfg.hpp`). Runtime storage owns immutable variant values and validates tags and payload types (`engine/cpp/include/vj/value_store.hpp`, `engine/cpp/src/value_store.cpp`); `variant_runtime.hpp` exposes the checked operations to the component runtime.

The maintained runtime test `test-doctest-variant-values` is registered in `build/tests/doctest.zig`. It covers checked-schema capture, unit and typed payloads, wrong-tag and malformed-operation rejection, nested variant/array collection, copies, and payload isolation. Language fixtures under `tests/misc/` cover generic enum construction and matching; formatter checks name those fixtures but are not execution receipts.

This evidence establishes the listed implementation and focused runtime cases. It does not establish complete VJBlog execution, every enum shape or execution strategy, or application performance. Consult the maintained product and language test registrations for those gates.
