#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

/* This worker is deliberately isolated from the host VM. VjValue is the
 * stable scalar ABI; strings use the native runtime's length-delimited ABI
 * and never cross the process boundary as pointers. */
union VjValue {
    uint64_t bits;
    double as_double;
};

struct VjNativeString {
    int64_t length;
    char chars[1];
};

static constexpr uint64_t QNAN = 0x7FFC000000000000ULL;
static constexpr uint64_t TAG_MASK = 0x0007000000000000ULL;
static constexpr uint64_t TAG_SHIFT = 48;
static constexpr uint64_t PAYLOAD_MASK = 0x0000FFFFFFFFFFFFULL;
static constexpr uint64_t STRING_TAG = 4ULL;
static constexpr size_t MAX_ARGS = 8;
static constexpr uint64_t MAX_WIRE_BYTES = 16ULL * 1024ULL * 1024ULL;
static constexpr size_t MAX_ARRAY_ELEMENTS = 4096;
static constexpr size_t MAX_ARRAY_DEPTH = 32;

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <unistd.h>
#endif

namespace {

using StringCreateFn = VjNativeString* (*)(const char*, int64_t);
using StringDataFn = const char* (*)(const VjNativeString*);
using StringLengthFn = int64_t (*)(const VjNativeString*);
using ArrayNewFn = int64_t (*)(void);
using ArrayPushFn = int64_t (*)(int64_t, int64_t);
using ArrayLenFn = int64_t (*)(int64_t);
using ArrayGetFn = int64_t (*)(int64_t, int64_t);
using ArrayIsFn = bool (*)(int64_t);
using BoxAnyFn = int64_t (*)(int64_t);
using ObjectNewTypedFn = int64_t (*)(int64_t, int64_t);
using ObjectSetNameFn = int64_t (*)(int64_t, int64_t, const char*);
using ObjectSetFn = int64_t (*)(int64_t, int64_t, int64_t);
using ObjectFieldCountFn = int64_t (*)(int64_t);
using ObjectTypeIdFn = int64_t (*)(int64_t);
using ObjectGetFn = int64_t (*)(int64_t, int64_t);
using ObjectGetNameFn = VjNativeString* (*)(int64_t, int64_t);
using BudgetSetFn = void (*)(uint64_t);
using CancelFlagSetFn = void (*)(const volatile uint8_t*);
using InstructionCountFn = uint64_t (*)(void);

bool parse_u64(const char* text, uint64_t* value) {
    if (!text || !value || text[0] == '\0') return false;
    char* end = nullptr;
    const unsigned long long parsed = std::strtoull(text, &end, 10);
    if (end == text || *end != '\0') return false;
    *value = static_cast<uint64_t>(parsed);
    return true;
}

bool read_exact(std::FILE* file, void* buffer, size_t size) {
    return size == 0 || std::fread(buffer, 1, size, file) == size;
}

bool write_exact(std::FILE* file, const void* buffer, size_t size) {
    return size == 0 || std::fwrite(buffer, 1, size, file) == size;
}

bool read_u64(std::FILE* file, uint64_t* value) {
    uint8_t bytes[8]{};
    if (!value || !read_exact(file, bytes, sizeof(bytes))) return false;
    *value = 0;
    for (unsigned index = 0; index < 8; ++index) {
        *value |= static_cast<uint64_t>(bytes[index]) << (index * 8);
    }
    return true;
}

bool write_u64(std::FILE* file, uint64_t value) {
    uint8_t bytes[8]{};
    for (unsigned index = 0; index < 8; ++index) {
        bytes[index] = static_cast<uint8_t>(value >> (index * 8));
    }
    return write_exact(file, bytes, sizeof(bytes));
}

bool is_string(VjValue value) {
    return (value.bits & (QNAN_TAG_MASK | TAG_MASK)) == (QNAN | (STRING_TAG << TAG_SHIFT));
}

bool scalar_value_supported(VjValue value) {
    if ((value.bits & QNAN_TAG_MASK) != QNAN) return true;
    const uint64_t tag = value.bits & (QNAN_TAG_MASK | TAG_MASK);
    return tag == QNAN || tag == (QNAN | (1ULL << TAG_SHIFT)) ||
           tag == (QNAN | (2ULL << TAG_SHIFT));
}

VjValue string_value(VjNativeString* value) {
    VjValue result{};
    result.bits = QNAN | (STRING_TAG << TAG_SHIFT) |
                  (reinterpret_cast<uintptr_t>(value) & PAYLOAD_MASK);
    return result;
}

VjValue invoke_entry(void* symbol, const VjValue* args, size_t count) {
    switch (count) {
        case 0: return reinterpret_cast<VjValue (*)(void)>(symbol)();
        case 1: return reinterpret_cast<VjValue (*)(VjValue)>(symbol)(args[0]);
        case 2: return reinterpret_cast<VjValue (*)(VjValue, VjValue)>(symbol)(args[0], args[1]);
        case 3: return reinterpret_cast<VjValue (*)(VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2]);
        case 4: return reinterpret_cast<VjValue (*)(VjValue, VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2], args[3]);
        case 5: return reinterpret_cast<VjValue (*)(VjValue, VjValue, VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2], args[3], args[4]);
        case 6: return reinterpret_cast<VjValue (*)(VjValue, VjValue, VjValue, VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2], args[3], args[4], args[5]);
        case 7: return reinterpret_cast<VjValue (*)(VjValue, VjValue, VjValue, VjValue, VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2], args[3], args[4], args[5], args[6]);
        case 8: return reinterpret_cast<VjValue (*)(VjValue, VjValue, VjValue, VjValue, VjValue, VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]);
        default: {
            VjValue invalid{};
            invalid.bits = 0;
            return invalid;
        }
    }
}

