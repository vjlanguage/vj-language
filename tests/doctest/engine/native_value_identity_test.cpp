#include "vj/native_abi.h"

#include "doctest/doctest.h"
#include <cstdint>
#include <vector>

extern "C" std::uint64_t legacy_value_vector_roundtrip(std::uint64_t value);

TEST_CASE("native value identity semantics") {
    constexpr std::uint64_t payload = 0x1122334455667788ULL;
    REQUIRE(legacy_value_vector_roundtrip(payload) == payload);
    std::vector<VjValue> values;
    values.reserve(2);
    values.push_back({VJ_VALUE_HEAP_HANDLE, 7, payload});
    values.push_back({VJ_VALUE_INT, 0, 42});
    REQUIRE(values.size() == 2);
    REQUIRE((values[0].tag == VJ_VALUE_HEAP_HANDLE && values[0].auxiliary == 7));
    REQUIRE(values[0].payload == payload);
    REQUIRE((values[1].tag == VJ_VALUE_INT && values[1].payload == 42));
    REQUIRE(legacy_value_vector_roundtrip(42) == 42);
}
