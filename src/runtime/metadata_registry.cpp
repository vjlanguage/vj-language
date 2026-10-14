/**
 * @file metadata_registry.cpp
 * @brief Loads compiler-emitted introspection metadata into the runtime registry.
 */

#include "vj/runtime/metadata_registry_impl.hpp"

#include "vj/bytecode.hpp"
#include "vj/types.hpp"
#include "vj/runtime/types_impl.hpp"

#include "../utils/vj_alloc.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

constexpr size_t kMaxMetadataString = 1024U * 1024U;
constexpr uint32_t kMaxMetadataEntries = 65536U;

struct Reader {
    const uint8_t* data = nullptr;
    size_t size = 0;
    size_t position = 0;
    bool error = false;

    bool remaining(size_t count) {
        if (count > size - (position <= size ? position : size)) {
            error = true;
            return false;
        }
        return true;
    }

    uint8_t u8() {
        if (!remaining(1)) return 0;
        return data[position++];
    }

    uint32_t u32() {
        if (!remaining(4)) return 0;
        uint32_t const value = static_cast<uint32_t>(data[position]) |
                               (static_cast<uint32_t>(data[position + 1]) << 8U) |
                               (static_cast<uint32_t>(data[position + 2]) << 16U) |
                               (static_cast<uint32_t>(data[position + 3]) << 24U);
        position += 4;
        return value;
    }

    uint16_t u16() {
        if (!remaining(2)) return 0;
        uint16_t const value = static_cast<uint16_t>(data[position]) |
                               (static_cast<uint16_t>(data[position + 1]) << 8U);
        position += 2;
        return value;
    }

    uint64_t u64() {
        uint64_t const low = u32();
        uint64_t const high = u32();
        return low | (high << 32U);
    }

    bool string(std::string* output) {
        uint32_t const length = u32();
        if (error || length > kMaxMetadataString || !remaining(length)) return false;
        output->assign(reinterpret_cast<const char*>(data + position), length);
        position += length;
        return true;
    }
};

struct ParsedField {
    std::string name;
    uint32_t type_id = 0;
    uint32_t flags = 0;
    std::string documentation;
    VjFieldDefaultKind default_kind = VJ_FIELD_DEFAULT_NONE;
    int64_t default_int = 0;
    double default_float = 0.0;
    std::string default_string;
    uint32_t default_source_line = 0;
    uint32_t default_source_column = 0;
    uint32_t default_source_offset = 0;
    uint32_t default_source_end_offset = 0;
    VjMetadataVisibility visibility = VJ_METADATA_INTERNAL;
};

struct ParsedMethod {
    std::string name;
    uint32_t function_id = 0;
    VjMetadataVisibility visibility = VJ_METADATA_INTERNAL;
    uint32_t flags = 0;
};

struct ParsedVariant {
    std::string name;
    std::vector<uint32_t> payload_type_ids;
    uint32_t flags = 0;
};

struct ParsedParameter {
    std::string name;
    uint32_t type_id = 0;
    uint32_t flags = 0;
    VjFunctionDefaultKind default_kind = VJ_FUNCTION_DEFAULT_NONE;
    int64_t default_int = 0;
    double default_float = 0.0;
    std::string default_string;
    uint32_t default_source_line = 0;
    uint32_t default_source_column = 0;
    uint32_t default_source_offset = 0;
    uint32_t default_source_end_offset = 0;
};

struct ParsedType {
    uint32_t id = 0;
    uint8_t kind = 0;
    uint32_t flags = 0;
    std::string name;
    std::string defining_module_path;
    uint64_t declaration_offset = 0;
    bool has_declaration_offset = false;
    uint32_t element_type_id = 0;
    uint32_t key_type_id = 0;
    uint32_t value_type_id = 0;
    uint32_t parent_type_id = 0;
    std::vector<uint32_t> parent_type_ids;
    std::string documentation;
    VjSourceSpan source_span{};
    std::vector<ParsedField> fields;
    std::vector<ParsedMethod> methods;
    std::vector<ParsedParameter> parameters;
    std::vector<uint32_t> arguments;
    std::vector<ParsedVariant> variants;
};

struct ParsedFunction {
    uint32_t id = 0;
    uint32_t flags = 0;
    VjMetadataVisibility visibility = VJ_METADATA_PRIVATE;
    std::string name;
    std::string documentation;
    std::string return_name;
    uint32_t return_type_id = 0;
    VjSourceSpan source_span{};
    std::vector<ParsedParameter> parameters;
    struct Capture {
        std::string name;
        uint32_t type_id = 0;
        uint32_t index = 0;
    };
    std::vector<Capture> captures;
};

struct ParsedDebugInfo {
    uint32_t function_id = 0;
    std::vector<VjFunctionDebugLineInfo> lines;
    struct Local {
        std::string name;
        uint32_t slot = 0;
        uint32_t type_index = 0;
        uint32_t type_id = 0;
        uint32_t start_pc = 0;
        uint32_t end_pc = 0;
    };
    std::vector<Local> locals;
};

struct ParsedExport {
    std::string name;
    VjModuleExportKind kind = VJ_MODULE_EXPORT_FUNCTION;
    uint32_t type_id = 0;
    uint32_t function_id = 0;
    std::string origin_module_name;
    std::string origin_name;
    std::string owner_module_name;
};

struct ParsedArtifact {
    std::string module_name;
    std::string source_file;
    std::vector<uint8_t> source_snapshot;
    uint64_t source_snapshot_identity = 0;
    std::string documentation;
    uint64_t identity = 0;
    uint8_t metadata_profile = 0;
    std::vector<ParsedType> types;
    std::vector<ParsedFunction> functions;
    std::vector<ParsedDebugInfo> debug_info;
    std::vector<ParsedExport> exports;
};

static void append_nominal_key_text(std::string* key, const std::string& value) {
    key->append(std::to_string(value.size()));
    key->push_back(':');
    key->append(value);
}

static bool append_nominal_type_key(const ParsedArtifact& artifact, uint32_t local_id,
                                    std::vector<uint8_t>* visiting, std::string* key) {
    if (local_id == 0 || local_id > artifact.types.size() ||
        (*visiting)[local_id - 1] != 0) return false;
    (*visiting)[local_id - 1] = 1;
    const ParsedType& type = artifact.types[local_id - 1];
    if (type.id != local_id) {
        (*visiting)[local_id - 1] = 0;
        return false;
    }
    bool valid = true;
    if (type.has_declaration_offset) {
        key->push_back('N');
        key->append(std::to_string(type.kind));
        key->push_back(':');
        append_nominal_key_text(key, type.defining_module_path);
        key->append(std::to_string(type.declaration_offset));
        key->push_back(':');
        append_nominal_key_text(key, type.name);
        key->append(std::to_string(type.arguments.size()));
        key->push_back(':');
        for (uint32_t argument : type.arguments) {
            if (!append_nominal_type_key(artifact, argument, visiting, key)) {
                valid = false;
                break;
            }
        }
    } else if (type.kind == VJ_TYPE_ARRAY && type.element_type_id != 0) {
        key->push_back('A');
        valid = append_nominal_type_key(artifact, type.element_type_id, visiting, key);
    } else if (type.kind == VJ_TYPE_MAP && type.key_type_id != 0 &&
               type.value_type_id != 0) {
        key->push_back('M');
        valid = append_nominal_type_key(artifact, type.key_type_id, visiting, key) &&
                append_nominal_type_key(artifact, type.value_type_id, visiting, key);
    } else {
        key->push_back('P');
        key->append(std::to_string(type.kind));
        key->push_back(':');
        append_nominal_key_text(key, type.name);
    }
    (*visiting)[local_id - 1] = 0;
    return valid;
}

static bool nominal_type_key(const ParsedArtifact& artifact, uint32_t local_id,
                             std::string* key) {
    key->clear();
    std::vector<uint8_t> visiting(artifact.types.size(), 0);
    return append_nominal_type_key(artifact, local_id, &visiting, key);
}

static bool nominal_layout_key(const ParsedArtifact& artifact, const ParsedType& type,
                               std::string* layout) {
    layout->clear();
    layout->append(std::to_string(type.kind));
    layout->push_back(':');
    layout->append(std::to_string(type.fields.size()));
    layout->push_back(':');
    for (const ParsedField& field : type.fields) {
        append_nominal_key_text(layout, field.name);
        layout->append(std::to_string(field.flags));
        layout->push_back(':');
        layout->append(std::to_string(field.visibility));
        layout->push_back(':');
        std::string field_type;
        if (field.type_id != 0 &&
            !nominal_type_key(artifact, field.type_id, &field_type)) return false;
        append_nominal_key_text(layout, field_type);
    }
    return true;
}