VjNativeString* invoke_string_entry(void* symbol, const VjValue* args, size_t count) {
    switch (count) {
        case 0: return reinterpret_cast<VjNativeString* (*)(void)>(symbol)();
        case 1: return reinterpret_cast<VjNativeString* (*)(VjValue)>(symbol)(args[0]);
        case 2: return reinterpret_cast<VjNativeString* (*)(VjValue, VjValue)>(symbol)(args[0], args[1]);
        case 3: return reinterpret_cast<VjNativeString* (*)(VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2]);
        case 4: return reinterpret_cast<VjNativeString* (*)(VjValue, VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2], args[3]);
        case 5: return reinterpret_cast<VjNativeString* (*)(VjValue, VjValue, VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2], args[3], args[4]);
        case 6: return reinterpret_cast<VjNativeString* (*)(VjValue, VjValue, VjValue, VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2], args[3], args[4], args[5]);
        case 7: return reinterpret_cast<VjNativeString* (*)(VjValue, VjValue, VjValue, VjValue, VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2], args[3], args[4], args[5], args[6]);
        case 8: return reinterpret_cast<VjNativeString* (*)(VjValue, VjValue, VjValue, VjValue, VjValue, VjValue, VjValue, VjValue)>(symbol)(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]);
        default: return nullptr;
    }
}

bool load_wire_value(std::FILE* file, uint8_t kind, uint64_t length,
                     StringCreateFn create_string, ArrayNewFn array_new,
                     ArrayPushFn array_push, BoxAnyFn box_any, ObjectNewTypedFn object_new_typed,
                     ObjectSetNameFn object_set_name, ObjectSetFn object_set,
                     size_t depth,
                     VjValue* out) {
    if (!file || !out || depth > MAX_ARRAY_DEPTH || length > MAX_WIRE_BYTES) return false;
    if (kind == 0) {
        return length == sizeof(uint64_t) && read_exact(file, &out->bits, sizeof(out->bits));
    }
    if (kind == 1) {
        if (!create_string) return false;
        std::vector<char> bytes(static_cast<size_t>(length));
        if (!read_exact(file, bytes.data(), bytes.size())) return false;
        VjNativeString* string = create_string(bytes.data(), static_cast<int64_t>(bytes.size()));
        if (!string) return false;
        *out = string_value(string);
        return true;
    }
    if (kind == 3) {
        if (!object_new_typed || !object_set_name || !object_set || !box_any ||
            length < 2 * sizeof(uint64_t)) return false;
        uint64_t type_id = 0;
        uint64_t count = 0;
        if (!read_u64(file, &type_id) || !read_u64(file, &count) || count > MAX_ARRAY_ELEMENTS) return false;
        uint64_t consumed = 2 * sizeof(uint64_t);
        int64_t object = object_new_typed(static_cast<int64_t>(count), static_cast<int64_t>(type_id));
        if (!object) return false;
        for (uint64_t index = 0; index < count; ++index) {
            uint64_t name_length = 0;
            if (!read_u64(file, &name_length) || length < consumed ||
                length - consumed < 16 || name_length > length - consumed - 16) return false;
            std::vector<char> name(static_cast<size_t>(name_length) + 1, '\0');
            if (!read_exact(file, name.data(), static_cast<size_t>(name_length))) return false;
            consumed += 8 + name_length;
            uint8_t field_kind = 0;
            uint8_t padding[7]{};
            uint64_t field_length = 0;
            if (!read_exact(file, &field_kind, sizeof(field_kind)) ||
                !read_exact(file, padding, sizeof(padding)) || !read_u64(file, &field_length) ||
                length < consumed || length - consumed < 16 ||
                field_length > length - consumed - 16) return false;
            consumed += 16 + field_length;
            VjValue field{};
            if (!load_wire_value(file, field_kind, field_length, create_string, array_new,
                                 array_push, box_any, object_new_typed, object_set_name,
                                 object_set, depth + 1, &field)) return false;
            if (name_length > 0 && !object_set_name(object, static_cast<int64_t>(index), name.data())) return false;
            object_set(object, static_cast<int64_t>(index), static_cast<int64_t>(field.bits));
        }
        if (consumed != length) return false;
        out->bits = static_cast<uint64_t>(box_any(object));
        return true;
    }
    if (kind != 2 || !array_new || !array_push || !box_any || length < sizeof(uint64_t)) {
        return false;
    }
    uint64_t count = 0;
    if (!read_u64(file, &count) || count > MAX_ARRAY_ELEMENTS) return false;
    uint64_t consumed = sizeof(uint64_t);
    int64_t array = array_new();
    if (!array) return false;
    for (uint64_t index = 0; index < count; ++index) {
        uint8_t element_kind = 0;
        uint8_t padding[7]{};
        uint64_t element_length = 0;
        if (!read_exact(file, &element_kind, sizeof(element_kind)) ||
            !read_exact(file, padding, sizeof(padding)) ||
            !read_u64(file, &element_length) || length < consumed ||
            length - consumed < 16 || element_length > length - consumed - 16) return false;
        consumed += 16 + element_length;
        VjValue element{};
        if (!load_wire_value(file, element_kind, element_length, create_string,
                             array_new, array_push, box_any, object_new_typed,
                             object_set_name, object_set, depth + 1, &element)) return false;
        array = array_push(array, static_cast<int64_t>(element.bits));
        if (!array) return false;
    }
    if (consumed != length) return false;
    out->bits = static_cast<uint64_t>(box_any(array));
    return true;
}

