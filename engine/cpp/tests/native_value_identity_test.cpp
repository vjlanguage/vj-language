#include "vj/native_abi.h"

#include <cassert>
#include <cstdint>
#include <vector>

extern "C" std::uint64_t legacy_value_vector_roundtrip(std::uint64_t value);

int main() {
    constexpr std::uint64_t payload = 0x1122334455667788ULL;
    assert(legacy_value_vector_roundtrip(payload) == payload);
    std::vector<VjValue> values;
    values.reserve(2);
    values.push_back({VJ_VALUE_HEAP_HANDLE, 7, payload});
    values.push_back({VJ_VALUE_INT, 0, 42});
    assert(values.size() == 2);
    assert(values[0].tag == VJ_VALUE_HEAP_HANDLE && values[0].auxiliary == 7);
    assert(values[0].payload == payload);
    assert(values[1].tag == VJ_VALUE_INT && values[1].payload == 42);
    assert(legacy_value_vector_roundtrip(42) == 42);
}