struct DeferredMetadataArtifact {
    const uint8_t* data = nullptr;
    size_t size = 0;
    uint64_t identity = 0;
};

static bool read_count(Reader* reader, uint32_t* count) {
    *count = reader->u32();
    return !reader->error && *count <= kMaxMetadataEntries;
}

static uint64_t calculate_identity(const uint8_t* data, size_t size) {
    uint64_t hash = 1469598103934665603ULL;
    for (size_t index = 0; index < size; index++) {
        if (index >= 12 && index < 20) continue;
        hash ^= data[index];
        hash *= 1099511628211ULL;
    }
    return hash;
}

static bool parse_artifact(const uint8_t* data, size_t size, ParsedArtifact* artifact) {
    if (!data || size < 24 || !artifact) return false;

    Reader reader{data, size};
    if (reader.u32() != BC_METADATA_MAGIC || reader.u32() != BC_METADATA_VERSION) {
        return false;
    }

    uint8_t const profile = reader.u8();
    (void)reader.u8();
    (void)reader.u8();
    (void)reader.u8();
    uint64_t const identity = static_cast<uint64_t>(reader.u32()) |
                              (static_cast<uint64_t>(reader.u32()) << 32U);
    if (reader.error || profile > BC_METADATA_PROFILE_FULL || identity == 0) return false;
    artifact->identity = identity;
    artifact->metadata_profile = profile;

    uint32_t type_count = 0;
    uint32_t function_count = 0;
    uint32_t export_count = 0;
    if (!read_count(&reader, &type_count) || !read_count(&reader, &function_count) ||
        !read_count(&reader, &export_count) || !reader.string(&artifact->module_name)) {
        return false;
    }

    artifact->types.reserve(type_count);
    for (uint32_t i = 0; i < type_count; i++) {
        ParsedType type;
        type.id = reader.u32();
        type.kind = reader.u8();
        type.flags = reader.u32();
        if (!reader.string(&type.name)) return false;
        if (!reader.string(&type.defining_module_path)) return false;
        const uint8_t has_declaration_offset = reader.u8();
        type.declaration_offset = reader.u64();
        if (reader.error || has_declaration_offset > 1 ||
            type.defining_module_path.empty() != (has_declaration_offset == 0) ||
            (!has_declaration_offset && type.declaration_offset != 0)) return false;
        type.has_declaration_offset = has_declaration_offset != 0;
        type.element_type_id = reader.u32();
        type.key_type_id = reader.u32();
        type.value_type_id = reader.u32();
        type.parent_type_id = reader.u32();
        uint32_t parent_count = reader.u32();
        if (parent_count > kMaxMetadataEntries) return false;
        type.parent_type_ids.reserve(parent_count);
        for (uint32_t parent = 0; parent < parent_count; parent++) {
            type.parent_type_ids.push_back(reader.u32());
        }
        if (reader.error) return false;
        if (profile == BC_METADATA_PROFILE_FULL) {
            type.source_span.start_line = reader.u32();
            type.source_span.start_column = reader.u32();
            type.source_span.start_offset = reader.u32();
            type.source_span.end_line = reader.u32();
            type.source_span.end_column = reader.u32();
            type.source_span.end_offset = reader.u32();
        }

        uint32_t field_count = 0;
        if (!read_count(&reader, &field_count)) return false;
        type.fields.reserve(field_count);
        for (uint32_t field = 0; field < field_count; field++) {
            ParsedField parsed;
            if (!reader.string(&parsed.name)) return false;
            parsed.type_id = reader.u32();
            parsed.flags = reader.u32();
            uint32_t const encoded_visibility =
                (parsed.flags & VJ_TYPEFIELD_VISIBILITY_MASK) >> VJ_TYPEFIELD_VISIBILITY_SHIFT;
            if (encoded_visibility <= VJ_METADATA_INTERNAL) {
                parsed.visibility = static_cast<VjMetadataVisibility>(encoded_visibility);
            }
            parsed.flags &= ~VJ_TYPEFIELD_VISIBILITY_MASK;
            if (profile == BC_METADATA_PROFILE_FULL && !reader.string(&parsed.documentation)) {
                return false;
            }
            if (profile == BC_METADATA_PROFILE_FULL) {
                parsed.default_kind = static_cast<VjFieldDefaultKind>(reader.u8());
                switch (parsed.default_kind) {
                    case VJ_FIELD_DEFAULT_BOOL:
                    case VJ_FIELD_DEFAULT_INT:
                        parsed.default_int = static_cast<int64_t>(reader.u64());
                        break;
                    case VJ_FIELD_DEFAULT_FLOAT: {
                        uint64_t bits = reader.u64();
                        memcpy(&parsed.default_float, &bits, sizeof(bits));
                        break;
                    }
                    case VJ_FIELD_DEFAULT_STRING:
                        if (!reader.string(&parsed.default_string)) return false;
                        break;
                    default:
                        break;
                }
                parsed.default_source_line = reader.u32();
                parsed.default_source_column = reader.u32();
                parsed.default_source_offset = reader.u32();
                parsed.default_source_end_offset = reader.u32();
            }
            type.fields.push_back(std::move(parsed));
        }

        uint32_t method_count = 0;
        if (!read_count(&reader, &method_count)) return false;
        type.methods.reserve(method_count);
        for (uint32_t method = 0; method < method_count; method++) {
            ParsedMethod parsed;
            if (!reader.string(&parsed.name)) return false;
            parsed.function_id = reader.u32();
            parsed.visibility = static_cast<VjMetadataVisibility>(reader.u8());
            parsed.flags = reader.u32();
            type.methods.push_back(std::move(parsed));
        }

        uint32_t generic_count = 0;
        if (!read_count(&reader, &generic_count)) return false;
        type.parameters.reserve(generic_count);
        for (uint32_t parameter = 0; parameter < generic_count; parameter++) {
            ParsedParameter parsed;
            if (!reader.string(&parsed.name)) return false;
            parsed.type_id = reader.u32();
            parsed.flags = reader.u32();
            type.parameters.push_back(std::move(parsed));
        }
        uint32_t applied_count = 0;
        if (!read_count(&reader, &applied_count)) return false;
        type.arguments.reserve(applied_count);
        for (uint32_t argument = 0; argument < applied_count; argument++) {
            type.arguments.push_back(reader.u32());
        }
        uint32_t variant_count = 0;
        if (!read_count(&reader, &variant_count)) return false;
        type.variants.reserve(variant_count);
        for (uint32_t variant = 0; variant < variant_count; variant++) {
            ParsedVariant parsed;
            if (!reader.string(&parsed.name)) return false;
            uint32_t payload_count = 0;
            if (!read_count(&reader, &payload_count)) return false;
            parsed.payload_type_ids.reserve(payload_count);
            for (uint32_t payload = 0; payload < payload_count; payload++) {
                parsed.payload_type_ids.push_back(reader.u32());
            }
            parsed.flags = reader.u32();
            type.variants.push_back(std::move(parsed));
        }
        if (profile == BC_METADATA_PROFILE_FULL && !reader.string(&type.documentation)) {
            return false;
        }
        artifact->types.push_back(std::move(type));
    }

    artifact->functions.reserve(function_count);
    for (uint32_t i = 0; i < function_count; i++) {
        ParsedFunction function;
        function.id = reader.u32();
        function.flags = reader.u32();
        function.visibility = static_cast<VjMetadataVisibility>(reader.u8());
        if (!reader.string(&function.name) || !reader.string(&function.return_name)) return false;
        function.return_type_id = reader.u32();
        if (profile == BC_METADATA_PROFILE_FULL) {
            function.source_span.start_line = reader.u32();
            function.source_span.start_column = reader.u32();
            function.source_span.start_offset = reader.u32();
            function.source_span.end_line = reader.u32();
            function.source_span.end_column = reader.u32();
            function.source_span.end_offset = reader.u32();
        }

        uint32_t parameter_count = 0;
        if (!read_count(&reader, &parameter_count)) return false;
        function.parameters.reserve(parameter_count);
        for (uint32_t parameter = 0; parameter < parameter_count; parameter++) {
            ParsedParameter parsed;
            if (!reader.string(&parsed.name)) return false;
            parsed.type_id = reader.u32();
            parsed.flags = reader.u32();
            parsed.default_kind = static_cast<VjFunctionDefaultKind>(reader.u8());
            switch (parsed.default_kind) {
                case VJ_FUNCTION_DEFAULT_BOOL:
                case VJ_FUNCTION_DEFAULT_INT:
                    parsed.default_int = static_cast<int64_t>(reader.u64());
                    break;
                case VJ_FUNCTION_DEFAULT_FLOAT: {
                    uint64_t bits = reader.u64();
                    memcpy(&parsed.default_float, &bits, sizeof(bits));
                    break;
                }
                case VJ_FUNCTION_DEFAULT_STRING:
                    if (!reader.string(&parsed.default_string)) return false;
                    break;
                default:
                    break;
            }
            if (profile == BC_METADATA_PROFILE_FULL) {
                parsed.default_source_line = reader.u32();
                parsed.default_source_column = reader.u32();
                parsed.default_source_offset = reader.u32();
                parsed.default_source_end_offset = reader.u32();
            }
            function.parameters.push_back(std::move(parsed));
        }
        if (profile == BC_METADATA_PROFILE_FULL) {
            uint32_t capture_count = 0;
            if (!read_count(&reader, &capture_count)) return false;
            function.captures.reserve(capture_count);
            for (uint32_t capture = 0; capture < capture_count; capture++) {
                ParsedFunction::Capture parsed_capture;
                if (!reader.string(&parsed_capture.name)) return false;
                parsed_capture.type_id = reader.u32();
                parsed_capture.index = capture;
                function.captures.push_back(std::move(parsed_capture));
            }
        }
        if (profile == BC_METADATA_PROFILE_FULL && !reader.string(&function.documentation)) {
            return false;
        }
        artifact->functions.push_back(std::move(function));
    }

    artifact->exports.reserve(export_count);
    for (uint32_t i = 0; i < export_count; i++) {
        ParsedExport exported;
        if (!reader.string(&exported.name)) return false;
        exported.kind = static_cast<VjModuleExportKind>(reader.u8());
        exported.type_id = reader.u32();
        exported.function_id = reader.u32();
        if (!reader.string(&exported.origin_module_name) ||
            !reader.string(&exported.origin_name) ||
            !reader.string(&exported.owner_module_name)) return false;
        artifact->exports.push_back(std::move(exported));
    }

    if (profile == BC_METADATA_PROFILE_FULL) {
        if (!reader.string(&artifact->source_file)) return false;
        uint32_t const snapshot_size = reader.u32();
        if (reader.error || snapshot_size > BC_MAX_EMBEDDED_SOURCE_SNAPSHOT_SIZE) return false;
        uint64_t const snapshot_identity = static_cast<uint64_t>(reader.u32()) |
                                           (static_cast<uint64_t>(reader.u32()) << 32U);
        if (reader.error || !reader.remaining(snapshot_size)) return false;
        artifact->source_snapshot.assign(reader.data + reader.position,
                                         reader.data + reader.position + snapshot_size);
        reader.position += snapshot_size;
        artifact->source_snapshot_identity = snapshot_identity;
        uint64_t calculated_snapshot_identity = 1469598103934665603ULL;
        for (uint8_t byte : artifact->source_snapshot) {
            calculated_snapshot_identity ^= byte;
            calculated_snapshot_identity *= 1099511628211ULL;
        }
        if (calculated_snapshot_identity == 0) calculated_snapshot_identity = 1;
        if (snapshot_identity != calculated_snapshot_identity) return false;
        if (!reader.string(&artifact->documentation)) return false;
        uint32_t debug_count = 0;
        if (!read_count(&reader, &debug_count)) return false;
        artifact->debug_info.reserve(debug_count);
        for (uint32_t debug = 0; debug < debug_count; debug++) {
            ParsedDebugInfo parsed_debug;
            // Bytecode function-table indices are zero-based; the canonical
            // introspection function artifact IDs are one-based.
            parsed_debug.function_id = reader.u32() + 1U;
            uint32_t line_count = 0;
            if (!read_count(&reader, &line_count)) return false;
            parsed_debug.lines.reserve(line_count);
            for (uint32_t line = 0; line < line_count; line++) {
                VjFunctionDebugLineInfo source_line{};
                source_line.pc = reader.u32();
                source_line.line = reader.u32();
                parsed_debug.lines.push_back(source_line);
            }
            uint32_t local_count = 0;
            if (!read_count(&reader, &local_count)) return false;
            parsed_debug.locals.reserve(local_count);
            for (uint32_t local = 0; local < local_count; local++) {
                std::string local_name;
                if (!reader.string(&local_name)) return false;
                ParsedDebugInfo::Local parsed_local;
                parsed_local.name = std::move(local_name);
                parsed_local.slot = reader.u16();
                parsed_local.type_index = reader.u16();
                parsed_local.type_id = reader.u32();
                parsed_local.start_pc = reader.u32();
                parsed_local.end_pc = reader.u32();
                parsed_debug.locals.push_back(parsed_local);
            }
            artifact->debug_info.push_back(std::move(parsed_debug));
        }
    }

    return !reader.error && reader.position == reader.size &&
           identity == calculate_identity(data, size);
}

