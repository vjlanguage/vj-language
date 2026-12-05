# Checked graph executable providers

Current boundary, checked 2026-12-05. Semantic graph admission carries exact
provider paths and admitted file fingerprints. Compilation loads each distinct
provider, checks its producer and admitted bytes, and composes complete storage
units before publication. Identical generations may share storage; conflicting
unit generations are rejected.

Semantic-pack publication and hydration compare the admitted nearest-manifest
witness with the current resolver observation. Reserved `std/` modules are
manifest-independent. See [semantic-pack witness handling](../../src/module/module_semantic_pack.cpp),
[graph provider loading](../../engine/cpp/src/cpp_product_compile.cpp),
[artifact file admission](../../engine/cpp/include/vj/checked_program_artifact_file.hpp),
and the [provider and storage fixtures](../../tests/doctest/engine/component_product_session_test.cpp).

The maintained storage fixture exercises shared owned data and conflict
rejection; it does not establish every valid overlapping application-provider
case or full cross-package product acceptance. No current performance claim is
made here. The former failure reports and migration plan are historical and are
not current product acceptance evidence.