bool load_arguments(const char* path, VjValue* arguments, size_t expected_count,
                    StringCreateFn create_string, ArrayNewFn array_new,
                    ArrayPushFn array_push, BoxAnyFn box_any, ObjectNewTypedFn object_new_typed,
                    ObjectSetNameFn object_set_name, ObjectSetFn object_set) {
    if (!path || !arguments) return false;
    std::FILE* file = std::fopen(path, "rb");
    if (!file) return false;
    char magic[8]{};
    uint8_t count = 0;
    uint8_t reserved[7]{};
    bool ok = read_exact(file, magic, sizeof(magic)) &&
              std::memcmp(magic, "VJL5ARG1", 8) == 0 &&
              read_exact(file, &count, sizeof(count)) &&
              read_exact(file, reserved, sizeof(reserved)) && count == expected_count;
    uint64_t total = 0;
    for (size_t index = 0; ok && index < expected_count; ++index) {
        uint8_t kind = 0;
        uint8_t padding[7]{};
        uint64_t length = 0;
        ok = read_exact(file, &kind, sizeof(kind)) &&
             read_exact(file, padding, sizeof(padding)) && read_u64(file, &length);
        if (!ok || length > MAX_WIRE_BYTES || total > MAX_WIRE_BYTES - length) {
            ok = false;
            break;
        }
        total += length;
        ok = load_wire_value(file, kind, length, create_string, array_new,
                             array_push, box_any, object_new_typed, object_set_name, object_set,
                             0, &arguments[index]);
    }
    if (ok) ok = std::fgetc(file) == EOF;
    std::fclose(file);
    return ok;
}

bool worker_value_is_array(VjValue value, ArrayLenFn array_len, ArrayIsFn array_is) {
    const uint64_t array_tag = QNAN | (5ULL << TAG_SHIFT);
    return (value.bits & (QNAN_TAG_MASK | TAG_MASK)) == array_tag ||
           (array_is && array_is(static_cast<int64_t>(value.bits)));
}

bool worker_array_payload_size(VjValue value, ArrayLenFn array_len, ArrayGetFn array_get,
                               ArrayIsFn array_is, StringLengthFn string_length,
                               ObjectFieldCountFn object_field_count, ObjectTypeIdFn object_type_id,
                               ObjectGetFn object_get, ObjectGetNameFn object_get_name,
                               uint64_t* size, size_t depth);
bool worker_write_value_payload(std::FILE* file, VjValue value, ArrayLenFn array_len,
                                ArrayGetFn array_get, StringDataFn string_data,
                                ArrayIsFn array_is, StringLengthFn string_length,
                                ObjectFieldCountFn object_field_count, ObjectTypeIdFn object_type_id,
                                ObjectGetFn object_get, ObjectGetNameFn object_get_name, size_t depth);

bool worker_value_is_object(VjValue value, ObjectFieldCountFn field_count) {
    const uint64_t object_tag = QNAN | (3ULL << TAG_SHIFT);
    return (value.bits & (QNAN_TAG_MASK | TAG_MASK)) == object_tag ||
           (field_count && field_count(static_cast<int64_t>(value.bits)) >= 0);
}

