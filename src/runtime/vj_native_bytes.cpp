/** @file vj_native_bytes.cpp */
#include "vj/runtime/vj_native_bytes_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"
#include "vj/value.hpp"
#include "vj/runtime/vj_native_l5_budget_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "../utils/vj_alloc.hpp"

#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>

#include "vj/crypto.hpp"

#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

namespace {

int64_t null_bits(void) {
    constexpr uint64_t kQnan = 0x7FF8000000000000ULL;
    return static_cast<int64_t>(kQnan);
}

VjBytes* bytes_new_zeroed(uint32_t length) {
    if (length > SIZE_MAX - sizeof(VjBytes) ||
        !vj::runtime::l5_native_allocation_permitted_impl()) return nullptr;
    auto* bytes = static_cast<VjBytes*>(vj_heap_alloc(sizeof(VjBytes) + length));
    if (!bytes) return nullptr;
    bytes->obj.type = VJ_OBJ_BYTES;
    bytes->obj.is_marked = false;
    bytes->obj.next = nullptr;
    bytes->length = length;
    bytes->capacity = length;
    if (length != 0) std::memset(bytes->data, 0, length);
    if (!vj::runtime::native_register_bytes_object_impl(&bytes->obj)) {
        vj_heap_free(bytes);
        return nullptr;
    }
    return bytes;
}

int64_t bytes_value_bits(VjBytes* bytes) {
    if (!bytes) return null_bits();
    return native_box_object_bits_impl(static_cast<int64_t>(reinterpret_cast<uintptr_t>(bytes)));
}

VjBytes* bytes_from_copy(const uint8_t* data, uint32_t length) {
    if (length != 0 && !data) return nullptr;
    if (length > SIZE_MAX - sizeof(VjBytes) ||
        !vj::runtime::l5_native_allocation_permitted_impl()) return nullptr;
    auto* bytes = static_cast<VjBytes*>(vj_heap_alloc(sizeof(VjBytes) + length));
    if (!bytes) return nullptr;
    bytes->obj.type = VJ_OBJ_BYTES;
    bytes->obj.is_marked = false;
    bytes->obj.next = nullptr;
    bytes->length = length;
    bytes->capacity = length;
    if (length != 0) std::memcpy(bytes->data, data, length);
    if (!vj::runtime::native_register_bytes_object_impl(&bytes->obj)) {
        vj_heap_free(bytes);
        return nullptr;
    }
    return bytes;
}

VjBytes* bytes_resolve(int64_t bits) {
    VjValue value{};
    value.bits = static_cast<uint64_t>(bits);
    if ((value.bits & QNAN_TAG_MASK) != QNAN) return nullptr;
    uint64_t const tag = (value.bits & TAG_MASK) >> TAG_SHIFT;
    if (tag != VJ_TAG_OBJECT) return nullptr;
    uintptr_t const payload = static_cast<uintptr_t>(value.bits & PAYLOAD_MASK);
    auto* object = reinterpret_cast<VjObj*>(payload);
    if (!object || !vj::runtime::native_is_registered_bytes_object_impl(object)) {
        return nullptr;
    }
    return reinterpret_cast<VjBytes*>(object);
}

}  // namespace

int64_t bytes_from_string_impl(const VjNativeString* text) {
    if (!text || text->length < 0 || static_cast<uint64_t>(text->length) > UINT32_MAX) {
        return null_bits();
    }
    return bytes_value_bits(bytes_from_copy(reinterpret_cast<const uint8_t*>(text->chars),
                                            static_cast<uint32_t>(text->length)));
}

int64_t bytes_from_raw_impl(const uint8_t* data, size_t length) {
    if (length > std::numeric_limits<uint32_t>::max() || (length != 0 && !data)) {
        return null_bits();
    }
    return bytes_value_bits(bytes_from_copy(data, static_cast<uint32_t>(length)));
}

int64_t bytes_from_base64_impl(const VjNativeString* text) {
    if (!text || text->length < 0 || static_cast<uint64_t>(text->length) > UINT32_MAX) {
        return null_bits();
    }
    size_t out_len = 0;
    uint8_t* decoded = vj_base64_decode_alloc(text->chars, &out_len);
    if (!decoded || out_len > UINT32_MAX) {
        std::free(decoded);
        return null_bits();
    }
    VjBytes* result = bytes_from_copy(decoded, static_cast<uint32_t>(out_len));
    std::free(decoded);
    return bytes_value_bits(result);
}

int64_t bytes_from_hex_impl(const VjNativeString* text) {
    if (!text || text->length < 0 || static_cast<uint64_t>(text->length) > UINT32_MAX) {
        return null_bits();
    }
    size_t out_len = 0;
    uint8_t* decoded = vj_hex_decode_alloc(text->chars, &out_len);
    if (!decoded || out_len > UINT32_MAX) {
        std::free(decoded);
        return null_bits();
    }
    VjBytes* result = bytes_from_copy(decoded, static_cast<uint32_t>(out_len));
    std::free(decoded);
    return bytes_value_bits(result);
}

