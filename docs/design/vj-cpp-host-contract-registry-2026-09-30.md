# Compiler-owned C++ host contract registry

Compiler host identities, source-module owners, and type shapes are declared in [`compiler_host_contract.hpp`](../../include/vj/compiler_host_contract.hpp). Component host dispatch consumes those identities in [`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp); symbol cloning and builtin rebinding have focused semantic coverage in [`test_symbol_table.cpp`](../../tests/doctest/semantic/test_symbol_table.cpp).

The 2026-09-30 stdout and five-strategy qualification is historical. Its cited evidence JSON is absent; no current all-strategy or full-service acceptance is claimed here.