bool worker_object_payload_size(VjValue value, ObjectFieldCountFn field_count,
                                ObjectTypeIdFn type_id, ObjectGetFn get_field,
                                ObjectGetNameFn get_name, ArrayLenFn array_len,
                                ArrayGetFn array_get, ArrayIsFn array_is,
                                StringLengthFn string_length, uint64_t* size, size_t depth) {
    if (!field_count || !type_id || !get_field || !get_name || depth > MAX_ARRAY_DEPTH) return false;
    const int64_t handle = static_cast<int64_t>(value.bits);
    const int64_t count = field_count(handle);
    if (count < 0 || count > static_cast<int64_t>(MAX_ARRAY_ELEMENTS)) return false;
    uint64_t total = 2 * sizeof(uint64_t);
    for (int64_t index = 0; index < count; ++index) {
        const VjNativeString* name = get_name(handle, index);
        const uint64_t name_length = name && string_length ? static_cast<uint64_t>(string_length(name)) : 0;
        VjValue field{};
        field.bits = static_cast<uint64_t>(get_field(handle, index));
        uint64_t field_length = sizeof(uint64_t);
        if (worker_value_is_array(field, array_len, array_is)) {
            if (!worker_array_payload_size(field, array_len, array_get, array_is, string_length,
                                           field_count, type_id, get_field, get_name,
                                           &field_length, depth + 1)) return false;
        } else if (worker_value_is_object(field, field_count)) {
            if (!worker_object_payload_size(field, field_count, type_id, get_field, get_name,
                                            array_len, array_get, array_is, string_length,
                                            &field_length, depth + 1)) return false;
        } else if (is_string(field)) {
            field_length = string_length ? static_cast<uint64_t>(string_length(
                reinterpret_cast<const VjNativeString*>(field.bits & PAYLOAD_MASK))) : 0;
        } else if (!scalar_value_supported(field)) {
            return false;
        }
        if (name_length > MAX_WIRE_BYTES || total > MAX_WIRE_BYTES ||
            MAX_WIRE_BYTES - total < 24 + name_length + field_length) return false;
        total += 24 + name_length + field_length;
    }
    (void)type_id;
    *size = total;
    return true;
}

bool worker_write_object_payload(std::FILE* file, VjValue value, ObjectFieldCountFn field_count,
                                 ObjectTypeIdFn type_id, ObjectGetFn get_field,
                                 ObjectGetNameFn get_name, ArrayLenFn array_len,
                                 ArrayGetFn array_get, ArrayIsFn array_is,
                                 StringDataFn string_data, StringLengthFn string_length,
                                 size_t depth) {
    const int64_t handle = static_cast<int64_t>(value.bits);
    const int64_t count = field_count ? field_count(handle) : -1;
    if (!file || depth > MAX_ARRAY_DEPTH || !field_count || !type_id || !get_field || !get_name || count < 0 ||
        count > static_cast<int64_t>(MAX_ARRAY_ELEMENTS) ||
        !write_u64(file, static_cast<uint64_t>(type_id(handle))) ||
        !write_u64(file, static_cast<uint64_t>(count))) return false;
    for (int64_t index = 0; index < count; ++index) {
        const VjNativeString* name = get_name(handle, index);
        const uint64_t name_length = name && string_length ? static_cast<uint64_t>(string_length(name)) : 0;
        VjValue field{};
        field.bits = static_cast<uint64_t>(get_field(handle, index));
        uint64_t field_length = sizeof(uint64_t);
        const uint8_t kind = worker_value_is_object(field, field_count) ? 3 :
            (worker_value_is_array(field, array_len, array_is) ? 2 :
             (is_string(field) ? 1 : 0));
        if (kind == 2 && !worker_array_payload_size(field, array_len, array_get, array_is,
                                                      string_length, field_count, type_id, get_field,
                                                      get_name,
                                                      &field_length, depth + 1)) return false;
        if (kind == 3 && !worker_object_payload_size(field, field_count, type_id, get_field,
                                                      get_name, array_len, array_get, array_is,
                                                      string_length, &field_length, depth + 1)) return false;
        if (kind == 1) {
            const int64_t length = string_length ? string_length(
                reinterpret_cast<const VjNativeString*>(field.bits & PAYLOAD_MASK)) : -1;
            if (length < 0) return false;
            field_length = static_cast<uint64_t>(length);
        }
        if (kind == 0 && !scalar_value_supported(field)) return false;
        if (!write_u64(file, name_length) ||
            (name_length > 0 && !write_exact(file, string_data(name), static_cast<size_t>(name_length)))) return false;
        uint8_t padding[7]{};
        if (!write_exact(file, &kind, 1) || !write_exact(file, padding, sizeof(padding)) ||
            !write_u64(file, field_length)) return false;
        if (kind == 2) {
            if (!worker_write_value_payload(file, field, array_len, array_get, string_data,
                                            array_is, string_length, field_count, type_id, get_field,
                                            get_name,
                                            depth + 1)) return false;
        } else if (kind == 1) {
            if (!worker_write_value_payload(file, field, array_len, array_get, string_data,
                                            array_is, string_length, field_count, type_id, get_field,
                                            get_name,
                                            depth + 1)) return false;
        } else if (kind == 3) {
            if (!worker_write_object_payload(file, field, field_count, type_id, get_field,
                                             get_name, array_len, array_get, array_is, string_data,
                                             string_length, depth + 1)) return false;
        } else if (!write_exact(file, &field.bits, sizeof(field.bits))) return false;
    }
    return true;
}

