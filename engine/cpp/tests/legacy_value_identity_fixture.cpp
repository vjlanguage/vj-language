// This translation unit models the legacy type that remains linked into the
// transitional product. Never include both value contracts in one unit.
#include "vj/value.hpp"

#include <cstdint>
#include <vector>

extern "C" std::uint64_t legacy_value_vector_roundtrip(std::uint64_t value) {
    std::vector<VjValue> values;
    values.reserve(2);
    values.push_back({value});
    values.push_back({value});
    return values[1].bits;
}