int64_t bytes_alloc_impl(int64_t length) {
    if (length < 0 || static_cast<uint64_t>(length) > UINT32_MAX) {
        return null_bits();
    }
    return bytes_value_bits(bytes_new_zeroed(static_cast<uint32_t>(length)));
}

int64_t crypto_random_bytes_native_impl(int64_t length) {
    if (length < 0 || static_cast<uint64_t>(length) > UINT32_MAX) {
        return null_bits();
    }
    if (length == 0) return bytes_value_bits(bytes_new_zeroed(0));
    auto len = static_cast<size_t>(length);
    auto* buf = static_cast<uint8_t*>(std::malloc(len));
    if (!buf) {
        return null_bits();
    }
    if (!vj_random_bytes(buf, len)) {
        std::free(buf);
        return null_bits();
    }
    int64_t const value = bytes_value_bits(bytes_from_copy(buf, static_cast<uint32_t>(len)));
    std::free(buf);
    return value;
}

int64_t bytes_len_impl(int64_t handle) {
    VjBytes const* bytes = bytes_resolve(handle);
    return bytes ? static_cast<int64_t>(bytes->length) : 0;
}

bool bytes_is_bytes_impl(int64_t handle) {
    return bytes_resolve(handle) != nullptr;
}

int64_t bytes_get_impl(int64_t handle, int64_t index) {
    VjBytes const* bytes = bytes_resolve(handle);
    if (!bytes || index < 0 || static_cast<uint32_t>(index) >= bytes->length) {
        return -1;
    }
    return static_cast<int64_t>(bytes->data[index]);
}

bool bytes_set_impl(int64_t handle, int64_t index, int64_t byte_val) {
    VjBytes* bytes = bytes_resolve(handle);
    if (!bytes || index < 0 || static_cast<uint32_t>(index) >= bytes->length) {
        return false;
    }
    if (byte_val < 0 || byte_val > 255) {
        return false;
    }
    bytes->data[index] = static_cast<uint8_t>(byte_val);
    return true;
}

int64_t bytes_slice_impl(int64_t handle, int64_t start, int64_t end) {
    VjBytes const* bytes = bytes_resolve(handle);
    if (!bytes || start < 0 || end < start || static_cast<uint64_t>(end) > bytes->length) {
        return null_bits();
    }
    uint32_t const slice_length = static_cast<uint32_t>(end - start);
    const uint8_t* slice_data = slice_length == 0 ? nullptr : bytes->data + start;
    return bytes_value_bits(bytes_from_copy(slice_data, slice_length));
}

int64_t bytes_concat_impl(int64_t left, int64_t right) {
    VjBytes const* lhs = bytes_resolve(left);
    VjBytes const* rhs = bytes_resolve(right);
    if (!lhs || !rhs || lhs->length > UINT32_MAX - rhs->length) return null_bits();
    uint32_t const total = lhs->length + rhs->length;
    auto* result = static_cast<uint8_t*>(std::malloc(total));
    if (total != 0 && !result) return null_bits();
    if (lhs->length != 0) std::memcpy(result, lhs->data, lhs->length);
    if (rhs->length != 0) std::memcpy(result + lhs->length, rhs->data, rhs->length);
    int64_t const value = bytes_value_bits(bytes_from_copy(result, total));
    std::free(result);
    return value;
}

bool bytes_equals_impl(int64_t left, int64_t right) {
    VjBytes const* lhs = bytes_resolve(left);
    VjBytes const* rhs = bytes_resolve(right);
    if (!lhs || !rhs || lhs->length != rhs->length) {
        return false;
    }
    return std::memcmp(lhs->data, rhs->data, lhs->length) == 0;
}

VjNativeString* bytes_to_string_impl(int64_t handle) {
    VjBytes const* bytes = bytes_resolve(handle);
    if (!bytes) {
        return native_make_string_impl("", 0);
    }
    return native_make_string_impl(reinterpret_cast<const char*>(bytes->data), bytes->length);
}

VjNativeString* bytes_to_base64_impl(int64_t handle) {
    VjBytes const* bytes = bytes_resolve(handle);
    if (!bytes) {
        return native_make_string_impl("", 0);
    }
    char* encoded = vj_base64_encode_alloc(bytes->data, bytes->length);
    if (!encoded) {
        return native_make_string_impl("", 0);
    }
    VjNativeString* result = native_make_string_impl(encoded, std::strlen(encoded));
    std::free(encoded);
    return result;
}

VjNativeString* bytes_to_hex_impl(int64_t handle) {
    VjBytes const* bytes = bytes_resolve(handle);
    if (!bytes) {
        return native_make_string_impl("", 0);
    }
    char* encoded = vj_hex_encode_alloc(bytes->data, bytes->length);
    if (!encoded) {
        return native_make_string_impl("", 0);
    }
    VjNativeString* result = native_make_string_impl(encoded, std::strlen(encoded));
    std::free(encoded);
    return result;
}

}  // namespace vj::runtime