bool worker_array_payload_size(VjValue value, ArrayLenFn array_len, ArrayGetFn array_get,
                               ArrayIsFn array_is, StringLengthFn string_length,
                               ObjectFieldCountFn object_field_count, ObjectTypeIdFn object_type_id,
                               ObjectGetFn object_get, ObjectGetNameFn object_get_name,
                               uint64_t* size, size_t depth) {
    if (!size || depth > MAX_ARRAY_DEPTH || !array_len || !array_get) return false;
    const int64_t handle = static_cast<int64_t>(value.bits);
    const int64_t count = array_len(handle);
    if (count < 0 || count > static_cast<int64_t>(MAX_ARRAY_ELEMENTS)) return false;
    uint64_t total = sizeof(uint64_t);
    for (int64_t index = 0; index < count; ++index) {
        VjValue element{};
        element.bits = static_cast<uint64_t>(array_get(handle, index));
        uint64_t element_size = sizeof(uint64_t);
        if (worker_value_is_array(element, array_len, array_is)) {
            if (!worker_array_payload_size(element, array_len, array_get, array_is, string_length,
                                           object_field_count, object_type_id, object_get,
                                           object_get_name, &element_size, depth + 1)) return false;
        } else if (worker_value_is_object(element, object_field_count)) {
            if (!worker_object_payload_size(element, object_field_count, object_type_id, object_get,
                                            object_get_name, array_len, array_get, array_is,
                                            string_length, &element_size, depth + 1)) return false;
        } else if (is_string(element)) {
            const auto* string = reinterpret_cast<const VjNativeString*>(element.bits & PAYLOAD_MASK);
            const int64_t length = string_length ? string_length(string) : -1;
            if (length < 0 || static_cast<uint64_t>(length) > MAX_WIRE_BYTES) return false;
            element_size = static_cast<uint64_t>(length);
        }
        if (total > MAX_WIRE_BYTES || MAX_WIRE_BYTES - total < 16 ||
            element_size > MAX_WIRE_BYTES - total - 16) return false;
        total += 16 + element_size;
    }
    *size = total;
    return true;
}

bool worker_write_value_payload(std::FILE* file, VjValue value, ArrayLenFn array_len,
                                ArrayGetFn array_get, StringDataFn string_data,
                                ArrayIsFn array_is, StringLengthFn string_length,
                                ObjectFieldCountFn object_field_count, ObjectTypeIdFn object_type_id,
                                ObjectGetFn object_get, ObjectGetNameFn object_get_name, size_t depth) {
    if (!file || depth > MAX_ARRAY_DEPTH) return false;
    if (is_string(value)) {
        const auto* string = reinterpret_cast<const VjNativeString*>(value.bits & PAYLOAD_MASK);
        const int64_t length = string_length ? string_length(string) : -1;
        const char* bytes = string_data ? string_data(string) : nullptr;
        return length >= 0 && (length == 0 || bytes) &&
               write_exact(file, bytes, static_cast<size_t>(length));
    }
    if (worker_value_is_object(value, object_field_count)) {
        return worker_write_object_payload(file, value, object_field_count, object_type_id, object_get,
                                           object_get_name, array_len, array_get, array_is, string_data,
                                           string_length, depth);
    }
    if (depth != 0 && !worker_value_is_array(value, array_len, array_is) &&
        !worker_value_is_object(value, object_field_count)) {
        return write_exact(file, &value.bits, sizeof(value.bits));
    }
    const int64_t handle = static_cast<int64_t>(value.bits);
    const int64_t count = array_len ? array_len(handle) : -1;
    if (!array_len || !array_get || count < 0 || count > static_cast<int64_t>(MAX_ARRAY_ELEMENTS) ||
        !write_u64(file, static_cast<uint64_t>(count))) return false;
    for (int64_t index = 0; index < count; ++index) {
        VjValue element{};
        element.bits = static_cast<uint64_t>(array_get(handle, index));
        uint64_t element_size = sizeof(uint64_t);
        const bool nested = worker_value_is_array(element, array_len, array_is);
        if (nested) {
            if (!worker_array_payload_size(element, array_len, array_get, array_is, string_length,
                                           object_field_count, object_type_id, object_get,
                                           object_get_name, &element_size, depth + 1)) return false;
        } else if (worker_value_is_object(element, object_field_count)) {
            if (!worker_object_payload_size(element, object_field_count, object_type_id, object_get,
                                            object_get_name, array_len, array_get, array_is,
                                            string_length, &element_size, depth + 1)) return false;
        } else if (is_string(element)) {
            const auto* string = reinterpret_cast<const VjNativeString*>(element.bits & PAYLOAD_MASK);
            const int64_t length = string_length ? string_length(string) : -1;
            if (length < 0) return false;
            element_size = static_cast<uint64_t>(length);
        }
        if (!nested && !is_string(element) && !worker_value_is_object(element, object_field_count) &&
            !scalar_value_supported(element)) return false;
        const uint8_t kind = nested ? 2 :
            (worker_value_is_object(element, object_field_count) ? 3 :
             (is_string(element) ? 1 : 0));
        uint8_t padding[7]{};
        if (!write_exact(file, &kind, sizeof(kind)) ||
            !write_exact(file, padding, sizeof(padding)) ||
            !write_u64(file, element_size) ||
            !worker_write_value_payload(file, element, array_len, array_get, string_data, array_is,
                                        string_length, object_field_count, object_type_id, object_get,
                                        object_get_name, depth + 1)) return false;
    }
    return true;
}

