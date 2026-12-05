# Checked Source Publication

This dated record describes source-generation ownership in the C++ product. Its former performance tables are removed because the cited raw acquisition directory is absent from this checkout.

`FrontendStorage` owns the parser, analyzer, package session, type context, arena, and source bytes. The CLI passes a shared generation token into product compilation; the checked source program retains it so borrowed source metadata remains valid through execution. The current path does not destroy the analyzer and source arena before runtime instantiation.

Owners: [CLI frontend generation](../../src/main.cpp), [product compilation](../../engine/cpp/src/cpp_product_compile.cpp), and [checked source program](../../engine/cpp/include/vj/checked_source_program.hpp). The generation-retirement regression is registered as `test-checked-source-generation-retirement` in [build/runtime.zig](../../build/runtime.zig) and implemented in [component_product_session_test.cpp](../../tests/doctest/engine/component_product_session_test.cpp).

The former five-policy measurements and acceptance totals are unverified historical claims. Current build selection is `component-runtime`, configured in [build/runtime.zig](../../build/runtime.zig); this note makes no performance or whole-language acceptance claim.
