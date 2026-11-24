#include <cstdlib>

#include "doctest/doctest.h"
#include "vj/bytecode.hpp"

TEST_CASE("bytecode runtime boundary works without compiler IR") {
    BCModule* module = bc_module_create("runtime-boundary");
    CHECK(module != nullptr);
    if (!module) return;

    CHECK(bc_const_add_int(module, 42) != UINT32_MAX);
    CHECK(bc_verify(module));

    size_t bytes_size = 0;
    uint8_t* bytes = bc_serialize(module, &bytes_size);
    CHECK(bytes != nullptr);
    CHECK(bytes_size > 0);

    BCModule* restored = bytes ? bc_deserialize(bytes, bytes_size) : nullptr;
    CHECK(restored != nullptr);
    const bool restored_is_valid = restored == nullptr || bc_verify(restored);
    CHECK(restored_is_valid);
    const bool restored_has_no_retained_ir = restored == nullptr || restored->retained_ir == nullptr;
    CHECK(restored_has_no_retained_ir);

    std::free(bytes);
    bc_module_destroy(restored);
    bc_module_destroy(module);
}