// Deferred dependency metadata is normally an immutable execution contract,
// not an immediate reflection request.  The source launcher may retain many
// complete graphs in one aggregate, so the deferred lookup index must be able
// to answer a public-type query without constructing every ParsedType and
// ParsedFunction first.  These scanners only advance an authenticated reader;
// they allocate nothing and deliberately do not publish runtime descriptors.
static bool skip_metadata_string(Reader* reader) {
    const uint32_t length = reader->u32();
    return !reader->error && length <= kMaxMetadataString && reader->remaining(length)
        ? (reader->position += length, true)
        : false;
}

static bool skip_field_default(Reader* reader, bool full) {
    if (!full) return true;
    const uint8_t kind = reader->u8();
    switch (kind) {
        case VJ_FIELD_DEFAULT_BOOL:
        case VJ_FIELD_DEFAULT_INT:
        case VJ_FIELD_DEFAULT_FLOAT:
            (void)reader->u64();
            break;
        case VJ_FIELD_DEFAULT_STRING:
            if (!skip_metadata_string(reader)) return false;
            break;
        default:
            break;
    }
    (void)reader->u32();
    (void)reader->u32();
    (void)reader->u32();
    (void)reader->u32();
    return !reader->error;
}

static bool skip_metadata_type(Reader* reader, bool full) {
    (void)reader->u32();
    (void)reader->u8();
    (void)reader->u32();
    if (!skip_metadata_string(reader)) return false;
    if (!skip_metadata_string(reader)) return false;
    (void)reader->u8();
    (void)reader->u64();
    (void)reader->u32();
    (void)reader->u32();
    (void)reader->u32();
    (void)reader->u32();
    const uint32_t parent_count = reader->u32();
    if (parent_count > kMaxMetadataEntries ||
        !reader->remaining(static_cast<size_t>(parent_count) * sizeof(uint32_t))) return false;
    reader->position += static_cast<size_t>(parent_count) * sizeof(uint32_t);
    if (full) {
        if (!reader->remaining(6U * sizeof(uint32_t))) return false;
        reader->position += 6U * sizeof(uint32_t);
    }
    uint32_t count = reader->u32();
    if (count > kMaxMetadataEntries) return false;
    for (uint32_t index = 0; index < count; ++index) {
        if (!skip_metadata_string(reader)) return false;
        (void)reader->u32();
        (void)reader->u32();
        if (!skip_field_default(reader, full)) return false;
    }
    count = reader->u32();
    if (count > kMaxMetadataEntries) return false;
    for (uint32_t index = 0; index < count; ++index) {
        if (!skip_metadata_string(reader)) return false;
        (void)reader->u32();
        (void)reader->u8();
        (void)reader->u32();
    }
    count = reader->u32();
    if (count > kMaxMetadataEntries) return false;
    for (uint32_t index = 0; index < count; ++index) {
        if (!skip_metadata_string(reader)) return false;
        (void)reader->u32();
        (void)reader->u32();
    }
    count = reader->u32();
    if (count > kMaxMetadataEntries ||
        !reader->remaining(static_cast<size_t>(count) * sizeof(uint32_t))) return false;
    reader->position += static_cast<size_t>(count) * sizeof(uint32_t);
    count = reader->u32();
    if (count > kMaxMetadataEntries) return false;
    for (uint32_t index = 0; index < count; ++index) {
        if (!skip_metadata_string(reader)) return false;
        const uint32_t payload_count = reader->u32();
        if (payload_count > kMaxMetadataEntries ||
            !reader->remaining(static_cast<size_t>(payload_count) * sizeof(uint32_t))) {
            return false;
        }
        reader->position += static_cast<size_t>(payload_count) * sizeof(uint32_t);
        (void)reader->u32();
    }
    if (full && !skip_metadata_string(reader)) return false;
    return !reader->error;
}

