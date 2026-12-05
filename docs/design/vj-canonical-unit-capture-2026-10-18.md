# Checked storage-unit capture owner map

`CheckedStorageUnitCapture` in `engine/cpp/include/vj/checked_storage_unit_capture.hpp` snapshots canonical checked tables and captures completed deferred bodies into storage units. `CheckedStorageUnit` and its catalog codec own unit validation and artifact persistence; `cpp_product_artifact.cpp` invokes capture for artifact production.

`complete_storage_units_share_data_and_reject_conflicts` in `tests/doctest/engine/component_product_session_test.cpp` covers shared data and conflicting providers; `storage_module_graph_selects_initializers_with_real_unit_authority` covers initialization ownership. These source and fixture boundaries do not establish the former proposal's full cross-package or performance acceptance.
