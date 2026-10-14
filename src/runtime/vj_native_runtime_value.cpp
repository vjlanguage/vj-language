/** @file vj_native_runtime_value.cpp */

#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/vj_native_box_impl.hpp"

#include <cstdint>
#include <cstring>

#include "vj/value.hpp"

namespace vj::runtime {

namespace {

constexpr uint64_t kQnan = UINT64_C(0x7FF8000000000000);
constexpr uint64_t kQnanTagMask = UINT64_C(0xFFF8000000000000);
constexpr uint64_t kTagMask = UINT64_C(0x0007000000000000);
constexpr uint64_t kTagShift = 48;
constexpr uint64_t kPayloadMask = UINT64_C(0x0000FFFFFFFFFFFF);
constexpr uint64_t kNullTag = 0;
constexpr uint64_t kBoolTag = 1;
constexpr uint64_t kIntTag = 2;
constexpr uint64_t kObjectTag = 3;

uint64_t tag_bits(uint64_t tag, uint64_t payload = 0) {
    return kQnan | (tag << kTagShift) | (payload & kPayloadMask);
}

bool is_tagged(uint64_t bits, uint64_t tag) {
    return (bits & (kQnanTagMask | kTagMask)) == (kQnan | (tag << kTagShift));
}

}  // namespace

int64_t native_unbox_int_value_impl(int64_t value_bits) {
    VjValue value;
    value.bits = static_cast<uint64_t>(value_bits);
    if (vj_is_int(value)) return vj_as_int(value);
    uint64_t const bits = static_cast<uint64_t>(value_bits);
    if (!is_tagged(bits, kIntTag)) {
        int64_t const result = is_tagged(bits, kBoolTag) && (bits & 1) ? 1 : 0;
        return result;
    }
    int64_t payload = static_cast<int64_t>(bits & kPayloadMask);
    if (payload & (INT64_C(1) << 47)) {
        payload |= static_cast<int64_t>(UINT64_C(0xFFFF000000000000));
    }
    return payload;
}

int64_t native_box_int_value_impl(int64_t value) {
    if (value >= -(INT64_C(1) << 47) && value < (INT64_C(1) << 47)) {
        return static_cast<int64_t>(tag_bits(kIntTag, static_cast<uint64_t>(value)));
    }
    return native_box_wide_int_value_impl(value);
}

int64_t native_box_bool_value_impl(bool value) {
    return static_cast<int64_t>(tag_bits(kBoolTag, value ? 1 : 0));
}

int64_t native_box_float_value_impl(double value) {
    return static_cast<int64_t>(vj_value_double(value).bits);
}

int64_t native_null_bits_impl(void) {
    return static_cast<int64_t>(tag_bits(kNullTag));
}

int64_t native_box_object_bits_impl(int64_t object) {
    uint64_t tag = kObjectTag;
    auto const* value = reinterpret_cast<const VjObj*>(static_cast<uintptr_t>(object));
    if (value) {
        if (value->type == VJ_OBJ_STRING) tag = 4;
        if (value->type == VJ_OBJ_ARRAY) tag = 5;
        if (value->type == VJ_OBJ_INT64) tag = 2;
    }
    return static_cast<int64_t>(tag_bits(tag, static_cast<uint64_t>(object)));
}

double native_unbox_float_value_impl(int64_t value_bits) {
    VjValue tagged;
    tagged.bits = static_cast<uint64_t>(value_bits);
    if (vj_is_int(tagged)) return static_cast<double>(vj_as_int(tagged));
    uint64_t const bits = static_cast<uint64_t>(value_bits);
    if ((bits & kQnanTagMask) != kQnan) {
        double value = 0.0;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
    if (is_tagged(bits, kIntTag)) return static_cast<double>(native_unbox_int_value_impl(value_bits));
    if (is_tagged(bits, kBoolTag)) return (bits & 1) ? 1.0 : 0.0;
    return 0.0;
}

bool native_unbox_bool_value_impl(int64_t value_bits) {
    VjValue tagged;
    tagged.bits = static_cast<uint64_t>(value_bits);
    if (vj_is_int(tagged)) return vj_as_int(tagged) != 0;
    uint64_t const bits = static_cast<uint64_t>(value_bits);
    if (is_tagged(bits, kBoolTag)) return (bits & 1) != 0;
    if (is_tagged(bits, kIntTag)) return native_unbox_int_value_impl(value_bits) != 0;
    return false;
}

}  // namespace vj::runtime