static bool skip_function_default(Reader* reader) {
    const uint8_t kind = reader->u8();
    switch (kind) {
        case VJ_FUNCTION_DEFAULT_BOOL:
        case VJ_FUNCTION_DEFAULT_INT:
        case VJ_FUNCTION_DEFAULT_FLOAT:
            (void)reader->u64();
            break;
        case VJ_FUNCTION_DEFAULT_STRING:
            if (!skip_metadata_string(reader)) return false;
            break;
        default:
            break;
    }
    return !reader->error;
}

static bool skip_metadata_function(Reader* reader, bool full) {
    (void)reader->u32();
    (void)reader->u32();
    (void)reader->u8();
    if (!skip_metadata_string(reader) || !skip_metadata_string(reader)) return false;
    (void)reader->u32();
    if (full) {
        if (!reader->remaining(6U * sizeof(uint32_t))) return false;
        reader->position += 6U * sizeof(uint32_t);
    }
    uint32_t count = reader->u32();
    if (count > kMaxMetadataEntries) return false;
    for (uint32_t index = 0; index < count; ++index) {
        if (!skip_metadata_string(reader)) return false;
        (void)reader->u32();
        (void)reader->u32();
        if (!skip_function_default(reader)) return false;
        if (full) {
            if (!reader->remaining(4U * sizeof(uint32_t))) return false;
            reader->position += 4U * sizeof(uint32_t);
        }
    }
    if (full) {
        count = reader->u32();
        if (count > kMaxMetadataEntries) return false;
        for (uint32_t index = 0; index < count; ++index) {
            if (!skip_metadata_string(reader)) return false;
            (void)reader->u32();
            (void)reader->u32();
        }
        if (!skip_metadata_string(reader)) return false;
    }
    return !reader->error;
}

static bool deferred_artifact_exports_type(const DeferredMetadataArtifact& artifact,
                                           const char* name) {
    if (!artifact.data || artifact.size < 24 || !name || name[0] == '\0') return false;
    Reader reader{artifact.data, artifact.size};
    if (reader.u32() != BC_METADATA_MAGIC || reader.u32() != BC_METADATA_VERSION) return false;
    const uint8_t profile = reader.u8();
    (void)reader.u8();
    (void)reader.u8();
    (void)reader.u8();
    (void)reader.u64();
    if (profile > BC_METADATA_PROFILE_FULL) return false;
    const bool full = profile == BC_METADATA_PROFILE_FULL;
    uint32_t type_count = 0;
    uint32_t function_count = 0;
    uint32_t export_count = 0;
    if (!read_count(&reader, &type_count) || !read_count(&reader, &function_count) ||
        !read_count(&reader, &export_count) || !skip_metadata_string(&reader)) return false;
    for (uint32_t index = 0; index < type_count; ++index) {
        if (!skip_metadata_type(&reader, full)) return false;
    }
    for (uint32_t index = 0; index < function_count; ++index) {
        if (!skip_metadata_function(&reader, full)) return false;
    }
    if (full) {
        if (!skip_metadata_string(&reader)) return false;
        const uint32_t snapshot_size = reader.u32();
        (void)reader.u64();
        if (snapshot_size > BC_MAX_EMBEDDED_SOURCE_SNAPSHOT_SIZE ||
            !reader.remaining(snapshot_size)) return false;
        reader.position += snapshot_size;
        if (!skip_metadata_string(&reader)) return false;
        const uint32_t debug_count = reader.u32();
        if (debug_count > kMaxMetadataEntries) return false;
        for (uint32_t index = 0; index < debug_count; ++index) {
            (void)reader.u32();
            uint32_t line_count = reader.u32();
            if (line_count > kMaxMetadataEntries ||
                !reader.remaining(static_cast<size_t>(line_count) * 2U * sizeof(uint32_t))) return false;
            reader.position += static_cast<size_t>(line_count) * 2U * sizeof(uint32_t);
            uint32_t local_count = reader.u32();
            if (local_count > kMaxMetadataEntries) return false;
            for (uint32_t local = 0; local < local_count; ++local) {
                if (!skip_metadata_string(&reader)) return false;
                if (!reader.remaining(sizeof(uint16_t) * 2U + sizeof(uint32_t) * 3U)) return false;
                reader.position += sizeof(uint16_t) * 2U + sizeof(uint32_t) * 3U;
            }
        }
    }
    for (uint32_t index = 0; index < export_count; ++index) {
        uint32_t name_length = reader.u32();
        if (reader.error || name_length > kMaxMetadataString || !reader.remaining(name_length)) return false;
        const bool name_matches = strlen(name) == name_length &&
            memcmp(reader.data + reader.position, name, name_length) == 0;
        reader.position += name_length;
        const uint8_t kind = reader.u8();
        (void)reader.u32();
        (void)reader.u32();
        if (!skip_metadata_string(&reader) || !skip_metadata_string(&reader) ||
            !skip_metadata_string(&reader)) return false;
        if (name_matches && kind == VJ_MODULE_EXPORT_TYPE) return true;
    }
    return false;
}

static VjTypeKind map_type_kind(uint8_t kind) {
    // Metadata v2 stores the canonical VjTypeKind. Keep the historical IR
    // struct value accepted for hand-built v2 fixtures.
    switch (kind) {
        case VJ_TYPE_VOID: return VJ_TYPE_VOID;
        case VJ_TYPE_NULL: return VJ_TYPE_NULL;
        case VJ_TYPE_BOOL: return VJ_TYPE_BOOL;
        case VJ_TYPE_INT: return VJ_TYPE_INT;
        case VJ_TYPE_FLOAT: return VJ_TYPE_FLOAT;
        case VJ_TYPE_STRING: return VJ_TYPE_STRING;
        case VJ_TYPE_ARRAY: return VJ_TYPE_ARRAY;
        case VJ_TYPE_MAP: return VJ_TYPE_MAP;
        case VJ_TYPE_FUNCTION: return VJ_TYPE_FUNCTION;
        case VJ_TYPE_CLOSURE: return VJ_TYPE_CLOSURE;
        case VJ_TYPE_CLASS: return VJ_TYPE_CLASS;
        case VJ_TYPE_MODULE: return VJ_TYPE_MODULE;
        case VJ_TYPE_ANY: return VJ_TYPE_ANY;
        case VJ_TYPE_STRUCT: return VJ_TYPE_STRUCT;
        case VJ_TYPE_ENUM: return VJ_TYPE_ENUM;
        case VJ_TYPE_INTERFACE: return VJ_TYPE_INTERFACE;
        case VJ_TYPE_UNION: return VJ_TYPE_UNION;
        case VJ_TYPE_OPAQUE: return VJ_TYPE_OPAQUE;
        case 11: return VJ_TYPE_STRUCT; // legacy IR_TYPE_STRUCT fixture
        default: return VJ_TYPE_OPAQUE;
    }
}

static uint32_t map_id(const std::unordered_map<uint32_t, uint32_t>& ids, uint32_t local_id) {
    if (local_id == 0) return 0;
    auto const found = ids.find(local_id);
    return found == ids.end() ? 0 : found->second;
}

static bool is_builtin_metadata_name(const std::string& name) {
    return name == "void" || name == "null" || name == "bool" || name == "int" ||
           name == "float" || name == "string" || name == "any" || name == "array" ||
           name == "map" || name == "function" || name == "closure" ||
           name == "instance" || name == "interface" || name == "opaque";
}

static void append_json_string(const std::string& value, std::string* output) {
    output->push_back('"');
    for (unsigned char byte : value) {
        switch (byte) {
            case '"': output->append("\\\""); break;
            case '\\': output->append("\\\\"); break;
            case '\b': output->append("\\b"); break;
            case '\f': output->append("\\f"); break;
            case '\n': output->append("\\n"); break;
            case '\r': output->append("\\r"); break;
            case '\t': output->append("\\t"); break;
            default:
                if (byte < 0x20U) {
                    char escaped[7];
                    snprintf(escaped, sizeof(escaped), "\\u%04x", byte);
                    output->append(escaped);
                } else {
                    output->push_back(static_cast<char>(byte));
                }
                break;
        }
    }
    output->push_back('"');
}

