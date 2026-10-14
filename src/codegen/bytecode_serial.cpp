/**
 * @file bytecode_serial.cpp
 * @brief VJ Language Bytecode Serialization and Deserialization
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/bytecode.hpp"
#include "call_type_graph.hpp"
#include "vj/bytecode_impl.hpp"
#include "vj/types.hpp"
#include "vj/bytecode_serial_impl.hpp"
#include "vj/runtime/startup_trace_impl.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <vector>
#if defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#define bc_module_add_initializer bc_module_add_initializer_impl
#define bc_metadata_validate bc_metadata_validate_impl
#define bc_metadata_validate_authenticated bc_metadata_validate_authenticated_impl
#define bc_metadata_profile bc_metadata_profile_impl
#define bc_metadata_identity bc_metadata_identity_impl
#define bc_serialize bc_serialize_impl
#define bc_write_file bc_write_file_impl
#define bc_deserialize bc_deserialize_impl
#define bc_deserialize_with_backing bc_deserialize_with_backing_impl
#define bc_deserialize_with_backing_verified bc_deserialize_with_backing_verified_impl
#define bc_read_file bc_read_file_impl
#define bc_read_file_verified bc_read_file_verified_impl
#define bc_module_add_async_resume_point bc_module_add_async_resume_point_impl
#define bc_bytecode_last_error bc_bytecode_last_error_impl
#define vj_metadata_register_bytecode_file vj_metadata_register_bytecode_file_impl

namespace vj::codegen {

namespace {

constexpr uint32_t kNativeTierInputMarker = 0x564A4E54U; // "VJNT"
constexpr uint32_t kStartupExecutionIndexMarker = 0x564A5849U; // "VJXI"
constexpr uint32_t kStartupExecutionIndexVersion = 1;
constexpr size_t kStartupExecutionIndexRecordSize = 16;

thread_local char g_bc_bytecode_last_error[256] = {};

using StartupDeserializeClock = std::chrono::steady_clock;

void trace_deserialize_phase(const char* phase,
                             StartupDeserializeClock::time_point started,
                             StartupDeserializeClock::time_point* previous) {
    if (std::getenv("VJ_STARTUP_TRACE_FILE")) {
        const auto now = StartupDeserializeClock::now();
        const double cumulative = std::chrono::duration<double, std::milli>(
            now - started).count();
        const double exclusive = std::chrono::duration<double, std::milli>(
            now - (previous ? *previous : started)).count();
        vj::runtime::startup_trace_process_phase(
            phase, cumulative, exclusive, "bytecode-deserialize");
        if (previous) *previous = now;
    }
}

void set_bc_bytecode_error(const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(g_bc_bytecode_last_error, sizeof(g_bc_bytecode_last_error), format, arguments);
    va_end(arguments);
}

bool parse_startup_index_number(std::string_view text, uint32_t* value) {
    if (!value || text.empty()) return false;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), *value);
    return result.ec == std::errc() && result.ptr == text.data() + text.size();
}

bool restore_artifact_source_identity(BCModule* module) {
    if (!module || module->source_file || module->artifact_manifest_size == 0 ||
        !module->artifact_manifest) {
        return true;
    }
    const std::string_view manifest(
        reinterpret_cast<const char*>(module->artifact_manifest),
        module->artifact_manifest_size);
    constexpr std::string_view prefix = "entry\t";
    const size_t start = manifest.find(prefix);
    if (start == std::string_view::npos) return true;
    const size_t value_start = start + prefix.size();
    const size_t end = manifest.find('\n', value_start);
    const size_t value_end = end == std::string_view::npos ? manifest.size() : end;
    if (value_end <= value_start) return true;
    const std::string path(manifest.substr(value_start, value_end - value_start));
    module->source_file = vj_heap_strdup(path.c_str());
    return module->source_file != nullptr;
}

bool startup_function_is_eager(const BCModule* module, const BCFuncDef& function,
                               uint32_t eager) {
    if (eager > 1 || function.code_offset > module->code_size ||
        function.code_size > module->code_size - function.code_offset) {
        return false;
    }
    // A zero-sized non-native entry is a declaration/placeholder and has no
    // eager body to authenticate. It may remain a deferred empty entry, but it
    // must never be advertised as an eager executable body.
    if (function.code_size == 0 && (function.flags & BC_FUNC_FLAG_NATIVE) == 0) {
        return eager == 0;
    }
    return true;
}

bool read_startup_execution_index(const BCModule* module,
                                  std::vector<uint8_t>* eager_out) {
    if (!module || !eager_out || !module->startup_execution_index ||
        module->startup_execution_index_size < 8) {
        return false;
    }
    const uint8_t* data = module->startup_execution_index;
    const size_t size = module->startup_execution_index_size;
    const auto read_u32 = [](const uint8_t* value) -> uint32_t {
        return static_cast<uint32_t>(value[0]) |
               (static_cast<uint32_t>(value[1]) << 8U) |
               (static_cast<uint32_t>(value[2]) << 16U) |
               (static_cast<uint32_t>(value[3]) << 24U);
    };
    const uint32_t version = read_u32(data);
    const uint32_t function_count = read_u32(data + 4);
    if (version != kStartupExecutionIndexVersion ||
        function_count != module->func_table.count ||
        function_count > (std::numeric_limits<size_t>::max() - 8U) /
                             kStartupExecutionIndexRecordSize ||
        size != 8U + static_cast<size_t>(function_count) *
                         kStartupExecutionIndexRecordSize) {
        return false;
    }
    eager_out->assign(function_count, 0);
    for (uint32_t index = 0; index < function_count; ++index) {
        const uint8_t* record = data + 8U +
            static_cast<size_t>(index) * kStartupExecutionIndexRecordSize;
        const uint32_t offset = read_u32(record);
        const uint32_t code_size = read_u32(record + 4);
        const uint32_t eager = read_u32(record + 8);
        const uint32_t reserved = read_u32(record + 12);
        if (reserved != 0 || !startup_function_is_eager(
                                  module, module->func_table.functions[index], eager)) {
            return false;
        }
        const BCFuncDef& function = module->func_table.functions[index];
        if (offset != function.code_offset || code_size != function.code_size) {
            return false;
        }
        (*eager_out)[index] = static_cast<uint8_t>(eager);
    }
    return true;
}

bool startup_function_selected_eager(const BCModule* module, size_t function_index) {
    const BCFuncDef& function = module->func_table.functions[function_index];
    bool eager = function_index == module->entry_function_index;
    const BCConstant* name_constant = bc_const_get(module, function.name_idx);
    const char* function_name = name_constant
        ? bc_const_get_string(module, name_constant) : nullptr;
    if (function_name &&
        (std::strcmp(function_name, "__vj_deserialize_main") == 0 ||
         std::strcmp(function_name, "__vj_prepare") == 0 ||
         std::strcmp(function_name, "__vj_init") == 0 ||
         std::strcmp(function_name, "main") == 0)) {
        eager = true;
    }
    for (size_t initializer = 0; !eager && initializer < module->initializer_count;
         ++initializer) {
        eager = module->initializer_function_indices &&
                module->initializer_function_indices[initializer] == function_index;
    }
    return eager || (function.flags & BC_FUNC_FLAG_NATIVE) != 0;
}

} // namespace

// ============================================================================
// Serialization Helpers
// ============================================================================

struct ByteBuffer {
    uint8_t* data;
    size_t size;
    size_t capacity;
    bool error;
};

static void buffer_init(ByteBuffer* buf) {
    buf->data = nullptr;
    buf->size = 0;
    buf->capacity = 0;
    buf->error = false;
}

static void buffer_free(ByteBuffer* buf) {
    vj_heap_free(buf->data);
    buf->data = nullptr;
    buf->size = 0;
    buf->capacity = 0;
}

static bool buffer_grow(ByteBuffer* buf, size_t needed) {
    if (buf->size + needed <= buf->capacity) return true;
    
    size_t new_cap = buf->capacity ? buf->capacity * 2 : 4096;
    while (new_cap < buf->size + needed) {
        new_cap *= 2;
    }
    
    uint8_t* new_data = static_cast<uint8_t*>(vj_heap_realloc(buf->data, new_cap));
    if (!new_data) {
        buf->error = true;
        return false;
    }
    
    buf->data = new_data;
    buf->capacity = new_cap;
    return true;
}

static void buffer_write_u8(ByteBuffer* buf, uint8_t value) {
    if (!buffer_grow(buf, 1)) return;
    buf->data[buf->size++] = value;
}

static void buffer_write_u16(ByteBuffer* buf, uint16_t value) {
    if (!buffer_grow(buf, 2)) return;
    buf->data[buf->size++] = (uint8_t)(value & 0xFF);
    buf->data[buf->size++] = (uint8_t)(value >> 8);
}

static void buffer_write_u32(ByteBuffer* buf, uint32_t value) {
    if (!buffer_grow(buf, 4)) return;
    buf->data[buf->size++] = (uint8_t)(value & 0xFF);
    buf->data[buf->size++] = (uint8_t)((value >> 8) & 0xFF);
    buf->data[buf->size++] = (uint8_t)((value >> 16) & 0xFF);
    buf->data[buf->size++] = (uint8_t)(value >> 24);
}

static void buffer_write_u64(ByteBuffer* buf, uint64_t value) {
    buffer_write_u32(buf, (uint32_t)(value & 0xFFFFFFFF));
    buffer_write_u32(buf, (uint32_t)(value >> 32));
}

static void buffer_write_bytes(ByteBuffer* buf, const void* data, size_t len) {
    if (!buffer_grow(buf, len)) return;
    memcpy(buf->data + buf->size, data, len);
    buf->size += len;
}

// ============================================================================
// Deserialization Helpers
// ============================================================================

struct ByteReader {
    const uint8_t* data;
    size_t size;
    size_t pos;
    bool error;
};

static void reader_init(ByteReader* reader, const uint8_t* data, size_t size) {
    reader->data = data;
    reader->size = size;
    reader->pos = 0;
    reader->error = false;
}

static bool reader_remaining(ByteReader* reader, size_t needed) {
    if (reader->pos + needed > reader->size) {
        reader->error = true;
        return false;
    }
    return true;
}

static uint8_t reader_read_u8(ByteReader* reader) {
    if (!reader_remaining(reader, 1)) return 0;
    return reader->data[reader->pos++];
}

static uint16_t reader_read_u16(ByteReader* reader) {
    if (!reader_remaining(reader, 2)) return 0;
    uint16_t const value =
        reader->data[reader->pos] | ((uint16_t)reader->data[reader->pos + 1] << 8);
    reader->pos += 2;
    return value;
}

static uint32_t reader_read_u32(ByteReader* reader) {
    if (!reader_remaining(reader, 4)) return 0;
    uint32_t const value = reader->data[reader->pos] |
                           ((uint32_t)reader->data[reader->pos + 1] << 8) |
                           ((uint32_t)reader->data[reader->pos + 2] << 16) |
                           ((uint32_t)reader->data[reader->pos + 3] << 24);
    reader->pos += 4;
    return value;
}

static uint64_t reader_read_u64(ByteReader* reader) {
    uint32_t const low = reader_read_u32(reader);
    uint32_t const high = reader_read_u32(reader);
    return ((uint64_t)high << 32) | low;
}

static void reader_read_bytes(ByteReader* reader, void* dest, size_t len) {
    if (!reader_remaining(reader, len)) return;
    memcpy(dest, reader->data + reader->pos, len);
    reader->pos += len;
}

static bool metadata_reader_skip_string(ByteReader* reader) {
    uint32_t const length = reader_read_u32(reader);
    if (reader->error || !reader_remaining(reader, length)) return false;
    reader->pos += length;
    return true;
}

static bool metadata_reader_string_view(ByteReader* reader, std::string_view* out) {
    const uint32_t length = reader_read_u32(reader);
    if (reader->error || !reader_remaining(reader, length)) return false;
    *out = {reinterpret_cast<const char*>(reader->data + reader->pos), length};
    reader->pos += length;
    return true;
}

static uint64_t calculate_metadata_identity(const uint8_t* data, size_t size) {
    uint64_t hash = 1469598103934665603ULL;
    for (size_t index = 0; index < size; index++) {
        if (index >= 12 && index < 20) continue;
        hash ^= data[index];
        hash *= 1099511628211ULL;
    }
    return hash;
}

static bool bc_metadata_validate_internal(const uint8_t* data, size_t size,
                                          bool verify_identity,
                                          BCMetadataTypeOriginVisitor visitor = nullptr,
                                          void* visitor_context = nullptr) {
    if (!data || size < 24) return false;
    ByteReader reader;
    reader_init(&reader, data, size);
    if (reader_read_u32(&reader) != BC_METADATA_MAGIC ||
        reader_read_u32(&reader) != BC_METADATA_VERSION) {
        return false;
    }
    uint8_t const profile = reader_read_u8(&reader);
    (void)reader_read_u8(&reader);
    (void)reader_read_u8(&reader);
    (void)reader_read_u8(&reader);
    uint64_t const stored_identity = reader_read_u64(&reader);
    if (profile == BC_METADATA_PROFILE_CONTRACT) {
        if (size != 24 || stored_identity == 0 || data[9] != 0 || data[10] != 0 ||
            data[11] != 0) return false;
        uint32_t const type_count = reader_read_u32(&reader);
        return !reader.error && type_count <= BC_MAX_CONSTANTS &&
               reader.pos == size;
    }
    if (profile > BC_METADATA_PROFILE_FULL || stored_identity == 0 ||
        (verify_identity && stored_identity != calculate_metadata_identity(data, size))) {
        return false;
    }
    uint32_t const type_count = reader_read_u32(&reader);
    uint32_t const function_count = reader_read_u32(&reader);
    uint32_t const export_count = reader_read_u32(&reader);
    std::string_view module_path;
    if (type_count > BC_MAX_CONSTANTS || function_count > BC_MAX_FUNCTIONS ||
        export_count > BC_MAX_FUNCTIONS || reader.error ||
        !metadata_reader_string_view(&reader, &module_path)) {
        return false;
    }
    for (uint32_t i = 0; i < type_count; i++) {
        // Canonical graph IDs are dense and one-based. Checking the declared
        // IDs makes reference bounds meaningful, including forward/cyclic edges.
        if (reader_read_u32(&reader) != i + 1) return false;
        const uint8_t kind = reader_read_u8(&reader);
        if (kind >= VJ_TYPE_COUNT) return false;
        (void)reader_read_u32(&reader);
        std::string_view type_name;
        std::string_view origin;
        if (!metadata_reader_string_view(&reader, &type_name) ||
            !metadata_reader_string_view(&reader, &origin)) return false;
        const uint8_t has_declaration_offset = reader_read_u8(&reader);
        const uint64_t declaration_offset = reader_read_u64(&reader);
        if (reader.error || has_declaration_offset > 1 ||
            origin.empty() != (has_declaration_offset == 0) ||
            (has_declaration_offset == 0 && declaration_offset != 0)) return false;
        // Derived type graph edges (element, key, value, parent).
        // Zero is an unresolved edge, not an implicit Any descriptor.
        const uint32_t element_type_id = reader_read_u32(&reader);
        const uint32_t key_type_id = reader_read_u32(&reader);
        const uint32_t value_type_id = reader_read_u32(&reader);
        const uint32_t parent_type_id = reader_read_u32(&reader);
        if (element_type_id > type_count || key_type_id > type_count ||
            value_type_id > type_count || parent_type_id > type_count) return false;
        uint32_t const parent_count = reader_read_u32(&reader);
        if (parent_count > BC_MAX_CONSTANTS) return false;
        for (uint32_t parent = 0; parent < parent_count; parent++) {
            if (reader_read_u32(&reader) > type_count) return false;
        }
        if (profile == BC_METADATA_PROFILE_FULL) {
            (void)reader_read_u32(&reader);
            (void)reader_read_u32(&reader);
            (void)reader_read_u32(&reader);
            (void)reader_read_u32(&reader);
            (void)reader_read_u32(&reader);
            (void)reader_read_u32(&reader);
        }
        uint32_t const field_count = reader_read_u32(&reader);
        if (field_count > BC_MAX_CONSTANTS) return false;
        for (uint32_t field = 0; field < field_count; field++) {
            if (!metadata_reader_skip_string(&reader)) return false;
            if (reader_read_u32(&reader) > type_count) return false;
            (void)reader_read_u32(&reader);
            if (profile == BC_METADATA_PROFILE_FULL) {
                if (!metadata_reader_skip_string(&reader)) return false;
                uint8_t const default_kind = reader_read_u8(&reader);
                switch (default_kind) {
                    case VJ_FIELD_DEFAULT_BOOL:
                    case VJ_FIELD_DEFAULT_INT:
                    case VJ_FIELD_DEFAULT_FLOAT:
                        (void)reader_read_u64(&reader);
                        break;
                    case VJ_FIELD_DEFAULT_STRING:
                        if (!metadata_reader_skip_string(&reader)) return false;
                        break;
                    default:
                        break;
                }
                (void)reader_read_u32(&reader);
                (void)reader_read_u32(&reader);
                (void)reader_read_u32(&reader);
                (void)reader_read_u32(&reader);
            }
        }
        uint32_t const method_count = reader_read_u32(&reader);
        if (method_count > BC_MAX_FUNCTIONS) return false;
        for (uint32_t method = 0; method < method_count; method++) {
            if (!metadata_reader_skip_string(&reader)) return false;
            (void)reader_read_u32(&reader);
            (void)reader_read_u8(&reader);
            (void)reader_read_u32(&reader);
        }
        uint32_t const generic_count = reader_read_u32(&reader);
        if (generic_count > BC_MAX_CONSTANTS) return false;
        for (uint32_t parameter = 0; parameter < generic_count; parameter++) {
            if (!metadata_reader_skip_string(&reader)) return false;
            if (reader_read_u32(&reader) > type_count ||
                reader_read_u32(&reader) > type_count) return false;
        }
        uint32_t const applied_count = reader_read_u32(&reader);
        if (applied_count > BC_MAX_CONSTANTS) return false;
        const uint8_t* applied_argument_ids_le = reader.data + reader.pos;
        for (uint32_t argument = 0; argument < applied_count; argument++) {
            if (reader_read_u32(&reader) > type_count) return false;
        }
        uint32_t const variant_count = reader_read_u32(&reader);
        if (variant_count > BC_MAX_CONSTANTS) return false;
        for (uint32_t variant = 0; variant < variant_count; variant++) {
            if (!metadata_reader_skip_string(&reader)) return false;
            uint32_t const payload_count = reader_read_u32(&reader);
            if (payload_count > BC_MAX_CONSTANTS) return false;
            for (uint32_t payload = 0; payload < payload_count; payload++) {
                if (reader_read_u32(&reader) > type_count) return false;
            }
            (void)reader_read_u32(&reader);
        }
        if (profile == BC_METADATA_PROFILE_FULL && !metadata_reader_skip_string(&reader)) {
            return false;
        }
        if (visitor && !visitor(BCMetadataTypeOriginView{
                            module_path, type_name, origin, declaration_offset,
                            i + 1, element_type_id, key_type_id, value_type_id,
                            parent_type_id, applied_count, applied_argument_ids_le,
                            kind, has_declaration_offset != 0}, visitor_context)) {
            return false;
        }
    }
    for (uint32_t i = 0; i < function_count; i++) {
        (void)reader_read_u32(&reader);
        (void)reader_read_u32(&reader);
        (void)reader_read_u8(&reader);
        if (!metadata_reader_skip_string(&reader) ||
            !metadata_reader_skip_string(&reader)) {
            return false;
        }
        if (reader_read_u32(&reader) > type_count) return false;
        if (profile == BC_METADATA_PROFILE_FULL) {
            (void)reader_read_u32(&reader);
            (void)reader_read_u32(&reader);
            (void)reader_read_u32(&reader);
            (void)reader_read_u32(&reader);
            (void)reader_read_u32(&reader);
            (void)reader_read_u32(&reader);
        }
        uint32_t const parameter_count = reader_read_u32(&reader);
        if (parameter_count > BC_MAX_ARGS) return false;
        for (uint32_t parameter = 0; parameter < parameter_count; parameter++) {
            if (!metadata_reader_skip_string(&reader)) return false;
            if (reader_read_u32(&reader) > type_count) return false;
            (void)reader_read_u32(&reader);
            uint8_t const default_kind = reader_read_u8(&reader);
            switch (default_kind) {
                case VJ_FUNCTION_DEFAULT_BOOL:
                case VJ_FUNCTION_DEFAULT_INT:
                case VJ_FUNCTION_DEFAULT_FLOAT:
                    (void)reader_read_u64(&reader);
                    break;
                case VJ_FUNCTION_DEFAULT_STRING:
                    if (!metadata_reader_skip_string(&reader)) return false;
                    break;
                default:
                    break;
            }
            if (profile == BC_METADATA_PROFILE_FULL) {
                (void)reader_read_u32(&reader);
                (void)reader_read_u32(&reader);
                (void)reader_read_u32(&reader);
                (void)reader_read_u32(&reader);
            }
        }
        if (profile == BC_METADATA_PROFILE_FULL) {
            uint32_t const capture_count = reader_read_u32(&reader);
            if (capture_count > BC_MAX_CONSTANTS) return false;
            for (uint32_t capture = 0; capture < capture_count; capture++) {
                if (!metadata_reader_skip_string(&reader)) return false;
                if (reader_read_u32(&reader) > type_count) return false;
            }
        }
        if (profile == BC_METADATA_PROFILE_FULL && !metadata_reader_skip_string(&reader)) {
            return false;
        }
    }
    for (uint32_t i = 0; i < export_count; i++) {
        if (!metadata_reader_skip_string(&reader)) return false;
        (void)reader_read_u8(&reader);
        if (reader_read_u32(&reader) > type_count) return false;
        (void)reader_read_u32(&reader);
        if (!metadata_reader_skip_string(&reader) ||
            !metadata_reader_skip_string(&reader) ||
            !metadata_reader_skip_string(&reader)) return false;
    }
    if (profile == BC_METADATA_PROFILE_FULL) {
        if (!metadata_reader_skip_string(&reader)) return false;
        uint32_t const snapshot_size = reader_read_u32(&reader);
        (void)reader_read_u64(&reader);
        if (snapshot_size > BC_MAX_EMBEDDED_SOURCE_SNAPSHOT_SIZE ||
            !reader_remaining(&reader, snapshot_size)) return false;
        reader.pos += snapshot_size;
        if (!metadata_reader_skip_string(&reader)) return false;
        uint32_t const debug_count = reader_read_u32(&reader);
        if (debug_count > BC_MAX_FUNCTIONS) return false;
        for (uint32_t debug = 0; debug < debug_count; debug++) {
            (void)reader_read_u32(&reader);
            uint32_t const line_count = reader_read_u32(&reader);
            if (line_count > BC_MAX_CONSTANTS) return false;
            for (uint32_t line = 0; line < line_count; line++) {
                (void)reader_read_u32(&reader);
                (void)reader_read_u32(&reader);
            }
            uint32_t const local_count = reader_read_u32(&reader);
            if (local_count > BC_MAX_CONSTANTS) return false;
            for (uint32_t local = 0; local < local_count; local++) {
                if (!metadata_reader_skip_string(&reader)) return false;
                (void)reader_read_u16(&reader);
                (void)reader_read_u16(&reader);
                if (reader_read_u32(&reader) > type_count) return false;
                (void)reader_read_u32(&reader);
                (void)reader_read_u32(&reader);
            }
        }
    }
    return !reader.error && reader.pos == reader.size;
}

bool bc_metadata_validate(const uint8_t* data, size_t size) {
    return bc_metadata_validate_internal(data, size, true);
}

bool bc_metadata_visit_type_origins_impl(const uint8_t* data, size_t size,
                                         BCMetadataTypeOriginVisitor visitor,
                                         void* context) {
    return visitor && bc_metadata_validate_internal(data, size, true, visitor, context);
}

bool bc_metadata_validate_authenticated(const uint8_t* data, size_t size) {
    return bc_metadata_validate_internal(data, size, false);
}

BCMetadataProfile bc_metadata_profile(const uint8_t* data, size_t size) {
    if (!bc_metadata_validate(data, size)) return BC_METADATA_PROFILE_MINIMAL;
    return static_cast<BCMetadataProfile>(data[8]);
}

uint64_t bc_metadata_identity(const uint8_t* data, size_t size) {
    if (!bc_metadata_validate(data, size)) return 0;
    return static_cast<uint64_t>(data[12]) |
           (static_cast<uint64_t>(data[13]) << 8U) |
           (static_cast<uint64_t>(data[14]) << 16U) |
           (static_cast<uint64_t>(data[15]) << 24U) |
           (static_cast<uint64_t>(data[16]) << 32U) |
           (static_cast<uint64_t>(data[17]) << 40U) |
           (static_cast<uint64_t>(data[18]) << 48U) |
           (static_cast<uint64_t>(data[19]) << 56U);
}

// ============================================================================
// Checksum Calculation
// ============================================================================

static uint32_t calculate_checksum(const uint8_t* data, size_t size) {
#if defined(__APPLE__) && defined(__aarch64__) && defined(__clang__) && \
    __has_builtin(__builtin_arm_crc32b) && __has_builtin(__builtin_arm_crc32d)
    // Startup images already authenticate their complete bytecode payload at
    // the container boundary. Keep the per-function checksum for lazy-body
    // integrity and ordinary bytecode callers, but use the ARM CRC extension
    // on Apple Silicon so validation does not become a software bottleneck
    // during every process start.
    uint32_t crc = 0xFFFFFFFFU;
    while (size >= sizeof(uint64_t)) {
        uint64_t block = 0;
        std::memcpy(&block, data, sizeof(block));
        crc = __builtin_arm_crc32d(crc, block);
        data += sizeof(block);
        size -= sizeof(block);
    }
    while (size != 0) {
        crc = __builtin_arm_crc32b(crc, *data++);
        --size;
    }
    return ~crc;
#else
    // IEEE CRC32. The table-driven form is byte-for-byte compatible with the
    // previous bit-at-a-time implementation while avoiding eight branches per
    // byte during startup image validation, especially in Debug builds.
    static constexpr auto table = [] {
        std::array<uint32_t, 256> values{};
        for (uint32_t byte = 0; byte < values.size(); ++byte) {
            uint32_t crc = byte;
            for (int bit = 0; bit < 8; ++bit) {
                crc = (crc & 1U) ? (crc >> 1U) ^ 0xEDB88320U : crc >> 1U;
            }
            values[byte] = crc;
        }
        return values;
    }();

    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < size; i++) {
        crc = (crc >> 8U) ^ table[(crc ^ data[i]) & 0xFFU];
    }
    return ~crc;
#endif
}

// ============================================================================
// Serialization Implementation
// ============================================================================

static uint8_t* bc_serialize_with_mode(const BCModule* module, size_t* size_out,
                                       bool deployment_artifact,
                                       bool compact_contract_graphs,
                                       bool split_startup_bodies_override = false) {
    if (!module || !size_out) return nullptr;
    if (!validate_call_type_graph_references(module)) return nullptr;
    
    const bool split_startup_bodies = compact_contract_graphs || split_startup_bodies_override;
    std::vector<uint32_t> serialized_offsets(module->func_table.count, 0);
    std::vector<uint8_t> serialized_eager(module->func_table.count, 0);
    uint64_t serialized_code_size = 0;
    for (size_t index = 0; index < module->func_table.count; ++index) {
        const BCFuncDef& function = module->func_table.functions[index];
        if (function.code_offset > module->code_size ||
            function.code_size > module->code_size - function.code_offset ||
            (split_startup_bodies && serialized_code_size > UINT32_MAX)) {
            return nullptr;
        }
        if (split_startup_bodies) {
            serialized_offsets[index] = static_cast<uint32_t>(serialized_code_size);
            serialized_code_size += function.code_size;
        } else {
            // A normal bytecode module preserves its existing code buffer.
            // Function aliases may point at the same range, so summing every
            // function body would overstate the single code section and make
            // the following debug section unreadable.
            serialized_offsets[index] = function.code_offset;
        }
        serialized_eager[index] = split_startup_bodies &&
            startup_function_selected_eager(module, index) &&
            (function.code_size != 0 || (function.flags & BC_FUNC_FLAG_NATIVE) != 0)
            ? 1 : 0;
    }
    if (!split_startup_bodies) serialized_code_size = module->code_size;
    if (serialized_code_size > BC_MAX_CODE_SIZE) return nullptr;

    ByteBuffer buf;
    buffer_init(&buf);
    
    // === Write Header ===
    buffer_write_u32(&buf, BC_MAGIC);
    buffer_write_u8(&buf, BC_VERSION_MAJOR);
    buffer_write_u8(&buf, BC_VERSION_MINOR);
    buffer_write_u8(&buf, BC_VERSION_PATCH);
    const uint8_t serialized_flags = static_cast<uint8_t>(
        module->header.flags | (split_startup_bodies ? BC_FLAG_STARTUP_BODY_SLICES : 0));
    buffer_write_u8(&buf, serialized_flags);
    buffer_write_u32(&buf, 0);  // Placeholder for checksum
    buffer_write_u32(&buf, 0);  // Placeholder for file_size
    
    // === Write Constant Pool ===
    buffer_write_u32(&buf, (uint32_t)module->const_pool.count);
    buffer_write_u32(&buf, (uint32_t)module->const_pool.string_size);
    
    // Write constant entries
    for (size_t i = 0; i < module->const_pool.count; i++) {
        const BCConstant* c = &module->const_pool.entries[i];
        buffer_write_u8(&buf, c->type);
        
        switch (c->type) {
            case BC_TYPE_NULL:
            case BC_TYPE_BOOL:
            case BC_TYPE_I8:
                buffer_write_u8(&buf, (uint8_t)c->value.i64);
                break;
            case BC_TYPE_I16:
                buffer_write_u16(&buf, (uint16_t)c->value.i64);
                break;
            case BC_TYPE_I32:
                buffer_write_u32(&buf, (uint32_t)c->value.i64);
                break;
            case BC_TYPE_I64:
                buffer_write_u64(&buf, (uint64_t)c->value.i64);
                break;
            case BC_TYPE_F32:
                buffer_write_u32(&buf, *(uint32_t*)&c->value.f64);  // IEEE 754
                break;
            case BC_TYPE_F64:
                buffer_write_u64(&buf, *(uint64_t*)&c->value.f64);  // IEEE 754
                break;
            case BC_TYPE_STRING:
                buffer_write_u32(&buf, c->value.string.offset);
                buffer_write_u32(&buf, c->value.string.length);
                break;
            case BC_TYPE_NOMINAL_OBJECT:
                buffer_write_u64(&buf, c->value.nominal_object.graph_identity);
                buffer_write_u32(&buf, c->value.nominal_object.local_type_id);
                buffer_write_u32(&buf, c->value.nominal_object.schema_idx);
                break;
            default:
                buffer_write_u64(&buf, 0);
                break;
        }
    }
    
    // Write string table
    if (module->const_pool.string_size > 0) {
        buffer_write_bytes(&buf, module->const_pool.string_data, 
                          module->const_pool.string_size);
    }
    
    // === Write Function Table ===
    buffer_write_u32(&buf, (uint32_t)module->func_table.count);
    
    for (size_t i = 0; i < module->func_table.count; i++) {
        const BCFuncDef* f = &module->func_table.functions[i];
        const bool serializable_lazy_body =
            split_startup_bodies && f->reserved == BC_FUNC_BODY_LAZY;
        if (f->reserved != BC_FUNC_BODY_READY && !serializable_lazy_body) {
            set_bc_bytecode_error("cannot serialize a module with lazy or failed function bodies");
            buffer_free(&buf);
            return nullptr;
        }
        buffer_write_u32(&buf, f->name_idx);
        buffer_write_u32(&buf, split_startup_bodies
            ? serialized_offsets[i] : f->code_offset);
        buffer_write_u32(&buf, f->code_size);
        buffer_write_u16(&buf, f->max_stack);
        buffer_write_u16(&buf, f->max_locals);
        buffer_write_u8(&buf, f->param_count);
        buffer_write_u8(&buf, f->return_type);
        buffer_write_u8(&buf, f->flags);
        buffer_write_u16(&buf, 0);  // Reserved/padding
        if (f->constraint_count > f->param_count ||
            (f->has_call_contract && f->constraint_owner_identity == 0) ||
            (!f->has_call_contract && f->constraint_count != 0) ||
            (f->constraint_count && !f->parameter_constraints) ||
            (f->has_call_contract && f->constraint_count != f->param_count)) {
            buffer_free(&buf);
            return nullptr;
        }
        buffer_write_u8(&buf, f->has_call_contract ? 1 : 0);
        buffer_write_u16(&buf, f->constraint_count);
        buffer_write_u64(&buf, f->constraint_owner_identity);
        for (size_t parameter = 0; parameter < f->constraint_count; ++parameter) {
            if (f->parameter_constraints[parameter].kind >= VJ_TYPE_COUNT) {
                buffer_free(&buf);
                return nullptr;
            }
            buffer_write_u32(&buf, f->parameter_constraints[parameter].type_id);
            buffer_write_u32(&buf, f->parameter_constraints[parameter].kind);
        }
        const BCHttpFrameContract& frame = f->http_frame_contract;
        if ((frame.flags & ~static_cast<uint8_t>(BC_HTTP_FRAME_REQUEST_READ |
                                                  BC_HTTP_FRAME_RESPONSE_TERMINAL |
                                                  BC_HTTP_FRAME_HELPER_PRESERVING)) != 0 ||
            (frame.flags != BC_HTTP_FRAME_CONTRACT_NONE && frame.version == 0) ||
            (frame.flags == BC_HTTP_FRAME_CONTRACT_NONE && frame.version != 0) ||
            (frame.flags != BC_HTTP_FRAME_CONTRACT_NONE &&
             ((frame.request_parameter != 0xFF &&
               frame.request_parameter >= f->param_count) ||
              (frame.response_parameter != 0xFF &&
               frame.response_parameter >= f->param_count) ||
              (frame.request_parameter != 0xFF && frame.response_parameter != 0xFF &&
               frame.request_parameter == frame.response_parameter) ||
              (frame.request_parameter == 0xFF && frame.response_parameter == 0xFF) ||
              frame.shape_id == 0 || frame.effect_identity == 0))) {
            buffer_free(&buf);
            return nullptr;
        }
        buffer_write_u8(&buf, frame.flags);
        buffer_write_u8(&buf, frame.request_parameter);
        buffer_write_u8(&buf, frame.response_parameter);
        buffer_write_u8(&buf, frame.version);
        buffer_write_u32(&buf, frame.shape_id);
        buffer_write_u64(&buf, frame.effect_identity);
    }
    
    // === Write Code Section ===
    buffer_write_u32(&buf, static_cast<uint32_t>(serialized_code_size));
    if (!split_startup_bodies) {
        if (module->code_size > 0) buffer_write_bytes(&buf, module->code, module->code_size);
    } else {
        uint32_t eager_count = 0;
        for (uint8_t eager : serialized_eager) eager_count += eager;
        buffer_write_u32(&buf, eager_count);
        for (size_t index = 0; index < module->func_table.count; ++index) {
            if (!serialized_eager[index]) continue;
            const BCFuncDef& function = module->func_table.functions[index];
            buffer_write_u32(&buf, static_cast<uint32_t>(index));
            buffer_write_u32(&buf, serialized_offsets[index]);
            buffer_write_u32(&buf, function.code_size);
            if (function.code_size > 0) {
                buffer_write_bytes(&buf, module->code + function.code_offset,
                                   function.code_size);
            }
        }
    }
    
    // === Write Debug Info (Optional) ===
    // Standard and contract deployment artifacts are execution images. Keep
    // debug/source-position data out of that hot restore path; FULL metadata
    // remains the explicit reflection/debugging contract and retains the
    // legacy table for tools that request it.
    const bool include_debug_info = !deployment_artifact ||
                                    module->metadata_profile == BC_METADATA_PROFILE_FULL;
    buffer_write_u32(&buf, include_debug_info ? (uint32_t)module->debug_count : 0U);

    for (size_t i = 0; include_debug_info && i < module->debug_count; i++) {
        const BCDebugInfo* dbg = &module->debug_info[i];
        buffer_write_u32(&buf, dbg->func_idx);
        
        // Line info
        buffer_write_u32(&buf, (uint32_t)dbg->line_count);
        for (size_t j = 0; j < dbg->line_count; j++) {
            buffer_write_u32(&buf, dbg->lines[j].pc);
            buffer_write_u32(&buf, dbg->lines[j].line);
        }
        
        // Local info
        buffer_write_u32(&buf, (uint32_t)dbg->local_count);
        for (size_t j = 0; j < dbg->local_count; j++) {
            buffer_write_u32(&buf, dbg->locals[j].name_idx);
            buffer_write_u16(&buf, dbg->locals[j].slot);
            buffer_write_u16(&buf, dbg->locals[j].type_idx);
            buffer_write_u32(&buf, dbg->locals[j].start_pc);
            buffer_write_u32(&buf, dbg->locals[j].end_pc);
        }
    }

    // === Canonical Introspection Metadata (Optional) ===
    buffer_write_u32(&buf, static_cast<uint32_t>(module->metadata_size));
    if (module->metadata_size > 0) {
        buffer_write_bytes(&buf, module->metadata, module->metadata_size);
    }

    // === Linked Artifact Initializer Order (Optional) ===
    buffer_write_u32(&buf, static_cast<uint32_t>(module->initializer_count));
    for (size_t i = 0; i < module->initializer_count; i++) {
        const char* name = module->initializer_names[i];
        const size_t length = name ? strlen(name) : 0;
        if (length > BC_MAX_INITIALIZER_NAME_SIZE) {
            buffer_free(&buf);
            return nullptr;
        }
        buffer_write_u32(&buf, static_cast<uint32_t>(length));
        if (length > 0) buffer_write_bytes(&buf, name, length);
    }
    // Persist the resolved function-table indices next to the human-readable
    // names.  Resolution belongs to artifact production; a runtime host must
    // not scan the function table while bringing a linked application up.
    buffer_write_u32(&buf, static_cast<uint32_t>(module->initializer_count));
    for (size_t i = 0; i < module->initializer_count; i++) {
        const char* name = module->initializer_names[i];
        const uint32_t function_index = name ? bc_func_find(module, name) : UINT32_MAX;
        buffer_write_u32(&buf, function_index);
    }
    // The linker resolves the entry identity before serialization. Preserve
    // that exact function-table index; looking it up again by name is unsafe
    // for linked modules that contain multiple initializer/name aliases.
    const uint32_t entry_function_index =
        module->entry_function_index != UINT32_MAX
            ? module->entry_function_index
            : (bc_func_find(module, "__vj_init") != UINT32_MAX
                   ? bc_func_find(module, "__vj_init")
                   : bc_func_find(module, "main"));
    buffer_write_u32(&buf, entry_function_index);

    // A published linked application may carry an authenticated, relocatable
    // identity table. Startup images additionally carry their own versioned
    // execution index so single-file prepared images do not depend on an
    // outer linker manifest to describe function ranges.
    std::string startup_manifest;
    const uint8_t* artifact_manifest = module->artifact_manifest;
    size_t artifact_manifest_size = module->artifact_manifest_size;
    if (split_startup_bodies) {
        if (artifact_manifest_size > 0 && !artifact_manifest) {
            buffer_free(&buf);
            return nullptr;
        }
        startup_manifest.assign(reinterpret_cast<const char*>(artifact_manifest),
                                artifact_manifest_size);
        if (!startup_manifest.empty() && startup_manifest.back() != '\n') {
            startup_manifest.push_back('\n');
        }
        startup_manifest += "startup-index\t1\nstartup-function-count\t";
        startup_manifest += std::to_string(module->func_table.count);
        startup_manifest += "\n";
        for (size_t function_index = 0; function_index < module->func_table.count;
             ++function_index) {
            const BCFuncDef& function = module->func_table.functions[function_index];
            const bool eager = serialized_eager[function_index] != 0;
            startup_manifest += "startup-function\t";
            startup_manifest += std::to_string(function_index);
            startup_manifest += "\t";
            startup_manifest += std::to_string(serialized_offsets[function_index]);
            startup_manifest += "\t";
            startup_manifest += std::to_string(function.code_size);
            startup_manifest += "\t";
            startup_manifest += eager ? "1\n" : "0\n";
        }
        artifact_manifest = reinterpret_cast<const uint8_t*>(startup_manifest.data());
        artifact_manifest_size = startup_manifest.size();
    }
    if (artifact_manifest_size > BC_MAX_BYTECODE_FILE_SIZE ||
        artifact_manifest_size > UINT32_MAX ||
        (artifact_manifest_size > 0 && !artifact_manifest)) {
        buffer_free(&buf);
        return nullptr;
    }
    buffer_write_u32(&buf, static_cast<uint32_t>(artifact_manifest_size));
    if (artifact_manifest_size > 0) {
        buffer_write_bytes(&buf, artifact_manifest, artifact_manifest_size);
    }

    // Prepared startup artifacts carry a fixed-width execution index beside
    // the human-readable manifest.  The runtime can restore eagerness and
    // exact function ranges without allocating or scanning text.  Keep the
    // text form above for diagnostics and compatibility with older readers.
    if (split_startup_bodies) {
        const size_t function_count = module->func_table.count;
        if (function_count > UINT32_MAX ||
            function_count > (std::numeric_limits<size_t>::max() - 8U) /
                                 kStartupExecutionIndexRecordSize) {
            buffer_free(&buf);
            return nullptr;
        }
        const size_t index_size = 8U + function_count * kStartupExecutionIndexRecordSize;
        if (index_size > BC_MAX_BYTECODE_FILE_SIZE || index_size > UINT32_MAX) {
            buffer_free(&buf);
            return nullptr;
        }
        buffer_write_u32(&buf, kStartupExecutionIndexMarker);
        buffer_write_u32(&buf, static_cast<uint32_t>(index_size));
        buffer_write_u32(&buf, kStartupExecutionIndexVersion);
        buffer_write_u32(&buf, static_cast<uint32_t>(function_count));
        for (size_t function_index = 0; function_index < function_count;
             ++function_index) {
            const BCFuncDef& function = module->func_table.functions[function_index];
            buffer_write_u32(&buf, serialized_offsets[function_index]);
            buffer_write_u32(&buf, function.code_size);
            buffer_write_u32(&buf, serialized_eager[function_index]);
            buffer_write_u32(&buf, 0);
        }
    }

    // Keep portable native-tier input as an explicit, skippable extension.
    // Older readers see the following graph-count field only when no input is
    // attached; the marker is outside every valid graph-count range and lets
    // newer readers distinguish the extension without changing the base
    // bytecode version.
    if (module->native_tier_input_size > 0) {
        if (!module->native_tier_input ||
            module->native_tier_input_size > BC_MAX_BYTECODE_FILE_SIZE ||
            module->native_tier_input_size > UINT32_MAX) {
            buffer_free(&buf);
            return nullptr;
        }
        buffer_write_u32(&buf, kNativeTierInputMarker);
        buffer_write_u32(&buf, static_cast<uint32_t>(module->native_tier_input_size));
        buffer_write_bytes(&buf, module->native_tier_input,
                           module->native_tier_input_size);
    }
    buffer_write_u32(&buf, static_cast<uint32_t>(module->call_type_graph_count));
    // Deployment and startup images retain complete authenticated graph
    // records. Prepared state may contain typed application objects, so the
    // receiving process must be able to rebuild every descriptor referenced by
    // the restored object graph. Contract-only compaction remains available
    // for deployment modes that explicitly request it.
    for (size_t index = 0; index < module->call_type_graph_count; ++index) {
        const BCCallTypeGraph& graph = module->call_type_graphs[index];
        const BCMetadataProfile graph_profile =
            graph.data && graph.size >= 24 ? bc_metadata_profile(graph.data, graph.size)
                                           : BC_METADATA_PROFILE_MINIMAL;
        if (graph.size > BC_MAX_BYTECODE_FILE_SIZE || !graph.data || graph.size < 24 ||
            (compact_contract_graphs &&
             (graph_profile != BC_METADATA_PROFILE_STANDARD &&
              graph_profile != BC_METADATA_PROFILE_CONTRACT)) ||
            (!compact_contract_graphs &&
             bc_metadata_identity(graph.data, graph.size) != graph.identity)) {
            buffer_free(&buf);
            return nullptr;
        }
        if (compact_contract_graphs && graph_profile == BC_METADATA_PROFILE_CONTRACT) {
            buffer_write_u32(&buf, static_cast<uint32_t>(graph.size));
            buffer_write_bytes(&buf, graph.data, graph.size);
            continue;
        }
        if (!compact_contract_graphs) {
            buffer_write_u32(&buf, static_cast<uint32_t>(graph.size));
            buffer_write_bytes(&buf, graph.data, graph.size);
            continue;
        }
        uint32_t type_count = 0;
        for (size_t byte = 0; byte < 4; ++byte) {
            type_count |= uint32_t(graph.data[20 + byte]) << (byte * 8);
        }
        buffer_write_u32(&buf, 24);
        buffer_write_u32(&buf, BC_METADATA_MAGIC);
        buffer_write_u32(&buf, BC_METADATA_VERSION);
        buffer_write_u8(&buf, BC_METADATA_PROFILE_CONTRACT);
        buffer_write_u8(&buf, 0);
        buffer_write_u8(&buf, 0);
        buffer_write_u8(&buf, 0);
        buffer_write_u64(&buf, graph.identity);
        buffer_write_u32(&buf, type_count);
    }

    // Suspension boundaries are execution metadata. Keep them after the
    // graph section so older readers can still reject only when they require
    // an exact end-of-file check, while newer readers can restore them without
    // reparsing source or rediscovering await calls.
    buffer_write_u32(&buf, static_cast<uint32_t>(module->async_resume_point_count));
    for (size_t index = 0; index < module->async_resume_point_count; ++index) {
        const BCAsyncResumePoint& point = module->async_resume_points[index];
        if (point.function_index >= module->func_table.count ||
            point.suspend_offset >= point.resume_offset ||
            point.resume_offset > module->code_size) {
            buffer_free(&buf);
            return nullptr;
        }
        buffer_write_u32(&buf, point.function_index);
        const BCFuncDef& owner = module->func_table.functions[point.function_index];
        if (point.suspend_offset < owner.code_offset ||
            point.resume_offset > owner.code_offset + owner.code_size) {
            buffer_free(&buf);
            return nullptr;
        }
        const uint32_t owner_offset = split_startup_bodies
            ? serialized_offsets[point.function_index] : owner.code_offset;
        buffer_write_u32(&buf, owner_offset + point.suspend_offset - owner.code_offset);
        buffer_write_u32(&buf, owner_offset + point.resume_offset - owner.code_offset);
        buffer_write_u16(&buf, point.stack_depth);
        buffer_write_u16(&buf, point.local_count);
        buffer_write_u16(&buf, point.flags);
        buffer_write_u16(&buf, point.reserved);
    }

    if (split_startup_bodies) {
        uint32_t lazy_count = 0;
        for (size_t index = 0; index < module->func_table.count; ++index) {
            if (!serialized_eager[index] &&
                (module->func_table.functions[index].flags & BC_FUNC_FLAG_NATIVE) == 0) {
                ++lazy_count;
            }
        }
        buffer_write_u32(&buf, lazy_count);
        for (size_t index = 0; index < module->func_table.count; ++index) {
            if (serialized_eager[index] ||
                (module->func_table.functions[index].flags & BC_FUNC_FLAG_NATIVE) != 0) continue;
            const BCFuncDef& function = module->func_table.functions[index];
            buffer_write_u32(&buf, static_cast<uint32_t>(index));
            buffer_write_u32(&buf, serialized_offsets[index]);
            buffer_write_u32(&buf, function.code_size);
            const uint8_t* body = module->code + function.code_offset;
            // A linked startup image may already hold the relocated body in
            // an authenticated mapped slice while its ordinary code section
            // intentionally contains only zero placeholders. Serialize the
            // slice bytes, not the placeholder, or every restored lazy
            // function becomes an all-zero instruction stream.
            if (module->mapped_lazy_bodies) {
                const BCMappedBodySlice* slice =
                    bc_mapped_body_slice_find_impl(module, static_cast<uint32_t>(index));
                if (slice && slice->code_offset == function.code_offset &&
                    slice->code_size == function.code_size) {
                    body = slice->data;
                }
            }
            if (function.code_size > 0 && !body) {
                buffer_free(&buf);
                return nullptr;
            }
            buffer_write_u32(&buf, calculate_checksum(body, function.code_size));
            if (function.code_size > 0) {
                buffer_write_bytes(&buf, body, function.code_size);
            }
        }
    }
    
    if (buf.error) {
        buffer_free(&buf);
        return nullptr;
    }
    
    // === Update Header with Size and Checksum ===
    // File size (at offset 12)
    uint32_t const file_size = (uint32_t)buf.size;
    buf.data[12] = (uint8_t)(file_size & 0xFF);
    buf.data[13] = (uint8_t)((file_size >> 8) & 0xFF);
    buf.data[14] = (uint8_t)((file_size >> 16) & 0xFF);
    buf.data[15] = (uint8_t)(file_size >> 24);
    
    // Checksum (at offset 8) - compute over everything except the checksum field
    uint32_t const checksum = calculate_checksum(buf.data + 12, buf.size - 12);
    buf.data[8] = (uint8_t)(checksum & 0xFF);
    buf.data[9] = (uint8_t)((checksum >> 8) & 0xFF);
    buf.data[10] = (uint8_t)((checksum >> 16) & 0xFF);
    buf.data[11] = (uint8_t)(checksum >> 24);
    
    *size_out = buf.size;
    return buf.data;
}

uint8_t* bc_serialize(const BCModule* module, size_t* size_out) {
    return bc_serialize_with_mode(module, size_out, false, false);
}

uint8_t* bc_serialize_deployment_impl(const BCModule* module, size_t* size_out) {
    return bc_serialize_with_mode(module, size_out, true, false);
}

uint8_t* bc_serialize_startup_image_impl(const BCModule* module, size_t* size_out) {
    // Startup images still use the split/eager body layout, but retain the
    // complete authenticated type graphs. Prepared state can contain typed
    // handler objects; compact 24-byte contract records are insufficient to
    // rebuild their descriptors in a fresh process.
    return bc_serialize_with_mode(module, size_out, true, false, true);
}

bool bc_write_file(const BCModule* module, const char* filename) {
    if (!module || !filename) return false;
    
    size_t size;
    uint8_t* data = bc_serialize(module, &size);
    if (!data) return false;
    
    FILE* file = fopen(filename, "wb");
    if (!file) {
        vj_heap_free(data);
        return false;
    }

    size_t const written = fwrite(data, 1, size, file);
    fclose(file);
    vj_heap_free(data);
    
    return written == size;
}

bool bc_write_startup_image_file_impl(const BCModule* module, const char* filename) {
    if (!module || !filename) return false;

    size_t size = 0;
    uint8_t* data = bc_serialize_startup_image_impl(module, &size);
    if (!data) return false;

    FILE* file = fopen(filename, "wb");
    if (!file) {
        vj_heap_free(data);
        return false;
    }
    const size_t written = fwrite(data, 1, size, file);
    fclose(file);
    vj_heap_free(data);
    return written == size;
}

// ============================================================================
// Deserialization Implementation
// ============================================================================

static BCModule* bc_deserialize_with_backing_internal(
    const uint8_t* data, size_t size, const void* backing_mapping,
    size_t backing_mapping_size, bool checksum_prevalidated) { // NOLINT(readability-function-size): bytecode validation and ownership reconstruction are one bounded parse pass.
    g_bc_bytecode_last_error[0] = '\0';
    if (!data || size < sizeof(BCHeader)) {
        set_bc_bytecode_error("bytecode artifact is truncated (size=%zu)", size);
        return nullptr;
    }
    if (size > BC_MAX_BYTECODE_FILE_SIZE) {
        set_bc_bytecode_error("bytecode artifact exceeds the maximum size (%zu bytes)", size);
        return nullptr;
    }
    
    ByteReader reader;
    reader_init(&reader, data, size);
    
    // === Read Header ===
    uint32_t const magic = reader_read_u32(&reader);
    if (magic != BC_MAGIC) {
        set_bc_bytecode_error("bytecode artifact magic is invalid");
        return nullptr;  // Invalid magic number
    }

    uint8_t const version_major = reader_read_u8(&reader);
    uint8_t const version_minor = reader_read_u8(&reader);
    uint8_t const version_patch = reader_read_u8(&reader);
    uint8_t const flags = reader_read_u8(&reader);

    if (version_major != BC_VERSION_MAJOR || version_minor != BC_VERSION_MINOR ||
        version_patch != BC_VERSION_PATCH) {
        set_bc_bytecode_error("bytecode artifact version %u.%u.%u is incompatible; expected %u.%u.%u",
                              version_major, version_minor, version_patch,
                              BC_VERSION_MAJOR, BC_VERSION_MINOR, BC_VERSION_PATCH);
        return nullptr;
    }
    (void)flags;

    uint32_t const stored_checksum = reader_read_u32(&reader);
    uint32_t const file_size = reader_read_u32(&reader);

    // Verify size
    if (file_size != size) {
        set_bc_bytecode_error("bytecode artifact size mismatch (header=%u, actual=%zu)",
                              file_size, size);
        return nullptr;  // Size mismatch
    }
    
    // A prepared-image container authenticates the exact immutable bytecode
    // payload before entering this parser. Do not checksum those bytes again.
    if (!checksum_prevalidated) {
        uint32_t const computed_checksum = calculate_checksum(data + 12, size - 12);
        if (stored_checksum != computed_checksum) {
            set_bc_bytecode_error("bytecode artifact checksum mismatch (stored=%08x, computed=%08x)",
                                  stored_checksum, computed_checksum);
            return nullptr;  // Checksum mismatch
        }
    }
    
    BCModule* module = bc_module_create("deserialized");
    if (!module) {
        set_bc_bytecode_error("bytecode artifact could not allocate its module");
        return nullptr;
    }
    const StartupDeserializeClock::time_point deserialize_started =
        StartupDeserializeClock::now();
    StartupDeserializeClock::time_point deserialize_previous = deserialize_started;
    
    module->header.magic = magic;
    module->header.version_major = version_major;
    module->header.version_minor = version_minor;
    module->header.version_patch = version_patch;
    module->header.flags = flags;
    if (bc_module_artifact_kind(module->header) != BC_MODULE_ARTIFACT_EXECUTABLE_GRAPH &&
        bc_module_artifact_kind(module->header) != BC_MODULE_ARTIFACT_SPLIT_MODULE) {
        set_bc_bytecode_error("bytecode artifact has an unsupported module artifact kind");
        bc_module_destroy(module);
        return nullptr;
    }
    module->header.checksum = stored_checksum;
    module->header.file_size = file_size;
    module->backing_mapping = backing_mapping;
    module->backing_mapping_size = backing_mapping_size;
    
    // === Read Constant Pool ===
    uint32_t const const_count = reader_read_u32(&reader);
    uint32_t const string_size = reader_read_u32(&reader);

    if (const_count > BC_MAX_CONSTANTS) {
        bc_module_destroy(module);
        return nullptr;
    }
    
    if (const_count > 0) {
        module->const_pool.entries = static_cast<decltype(module->const_pool.entries)>(vj_heap_calloc(const_count, sizeof(BCConstant)));
        if (!module->const_pool.entries) {
            bc_module_destroy(module);
            return nullptr;
        }
        module->const_pool.count = const_count;
        module->const_pool.capacity = const_count;
    }
    
    for (size_t i = 0; i < const_count; i++) {
        BCConstant* c = &module->const_pool.entries[i];
        c->type = (BCTypeTag)reader_read_u8(&reader);
        
        switch (c->type) {
            case BC_TYPE_NULL:
            case BC_TYPE_BOOL:
                c->value.i64 = reader_read_u8(&reader);
                break;
            case BC_TYPE_I8:
                {
                    uint8_t const raw = reader_read_u8(&reader);
                    c->value.i64 = raw < 0x80U ? static_cast<int64_t>(raw)
                                               : static_cast<int64_t>(raw) - 0x100;
                }
                break;
            case BC_TYPE_I16:
                c->value.i64 = (int16_t)reader_read_u16(&reader);
                break;
            case BC_TYPE_I32:
                c->value.i64 = (int32_t)reader_read_u32(&reader);
                break;
            case BC_TYPE_I64:
                c->value.i64 = (int64_t)reader_read_u64(&reader);
                break;
            case BC_TYPE_F32: {
                uint32_t bits = reader_read_u32(&reader);
                c->value.f64 = *(float*)&bits;
                break;
            }
            case BC_TYPE_F64: {
                uint64_t bits = reader_read_u64(&reader);
                c->value.f64 = *(double*)&bits;
                break;
            }
            case BC_TYPE_STRING:
                c->value.string.offset = reader_read_u32(&reader);
                c->value.string.length = reader_read_u32(&reader);
                break;
            case BC_TYPE_NOMINAL_OBJECT:
                c->value.nominal_object.graph_identity = reader_read_u64(&reader);
                c->value.nominal_object.local_type_id = reader_read_u32(&reader);
                c->value.nominal_object.schema_idx = reader_read_u32(&reader);
                break;
            default:
                reader_read_u64(&reader);  // Skip unknown
                break;
        }
    }
    
    // Read string table
    if (string_size > 0) {
        if (backing_mapping) {
            if (!reader_remaining(&reader, string_size)) {
                bc_module_destroy(module);
                return nullptr;
            }
            module->const_pool.string_data = const_cast<decltype(module->const_pool.string_data)>(
                reinterpret_cast<const char*>(reader.data + reader.pos));
            reader.pos += string_size;
        } else {
            module->const_pool.string_data = static_cast<decltype(module->const_pool.string_data)>(vj_heap_alloc(string_size));
            if (!module->const_pool.string_data) {
                bc_module_destroy(module);
                return nullptr;
            }
            reader_read_bytes(&reader, module->const_pool.string_data, string_size);
        }
        module->const_pool.string_size = string_size;
        module->const_pool.string_capacity = string_size;
    }
    trace_deserialize_phase("vm.load.module.const-pool", deserialize_started, &deserialize_previous);
    
    // === Read Function Table ===
    uint32_t const func_count = reader_read_u32(&reader);

    if (func_count > BC_MAX_FUNCTIONS) {
        bc_module_destroy(module);
        return nullptr;
    }
    
    if (func_count > 0) {
        module->func_table.functions = static_cast<decltype(module->func_table.functions)>(vj_heap_calloc(func_count, sizeof(BCFuncDef)));
        if (!module->func_table.functions) {
            bc_module_destroy(module);
            return nullptr;
        }
        module->func_table.count = func_count;
        module->func_table.capacity = func_count;
    }
    
    for (size_t i = 0; i < func_count; i++) {
        BCFuncDef* f = &module->func_table.functions[i];
        f->name_idx = reader_read_u32(&reader);
        f->code_offset = reader_read_u32(&reader);
        f->code_size = reader_read_u32(&reader);
        f->max_stack = reader_read_u16(&reader);
        f->max_locals = reader_read_u16(&reader);
        f->param_count = reader_read_u8(&reader);
        f->return_type = reader_read_u8(&reader);
        f->flags = reader_read_u8(&reader);
        reader_read_u16(&reader);  // Reserved/padding
        const uint8_t contract_present = reader_read_u8(&reader);
        f->has_call_contract = contract_present == 1;
        f->constraint_count = reader_read_u16(&reader);
        f->constraint_owner_identity = reader_read_u64(&reader);
        if (contract_present > 1 || f->constraint_count > f->param_count ||
            (f->has_call_contract && f->constraint_owner_identity == 0) ||
            (!f->has_call_contract && f->constraint_count != 0) ||
            (f->has_call_contract && f->constraint_count != f->param_count) ||
            !reader_remaining(&reader, f->constraint_count * 8U)) {
            // No allocation has been made for this entry yet.
            f->constraint_count = 0;
            bc_module_destroy(module);
            return nullptr;
        }
        if (f->constraint_count) {
            f->parameter_constraints = static_cast<BCCallParameterConstraint*>(
                vj_heap_alloc(f->constraint_count * sizeof(BCCallParameterConstraint)));
            if (!f->parameter_constraints) {
                bc_module_destroy(module);
                return nullptr;
            }
            for (size_t parameter = 0; parameter < f->constraint_count; ++parameter) {
                f->parameter_constraints[parameter].type_id = reader_read_u32(&reader);
                f->parameter_constraints[parameter].kind = reader_read_u32(&reader);
                if (f->parameter_constraints[parameter].kind >= VJ_TYPE_COUNT) {
                    bc_module_destroy(module);
                    return nullptr;
                }
            }
        }
        f->http_frame_contract.flags = reader_read_u8(&reader);
        f->http_frame_contract.request_parameter = reader_read_u8(&reader);
        f->http_frame_contract.response_parameter = reader_read_u8(&reader);
        f->http_frame_contract.version = reader_read_u8(&reader);
        f->http_frame_contract.shape_id = reader_read_u32(&reader);
        f->http_frame_contract.effect_identity = reader_read_u64(&reader);
        const uint8_t frame_flags = f->http_frame_contract.flags;
        const uint8_t frame_known = static_cast<uint8_t>(BC_HTTP_FRAME_REQUEST_READ |
                                                         BC_HTTP_FRAME_RESPONSE_TERMINAL |
                                                         BC_HTTP_FRAME_HELPER_PRESERVING);
        if ((frame_flags & ~frame_known) != 0 ||
            (frame_flags != BC_HTTP_FRAME_CONTRACT_NONE &&
             (f->http_frame_contract.version == 0 ||
              (f->http_frame_contract.request_parameter != 0xFF &&
               f->http_frame_contract.request_parameter >= f->param_count) ||
              (f->http_frame_contract.response_parameter != 0xFF &&
               f->http_frame_contract.response_parameter >= f->param_count) ||
              (f->http_frame_contract.request_parameter != 0xFF &&
               f->http_frame_contract.response_parameter != 0xFF &&
               f->http_frame_contract.request_parameter ==
                   f->http_frame_contract.response_parameter) ||
              (f->http_frame_contract.request_parameter == 0xFF &&
               f->http_frame_contract.response_parameter == 0xFF) ||
              f->http_frame_contract.shape_id == 0 ||
              f->http_frame_contract.effect_identity == 0)) ||
            (frame_flags == BC_HTTP_FRAME_CONTRACT_NONE &&
             (f->http_frame_contract.version != 0 ||
              f->http_frame_contract.shape_id != 0 ||
              f->http_frame_contract.effect_identity != 0))) {
            bc_module_destroy(module);
            return nullptr;
        }
    }
    
    trace_deserialize_phase("vm.load.module.function-table", deserialize_started, &deserialize_previous);

    // === Read Code Section ===
    uint32_t const code_size = reader_read_u32(&reader);

    if (code_size > BC_MAX_CODE_SIZE) {
        bc_module_destroy(module);
        return nullptr;
    }
    
    const bool split_startup_bodies = (flags & BC_FLAG_STARTUP_BODY_SLICES) != 0;
    if (split_startup_bodies) {
        if (code_size > 0) {
            module->code = static_cast<decltype(module->code)>(vj_heap_calloc(code_size, 1));
            if (!module->code) {
                bc_module_destroy(module);
                return nullptr;
            }
        }
        module->code_size = code_size;
        module->code_capacity = code_size;
        const uint32_t eager_count = reader_read_u32(&reader);
            if (eager_count > func_count || !reader_remaining(&reader, eager_count * 12ULL)) {
                bc_module_destroy(module);
                return nullptr;
            }
            std::vector<uint8_t> seen_eager(func_count, 0);
            for (uint32_t eager = 0; eager < eager_count; ++eager) {
                const uint32_t function_index = reader_read_u32(&reader);
                const uint32_t offset = reader_read_u32(&reader);
                const uint32_t body_size = reader_read_u32(&reader);
                if (function_index >= func_count || seen_eager[function_index] != 0 ||
                    offset != module->func_table.functions[function_index].code_offset ||
                    body_size != module->func_table.functions[function_index].code_size ||
                    offset > code_size || body_size > code_size - offset ||
                    !reader_remaining(&reader, body_size)) {
                    bc_module_destroy(module);
                    return nullptr;
                }
                std::memcpy(module->code + offset, reader.data + reader.pos, body_size);
                reader.pos += body_size;
                seen_eager[function_index] = 1;
            }
    } else if (code_size > 0) {
        if (backing_mapping) {
            if (!reader_remaining(&reader, code_size)) {
                bc_module_destroy(module);
                return nullptr;
            }
            module->code = const_cast<decltype(module->code)>(reader.data + reader.pos);
            reader.pos += code_size;
        } else {
            module->code = static_cast<decltype(module->code)>(vj_heap_alloc(code_size));
            if (!module->code) {
                bc_module_destroy(module);
                return nullptr;
            }
            reader_read_bytes(&reader, module->code, code_size);
        }
        module->code_size = code_size;
        module->code_capacity = code_size;
    }
    
    trace_deserialize_phase("vm.load.module.code", deserialize_started, &deserialize_previous);

    // === Read Debug Info ===
    uint32_t const debug_count = reader_read_u32(&reader);

    if (debug_count > 0 && !reader.error) {
        module->debug_info = static_cast<decltype(module->debug_info)>(vj_heap_calloc(debug_count, sizeof(BCDebugInfo)));
        if (!module->debug_info) {
            bc_module_destroy(module);
            return nullptr;
        }
        module->debug_count = debug_count;
        
        for (size_t i = 0; i < debug_count; i++) {
            BCDebugInfo* dbg = &module->debug_info[i];
            dbg->func_idx = reader_read_u32(&reader);
            
            // Line info
            uint32_t const line_count = reader_read_u32(&reader);
            if (line_count > 0) {
                dbg->lines = static_cast<decltype(dbg->lines)>(vj_heap_calloc(line_count, sizeof(BCLineInfo)));
                if (!dbg->lines) {
                    bc_module_destroy(module);
                    return nullptr;
                }
                dbg->line_count = line_count;
                
                for (size_t j = 0; j < line_count; j++) {
                    dbg->lines[j].pc = reader_read_u32(&reader);
                    dbg->lines[j].line = reader_read_u32(&reader);
                }
            }
            
            // Local info
            uint32_t const local_count = reader_read_u32(&reader);
            if (local_count > 0) {
                dbg->locals = static_cast<decltype(dbg->locals)>(vj_heap_calloc(local_count, sizeof(BCLocalInfo)));
                if (!dbg->locals) {
                    bc_module_destroy(module);
                    return nullptr;
                }
                dbg->local_count = local_count;
                
                for (size_t j = 0; j < local_count; j++) {
                    dbg->locals[j].name_idx = reader_read_u32(&reader);
                    dbg->locals[j].slot = reader_read_u16(&reader);
                    dbg->locals[j].type_idx = reader_read_u16(&reader);
                    dbg->locals[j].start_pc = reader_read_u32(&reader);
                    dbg->locals[j].end_pc = reader_read_u32(&reader);
                }
            }
        }
    }

    trace_deserialize_phase("vm.load.module.debug", deserialize_started, &deserialize_previous);

    // Older bytecode files ended after debug information. New files append a
    // self-contained metadata section, so preserve compatibility with the
    // older layout when no bytes remain.

    if (!reader.error && reader.pos < reader.size) {
        uint32_t const metadata_size = reader_read_u32(&reader);
        if (metadata_size > BC_MAX_BYTECODE_FILE_SIZE ||
            !reader_remaining(&reader, metadata_size)) {
            bc_module_destroy(module);
            return nullptr;
        }
        if (metadata_size > 0) {
            if (backing_mapping) {
                module->metadata = const_cast<decltype(module->metadata)>(
                    reader.data + reader.pos);
                reader.pos += metadata_size;
            } else {
                module->metadata = static_cast<decltype(module->metadata)>(
                    vj_heap_alloc(metadata_size));
                if (!module->metadata) {
                    bc_module_destroy(module);
                    return nullptr;
                }
                reader_read_bytes(&reader, module->metadata, metadata_size);
            }
            module->metadata_size = metadata_size;
            // Verified startup-image containers authenticate the complete
            // bytecode payload before entering this parser.  The metadata
            // registry is the single authoritative structural decoder and
            // will parse this exact blob before typed state restoration.
            // Avoid scanning the same metadata twice on that path.  Ordinary
            // bytecode deserialization keeps the independent validation
            // boundary because its input is not container-authenticated.
            if (!checksum_prevalidated &&
                !bc_metadata_validate(module->metadata, metadata_size)) {
                bc_module_destroy(module);
                return nullptr;
            }
            // The metadata bytes have just passed the complete structural and
            // identity validation above.  Read the authenticated header
            // fields directly instead of calling the public query helpers,
            // which intentionally validate their input on every call.  The
            // startup-image path must not parse the same immutable metadata
            // three times.
            module->metadata_profile = static_cast<BCMetadataProfile>(module->metadata[8]);
            module->metadata_identity = static_cast<uint64_t>(module->metadata[12]) |
                (static_cast<uint64_t>(module->metadata[13]) << 8U) |
                (static_cast<uint64_t>(module->metadata[14]) << 16U) |
                (static_cast<uint64_t>(module->metadata[15]) << 24U) |
                (static_cast<uint64_t>(module->metadata[16]) << 32U) |
                (static_cast<uint64_t>(module->metadata[17]) << 40U) |
                (static_cast<uint64_t>(module->metadata[18]) << 48U) |
                (static_cast<uint64_t>(module->metadata[19]) << 56U);
        }
    }

    trace_deserialize_phase("vm.load.module.metadata", deserialize_started, &deserialize_previous);

    // Older bytecode files ended after metadata. New linked artifacts append
    // their ordered dependency initializer names so direct execution is
    // equivalent to the graph-aware source/cache path.
    if (!reader.error && reader.pos < reader.size) {
        uint32_t const initializer_count = reader_read_u32(&reader);
        if (initializer_count > BC_MAX_INITIALIZERS) {
            bc_module_destroy(module);
            return nullptr;
        }
        for (uint32_t i = 0; i < initializer_count; i++) {
            uint32_t const length = reader_read_u32(&reader);
            if (length == 0 || length > BC_MAX_INITIALIZER_NAME_SIZE ||
                !reader_remaining(&reader, length)) {
                bc_module_destroy(module);
                return nullptr;
            }
            std::string name(reinterpret_cast<const char*>(reader.data + reader.pos), length);
            reader.pos += length;
            if (!bc_module_add_initializer(module, name.c_str(), name.size())) {
                bc_module_destroy(module);
                return nullptr;
            }
        }
        // New artifacts append a one-to-one index table.  Older artifacts end
        // after the name table and remain loadable through the legacy path.
        if (!reader.error && reader.pos < reader.size) {
            uint32_t const index_count = reader_read_u32(&reader);
            if (index_count != initializer_count ||
                !reader_remaining(&reader, static_cast<size_t>(index_count) * sizeof(uint32_t))) {
                bc_module_destroy(module);
                return nullptr;
            }
            if (index_count > 0) {
                module->initializer_function_indices = static_cast<uint32_t*>(
                    vj_heap_alloc(static_cast<size_t>(index_count) * sizeof(uint32_t)));
                if (!module->initializer_function_indices) {
                    bc_module_destroy(module);
                    return nullptr;
                }
                for (uint32_t i = 0; i < index_count; i++) {
                    module->initializer_function_indices[i] = reader_read_u32(&reader);
                }
            }
            if (!reader.error && reader.pos < reader.size) {
                module->entry_function_index = reader_read_u32(&reader);
                if (module->entry_function_index != UINT32_MAX &&
                    module->entry_function_index >= module->func_table.count) {
                    bc_module_destroy(module);
                    return nullptr;
                }
                if (!reader.error && reader.pos < reader.size) {
                    const uint32_t artifact_manifest_size = reader_read_u32(&reader);
                    if (artifact_manifest_size > BC_MAX_BYTECODE_FILE_SIZE ||
                        !reader_remaining(&reader, artifact_manifest_size)) {
                        bc_module_destroy(module);
                        return nullptr;
                    }
                    if (artifact_manifest_size > 0) {
                        if (backing_mapping) {
                            module->artifact_manifest = const_cast<uint8_t*>(
                                reader.data + reader.pos);
                            reader.pos += artifact_manifest_size;
                        } else {
                            module->artifact_manifest = static_cast<uint8_t*>(
                                vj_heap_alloc(artifact_manifest_size));
                            if (!module->artifact_manifest) {
                                bc_module_destroy(module);
                                return nullptr;
                            }
                            reader_read_bytes(&reader, module->artifact_manifest,
                                              artifact_manifest_size);
                        }
                        module->artifact_manifest_size = artifact_manifest_size;
                    }
                }
            }
        }
    }
    
    trace_deserialize_phase("vm.load.module.initializers", deserialize_started, &deserialize_previous);

    uint32_t graph_count = reader_read_u32(&reader);
    if (graph_count == kStartupExecutionIndexMarker) {
        const uint32_t index_size = reader_read_u32(&reader);
        if (index_size < 8 || index_size > BC_MAX_BYTECODE_FILE_SIZE ||
            !reader_remaining(&reader, index_size)) {
            bc_module_destroy(module);
            return nullptr;
        }
        const uint8_t* index_data = reader.data + reader.pos;
        if (reader_read_u32(&reader) != kStartupExecutionIndexVersion) {
            bc_module_destroy(module);
            return nullptr;
        }
        const uint32_t index_function_count = reader_read_u32(&reader);
        if (index_function_count != module->func_table.count ||
            index_function_count > (std::numeric_limits<size_t>::max() - 8U) /
                                       kStartupExecutionIndexRecordSize ||
            index_size != 8U + static_cast<size_t>(index_function_count) *
                                      kStartupExecutionIndexRecordSize) {
            bc_module_destroy(module);
            return nullptr;
        }
        const size_t remaining_records = static_cast<size_t>(index_size) - 8U;
        if (!reader_remaining(&reader, remaining_records)) {
            bc_module_destroy(module);
            return nullptr;
        }
        if (backing_mapping) {
            module->startup_execution_index = const_cast<uint8_t*>(index_data);
            reader.pos += remaining_records;
        } else {
            module->startup_execution_index = static_cast<const uint8_t*>(
                vj_heap_alloc(index_size));
            if (!module->startup_execution_index) {
                bc_module_destroy(module);
                return nullptr;
            }
            std::memcpy(const_cast<uint8_t*>(module->startup_execution_index),
                        index_data, index_size);
            module->startup_execution_index_owned = true;
            module->startup_execution_index_size = index_size;
            reader.pos += remaining_records;
        }
        if (backing_mapping) {
            module->startup_execution_index_size = index_size;
        }
        std::vector<uint8_t> ignored_eager;
        if (!read_startup_execution_index(module, &ignored_eager)) {
            bc_module_destroy(module);
            return nullptr;
        }
        graph_count = reader_read_u32(&reader);
    }
    if (graph_count == kNativeTierInputMarker) {
        const uint32_t input_size = reader_read_u32(&reader);
        if (input_size > BC_MAX_BYTECODE_FILE_SIZE ||
            !reader_remaining(&reader, input_size)) {
            bc_module_destroy(module);
            return nullptr;
        }
        if (backing_mapping) {
            module->native_tier_input = const_cast<uint8_t*>(reader.data + reader.pos);
            reader.pos += input_size;
        } else if (input_size > 0) {
            module->native_tier_input = static_cast<uint8_t*>(vj_heap_alloc(input_size));
            if (!module->native_tier_input) {
                bc_module_destroy(module);
                return nullptr;
            }
            reader_read_bytes(&reader, module->native_tier_input, input_size);
            module->native_tier_input_owned = true;
        }
        module->native_tier_input_size = input_size;
        graph_count = reader_read_u32(&reader);
    }
    if (graph_count > BC_MAX_FUNCTIONS) reader.error = true;
    for (uint32_t index = 0; index < graph_count && !reader.error; ++index) {
        const uint32_t graph_size = reader_read_u32(&reader);
            if (!reader_remaining(&reader, graph_size) ||
            !(backing_mapping && checksum_prevalidated
                ? append_call_type_graph_borrowed_verified(
                      module, reader.data + reader.pos, graph_size)
                : (backing_mapping
                    ? append_call_type_graph_borrowed(
                          module, reader.data + reader.pos, graph_size, checksum_prevalidated)
                    : append_call_type_graph(
                          module, reader.data + reader.pos, graph_size)))) {
            reader.error = true;
            break;
        }
        reader.pos += graph_size;
    }
    trace_deserialize_phase("vm.load.module.call-type-graphs", deserialize_started, &deserialize_previous);
    if (!reader.error && reader.pos < reader.size) {
        const uint32_t resume_point_count = reader_read_u32(&reader);
        if (resume_point_count > BC_MAX_CODE_SIZE / sizeof(BCAsyncResumePoint)) {
            reader.error = true;
        } else {
            for (uint32_t index = 0; index < resume_point_count && !reader.error; ++index) {
                BCAsyncResumePoint point{
                    reader_read_u32(&reader), reader_read_u32(&reader),
                    reader_read_u32(&reader), reader_read_u16(&reader),
                    reader_read_u16(&reader), reader_read_u16(&reader),
                    reader_read_u16(&reader),
                };
                if (point.function_index >= module->func_table.count ||
                    point.suspend_offset >= point.resume_offset ||
                    point.resume_offset > module->code_size ||
                    !bc_module_add_async_resume_point(module, &point)) {
                    reader.error = true;
                }
            }
        }
    }
    trace_deserialize_phase("vm.load.module.async-resume-points", deserialize_started, &deserialize_previous);

    if (!reader.error && split_startup_bodies) {
        const uint32_t slice_count = reader_read_u32(&reader);
        if (slice_count > func_count ||
            !reader_remaining(&reader, static_cast<size_t>(slice_count) * 16ULL)) {
            reader.error = true;
        } else if (slice_count > 0) {
            module->mapped_body_slices = static_cast<BCMappedBodySlice*>(
                vj_heap_calloc(slice_count, sizeof(BCMappedBodySlice)));
            if (!module->mapped_body_slices) {
                reader.error = true;
            } else {
                module->mapped_body_slice_count = slice_count;
                module->mapped_body_slices_owned = backing_mapping == nullptr;
                std::vector<uint8_t> seen_slices(func_count, 0);
                uint32_t previous_function_index = 0;
                for (uint32_t index = 0; index < slice_count && !reader.error; ++index) {
                    BCMappedBodySlice& slice = module->mapped_body_slices[index];
                    slice.function_index = reader_read_u32(&reader);
                    slice.code_offset = reader_read_u32(&reader);
                    slice.code_size = reader_read_u32(&reader);
                    slice.checksum = reader_read_u32(&reader);
                    if (slice.function_index >= func_count ||
                        (index > 0 && slice.function_index <= previous_function_index) ||
                        seen_slices[slice.function_index] != 0 ||
                        slice.code_offset != module->func_table.functions[slice.function_index].code_offset ||
                        slice.code_size != module->func_table.functions[slice.function_index].code_size ||
                        slice.code_offset > code_size ||
                        slice.code_size > code_size - slice.code_offset ||
                        !reader_remaining(&reader, slice.code_size)) {
                        reader.error = true;
                        break;
                    }
                    if (calculate_checksum(reader.data + reader.pos, slice.code_size) !=
                        slice.checksum) {
                        reader.error = true;
                        break;
                    }
                    if (backing_mapping) {
                        slice.data = reader.data + reader.pos;
                    } else {
                        uint8_t* owned = static_cast<uint8_t*>(
                            vj_heap_alloc(slice.code_size));
                        if (slice.code_size > 0 && !owned) {
                            reader.error = true;
                            break;
                        }
                        if (slice.code_size > 0) {
                            std::memcpy(owned, reader.data + reader.pos, slice.code_size);
                        }
                        slice.data = owned;
                    }
                    reader.pos += slice.code_size;
                    seen_slices[slice.function_index] = 1;
                    previous_function_index = slice.function_index;
                }
            }
        }
    }
    trace_deserialize_phase("vm.load.module.lazy-slices", deserialize_started, &deserialize_previous);

    if (reader.error || reader.pos != reader.size ||
        !validate_call_type_graph_references(module)) {
        set_bc_bytecode_error("bytecode artifact has malformed serialized sections");
        bc_module_destroy(module);
        return nullptr;
    }
    if (!restore_artifact_source_identity(module)) {
        set_bc_bytecode_error("bytecode artifact could not restore source identity");
        bc_module_destroy(module);
        return nullptr;
    }
    return module;
}

bool bc_enable_mapped_lazy_bodies_impl(BCModule* module) {
    const auto reject = [&](const char* reason) -> bool {
        if (std::getenv("VJ_HTTP_PROFILE")) {
            std::fprintf(stderr,
                         "[VJ_HTTP_PROFILE] startup_lazy_admission_reject reason=%s "
                         "module=%p mapping=%p code=%p code_size=%zu manifest_size=%zu "
                         "functions=%zu slices=%zu\n",
                         reason ? reason : "unknown", static_cast<void*>(module),
                         module ? const_cast<void*>(module->backing_mapping) : nullptr,
                         module ? static_cast<void*>(module->code) : nullptr,
                         module ? module->code_size : 0U,
                         module ? module->artifact_manifest_size : 0U,
                         module ? module->func_table.count : 0U,
                         module ? module->mapped_body_slice_count : 0U);
        }
        return false;
    };
    if (!module || !module->backing_mapping || !module->code ||
        module->artifact_manifest_size == 0 || !module->artifact_manifest) {
        return reject("missing-container-sections");
    }
    const uint32_t function_count = static_cast<uint32_t>(module->func_table.count);
    std::vector<uint8_t> eager(function_count, 0);
    if (module->startup_execution_index) {
        if (!read_startup_execution_index(module, &eager)) {
            return reject("invalid-binary-function-index");
        }
    } else {
        const std::string manifest(
            reinterpret_cast<const char*>(module->artifact_manifest),
            module->artifact_manifest_size);
        constexpr std::string_view version_line = "startup-index\t1\n";
        constexpr std::string_view count_prefix = "startup-function-count\t";
        if (manifest.find(version_line) == std::string::npos) {
            return reject("missing-version");
        }
        const size_t count_offset = manifest.find(count_prefix);
        if (count_offset == std::string::npos) return reject("missing-function-count");
        const size_t count_end = manifest.find('\n', count_offset);
        if (count_end == std::string::npos) return reject("missing-count-line-end");
        uint32_t manifest_function_count = 0;
        if (!parse_startup_index_number(
                std::string_view(manifest).substr(
                    count_offset + count_prefix.size(),
                    count_end - count_offset - count_prefix.size()),
                &manifest_function_count) || manifest_function_count != function_count) {
            return reject("function-count-mismatch");
        }
        std::vector<uint8_t> seen(function_count, 0);
        size_t cursor = count_end + 1;
        size_t record_count = 0;
        constexpr std::string_view record_prefix = "startup-function\t";
        while (cursor < manifest.size()) {
            const size_t line_end = manifest.find('\n', cursor);
            const size_t end = line_end == std::string::npos ? manifest.size() : line_end;
            const std::string_view line(manifest.data() + cursor, end - cursor);
            if (line.substr(0, record_prefix.size()) == record_prefix) {
                std::array<std::string_view, 4> fields{};
                size_t field_start = record_prefix.size();
                size_t field_count = 0;
                while (field_start <= line.size() && field_count < fields.size()) {
                    const size_t separator = line.find('\t', field_start);
                    fields[field_count++] = line.substr(
                        field_start, separator == std::string_view::npos
                                        ? std::string_view::npos
                                        : separator - field_start);
                    if (separator == std::string_view::npos) break;
                    field_start = separator + 1;
                }
                if (field_count != fields.size()) return reject("malformed-function-record");
                uint32_t index = 0;
                uint32_t offset = 0;
                uint32_t size = 0;
                uint32_t eager_flag = 0;
                const bool parsed_record =
                    parse_startup_index_number(fields[0], &index) &&
                    parse_startup_index_number(fields[1], &offset) &&
                    parse_startup_index_number(fields[2], &size) &&
                    parse_startup_index_number(fields[3], &eager_flag);
                const bool valid_record = parsed_record && index < function_count &&
                    seen[index] == 0 &&
                    startup_function_is_eager(
                        module, module->func_table.functions[index], eager_flag);
                if (!valid_record) {
                    if (std::getenv("VJ_HTTP_PROFILE")) {
                        std::fprintf(stderr,
                                     "[VJ_HTTP_PROFILE] startup_lazy_admission_record_invalid "
                                     "parsed=%d index=%u offset=%u size=%u eager=%u count=%u\n",
                                     parsed_record ? 1 : 0, index, offset, size, eager_flag,
                                     function_count);
                    }
                    return reject("invalid-function-record");
                }
                const BCFuncDef& function = module->func_table.functions[index];
                if (offset != function.code_offset || size != function.code_size) {
                    return reject("function-range-mismatch");
                }
                seen[index] = 1;
                eager[index] = eager_flag;
                ++record_count;
            }
            cursor = line_end == std::string::npos ? manifest.size() : line_end + 1;
        }
        if (record_count != function_count ||
            !std::all_of(seen.begin(), seen.end(),
                         [](uint8_t value) { return value != 0; })) {
            return reject("incomplete-function-index");
        }
    }
    if ((module->header.flags & BC_FLAG_STARTUP_BODY_SLICES) != 0) {
        for (uint32_t index = 0; index < function_count; ++index) {
            if (eager[index] != 0 ||
                (module->func_table.functions[index].flags & BC_FUNC_FLAG_NATIVE) != 0) {
                continue;
            }
            const BCMappedBodySlice* body = bc_mapped_body_slice_find_impl(module, index);
            if (!body || body->code_offset != module->func_table.functions[index].code_offset ||
                body->code_size != module->func_table.functions[index].code_size) {
                return reject("missing-lazy-body-slice");
            }
        }
    }
    for (uint32_t index = 0; index < function_count; ++index) {
        if (eager[index] == 0 &&
            (module->func_table.functions[index].flags & BC_FUNC_FLAG_NATIVE) == 0) {
            module->func_table.functions[index].reserved = BC_FUNC_BODY_LAZY;
        }
    }

    // Do not discard file-backed lazy slices after admission.  The serialized
    // image is already demand-paged by the operating system, while
    // MADV_DONTNEED has platform-dependent semantics for MAP_PRIVATE mappings
    // and can expose zero-filled pages when a slice is materialized later.
    // Keeping the authenticated mapping intact is the correctness boundary;
    // page-in remains lazy because no slice bytes are touched until the first
    // call.
    module->mapped_lazy_bodies = true;
    return true;
}

bool bc_materialize_mapped_function_body_impl(BCModule* module, uint32_t function_index) {
    if (!module || !module->mapped_lazy_bodies ||
        function_index >= module->func_table.count || !module->code) {
        return false;
    }
    BCFuncDef& function = module->func_table.functions[function_index];
    if (function.reserved == BC_FUNC_BODY_READY) return true;
    if (function.reserved != BC_FUNC_BODY_LAZY ||
        function.code_offset > module->code_size ||
        function.code_size > module->code_size - function.code_offset) {
        return false;
    }
    const BCMappedBodySlice* slice =
        bc_mapped_body_slice_find_impl(module, function_index);
    if (!slice || slice->code_offset != function.code_offset ||
        slice->code_size != function.code_size ||
        calculate_checksum(slice->data, slice->code_size) != slice->checksum) {
        function.reserved = BC_FUNC_BODY_FAILED;
        return false;
    }
    if (slice->code_size > 0) {
        std::memcpy(module->code + slice->code_offset, slice->data, slice->code_size);
    }
    function.reserved = BC_FUNC_BODY_READY;
    return true;
}

const BCMappedBodySlice* bc_mapped_body_slice_find_impl(
    const BCModule* module, uint32_t function_index) {
    if (!module || !module->mapped_body_slices) return nullptr;
    size_t first = 0;
    size_t last = module->mapped_body_slice_count;
    while (first < last) {
        const size_t middle = first + (last - first) / 2;
        const BCMappedBodySlice& slice = module->mapped_body_slices[middle];
        if (slice.function_index < function_index) {
            first = middle + 1;
        } else {
            last = middle;
        }
    }
    if (first >= module->mapped_body_slice_count ||
        module->mapped_body_slices[first].function_index != function_index) {
        return nullptr;
    }
    return &module->mapped_body_slices[first];
}

bool bc_module_has_mapped_lazy_bodies_impl(const BCModule* module) {
    return module && module->mapped_lazy_bodies;
}

BCModule* bc_deserialize_with_backing(const uint8_t* data, size_t size,
                                      const void* backing_mapping,
                                      size_t backing_mapping_size) {
    return bc_deserialize_with_backing_internal(
        data, size, backing_mapping, backing_mapping_size, false);
}

BCModule* bc_deserialize_with_backing_verified(const uint8_t* data, size_t size,
                                               const void* backing_mapping,
                                               size_t backing_mapping_size) {
    return bc_deserialize_with_backing_internal(
        data, size, backing_mapping, backing_mapping_size, true);
}

const char* bc_bytecode_last_error(void) {
    return g_bc_bytecode_last_error;
}

BCModule* bc_deserialize(const uint8_t* data, size_t size) {
    return bc_deserialize_with_backing(data, size, nullptr, 0);
}

static BCModule* bc_read_file_internal(const char* filename, bool checksum_prevalidated) {
    if (!filename) return nullptr;

    const auto authenticate_file = [](const uint8_t* bytes, size_t size) -> bool {
        if (!bytes || size < 20) {
            set_bc_bytecode_error("bytecode artifact is truncated");
            return false;
        }
        const uint32_t stored = uint32_t(bytes[8]) |
                                (uint32_t(bytes[9]) << 8U) |
                                (uint32_t(bytes[10]) << 16U) |
                                (uint32_t(bytes[11]) << 24U);
        const uint32_t computed = calculate_checksum(bytes + 12, size - 12);
        if (stored != computed) {
            set_bc_bytecode_error("bytecode artifact checksum mismatch (stored=%08x, computed=%08x)",
                                  stored, computed);
            return false;
        }
        return true;
    };

#if defined(__unix__) || defined(__APPLE__)
    // Linked application artifacts are immutable during startup. Let the OS
    // map the serialized bytes directly and avoid the old file->heap copy
    // before deserialization. The returned BCModule owns the mapping for the
    // lifetime of its read-only code, string, and metadata sections; its
    // destructor releases that mapping after all VM users are gone.
    const int descriptor = open(filename, O_RDONLY);
    if (descriptor >= 0) {
        struct stat file_stat {};
        if (fstat(descriptor, &file_stat) == 0 && file_stat.st_size > 0 &&
            static_cast<uint64_t>(file_stat.st_size) <= BC_MAX_BYTECODE_FILE_SIZE) {
            const size_t file_size = static_cast<size_t>(file_stat.st_size);
            void* mapped = mmap(nullptr, file_size, PROT_READ, MAP_PRIVATE, descriptor, 0);
            if (mapped != MAP_FAILED) {
                const uint8_t* const bytes = static_cast<const uint8_t*>(mapped);
                BCModule* const module = checksum_prevalidated
                    ? (authenticate_file(bytes, file_size)
                        ? bc_deserialize_with_backing_verified(bytes, file_size, mapped, file_size)
                        : nullptr)
                    : bc_deserialize_with_backing(bytes, file_size, mapped, file_size);
                if (module) {
                    module->backing_mapping_file_backed = true;
                } else {
                    munmap(mapped, file_size);
                }
                close(descriptor);
                return module;
            }
        }
        close(descriptor);
    }
#endif
    
    FILE* file = fopen(filename, "rb");
    if (!file) return nullptr;
    
    // Get file size
    fseek(file, 0, SEEK_END);
    long const file_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    
    if (file_size <= 0 || (unsigned long)file_size > BC_MAX_BYTECODE_FILE_SIZE) {
        fclose(file);
        return nullptr;
    }
    
    uint8_t* data = static_cast<uint8_t*>(vj_heap_alloc((size_t)file_size));
    if (!data) {
        fclose(file);
        return nullptr;
    }

    size_t const read = fread(data, 1, (size_t)file_size, file);
    fclose(file);
    
    if (read != (size_t)file_size) {
        vj_heap_free(data);
        return nullptr;
    }
    
    BCModule* module = checksum_prevalidated
        ? (authenticate_file(data, (size_t)file_size)
            ? bc_deserialize_with_backing_verified(data, (size_t)file_size, nullptr, 0)
            : nullptr)
        : bc_deserialize(data, (size_t)file_size);
    vj_heap_free(data);
    
    return module;
}

BCModule* bc_read_file(const char* filename) {
    return bc_read_file_internal(filename, false);
}

BCModule* bc_read_file_verified(const char* filename) {
    return bc_read_file_internal(filename, true);
}

bool vj_metadata_register_bytecode_file(const char* filename) {
    BCModule* module = bc_read_file(filename);
    if (!module) return false;
    size_t metadata_size = 0;
    const uint8_t* metadata = bc_metadata_data(module, &metadata_size);
    bool const registered = metadata != nullptr && metadata_size > 0 &&
                            vj_metadata_register_artifact(metadata, metadata_size);
    bc_module_destroy(module);
    return registered;
}

} // namespace vj::codegen