bool write_result(const char* path, VjValue value, StringDataFn data,
                  StringLengthFn length, ArrayLenFn array_len, ArrayGetFn array_get,
                  ArrayIsFn array_is, ObjectFieldCountFn object_field_count,
                  ObjectTypeIdFn object_type_id, ObjectGetFn object_get,
                  ObjectGetNameFn object_get_name, uint8_t expected_kind,
                  uint64_t instruction_count) {
    std::FILE* file = std::fopen(path, "wb");
    if (!file) return false;
    const char magic[8] = {'V','J','L','5','R','E','S','2'};
    uint8_t kind = expected_kind == 2 ? 2 : (expected_kind == 1 ? 1 :
        (worker_value_is_object(value, object_field_count) ? 3 :
         (worker_value_is_array(value, array_len, array_is) ? 2 :
          (is_string(value) ? 1 : 0))));
    uint8_t padding[7]{};
    bool ok = write_exact(file, magic, sizeof(magic)) &&
              write_exact(file, &kind, sizeof(kind)) &&
              write_exact(file, padding, sizeof(padding)) &&
              write_u64(file, instruction_count);
    if (ok && kind == 0) {
        ok = scalar_value_supported(value) &&
             write_u64(file, sizeof(value.bits)) && write_exact(file, &value.bits, sizeof(value.bits));
    } else if (ok && kind == 1) {
        VjNativeString* string = reinterpret_cast<VjNativeString*>(value.bits & PAYLOAD_MASK);
        const int64_t string_length = length ? length(string) : -1;
        const char* string_data = data ? data(string) : nullptr;
        if (string_length < 0 || static_cast<uint64_t>(string_length) > MAX_WIRE_BYTES ||
            (string_length > 0 && !string_data)) {
            ok = false;
        } else {
            ok = write_u64(file, static_cast<uint64_t>(string_length)) &&
                 write_exact(file, string_data, static_cast<size_t>(string_length));
        }
    } else if (ok && kind == 2) {
        uint64_t payload_length = 0;
        ok = worker_array_payload_size(value, array_len, array_get, array_is, length,
                                       object_field_count, object_type_id, object_get, object_get_name,
                                       &payload_length, 0) &&
             payload_length <= MAX_WIRE_BYTES && write_u64(file, payload_length) &&
             worker_write_value_payload(file, value, array_len, array_get, data, array_is, length,
                                        object_field_count, object_type_id, object_get, object_get_name,
                                        0);
    } else if (ok && kind == 3) {
        uint64_t payload_length = 0;
        ok = worker_object_payload_size(value, object_field_count, object_type_id, object_get,
                                        object_get_name, array_len, array_get, array_is, length,
                                        &payload_length, 0) && payload_length <= MAX_WIRE_BYTES &&
             write_u64(file, payload_length) &&
             worker_write_object_payload(file, value, object_field_count, object_type_id, object_get,
                                         object_get_name, array_len, array_get, array_is, data,
                                         length, 0);
    }
    ok = ok && std::fclose(file) == 0;
    return ok;
}

#ifndef _WIN32
bool set_limit(int resource, uint64_t value) {
    if (value == 0) return false;
    struct rlimit limit{};
    limit.rlim_cur = static_cast<rlim_t>(value);
    limit.rlim_max = static_cast<rlim_t>(value);
    return setrlimit(resource, &limit) == 0;
}
#endif

} // namespace

