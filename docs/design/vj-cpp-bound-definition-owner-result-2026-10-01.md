# Bound definition ownership

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

Imported symbols carry a borrowed `definition_owner`; symbol construction,
worker cloning, and builtin rebinding are covered in
[`test_symbol_table.cpp`](../../tests/doctest/semantic/test_symbol_table.cpp).
The module loader authenticates ready owners, prefers a registered source
implementation, and resolves cached modules by canonical cache key in
[`module.cpp`](../../src/module/module.cpp). The IR builder rejects unresolved
imported owners in [`ir_builder_test.cpp`](../../tests/doctest/ir/ir_builder_test.cpp).
The owner fixture runs under `zig build test-module`.

The October 2026 performance tables and correctness cohorts are historical
reports. Their named acquisition files are unavailable in this checkout, so
this record makes no current performance or acceptance claim. Current product
routing and qualification are in the [architecture map](vj-current-architecture-2026-11-09.md).