static void append_json_span(const VjSourceSpan& span, std::string* output) {
    output->append("{\"startLine\":");
    output->append(std::to_string(span.start_line));
    output->append(",\"startColumn\":");
    output->append(std::to_string(span.start_column));
    output->append(",\"startOffset\":");
    output->append(std::to_string(span.start_offset));
    output->append(",\"endLine\":");
    output->append(std::to_string(span.end_line));
    output->append(",\"endColumn\":");
    output->append(std::to_string(span.end_column));
    output->append(",\"endOffset\":");
    output->append(std::to_string(span.end_offset));
    output->push_back('}');
}

static void append_json_type(const ParsedType& type, std::string* output) {
    output->append("{\"id\":");
    output->append(std::to_string(type.id));
    output->append(",\"kind\":");
    output->append(std::to_string(type.kind));
    output->append(",\"flags\":");
    output->append(std::to_string(type.flags));
    output->append(",\"name\":");
    append_json_string(type.name, output);
    output->append(",\"sourceSpan\":");
    append_json_span(type.source_span, output);
    output->append(",\"fields\":[");
    for (size_t index = 0; index < type.fields.size(); index++) {
        if (index != 0) output->push_back(',');
        const ParsedField& field = type.fields[index];
        output->append("{\"name\":");
        append_json_string(field.name, output);
        output->append(",\"typeId\":");
        output->append(std::to_string(field.type_id));
        output->append(",\"visibility\":");
        output->append(std::to_string(static_cast<uint8_t>(field.visibility)));
        output->append(",\"index\":");
        output->append(std::to_string(index));
        output->push_back('}');
    }
    output->append("],\"methods\":[");
    for (size_t index = 0; index < type.methods.size(); index++) {
        if (index != 0) output->push_back(',');
        const ParsedMethod& method = type.methods[index];
        output->append("{\"name\":");
        append_json_string(method.name, output);
        output->append(",\"functionId\":");
        output->append(std::to_string(method.function_id));
        output->append(",\"visibility\":");
        output->append(std::to_string(static_cast<uint8_t>(method.visibility)));
        output->push_back('}');
    }
    output->append("]}");
}

static void append_json_function(const ParsedFunction& function, std::string* output) {
    output->append("{\"id\":");
    output->append(std::to_string(function.id));
    output->append(",\"flags\":");
    output->append(std::to_string(function.flags));
    output->append(",\"visibility\":");
    output->append(std::to_string(static_cast<uint8_t>(function.visibility)));
    output->append(",\"name\":");
    append_json_string(function.name, output);
    output->append(",\"returnTypeId\":");
    output->append(std::to_string(function.return_type_id));
    output->append(",\"sourceSpan\":");
    append_json_span(function.source_span, output);
    output->append("}");
}

} // namespace

