# Runtime literal ownership map

The C++ component runtime's `ComponentLiteralPool` in `engine/cpp/include/vj/component_literal_pool.hpp` keys realized strings by canonical string shape and program literal index within one retained program/runtime. Pool creation registers one root owner without realizing literals; a first load allocates the string and later loads reuse its rooted handle. Invalid function, shape, or literal identities are rejected.

`runtime_literals_share_program_identity_and_remain_rooted` in `tests/doctest/engine/component_product_session_test.cpp` covers cross-function sharing, relocated shape graphs, collection, invalid identities, and allocation failure. The October startup measurements and performance conclusions have no linked acquisition here and are not current evidence.
