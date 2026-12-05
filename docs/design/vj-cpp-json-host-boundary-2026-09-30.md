# C++ JSON host boundary

The checked C++ JSON implementation lives in `engine/cpp/src/component_json.cpp`
and `engine/cpp/src/json_value_host.cpp`. It binds the checked recursive JSON
schema before executing parse and stringify operations. JSON values use the
component heap and checked aggregate layouts.

Current component coverage is in `tests/doctest/engine/component_json_test.cpp`,
`tests/doctest/engine/json_value_host_test.cpp`,
`tests/doctest/engine/json_duplicate_keys_test.cpp`, and the JSON encoding and
range tests beside them. The former note's claim that runtime operations were
unimplemented is stale. These component tests do not establish full application
acceptance or performance.