int main(int argc, char** argv) {
    if (argc != 11) return 64;
    uint64_t max_memory = 0;
    uint64_t max_wall_time_ms = 0;
    uint64_t parsed_arg_count = 0;
    uint64_t parsed_return_kind = 0;
    uint64_t max_instructions = 0;
    uint64_t max_allocations = 0;
    if (!parse_u64(argv[2], &max_memory) || !parse_u64(argv[3], &max_wall_time_ms) ||
        !parse_u64(argv[4], &parsed_arg_count) || parsed_arg_count > MAX_ARGS ||
        !parse_u64(argv[5], &max_instructions) || max_instructions == 0 ||
        !parse_u64(argv[6], &max_allocations) || max_allocations == 0 ||
        !parse_u64(argv[7], &parsed_return_kind) || parsed_return_kind > 2) return 64;
    const char* input_path = argv[8];
    const char* result_path = argv[9];
    const char* cancel_path = argv[10];

#ifdef _WIN32
    (void)max_memory;
    (void)max_wall_time_ms;
    HANDLE cancel_file = INVALID_HANDLE_VALUE;
    HANDLE cancel_mapping_handle = nullptr;
    void* cancel_mapping = nullptr;
    HMODULE library = LoadLibraryA(argv[1]);
    if (!library) return 70;
    auto* entry = GetProcAddress(library, "__vj_l5_entry");
    auto create_string = reinterpret_cast<StringCreateFn>(GetProcAddress(library, "vj_string_from_bytes"));
    auto string_data = reinterpret_cast<StringDataFn>(GetProcAddress(library, "vj_native_string_data"));
    auto string_length = reinterpret_cast<StringLengthFn>(GetProcAddress(library, "vj_native_string_length"));
    auto array_new = reinterpret_cast<ArrayNewFn>(GetProcAddress(library, "vj_array_new"));
    auto array_push = reinterpret_cast<ArrayPushFn>(GetProcAddress(library, "vj_array_push"));
    auto array_len = reinterpret_cast<ArrayLenFn>(GetProcAddress(library, "vj_array_len"));
    auto array_is = reinterpret_cast<ArrayIsFn>(GetProcAddress(library, "vj_array_is_handle"));
    auto array_get = reinterpret_cast<ArrayGetFn>(GetProcAddress(library, "vj_array_get_at"));
    auto box_any = reinterpret_cast<BoxAnyFn>(GetProcAddress(library, "vj_box_any_value_bits"));
    auto object_new_typed = reinterpret_cast<ObjectNewTypedFn>(GetProcAddress(library, "vj_rt_object_new_typed"));
    auto object_set_name = reinterpret_cast<ObjectSetNameFn>(GetProcAddress(library, "vj_rt_object_set_field_name"));
    auto object_set = reinterpret_cast<ObjectSetFn>(GetProcAddress(library, "vj_rt_object_set_field"));
    auto object_field_count = reinterpret_cast<ObjectFieldCountFn>(GetProcAddress(library, "vj_rt_object_field_count"));
    auto object_type_id = reinterpret_cast<ObjectTypeIdFn>(GetProcAddress(library, "vj_rt_object_type_id"));
    auto object_get = reinterpret_cast<ObjectGetFn>(GetProcAddress(library, "vj_rt_object_get_field"));
    auto object_get_name = reinterpret_cast<ObjectGetNameFn>(GetProcAddress(library, "vj_rt_object_get_field_name"));
    auto budget_set = reinterpret_cast<BudgetSetFn>(GetProcAddress(library, "vj_l5_native_budget_set"));
    auto cancel_flag_set = reinterpret_cast<CancelFlagSetFn>(GetProcAddress(library, "vj_l5_native_cancel_flag_set"));
    auto instruction_count = reinterpret_cast<InstructionCountFn>(GetProcAddress(library, "vj_l5_native_instruction_count"));
    auto allocation_budget_set = reinterpret_cast<void (*)(uint64_t)>(GetProcAddress(library, "vj_l5_native_allocation_budget_set"));
    auto allocation_count_reset = reinterpret_cast<void (*)(void)>(GetProcAddress(library, "vj_l5_native_allocation_count_reset"));
    auto allocation_limit_exceeded = reinterpret_cast<bool (*)(void)>(GetProcAddress(library, "vj_l5_native_allocation_limit_exceeded"));
    if (!entry) { FreeLibrary(library); return 71; }
#else
#if defined(__APPLE__)
    /* macOS exposes RLIMIT_RSS but rejects lowering RLIMIT_AS on supported
     * hosts; the parent remains responsible for RSS enforcement. */
    (void)set_limit(RLIMIT_RSS, max_memory);
#else
    if (!set_limit(RLIMIT_AS, max_memory)) return 65;
#endif
    const uint64_t cpu_seconds = (max_wall_time_ms + 999) / 1000;
    if (!set_limit(RLIMIT_CPU, cpu_seconds)) return 66;
    void* library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!library) return 70;
    void* entry = dlsym(library, "__vj_l5_entry");
    auto create_string = reinterpret_cast<StringCreateFn>(dlsym(library, "vj_string_from_bytes"));
    auto string_data = reinterpret_cast<StringDataFn>(dlsym(library, "vj_native_string_data"));
    auto string_length = reinterpret_cast<StringLengthFn>(dlsym(library, "vj_native_string_length"));
    auto array_new = reinterpret_cast<ArrayNewFn>(dlsym(library, "vj_array_new"));
    auto array_push = reinterpret_cast<ArrayPushFn>(dlsym(library, "vj_array_push"));
    auto array_len = reinterpret_cast<ArrayLenFn>(dlsym(library, "vj_array_len"));
    auto array_is = reinterpret_cast<ArrayIsFn>(dlsym(library, "vj_array_is_handle"));
    auto array_get = reinterpret_cast<ArrayGetFn>(dlsym(library, "vj_array_get_at"));
    auto box_any = reinterpret_cast<BoxAnyFn>(dlsym(library, "vj_box_any_value_bits"));
    auto object_new_typed = reinterpret_cast<ObjectNewTypedFn>(dlsym(library, "vj_rt_object_new_typed"));
    auto object_set_name = reinterpret_cast<ObjectSetNameFn>(dlsym(library, "vj_rt_object_set_field_name"));
    auto object_set = reinterpret_cast<ObjectSetFn>(dlsym(library, "vj_rt_object_set_field"));
    auto object_field_count = reinterpret_cast<ObjectFieldCountFn>(dlsym(library, "vj_rt_object_field_count"));
    auto object_type_id = reinterpret_cast<ObjectTypeIdFn>(dlsym(library, "vj_rt_object_type_id"));
    auto object_get = reinterpret_cast<ObjectGetFn>(dlsym(library, "vj_rt_object_get_field"));
    auto object_get_name = reinterpret_cast<ObjectGetNameFn>(dlsym(library, "vj_rt_object_get_field_name"));
    auto budget_set = reinterpret_cast<BudgetSetFn>(dlsym(library, "vj_l5_native_budget_set"));
    auto cancel_flag_set = reinterpret_cast<CancelFlagSetFn>(dlsym(library, "vj_l5_native_cancel_flag_set"));
    auto instruction_count = reinterpret_cast<InstructionCountFn>(dlsym(library, "vj_l5_native_instruction_count"));
    auto allocation_budget_set = reinterpret_cast<void (*)(uint64_t)>(dlsym(library, "vj_l5_native_allocation_budget_set"));
    auto allocation_count_reset = reinterpret_cast<void (*)(void)>(dlsym(library, "vj_l5_native_allocation_count_reset"));
    auto allocation_limit_exceeded = reinterpret_cast<bool (*)(void)>(dlsym(library, "vj_l5_native_allocation_limit_exceeded"));
    if (!entry) { dlclose(library); return 71; }
