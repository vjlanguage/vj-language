# C++ callable source boundary

Typed CFG admission requires `FunctionId` results and `CallIndirect` operands to use the function scalar type in [`checked_cfg_admission.hpp`](../../engine/cpp/include/vj/checked_cfg_admission.hpp). Program linking resolves function identities across package boundaries; [`function_values_link_beyond_two_packages`](../../tests/doctest/engine/component_product_session_test.cpp) exercises an indirect call across three linked packages. Runtime indirect host dispatch is separately handled by [`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp).

The dated capture, backend, and product checkpoints formerly collected here had unavailable raw reports, and several source fixtures in those records have no current references in the maintained test tree. They do not establish present closure, host-call, or whole-product acceptance. Consult current source and registered tests for those boundaries.