namespace vj::runtime {

namespace {

std::vector<DeferredMetadataArtifact>& deferred_metadata_artifacts() {
    static std::vector<DeferredMetadataArtifact> artifacts;
    return artifacts;
}

std::unordered_map<uint64_t, size_t>& deferred_metadata_artifact_sizes() {
    static std::unordered_map<uint64_t, size_t> artifacts;
    return artifacts;
}

std::unordered_map<uint64_t, size_t>& registered_metadata_artifacts() {
    static std::unordered_map<uint64_t, size_t> artifacts;
    return artifacts;
}

std::unordered_map<std::string, uint32_t>& canonical_nominal_type_ids() {
    static std::unordered_map<std::string, uint32_t> ids;
    return ids;
}

std::unordered_map<std::string, std::string>& canonical_nominal_layouts() {
    static std::unordered_map<std::string, std::string> layouts;
    return layouts;
}

bool& flushing_deferred_metadata() {
    static bool flushing = false;
    return flushing;
}

}  // namespace

void metadata_defer_artifact_impl(const uint8_t* data, size_t size,
                                  uint64_t identity) {
    if (!data || size == 0 || identity == 0) return;
    auto& index = deferred_metadata_artifact_sizes();
    const auto known = index.find(identity);
    if (known != index.end() && known->second == size) return;
    auto& deferred = deferred_metadata_artifacts();
    deferred.push_back({data, size, identity});
    index[identity] = size;
}

bool metadata_materialize_deferred_public_type_impl(const char* name) {
    if (!name || name[0] == '\0') return false;
    auto& deferred = deferred_metadata_artifacts();
    for (const DeferredMetadataArtifact& artifact : deferred) {
        if (!deferred_artifact_exports_type(artifact, name)) continue;
        if (std::getenv("VJ_RUN_CACHE_DEBUG")) {
            std::fprintf(stderr,
                         "[metadata] materialize public type name=%s artifact=%llu size=%zu\n",
                         name, static_cast<unsigned long long>(artifact.identity),
                         artifact.size);
        }
        return metadata_register_artifact_known_identity_impl(
            artifact.data, artifact.size, artifact.identity);
    }
    if (std::getenv("VJ_RUN_CACHE_DEBUG")) {
        std::fprintf(stderr, "[metadata] public type miss name=%s deferred=%zu; flushing\n",
                     name, deferred.size());
    }
    return false;
}

bool metadata_materialize_deferred_artifact_identity_impl(uint64_t identity) {
    if (identity == 0) return false;
    for (const DeferredMetadataArtifact& artifact : deferred_metadata_artifacts()) {
        if (artifact.identity == identity) {
            return metadata_register_artifact_known_identity_impl(
                artifact.data, artifact.size, identity);
        }
    }
    return false;
}

bool metadata_flush_deferred_impl() {
    bool& flushing = flushing_deferred_metadata();
    if (flushing) return false;
    flushing = true;
    auto deferred = std::move(deferred_metadata_artifacts());
    deferred_metadata_artifacts().clear();
    deferred_metadata_artifact_sizes().clear();
    if (std::getenv("VJ_RUN_CACHE_DEBUG")) {
        std::fprintf(stderr, "[metadata] flush deferred artifacts=%zu\n", deferred.size());
    }
    bool success = true;
    for (const DeferredMetadataArtifact& artifact : deferred) {
        if (!metadata_register_artifact_impl(artifact.data, artifact.size)) {
            success = false;
            break;
        }
    }
    flushing = false;
    return success;
}

void metadata_clear_deferred_impl() {
    deferred_metadata_artifacts().clear();
    deferred_metadata_artifact_sizes().clear();
}

void metadata_clear_registered_artifacts_impl() {
    registered_metadata_artifacts().clear();
    canonical_nominal_type_ids().clear();
    canonical_nominal_layouts().clear();
}

bool metadata_register_artifact_impl(const uint8_t* data, size_t size) {
    // Module loading can encounter the same authenticated metadata artifact
    // through the entry module, a split dependency image, and a lazily loaded
    // source module.  The old path parsed the complete type/function/export
    // graph before discovering that the artifact identity was already
    // registered.  That made repeated lazy module admission quadratic in the
    // metadata surface during source startup.  Validate the fixed header and
    // identity digest first; only an identity not seen in this registry needs
    // the full semantic parse below.
    if (!data || size < 24) return false;
    Reader header{data, size};
    const uint32_t magic = header.u32();
    const uint32_t version = header.u32();
    (void)header.u8();
    (void)header.u8();
    (void)header.u8();
    (void)header.u8();
    const uint64_t stored_identity = header.u64();
    const uint64_t calculated_identity = calculate_identity(data, size);
    if (header.error || magic != BC_METADATA_MAGIC || version != BC_METADATA_VERSION ||
        stored_identity == 0 || stored_identity != calculated_identity) {
        return false;
    }
    auto& registered = registered_metadata_artifacts();
    const auto known = registered.find(stored_identity);
    if (known != registered.end() && known->second == size) return true;

    ParsedArtifact artifact;
    if (!parse_artifact(data, size, &artifact) || artifact.module_name.empty()) return false;
    if (!vj_types_init()) return false;

    // Re-loading the exact artifact is idempotent. A new artifact for the same
    // module must continue through the stable-ID replacement path below. The
    // identity check also verifies that every type descriptor is present:
    // native introspection may have published a module shell before a lazy
    // dependency publishes its concrete type metadata, and that shell must
    // not suppress the later completion of the registry.
    const VjModuleInfo* existing_module = vj_module_find(artifact.module_name.c_str());
    if (existing_module && vj_module_artifact_identity(existing_module) == artifact.identity) {
        bool complete = true;
        for (const ParsedType& parsed : artifact.types) {
            if (!vj::runtime::type_find_by_artifact_identity_impl(
                    artifact.identity, parsed.id)) {
                complete = false;
                break;
            }
        }
        // A native introspection image can publish the type table before a
        // cache sidecar publishes the module export table.  Types alone are
        // not sufficient for public-boundary lookup: `Request` may exist as a
        // descriptor while `vj_type_find_public("Request")` still has no
        // export through which it can be reached.  Treat the module as
        // incomplete until every exported name/kind is present as well.
        if (complete && existing_module->export_count != artifact.exports.size()) {
            complete = false;
        }
        if (complete) {
            for (const ParsedExport& parsed : artifact.exports) {
                bool found_export = false;
                for (size_t index = 0; index < existing_module->export_count; ++index) {
                    const VjModuleExportInfo& existing_export = existing_module->exports[index];
                    if (existing_export.name && parsed.name == existing_export.name &&
                        existing_export.kind == parsed.kind &&
                        existing_export.visibility == VJ_METADATA_PUBLIC) {
                        found_export = true;
                        break;
                    }
                }
                if (!found_export) {
                    complete = false;
                    break;
                }
            }
        }
        if (complete) {
            registered[artifact.identity] = size;
            return true;
        }
    }

    // Reject conflicting declarations before publishing any type or alias from
    // this graph. A failed registration must not leave an earlier graph-local
    // reference bound in the process registry.
    std::unordered_map<std::string, std::string> pending_nominal_layouts;
    for (const ParsedType& parsed : artifact.types) {
        if (!parsed.has_declaration_offset) continue;
        std::string key;
        std::string layout;
        if (!nominal_type_key(artifact, parsed.id, &key) ||
            !nominal_layout_key(artifact, parsed, &layout)) return false;
        const auto known = canonical_nominal_layouts().find(key);
        if (known != canonical_nominal_layouts().end() &&
            known->second != layout) return false;
        const auto [entry, inserted] = pending_nominal_layouts.emplace(key, layout);
        if (!inserted && entry->second != layout) return false;
    }

    std::unordered_map<uint32_t, uint32_t> type_ids;
    std::unordered_set<uint32_t> reused_builtin_ids;
    std::unordered_set<uint32_t> imported_alias_ids;
    for (const ParsedType& parsed : artifact.types) {
        VjTypeInfo info{};
        info.kind = map_type_kind(parsed.kind);
        info.name = parsed.name.c_str();
        info.module_name = artifact.module_name.c_str();
        info.defining_module_path = parsed.defining_module_path.empty()
                                        ? nullptr : parsed.defining_module_path.c_str();
        info.declaration_offset = parsed.declaration_offset;
        info.has_declaration_offset = parsed.has_declaration_offset;
        info.flags = parsed.flags;
        info.artifact_id = parsed.id;
        info.artifact_identity = artifact.identity;
        info.documentation = parsed.documentation.empty() ? nullptr : parsed.documentation.c_str();
        const VjTypeInfo* existing = vj::runtime::type_find_by_module_artifact_impl(
            artifact.module_name.c_str(), artifact.identity, parsed.id);
        // A familiar name does not erase a concrete derived graph. In
        // particular IR arrays can be named "array" while retaining an
        // element constraint; reusing the unconstrained builtin skips the
        // second-pass edge installation and loses that constraint.
        const bool has_derived_edges = parsed.element_type_id != 0 ||
            parsed.key_type_id != 0 || parsed.value_type_id != 0 ||
            parsed.parent_type_id != 0;
        const VjTypeInfo* builtin = !has_derived_edges && is_builtin_metadata_name(parsed.name)
                                       ? vj_type_find(parsed.name.c_str())
                                       : nullptr;
        uint32_t id = 0;
        if (parsed.has_declaration_offset) {
            std::string key;
            std::string layout;
            if (!nominal_type_key(artifact, parsed.id, &key) ||
                !nominal_layout_key(artifact, parsed, &layout)) return false;
            auto& canonical = canonical_nominal_type_ids();
            const auto known = canonical.find(key);
            if (known != canonical.end()) {
                const auto prior_layout = canonical_nominal_layouts().find(key);
                if (prior_layout == canonical_nominal_layouts().end() ||
                    prior_layout->second != layout) return false;
                id = known->second;
                if (existing && existing->id != id) return false;
                if (parsed.defining_module_path != artifact.module_name) {
                    imported_alias_ids.insert(parsed.id);
                }
            } else {
                id = existing ? existing->id : vj_type_register(&info);
                if (id != 0) {
                    canonical_nominal_layouts().emplace(key, std::move(layout));
                    canonical.emplace(std::move(key), id);
                }
            }
        } else {
            id = builtin ? builtin->id : existing ? existing->id : vj_type_register(&info);
        }
        if (id == 0) return false;
        type_ids[parsed.id] = id;
        if (!vj::runtime::type_bind_artifact_alias_impl(
                artifact.identity, parsed.id, id)) return false;
        if (builtin) reused_builtin_ids.insert(parsed.id);
    }

    // Type references can only be resolved after every type has an actual
    // registry ID. Update the owned edge arrays in a second, deterministic pass.
    for (const ParsedType& parsed : artifact.types) {
        if (reused_builtin_ids.find(parsed.id) != reused_builtin_ids.end() ||
            imported_alias_ids.find(parsed.id) != imported_alias_ids.end()) continue;
        auto const found = type_ids.find(parsed.id);
        if (found == type_ids.end()) return false;
        std::vector<VjTypeFieldInfo> fields;
        fields.reserve(parsed.fields.size());
        for (size_t index = 0; index < parsed.fields.size(); index++) {
            ParsedField const& source = parsed.fields[index];
            VjTypeFieldInfo field{};
            field.name = source.name.c_str();
            field.type_id = map_id(type_ids, source.type_id);
            field.index = static_cast<uint32_t>(index);
            field.visibility = source.visibility;
            field.flags = source.flags;
            field.documentation = source.documentation.empty()
                                      ? nullptr
                                      : source.documentation.c_str();
            field.default_kind = source.default_kind;
            field.default_int = source.default_int;
            field.default_float = source.default_float;
            field.default_string = source.default_string.empty()
                                       ? nullptr
                                       : source.default_string.c_str();
            field.default_source_line = source.default_source_line;
            field.default_source_column = source.default_source_column;
            field.default_source_offset = source.default_source_offset;
            field.default_source_end_offset = source.default_source_end_offset;
            fields.push_back(field);
        }
        std::vector<VjTypeParameterInfo> parameters;
        parameters.reserve(parsed.parameters.size());
        for (const ParsedParameter& source : parsed.parameters) {
            VjTypeParameterInfo parameter{};
            parameter.name = source.name.c_str();
            parameter.constraint_type_id = map_id(type_ids, source.type_id);
            parameter.default_type_id = map_id(type_ids, source.flags);
            parameters.push_back(parameter);
        }
        std::vector<VjTypeArgumentInfo> arguments;
        arguments.reserve(parsed.arguments.size());
        for (size_t index = 0; index < parsed.arguments.size(); index++) {
            VjTypeArgumentInfo argument{};
            argument.type_id = map_id(type_ids, parsed.arguments[index]);
            argument.index = static_cast<uint32_t>(index);
            arguments.push_back(argument);
        }
        std::vector<VjTypeVariantInfo> variants;
        variants.reserve(parsed.variants.size());
        std::vector<std::vector<uint32_t>> payload_storage;
        payload_storage.reserve(parsed.variants.size());
        for (size_t index = 0; index < parsed.variants.size(); index++) {
            const ParsedVariant& source = parsed.variants[index];
            VjTypeVariantInfo variant{};
            variant.name = source.name.c_str();
            variant.index = static_cast<uint32_t>(index);
            variant.flags = source.flags;
            variant.payload_type_count = source.payload_type_ids.size();
            payload_storage.emplace_back();
            std::vector<uint32_t>& payloads = payload_storage.back();
            payloads.reserve(source.payload_type_ids.size());
            for (uint32_t payload : source.payload_type_ids) {
                payloads.push_back(map_id(type_ids, payload));
            }
            variant.payload_type_ids = payloads.data();
            variant.payload_type_id = payloads.empty() ? 0 : payloads[0];
            variants.push_back(variant);
        }
        VjTypeInfo update{};
        update.kind = map_type_kind(parsed.kind);
        update.name = parsed.name.c_str();
        update.module_name = artifact.module_name.c_str();
        update.defining_module_path = parsed.defining_module_path.empty()
                                          ? nullptr : parsed.defining_module_path.c_str();
        update.declaration_offset = parsed.declaration_offset;
        update.has_declaration_offset = parsed.has_declaration_offset;
        update.flags = parsed.flags;
        update.artifact_id = parsed.id;
        update.artifact_identity = artifact.identity;
        update.element = const_cast<VjTypeInfo*>(
            vj_type_get(map_id(type_ids, parsed.element_type_id)));
        update.key = const_cast<VjTypeInfo*>(
            vj_type_get(map_id(type_ids, parsed.key_type_id)));
        update.value = const_cast<VjTypeInfo*>(
            vj_type_get(map_id(type_ids, parsed.value_type_id)));
        update.parent = const_cast<VjTypeInfo*>(
            vj_type_get(map_id(type_ids, parsed.parent_type_id)));
        std::vector<uint32_t> parent_type_ids;
        parent_type_ids.reserve(parsed.parent_type_ids.size());
        for (uint32_t parent : parsed.parent_type_ids) {
            parent_type_ids.push_back(map_id(type_ids, parent));
        }
        // Preserve the legacy single-parent accessor as the first ordered
        // interface edge while exposing the complete list through
        // parent_type_ids/parent_count.
        if (!parent_type_ids.empty()) {
            update.parent = const_cast<VjTypeInfo*>(
                vj_type_get(parent_type_ids.front()));
        }
        update.parent_type_ids = parent_type_ids.data();
        update.parent_count = parent_type_ids.size();
        update.documentation = parsed.documentation.empty() ? nullptr : parsed.documentation.c_str();
        update.source_span = parsed.source_span;
        update.fields = fields.data();
        update.field_count = fields.size();
        update.parameters = parameters.data();
        update.parameter_count = parameters.size();
        update.arguments = arguments.data();
        update.argument_count = arguments.size();
        update.variants = variants.data();
        update.variant_count = variants.size();
        if (!vj_type_update_metadata(found->second, &update)) return false;
    }

    std::unordered_map<uint32_t, uint32_t> function_ids;
    for (const ParsedFunction& parsed : artifact.functions) {
        std::vector<VjFunctionParameterInfo> parameters;
        parameters.reserve(parsed.parameters.size());
        for (const ParsedParameter& source : parsed.parameters) {
            VjFunctionParameterInfo parameter{};
            parameter.name = source.name.c_str();
            parameter.type_id = map_id(type_ids, source.type_id);
            parameter.flags = source.flags;
            parameter.default_kind = source.default_kind;
            parameter.default_int = source.default_int;
            parameter.default_float = source.default_float;
            parameter.default_string = source.default_string.empty()
                                           ? nullptr
                                           : source.default_string.c_str();
            parameter.default_source_line = source.default_source_line;
            parameter.default_source_column = source.default_source_column;
            parameter.default_source_offset = source.default_source_offset;
            parameter.default_source_end_offset = source.default_source_end_offset;
            parameters.push_back(parameter);
        }
        VjFunctionInfo info{};
        info.name = parsed.name.c_str();
        info.module_name = artifact.module_name.c_str();
        info.return_type_id = map_id(type_ids, parsed.return_type_id);
        info.parameters = parameters.data();
        info.parameter_count = parameters.size();
        info.flags = parsed.flags;
        info.visibility = parsed.visibility;
        info.artifact_id = parsed.id;
        info.artifact_identity = artifact.identity;
        info.metadata_profile = artifact.metadata_profile;
        info.documentation = parsed.documentation.empty() ? nullptr : parsed.documentation.c_str();
        info.source_span = parsed.source_span;
        info.source_file = artifact.source_file.empty() ? nullptr : artifact.source_file.c_str();
        std::vector<VjFunctionCaptureInfo> captures;
        captures.reserve(parsed.captures.size());
        for (const ParsedFunction::Capture& source : parsed.captures) {
            VjFunctionCaptureInfo capture{};
            capture.name = source.name.c_str();
            capture.type_id = map_id(type_ids, source.type_id);
            capture.index = source.index;
            captures.push_back(capture);
        }
        info.captures = captures.data();
        info.capture_count = captures.size();
        std::vector<VjFunctionDebugLocalInfo> debug_locals;
        for (const ParsedDebugInfo& debug : artifact.debug_info) {
            if (debug.function_id == parsed.id) {
                info.debug_lines = debug.lines.data();
                info.debug_line_count = debug.lines.size();
                debug_locals.reserve(debug.locals.size());
                for (const ParsedDebugInfo::Local& source : debug.locals) {
                    VjFunctionDebugLocalInfo local{};
                    local.name = source.name.c_str();
                    local.slot = source.slot;
                    local.type_index = source.type_index;
                    local.type_id = map_id(type_ids, source.type_id);
                    local.start_pc = source.start_pc;
                    local.end_pc = source.end_pc;
                    debug_locals.push_back(local);
                }
                info.debug_locals = debug_locals.data();
                info.debug_local_count = debug_locals.size();
                break;
            }
        }
        const VjFunctionInfo* existing = vj::runtime::function_find_by_module_artifact_impl(
            artifact.module_name.c_str(), artifact.identity, parsed.id);
        uint32_t const id = existing ? existing->id : vj_function_register(&info);
        if (id == 0) return false;
        if (existing && !vj_function_update_metadata(id, &info)) return false;
        function_ids[parsed.id] = id;
    }

    // Method edges reference canonical function IDs, so attach them only
    // after every function in the artifact has been registered. Re-copy the
    // field edges in this replacement update because the descriptor API owns
    // the complete graph snapshot on each update.
    for (const ParsedType& parsed : artifact.types) {
        if (reused_builtin_ids.find(parsed.id) != reused_builtin_ids.end() ||
            imported_alias_ids.find(parsed.id) != imported_alias_ids.end() ||
            parsed.methods.empty()) {
            continue;
        }
        auto const found = type_ids.find(parsed.id);
        if (found == type_ids.end()) return false;
        std::vector<VjTypeFieldInfo> fields;
        fields.reserve(parsed.fields.size());
        for (size_t index = 0; index < parsed.fields.size(); index++) {
            ParsedField const& source = parsed.fields[index];
            VjTypeFieldInfo field{};
            field.name = source.name.c_str();
            field.type_id = map_id(type_ids, source.type_id);
            field.index = static_cast<uint32_t>(index);
            field.visibility = source.visibility;
            field.flags = source.flags;
            field.documentation = source.documentation.empty()
                                      ? nullptr
                                      : source.documentation.c_str();
            field.default_kind = source.default_kind;
            field.default_int = source.default_int;
            field.default_float = source.default_float;
            field.default_string = source.default_string.empty()
                                       ? nullptr
                                       : source.default_string.c_str();
            field.default_source_line = source.default_source_line;
            field.default_source_column = source.default_source_column;
            field.default_source_offset = source.default_source_offset;
            field.default_source_end_offset = source.default_source_end_offset;
            fields.push_back(field);
        }
        std::vector<VjTypeMethodInfo> methods;
        methods.reserve(parsed.methods.size());
        for (const ParsedMethod& source : parsed.methods) {
            VjTypeMethodInfo method{};
            method.name = source.name.c_str();
            method.function_id = map_id(function_ids, source.function_id);
            method.visibility = source.visibility;
            method.flags = source.flags;
            methods.push_back(method);
        }
        std::vector<VjTypeParameterInfo> parameters;
        parameters.reserve(parsed.parameters.size());
        for (const ParsedParameter& source : parsed.parameters) {
            VjTypeParameterInfo parameter{};
            parameter.name = source.name.c_str();
            parameter.constraint_type_id = map_id(type_ids, source.type_id);
            parameter.default_type_id = map_id(type_ids, source.flags);
            parameters.push_back(parameter);
        }
        std::vector<VjTypeArgumentInfo> arguments;
        arguments.reserve(parsed.arguments.size());
        for (size_t index = 0; index < parsed.arguments.size(); index++) {
            VjTypeArgumentInfo argument{};
            argument.type_id = map_id(type_ids, parsed.arguments[index]);
            argument.index = static_cast<uint32_t>(index);
            arguments.push_back(argument);
        }
        std::vector<VjTypeVariantInfo> variants;
        variants.reserve(parsed.variants.size());
        std::vector<std::vector<uint32_t>> payload_storage;
        payload_storage.reserve(parsed.variants.size());
        for (size_t index = 0; index < parsed.variants.size(); index++) {
            const ParsedVariant& source = parsed.variants[index];
            VjTypeVariantInfo variant{};
            variant.name = source.name.c_str();
            variant.index = static_cast<uint32_t>(index);
            variant.flags = source.flags;
            variant.payload_type_count = source.payload_type_ids.size();
            payload_storage.emplace_back();
            std::vector<uint32_t>& payloads = payload_storage.back();
            payloads.reserve(source.payload_type_ids.size());
            for (uint32_t payload : source.payload_type_ids) {
                payloads.push_back(map_id(type_ids, payload));
            }
            variant.payload_type_ids = payloads.data();
            variant.payload_type_id = payloads.empty() ? 0 : payloads[0];
            variants.push_back(variant);
        }
        VjTypeInfo update{};
        update.kind = map_type_kind(parsed.kind);
        update.name = parsed.name.c_str();
        update.module_name = artifact.module_name.c_str();
        update.defining_module_path = parsed.defining_module_path.empty()
                                          ? nullptr : parsed.defining_module_path.c_str();
        update.declaration_offset = parsed.declaration_offset;
        update.has_declaration_offset = parsed.has_declaration_offset;
        update.flags = parsed.flags;
        update.artifact_id = parsed.id;
        update.artifact_identity = artifact.identity;
        update.documentation = parsed.documentation.empty() ? nullptr : parsed.documentation.c_str();
        update.source_span = parsed.source_span;
        update.fields = fields.data();
        update.field_count = fields.size();
        update.methods = methods.data();
        update.method_count = methods.size();
        update.parameters = parameters.data();
        update.parameter_count = parameters.size();
        update.arguments = arguments.data();
        update.argument_count = arguments.size();
        update.variants = variants.data();
        update.variant_count = variants.size();
        if (!vj_type_update_metadata(found->second, &update)) return false;
    }

    std::vector<VjModuleExportInfo> exports;
    exports.reserve(artifact.exports.size());
    for (const ParsedExport& source : artifact.exports) {
        VjModuleExportInfo exported{};
        exported.name = source.name.c_str();
        exported.kind = source.kind;
        exported.type_id = map_id(type_ids, source.type_id);
        exported.function_id = map_id(function_ids, source.function_id);
        exported.visibility = VJ_METADATA_PUBLIC;
        exported.origin_module_name = source.origin_module_name.c_str();
        exported.origin_name = source.origin_name.c_str();
        exported.owner_module_name = source.owner_module_name.c_str();
        exports.push_back(exported);
    }
    VjModuleInfo module{};
    module.name = artifact.module_name.c_str();
    module.path = artifact.source_file.empty() ? nullptr : artifact.source_file.c_str();
    module.documentation = artifact.documentation.empty() ? nullptr : artifact.documentation.c_str();
    module.source_snapshot = artifact.source_snapshot.empty()
                                 ? nullptr
                                 : artifact.source_snapshot.data();
    module.source_snapshot_size = artifact.source_snapshot.size();
    module.source_snapshot_identity = artifact.source_snapshot_identity;
    module.exports = exports.data();
    module.export_count = exports.size();
    module.artifact_id = 1;
    module.artifact_identity = artifact.identity;
    if (existing_module) {
        if (!vj_module_update_metadata(existing_module->id, &module)) return false;
    } else if (vj_module_register(&module) == 0) {
        return false;
    }

    // A bundled native artifact contains exports from several source modules.
    // Preserve those source-module identities as read-only module views rather
    // than collapsing provenance into the entry module.
    std::unordered_map<std::string, std::vector<VjModuleExportInfo>> source_modules;
    for (const VjModuleExportInfo& exported : exports) {
        if (!exported.owner_module_name || exported.owner_module_name[0] == '\0' ||
            artifact.module_name == exported.owner_module_name) continue;
        source_modules[exported.owner_module_name].push_back(exported);
    }
    for (const auto& source : source_modules) {
        VjModuleInfo source_module{};
        source_module.name = source.first.c_str();
        source_module.path = artifact.source_file.empty() ? nullptr : artifact.source_file.c_str();
        source_module.documentation = artifact.documentation.empty()
                                        ? nullptr
                                        : artifact.documentation.c_str();
        source_module.source_snapshot = artifact.source_snapshot.empty()
                                           ? nullptr
                                           : artifact.source_snapshot.data();
        source_module.source_snapshot_size = artifact.source_snapshot.size();
        source_module.source_snapshot_identity = artifact.source_snapshot_identity;
        source_module.exports = source.second.data();
        source_module.export_count = source.second.size();
        source_module.artifact_id = 1;
        source_module.artifact_identity = artifact.identity;
        const VjModuleInfo* existing_source = vj_module_find(source.first.c_str());
        if (existing_source &&
            vj_module_artifact_identity(existing_source) == artifact.identity) {
            continue;
        }
        if (existing_source) {
            if (!vj_module_update_metadata(existing_source->id, &source_module)) return false;
        } else if (vj_module_register(&source_module) == 0) {
            return false;
        }
    }
    registered[artifact.identity] = size;
    return true;
}

bool metadata_register_artifact_known_identity_impl(const uint8_t* data, size_t size,
                                                    uint64_t identity) {
    if (!data || size < 24 || identity == 0) return false;

    // BCModule::metadata_identity is populated only after the bytecode reader
    // has validated the metadata header and identity.  Recheck the fixed
    // header here, then reuse the authenticated identity without hashing the
    // entire metadata payload on every VM module admission.
    Reader header{data, size};
    const uint32_t magic = header.u32();
    const uint32_t version = header.u32();
    (void)header.u8();
    (void)header.u8();
    (void)header.u8();
    (void)header.u8();
    const uint64_t stored_identity = header.u64();
    if (header.error || magic != BC_METADATA_MAGIC || version != BC_METADATA_VERSION ||
        stored_identity != identity) {
        return false;
    }

    auto& registered = registered_metadata_artifacts();
    const auto known = registered.find(identity);
    if (known != registered.end() && known->second == size) return true;
    return metadata_register_artifact_impl(data, size);
}

char* metadata_render_json_impl(const uint8_t* data, size_t size) {
    ParsedArtifact artifact;
    if (!parse_artifact(data, size, &artifact) || artifact.module_name.empty()) return nullptr;

    std::string json;
    json.reserve(size + 256U);
    json.append("{\"schemaVersion\":");
    json.append(std::to_string(BC_METADATA_VERSION));
    json.append(",\"profile\":");
    json.append(std::to_string(artifact.metadata_profile));
    json.append(",\"artifactIdentity\":");
    json.append(std::to_string(artifact.identity));
    json.append(",\"moduleName\":");
    append_json_string(artifact.module_name, &json);
    json.append(",\"sourceFile\":");
    append_json_string(artifact.source_file, &json);
    json.append(",\"types\":[");
    for (size_t index = 0; index < artifact.types.size(); index++) {
        if (index != 0) json.push_back(',');
        append_json_type(artifact.types[index], &json);
    }
    json.append("],\"functions\":[");
    for (size_t index = 0; index < artifact.functions.size(); index++) {
        if (index != 0) json.push_back(',');
        append_json_function(artifact.functions[index], &json);
    }
    json.append("],\"exports\":[");
    for (size_t index = 0; index < artifact.exports.size(); index++) {
        if (index != 0) json.push_back(',');
        const ParsedExport& exported = artifact.exports[index];
        json.append("{\"name\":");
        append_json_string(exported.name, &json);
        json.append(",\"kind\":");
        json.append(std::to_string(static_cast<uint8_t>(exported.kind)));
        json.append(",\"typeId\":");
        json.append(std::to_string(exported.type_id));
        json.append(",\"functionId\":");
        json.append(std::to_string(exported.function_id));
        json.append(",\"originModuleName\":");
        append_json_string(exported.origin_module_name, &json);
        json.append(",\"originName\":");
        append_json_string(exported.origin_name, &json);
        json.append(",\"ownerModuleName\":");
        append_json_string(exported.owner_module_name, &json);
        json.push_back('}');
    }
    json.append("]}");

    char* result = static_cast<char*>(vj_heap_alloc(json.size() + 1U));
    if (!result) return nullptr;
    memcpy(result, json.c_str(), json.size() + 1U);
    return result;
}

void metadata_free_json_impl(char* json) {
    vj_heap_free(json);
}

bool metadata_register_artifact_file_impl(const char* filename) {
    if (!filename) return false;

    FILE* file = std::fopen(filename, "rb");
    if (!file) return false;
    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        return false;
    }
    long const file_size = std::ftell(file);
    if (file_size <= 0 || static_cast<uint64_t>(file_size) > BC_MAX_BYTECODE_FILE_SIZE ||
        std::fseek(file, 0, SEEK_SET) != 0) {
        std::fclose(file);
        return false;
    }

    std::vector<uint8_t> bytes(static_cast<size_t>(file_size));
    size_t const read = std::fread(bytes.data(), 1, bytes.size(), file);
    std::fclose(file);
    if (read != bytes.size()) return false;

    return metadata_register_artifact_impl(bytes.data(), bytes.size());
}

}  // namespace vj::runtime