#endif
    if (!budget_set || !cancel_flag_set || !instruction_count ||
        !allocation_budget_set || !allocation_count_reset || !allocation_limit_exceeded) {
#ifdef _WIN32
        FreeLibrary(library);
#else
        dlclose(library);
#endif
        return 74;
    }
    budget_set(max_instructions);
    allocation_budget_set(max_allocations);
#ifdef _WIN32
    cancel_file = CreateFileA(cancel_path, GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (cancel_file == INVALID_HANDLE_VALUE) {
        FreeLibrary(library);
        return 75;
    }
    cancel_mapping_handle = CreateFileMappingA(cancel_file, nullptr, PAGE_READONLY, 0, 1,
                                               nullptr);
    if (!cancel_mapping_handle) {
        CloseHandle(cancel_file);
        FreeLibrary(library);
        return 75;
    }
    cancel_mapping = MapViewOfFile(cancel_mapping_handle, FILE_MAP_READ, 0, 0, 1);
    if (!cancel_mapping) {
        CloseHandle(cancel_mapping_handle);
        CloseHandle(cancel_file);
        FreeLibrary(library);
        return 75;
    }
    cancel_flag_set(static_cast<const volatile uint8_t*>(cancel_mapping));
    auto close_cancel_mapping = [&]() {
        if (cancel_mapping) UnmapViewOfFile(cancel_mapping);
        if (cancel_mapping_handle) CloseHandle(cancel_mapping_handle);
        if (cancel_file != INVALID_HANDLE_VALUE) CloseHandle(cancel_file);
        cancel_mapping = nullptr;
        cancel_mapping_handle = nullptr;
        cancel_file = INVALID_HANDLE_VALUE;
    };
#else
    const int cancel_fd = open(cancel_path, O_RDWR);
    if (cancel_fd < 0 || ftruncate(cancel_fd, 1) != 0) {
        if (cancel_fd >= 0) close(cancel_fd);
        dlclose(library);
        return 75;
    }
    void* cancel_mapping = mmap(nullptr, 1, PROT_READ | PROT_WRITE, MAP_SHARED,
                                cancel_fd, 0);
    close(cancel_fd);
    if (cancel_mapping == MAP_FAILED) {
        dlclose(library);
        return 75;
    }
    cancel_flag_set(static_cast<const volatile uint8_t*>(cancel_mapping));
#endif
    VjValue arguments[MAX_ARGS]{};
    if (!load_arguments(input_path, arguments, static_cast<size_t>(parsed_arg_count), create_string,
                        array_new, array_push, box_any, object_new_typed, object_set_name,
                        object_set)) {
#ifdef _WIN32
        close_cancel_mapping();
        FreeLibrary(library);
#else
        munmap(cancel_mapping, 1);
        dlclose(library);
#endif
        return 72;
    }
    allocation_count_reset();
    VjValue value{};
    if (parsed_return_kind == 1) {
        value = string_value(invoke_string_entry(reinterpret_cast<void*>(entry), arguments,
                                                  static_cast<size_t>(parsed_arg_count)));
    } else {
        value = invoke_entry(reinterpret_cast<void*>(entry), arguments,
                             static_cast<size_t>(parsed_arg_count));
    }
    if (allocation_limit_exceeded()) {
#ifdef _WIN32
        close_cancel_mapping();
        FreeLibrary(library);
#else
        munmap(cancel_mapping, 1);
        dlclose(library);
#endif
        return 76;
    }
    /* Result serialization is host/worker transport work, not user execution;
     * stop charging the execution allocation budget after the entry returns. */
    allocation_budget_set(UINT64_MAX);
    const bool written = write_result(result_path, value, string_data, string_length,
                                      array_len, array_get, array_is, object_field_count, object_type_id,
                                      object_get, object_get_name, static_cast<uint8_t>(parsed_return_kind),
                                      instruction_count());
#ifdef _WIN32
    close_cancel_mapping();
    FreeLibrary(library);
#else
    munmap(cancel_mapping, 1);
    dlclose(library);
#endif
    return written ? 0 : 73;
}
