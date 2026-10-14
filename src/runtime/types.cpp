/**
 * @file types.cpp
 * @brief Runtime type information implementation
 */

#include "vj/runtime/types_impl.hpp"
#include "vj/runtime/metadata_registry_impl.hpp"

#include "vj/types.hpp"
#include "vj/bytecode.hpp"

#include <cstdlib>
#include <cstring>
#include <chrono>
#include <mutex>
#include <atomic>
#include <unordered_map>

namespace vj::runtime {

namespace {

struct ArtifactTypeAliasKey {
    uint64_t identity;
    uint32_t local_id;
    bool operator==(const ArtifactTypeAliasKey&) const = default;
};

struct ArtifactTypeAliasHash {
    size_t operator()(const ArtifactTypeAliasKey& key) const {
        return static_cast<size_t>(key.identity ^
            (static_cast<uint64_t>(key.local_id) * 0x9e3779b97f4a7c15ULL));
    }
};

std::unordered_map<ArtifactTypeAliasKey, uint32_t, ArtifactTypeAliasHash>&
artifact_type_aliases() {
    static std::unordered_map<ArtifactTypeAliasKey, uint32_t, ArtifactTypeAliasHash> aliases;
    return aliases;
}

static std::mutex& function_profile_mutex() {
    static std::mutex mutex;
    return mutex;
}

// This C ABI unit keeps registry state and helpers with explicit internal
// linkage; document that boundary for clang-tidy.
// NOLINTBEGIN(misc-use-anonymous-namespace)


// ============================================================================
// Type Registry
// ============================================================================

// Native applications may fold the application, framework, and public
// standard-library modules into one metadata artifact.  The old limits were
// sized for small VM fixtures and made valid native builds fail while
// registering their introspection metadata.
#define MAX_FUNCTIONS 8192
#define MAX_MODULES 1024
#define TYPE_LOOKUP_CACHE_SIZE 64

static char* copy_string(const char* source) {
    if (!source) return nullptr;
    size_t const length = strlen(source);
    char* copy = static_cast<char*>(malloc(length + 1));
    if (!copy) return nullptr;
    memcpy(copy, source, length + 1);
    return copy;
}

static void release_type_metadata(VjTypeInfo* info) {
    if (!info) return;
    free(const_cast<char*>(info->name));
    free(const_cast<char*>(info->module_name));
    free(const_cast<char*>(info->defining_module_path));
    free(const_cast<char*>(info->documentation));
    if (info->fields) {
        VjTypeFieldInfo* fields = const_cast<VjTypeFieldInfo*>(info->fields);
        for (size_t i = 0; i < info->field_count; i++) {
            free(const_cast<char*>(fields[i].name));
            free(const_cast<char*>(fields[i].documentation));
            free(const_cast<char*>(fields[i].default_string));
        }
    }
    free(const_cast<VjTypeFieldInfo*>(info->fields));
    if (info->methods) {
        VjTypeMethodInfo* methods = const_cast<VjTypeMethodInfo*>(info->methods);
        for (size_t i = 0; i < info->method_count; i++) {
            free(const_cast<char*>(methods[i].name));
        }
    }
    free(const_cast<VjTypeMethodInfo*>(info->methods));
    if (info->parameters) {
        VjTypeParameterInfo* parameters = const_cast<VjTypeParameterInfo*>(info->parameters);
        for (size_t i = 0; i < info->parameter_count; i++) {
            free(const_cast<char*>(parameters[i].name));
        }
    }
    free(const_cast<VjTypeParameterInfo*>(info->parameters));
    free(const_cast<VjTypeArgumentInfo*>(info->arguments));
    if (info->variants) {
        VjTypeVariantInfo* variants = const_cast<VjTypeVariantInfo*>(info->variants);
        for (size_t i = 0; i < info->variant_count; i++) {
            free(const_cast<char*>(variants[i].name));
            free(const_cast<uint32_t*>(variants[i].payload_type_ids));
        }
    }
    free(const_cast<VjTypeVariantInfo*>(info->variants));
    free(const_cast<uint32_t*>(info->parent_type_ids));
    info->name = nullptr;
    info->module_name = nullptr;
    info->defining_module_path = nullptr;
    info->documentation = nullptr;
    info->fields = nullptr;
    info->methods = nullptr;
    info->parameters = nullptr;
    info->arguments = nullptr;
    info->variants = nullptr;
    info->parent_type_ids = nullptr;
    info->field_count = 0;
    info->method_count = 0;
    info->parameter_count = 0;
    info->argument_count = 0;
    info->variant_count = 0;
    info->parent_count = 0;
}

static bool copy_type_metadata(VjTypeInfo* destination,
                               const VjTypeInfo* source,
                               uint32_t id) {
    *destination = *source;
    destination->id = id;
    destination->metadata_version = VJ_TYPE_METADATA_VERSION;
    destination->name = copy_string(source->name);
    destination->module_name = copy_string(source->module_name);
    destination->defining_module_path = copy_string(source->defining_module_path);
    destination->documentation = copy_string(source->documentation);
    destination->fields = nullptr;
    destination->methods = nullptr;
    destination->parameters = nullptr;
    destination->arguments = nullptr;
    destination->variants = nullptr;
    destination->parent_type_ids = nullptr;

    if (source->name && !destination->name) return false;
    if ((source->module_name && !destination->module_name) ||
        (source->defining_module_path && !destination->defining_module_path) ||
        (source->documentation && !destination->documentation)) return false;

    if (source->field_count > 0) {
        if (!source->fields) return false;
        VjTypeFieldInfo* fields = static_cast<VjTypeFieldInfo*>(
            malloc(source->field_count * sizeof(VjTypeFieldInfo)));
        if (!fields) return false;
        memcpy(fields, source->fields,
               source->field_count * sizeof(VjTypeFieldInfo));
        for (size_t i = 0; i < source->field_count; i++) {
            fields[i].name = nullptr;
            fields[i].documentation = nullptr;
            fields[i].default_string = nullptr;
        }
        destination->fields = fields;
        for (size_t i = 0; i < source->field_count; i++) {
            fields[i].name = copy_string(source->fields[i].name);
            fields[i].documentation = copy_string(source->fields[i].documentation);
            fields[i].default_string = copy_string(source->fields[i].default_string);
            if ((source->fields[i].name && !fields[i].name) ||
                (source->fields[i].documentation && !fields[i].documentation) ||
                (source->fields[i].default_string && !fields[i].default_string)) return false;
        }
    }
    if (source->method_count > 0) {
        if (!source->methods) return false;
        VjTypeMethodInfo* methods = static_cast<VjTypeMethodInfo*>(
            malloc(source->method_count * sizeof(VjTypeMethodInfo)));
        if (!methods) return false;
        memcpy(methods, source->methods,
               source->method_count * sizeof(VjTypeMethodInfo));
        for (size_t i = 0; i < source->method_count; i++) {
            methods[i].name = nullptr;
        }
        destination->methods = methods;
        for (size_t i = 0; i < source->method_count; i++) {
            methods[i].name = copy_string(source->methods[i].name);
            if (source->methods[i].name && !methods[i].name) return false;
        }
    }
    if (source->parameter_count > 0) {
        if (!source->parameters) return false;
        VjTypeParameterInfo* parameters = static_cast<VjTypeParameterInfo*>(
            malloc(source->parameter_count * sizeof(VjTypeParameterInfo)));
        if (!parameters) return false;
        memcpy(parameters, source->parameters,
               source->parameter_count * sizeof(VjTypeParameterInfo));
        for (size_t i = 0; i < source->parameter_count; i++) {
            parameters[i].name = nullptr;
        }
        destination->parameters = parameters;
        for (size_t i = 0; i < source->parameter_count; i++) {
            parameters[i].name = copy_string(source->parameters[i].name);
            if (source->parameters[i].name && !parameters[i].name) return false;
        }
    }
    if (source->argument_count > 0) {
        if (!source->arguments) return false;
        VjTypeArgumentInfo* arguments = static_cast<VjTypeArgumentInfo*>(malloc(
            source->argument_count * sizeof(VjTypeArgumentInfo)));
        if (!arguments) return false;
        memcpy(arguments, source->arguments,
               source->argument_count * sizeof(VjTypeArgumentInfo));
        destination->arguments = arguments;
    }
    if (source->variant_count > 0) {
        if (!source->variants) return false;
        VjTypeVariantInfo* variants = static_cast<VjTypeVariantInfo*>(
            malloc(source->variant_count * sizeof(VjTypeVariantInfo)));
        if (!variants) return false;
        memcpy(variants, source->variants,
               source->variant_count * sizeof(VjTypeVariantInfo));
        for (size_t i = 0; i < source->variant_count; i++) variants[i].name = nullptr;
        for (size_t i = 0; i < source->variant_count; i++) {
            variants[i].payload_type_ids = nullptr;
            variants[i].payload_type_count = 0;
        }
        destination->variants = variants;
        for (size_t i = 0; i < source->variant_count; i++) {
            variants[i].name = copy_string(source->variants[i].name);
            if (source->variants[i].name && !variants[i].name) return false;
            if (source->variants[i].payload_type_count > 0) {
                if (!source->variants[i].payload_type_ids) return false;
                uint32_t* payloads = static_cast<uint32_t*>(malloc(
                    source->variants[i].payload_type_count * sizeof(uint32_t)));
                if (!payloads) return false;
                memcpy(payloads, source->variants[i].payload_type_ids,
                       source->variants[i].payload_type_count * sizeof(uint32_t));
                variants[i].payload_type_ids = payloads;
                variants[i].payload_type_count = source->variants[i].payload_type_count;
                variants[i].payload_type_id = payloads[0];
            }
        }
    }
    if (source->parent_count > 0) {
        if (!source->parent_type_ids) return false;
        uint32_t* parents = static_cast<uint32_t*>(malloc(
            source->parent_count * sizeof(uint32_t)));
        if (!parents) return false;
        memcpy(parents, source->parent_type_ids,
               source->parent_count * sizeof(uint32_t));
        destination->parent_type_ids = parents;
    }
    return true;
}

static void release_function_metadata(VjFunctionInfo* info) {
    if (!info) return;
    free(const_cast<char*>(info->name));
    free(const_cast<char*>(info->module_name));
    free(const_cast<char*>(info->documentation));
    free(const_cast<char*>(info->source_file));
    if (info->parameters) {
        VjFunctionParameterInfo* parameters =
            const_cast<VjFunctionParameterInfo*>(info->parameters);
        for (size_t i = 0; i < info->parameter_count; i++) {
            free(const_cast<char*>(parameters[i].name));
            free(const_cast<char*>(parameters[i].default_string));
        }
    }
    free(const_cast<VjFunctionParameterInfo*>(info->parameters));
    free(const_cast<VjFunctionDebugLineInfo*>(info->debug_lines));
    if (info->debug_locals) {
        VjFunctionDebugLocalInfo* locals = const_cast<VjFunctionDebugLocalInfo*>(info->debug_locals);
        for (size_t i = 0; i < info->debug_local_count; i++) {
            free(const_cast<char*>(locals[i].name));
        }
    }
    free(const_cast<VjFunctionDebugLocalInfo*>(info->debug_locals));
    if (info->captures) {
        VjFunctionCaptureInfo* captures = const_cast<VjFunctionCaptureInfo*>(info->captures);
        for (size_t i = 0; i < info->capture_count; i++) {
            free(const_cast<char*>(captures[i].name));
        }
    }
    free(const_cast<VjFunctionCaptureInfo*>(info->captures));
    memset(info, 0, sizeof(*info));
}

static bool copy_function_metadata(VjFunctionInfo* destination,
                                   const VjFunctionInfo* source,
                                   uint32_t id) {
    *destination = *source;
    destination->id = id;
    destination->metadata_version = VJ_TYPE_METADATA_VERSION;
    destination->name = copy_string(source->name);
    destination->module_name = copy_string(source->module_name);
    destination->documentation = copy_string(source->documentation);
    destination->source_file = copy_string(source->source_file);
    destination->parameters = nullptr;
    destination->debug_lines = nullptr;
    destination->debug_locals = nullptr;
    destination->captures = nullptr;
    if ((source->name && !destination->name) ||
        (source->module_name && !destination->module_name) ||
        (source->documentation && !destination->documentation) ||
        (source->source_file && !destination->source_file)) {
        return false;
    }
    if (source->parameter_count > 0) {
        if (!source->parameters) return false;
        VjFunctionParameterInfo* parameters = static_cast<VjFunctionParameterInfo*>(
            calloc(source->parameter_count, sizeof(VjFunctionParameterInfo)));
        if (!parameters) return false;
        destination->parameters = parameters;
        for (size_t i = 0; i < source->parameter_count; i++) {
            parameters[i] = source->parameters[i];
            parameters[i].name = copy_string(source->parameters[i].name);
            parameters[i].default_string = copy_string(source->parameters[i].default_string);
            if ((source->parameters[i].name && !parameters[i].name) ||
                (source->parameters[i].default_string && !parameters[i].default_string)) return false;
        }
    }
    if (source->debug_line_count > 0) {
        if (!source->debug_lines) return false;
        VjFunctionDebugLineInfo* lines = static_cast<VjFunctionDebugLineInfo*>(
            malloc(source->debug_line_count * sizeof(VjFunctionDebugLineInfo)));
        if (!lines) return false;
        memcpy(lines, source->debug_lines,
               source->debug_line_count * sizeof(VjFunctionDebugLineInfo));
        destination->debug_lines = lines;
    }
    if (source->debug_local_count > 0) {
        if (!source->debug_locals) return false;
        VjFunctionDebugLocalInfo* locals = static_cast<VjFunctionDebugLocalInfo*>(
            calloc(source->debug_local_count, sizeof(VjFunctionDebugLocalInfo)));
        if (!locals) return false;
        destination->debug_locals = locals;
        for (size_t i = 0; i < source->debug_local_count; i++) {
            locals[i] = source->debug_locals[i];
            locals[i].name = copy_string(source->debug_locals[i].name);
            if (source->debug_locals[i].name && !locals[i].name) return false;
        }
    }
    if (source->capture_count > 0) {
        if (!source->captures) return false;
        VjFunctionCaptureInfo* captures = static_cast<VjFunctionCaptureInfo*>(
            calloc(source->capture_count, sizeof(VjFunctionCaptureInfo)));
        if (!captures) return false;
        destination->captures = captures;
        for (size_t i = 0; i < source->capture_count; i++) {
            captures[i] = source->captures[i];
            captures[i].name = copy_string(source->captures[i].name);
            if (source->captures[i].name && !captures[i].name) return false;
        }
    }
    return true;
}

static void release_module_metadata(VjModuleInfo* info) {
    if (!info) return;
    free(const_cast<char*>(info->name));
    free(const_cast<char*>(info->path));
    free(const_cast<char*>(info->documentation));
    free(const_cast<uint8_t*>(info->source_snapshot));
    if (info->exports) {
        VjModuleExportInfo* exports = const_cast<VjModuleExportInfo*>(info->exports);
        for (size_t i = 0; i < info->export_count; i++) {
            free(const_cast<char*>(exports[i].name));
            free(const_cast<char*>(exports[i].origin_module_name));
            free(const_cast<char*>(exports[i].origin_name));
            free(const_cast<char*>(exports[i].owner_module_name));
        }
    }
    free(const_cast<VjModuleExportInfo*>(info->exports));
    memset(info, 0, sizeof(*info));
}

static bool copy_module_metadata(VjModuleInfo* destination,
                                 const VjModuleInfo* source,
                                 uint32_t id) {
    *destination = *source;
    destination->id = id;
    destination->metadata_version = VJ_TYPE_METADATA_VERSION;
    destination->name = copy_string(source->name);
    destination->path = copy_string(source->path);
    destination->documentation = copy_string(source->documentation);
    destination->source_snapshot = nullptr;
    destination->source_snapshot_size = source->source_snapshot_size;
    destination->source_snapshot_identity = source->source_snapshot_identity;
    destination->exports = nullptr;
    if ((source->name && !destination->name) ||
        (source->path && !destination->path) ||
        (source->documentation && !destination->documentation)) {
        return false;
    }
    if (source->source_snapshot_size > 0) {
        if (!source->source_snapshot ||
            source->source_snapshot_size > BC_MAX_EMBEDDED_SOURCE_SNAPSHOT_SIZE) {
            return false;
        }
        uint8_t* snapshot = static_cast<uint8_t*>(malloc(source->source_snapshot_size));
        if (!snapshot) return false;
        memcpy(snapshot, source->source_snapshot, source->source_snapshot_size);
        destination->source_snapshot = snapshot;
    }
    if (source->export_count == 0) return true;
    if (!source->exports) return false;
    VjModuleExportInfo* exports = static_cast<VjModuleExportInfo*>(
        calloc(source->export_count, sizeof(VjModuleExportInfo)));
    if (!exports) return false;
    destination->exports = exports;
    for (size_t i = 0; i < source->export_count; i++) {
        exports[i] = source->exports[i];
        exports[i].name = copy_string(source->exports[i].name);
        exports[i].origin_module_name = copy_string(source->exports[i].origin_module_name);
        exports[i].origin_name = copy_string(source->exports[i].origin_name);
        exports[i].owner_module_name = copy_string(source->exports[i].owner_module_name);
        if ((source->exports[i].name && !exports[i].name) ||
            (source->exports[i].origin_module_name && !exports[i].origin_module_name) ||
            (source->exports[i].origin_name && !exports[i].origin_name) ||
            (source->exports[i].owner_module_name && !exports[i].owner_module_name)) return false;
    }
    return true;
}

// Published descriptors contain raw graph edges and are returned through the
// public API. Grow the page directory, never relocate descriptor storage.
template <typename T>
struct RegistryPages {
    static constexpr size_t entries_per_page = 256;
    T** pages;
    size_t page_count;
    size_t directory_capacity;

    bool ensure(uint32_t index) {
        size_t const page = index / entries_per_page;
        if (page < page_count) return true;
        if (page != page_count) return false;
        T* storage = static_cast<T*>(calloc(entries_per_page, sizeof(T)));
        if (!storage) return false;
        if (page_count == directory_capacity) {
            size_t const capacity = directory_capacity == 0 ? 4 : directory_capacity * 2;
            if (capacity < directory_capacity || capacity > SIZE_MAX / sizeof(T*)) {
                free(storage);
                return false;
            }
            auto** directory = static_cast<T**>(realloc(pages, capacity * sizeof(T*)));
            if (!directory) {
                free(storage);
                return false;
            }
            pages = directory;
            directory_capacity = capacity;
        }
        pages[page_count++] = storage;
        return true;
    }

    T& operator[](uint32_t index) {
        return pages[index / entries_per_page][index % entries_per_page];
    }

    void release() {
        for (size_t page = 0; page < page_count; ++page) free(pages[page]);
        free(pages);
        pages = nullptr;
        page_count = 0;
        directory_capacity = 0;
    }
};

static struct {
    RegistryPages<VjTypeInfo> types;
    RegistryPages<uint32_t> legacy_ids;
    uint32_t count;
    VjFunctionInfo functions[MAX_FUNCTIONS];
    uint32_t function_count;
    VjFunctionProfileInfo function_profiles[MAX_FUNCTIONS];
    VjModuleInfo modules[MAX_MODULES];
    uint32_t module_count;
    uint64_t metadata_generation;
    bool initialized;
} g_type_registry = {};

static bool ensure_type_slot() {
    return g_type_registry.count < UINT32_MAX &&
           g_type_registry.types.ensure(g_type_registry.count) &&
           g_type_registry.legacy_ids.ensure(g_type_registry.count);
}

static std::atomic<uint64_t> g_type_metadata_generation{0};

static uint32_t legacy_type_name_id(const char* name) {
    if (!name || !name[0]) return 0;
    uint32_t hash = 2166136261u;
    for (const unsigned char* cursor = reinterpret_cast<const unsigned char*>(name);
         *cursor; ++cursor) {
        hash = (hash ^ static_cast<uint32_t>(*cursor)) * 16777619u;
    }
    return 0x80000000u | (hash & 0x7fffffffu);
}

struct TypeLookupCacheEntry {
    char* name = nullptr;
    uint32_t type_id = 0;
    uint64_t generation = 0;
};

static TypeLookupCacheEntry g_type_lookup_cache[TYPE_LOOKUP_CACHE_SIZE] = {};
static size_t g_type_lookup_cache_next = 0;

static void clear_type_lookup_cache(void) {
    for (TypeLookupCacheEntry& entry : g_type_lookup_cache) {
        free(entry.name);
        entry = {};
    }
    g_type_lookup_cache_next = 0;
}

static const VjTypeInfo* cached_public_type(const char* name) {
    if (!name) return nullptr;
    for (const TypeLookupCacheEntry& entry : g_type_lookup_cache) {
        if (entry.generation == g_type_registry.metadata_generation && entry.name &&
            strcmp(entry.name, name) == 0) {
            return type_get_impl(entry.type_id);
        }
    }
    return nullptr;
}

static void cache_public_type(const char* name, const VjTypeInfo* type) {
    if (!name || !type) return;
    TypeLookupCacheEntry& entry = g_type_lookup_cache[g_type_lookup_cache_next];
    free(entry.name);
    entry.name = copy_string(name);
    entry.type_id = type->id;
    entry.generation = g_type_registry.metadata_generation;
    g_type_lookup_cache_next = (g_type_lookup_cache_next + 1) % TYPE_LOOKUP_CACHE_SIZE;
}

// Built-in type IDs
static uint32_t g_type_void_id = 0;
static uint32_t g_type_null_id = 0;
static uint32_t g_type_bool_id = 0;
static uint32_t g_type_int_id = 0;
static uint32_t g_type_float_id = 0;
static uint32_t g_type_string_id = 0;
static uint32_t g_type_any_id = 0;

}  // namespace

// ============================================================================
// Type Kind Names
// ============================================================================

static const char* type_kind_names[] = {
    [VJ_TYPE_VOID]     = "void",
    [VJ_TYPE_NULL]     = "null",
    [VJ_TYPE_BOOL]     = "bool",
    [VJ_TYPE_INT]      = "int",
    [VJ_TYPE_FLOAT]    = "float",
    [VJ_TYPE_STRING]   = "string",
    [VJ_TYPE_ARRAY]    = "array",
    [VJ_TYPE_MAP]      = "map",
    [VJ_TYPE_FUNCTION] = "function",
    [VJ_TYPE_CLOSURE]  = "closure",
    [VJ_TYPE_CLASS]    = "class",
    [VJ_TYPE_INSTANCE] = "instance",
    [VJ_TYPE_MODULE]   = "module",
    [VJ_TYPE_ANY]      = "any",
    [VJ_TYPE_STRUCT]   = "struct",
    [VJ_TYPE_ENUM]     = "enum",
    [VJ_TYPE_INTERFACE] = "interface",
    [VJ_TYPE_UNION]    = "union",
    [VJ_TYPE_OPAQUE]   = "opaque",
};

const char* type_kind_name_impl(int kind) {
    if (kind >= 0 && kind < VJ_TYPE_COUNT) {
        return type_kind_names[kind];
    }
    return "unknown";
}

// ============================================================================
// Type Registry Operations
// ============================================================================

static uint32_t register_builtin_type(VjTypeKind kind, const char* name, 
                                       size_t size, uint32_t flags) {
    if (!ensure_type_slot()) return 0;

    uint32_t const id = g_type_registry.count + 1;  // 1-based IDs
    VjTypeInfo* info = &g_type_registry.types[g_type_registry.count];
    
    info->kind = kind;
    info->name = copy_string(name);
    if (!info->name) return 0;
    info->size = size;
    if (size == 0) {
        info->alignment = 1;
    } else {
        info->alignment = size > 8 ? 8 : size;
    }
    info->element = nullptr;
    info->key = nullptr;
    info->value = nullptr;
    info->parent = nullptr;
    info->flags = flags | VJ_TYPEFLAG_BUILTIN;
    info->id = id;
    info->module_name = nullptr;
    info->fields = nullptr;
    info->field_count = 0;
    info->methods = nullptr;
    info->method_count = 0;
    info->parameters = nullptr;
    info->parameter_count = 0;
    info->variants = nullptr;
    info->variant_count = 0;
    info->metadata_version = VJ_TYPE_METADATA_VERSION;
    g_type_registry.legacy_ids[g_type_registry.count] = legacy_type_name_id(info->name);
    g_type_registry.count++;
    return id;
}

bool types_init_impl(void) {
    if (g_type_registry.initialized) return true;
    
    memset(&g_type_registry, 0, sizeof(g_type_registry));
    g_type_metadata_generation.store(0, std::memory_order_release);
    
    // Register built-in types
    g_type_void_id = register_builtin_type(VJ_TYPE_VOID, "void", 0, 
                                           VJ_TYPEFLAG_PRIMITIVE);
    g_type_null_id = register_builtin_type(VJ_TYPE_NULL, "null", 0, 
                                           VJ_TYPEFLAG_PRIMITIVE | VJ_TYPEFLAG_NULLABLE);
    g_type_bool_id = register_builtin_type(VJ_TYPE_BOOL, "bool", sizeof(bool), 
                                           VJ_TYPEFLAG_PRIMITIVE);
    g_type_int_id = register_builtin_type(VJ_TYPE_INT, "int", sizeof(int64_t), 
                                          VJ_TYPEFLAG_PRIMITIVE);
    g_type_float_id = register_builtin_type(VJ_TYPE_FLOAT, "float", sizeof(double), 
                                            VJ_TYPEFLAG_PRIMITIVE);
    g_type_string_id = register_builtin_type(VJ_TYPE_STRING, "string", sizeof(void*), 
                                             VJ_TYPEFLAG_REFERENCE | VJ_TYPEFLAG_IMMUTABLE);
    g_type_any_id = register_builtin_type(VJ_TYPE_ANY, "any", sizeof(void*), 
                                          VJ_TYPEFLAG_REFERENCE | VJ_TYPEFLAG_NULLABLE);
    (void)register_builtin_type(VJ_TYPE_ARRAY, "array", sizeof(void*),
                                VJ_TYPEFLAG_REFERENCE);
    (void)register_builtin_type(VJ_TYPE_MAP, "map", sizeof(void*),
                                VJ_TYPEFLAG_REFERENCE);
    (void)register_builtin_type(VJ_TYPE_FUNCTION, "function", sizeof(void*),
                                VJ_TYPEFLAG_REFERENCE);
    (void)register_builtin_type(VJ_TYPE_CLOSURE, "closure", sizeof(void*),
                                VJ_TYPEFLAG_REFERENCE);
    (void)register_builtin_type(VJ_TYPE_INSTANCE, "instance", sizeof(void*),
                                VJ_TYPEFLAG_REFERENCE);
    (void)register_builtin_type(VJ_TYPE_INTERFACE, "interface", sizeof(void*),
                                VJ_TYPEFLAG_REFERENCE);
    (void)register_builtin_type(VJ_TYPE_OPAQUE, "opaque", sizeof(void*),
                                VJ_TYPEFLAG_REFERENCE);
    
    if (g_type_registry.count != 14) {
        types_shutdown_impl();
        return false;
    }
    g_type_registry.initialized = true;
    return true;
}

void types_shutdown_impl(void) {
    for (uint32_t i = 0; i < g_type_registry.count; i++) {
        release_type_metadata(&g_type_registry.types[i]);
    }
    for (uint32_t i = 0; i < g_type_registry.function_count; i++) {
        release_function_metadata(&g_type_registry.functions[i]);
    }
    for (uint32_t i = 0; i < g_type_registry.module_count; i++) {
        release_module_metadata(&g_type_registry.modules[i]);
    }
    clear_type_lookup_cache();
    artifact_type_aliases().clear();
    g_type_registry.types.release();
    g_type_registry.legacy_ids.release();
    memset(&g_type_registry, 0, sizeof(g_type_registry));
    metadata_clear_registered_artifacts_impl();
    metadata_clear_deferred_impl();
    g_type_metadata_generation.store(0, std::memory_order_release);
    g_type_void_id = 0;
    g_type_null_id = 0;
    g_type_bool_id = 0;
    g_type_int_id = 0;
    g_type_float_id = 0;
    g_type_string_id = 0;
    g_type_any_id = 0;
}

uint32_t type_register_impl(const VjTypeInfo* info) {
    if (!info || !ensure_type_slot()) return 0;

    uint32_t const id = g_type_registry.count + 1;
    if (!copy_type_metadata(&g_type_registry.types[g_type_registry.count], info, id)) {
        release_type_metadata(&g_type_registry.types[g_type_registry.count]);
        memset(&g_type_registry.types[g_type_registry.count], 0,
               sizeof(VjTypeInfo));
        return 0;
    }
    g_type_registry.legacy_ids[g_type_registry.count] =
        legacy_type_name_id(g_type_registry.types[g_type_registry.count].name);
    g_type_registry.count++;
    g_type_registry.metadata_generation++;
    g_type_metadata_generation.fetch_add(1, std::memory_order_release);
    
    return id;
}

bool type_update_metadata_impl(uint32_t type_id, const VjTypeInfo* info) {
    if (!info || type_id == 0 || type_id > g_type_registry.count) return false;

    VjTypeInfo replacement{};
    if (!copy_type_metadata(&replacement, info, type_id)) {
        release_type_metadata(&replacement);
        return false;
    }
    release_type_metadata(&g_type_registry.types[type_id - 1]);
    g_type_registry.types[type_id - 1] = replacement;
    g_type_registry.legacy_ids[type_id - 1] = legacy_type_name_id(replacement.name);
    g_type_registry.metadata_generation++;
    g_type_metadata_generation.fetch_add(1, std::memory_order_release);
    return true;
}

const VjTypeInfo* type_find_by_module_artifact_impl(const char* module_name,
                                                    uint64_t artifact_identity,
                                                    uint32_t artifact_id) {
    if (!module_name || artifact_identity == 0 || artifact_id == 0) return nullptr;
    for (uint32_t index = 0; index < g_type_registry.count; ++index) {
        const VjTypeInfo* type = &g_type_registry.types[index];
        if (type->module_name && strcmp(type->module_name, module_name) == 0 &&
            type->artifact_identity == artifact_identity &&
            type->artifact_id == artifact_id) return type;
    }
    return nullptr;
}

const VjTypeInfo* type_get_impl(uint32_t type_id) {
    if (type_id == 0 || type_id > g_type_registry.count) return nullptr;
    return &g_type_registry.types[type_id - 1];
}

const VjTypeInfo* type_find_impl(const char* name) {
    if (!name) return nullptr;
    
    for (uint32_t i = 0; i < g_type_registry.count; i++) {
        if (g_type_registry.types[i].name &&
            strcmp(g_type_registry.types[i].name, name) == 0) {
            return &g_type_registry.types[i];
        }
    }
    
    return nullptr;
}

const VjTypeInfo* type_find_by_artifact_identity_impl(uint64_t artifact_identity,
                                                     uint32_t artifact_id) {
    if (artifact_identity == 0 || artifact_id == 0) return nullptr;
    const auto alias = artifact_type_aliases().find({artifact_identity, artifact_id});
    if (alias != artifact_type_aliases().end()) return type_get_impl(alias->second);
    const VjTypeInfo* found = nullptr;
    for (uint32_t index = 0; index < g_type_registry.count; ++index) {
        const VjTypeInfo* candidate = &g_type_registry.types[index];
        if (candidate->artifact_identity != artifact_identity ||
            candidate->artifact_id != artifact_id) continue;
        if (found) return nullptr;
        found = candidate;
    }
    return found;
}

bool type_bind_artifact_alias_impl(uint64_t artifact_identity, uint32_t artifact_id,
                                   uint32_t canonical_id) {
    if (artifact_identity == 0 || artifact_id == 0 || !type_get_impl(canonical_id)) {
        return false;
    }
    const auto [entry, inserted] = artifact_type_aliases().emplace(
        ArtifactTypeAliasKey{artifact_identity, artifact_id}, canonical_id);
    return inserted || entry->second == canonical_id;
}

const VjTypeInfo* type_find_public_impl(const char* name) {
    if (!name) return nullptr;

    if (const VjTypeInfo* cached = cached_public_type(name)) return cached;

    // Primitive descriptors are part of the language's public type universe,
    // even though they do not belong to a source module.
    const VjTypeInfo* direct = type_find_impl(name);
    if (direct && type_is_public_impl(direct)) {
        cache_public_type(name, direct);
        return direct;
    }

    // Source declarations become reflection-addressable only through a
    // public module export. The registry may still retain private descriptors
    // for compiler/debugger ownership, so name lookup must not be the access
    // control check itself.
    for (uint32_t module_id = 1; module_id <= g_type_registry.module_count; module_id++) {
        const VjModuleInfo* module = module_get_impl(module_id);
        if (!module) continue;
        for (size_t index = 0; index < module->export_count; index++) {
            const VjModuleExportInfo* exported = &module->exports[index];
            if (exported->kind == VJ_MODULE_EXPORT_TYPE && exported->visibility == VJ_METADATA_PUBLIC &&
                exported->name && strcmp(exported->name, name) == 0) {
                const VjTypeInfo* type = type_get_impl(exported->type_id);
                if (type) {
                    cache_public_type(name, type);
                    return type;
                }
            }
        }
    }
    // Dependency metadata is retained as authenticated immutable graphs. A
    // public-type lookup should materialize only the graph that exports the
    // requested type; flushing every deferred dependency recreates the full
    // startup aggregate on the first HTTP boundary lookup.
    if (metadata_materialize_deferred_public_type_impl(name)) {
        direct = type_find_impl(name);
        if (direct && type_is_public_impl(direct)) {
            cache_public_type(name, direct);
            return direct;
        }
        for (uint32_t module_id = 1; module_id <= g_type_registry.module_count; module_id++) {
            const VjModuleInfo* module = module_get_impl(module_id);
            if (!module) continue;
            for (size_t index = 0; index < module->export_count; index++) {
                const VjModuleExportInfo* exported = &module->exports[index];
                if (exported->kind == VJ_MODULE_EXPORT_TYPE &&
                    exported->visibility == VJ_METADATA_PUBLIC && exported->name &&
                    strcmp(exported->name, name) == 0) {
                    const VjTypeInfo* type = type_get_impl(exported->type_id);
                    if (type) {
                        cache_public_type(name, type);
                        return type;
                    }
                }
            }
        }
    }
    // A public lookup miss is a real miss. Never turn it into a global flush:
    // deferred metadata may contain dozens of unrelated modules, and flushing
    // them here makes the first request pay the complete standard-library
    // registration cost. Private/internal callers that require all metadata
    // must use the explicit registry-flush boundary instead of public type
    // lookup as an implicit loader.
    return nullptr;
}

uint32_t type_resolve_legacy_id_impl(uint32_t legacy_id) {
    // Legacy name hashes always carry the high bit. Ordinary runtime IDs
    // cannot match them and need no registry traversal.
    if ((legacy_id & 0x80000000u) == 0) return legacy_id;
    for (uint32_t index = 0; index < g_type_registry.count; ++index) {
        // Derived at registration/update and cleared with the registry. An
        // ordered integer scan preserves the existing first-match behavior,
        // including collisions, without caching stale pointers or misses.
        if (g_type_registry.legacy_ids[index] == legacy_id) {
            return g_type_registry.types[index].id;
        }
    }
    return legacy_id;
}

bool type_is_public_impl(const VjTypeInfo* type) {
    if (!type) return false;
    if ((type->flags & VJ_TYPEFLAG_BUILTIN) != 0) return true;
    for (uint32_t module_id = 1; module_id <= g_type_registry.module_count; module_id++) {
        const VjModuleInfo* module = module_get_impl(module_id);
        if (!module) continue;
        for (size_t index = 0; index < module->export_count; index++) {
            const VjModuleExportInfo* exported = &module->exports[index];
            if (exported->kind == VJ_MODULE_EXPORT_TYPE &&
                exported->visibility == VJ_METADATA_PUBLIC &&
                exported->type_id == type->id) {
                return true;
            }
        }
    }
    return false;
}

const VjTypeInfo* type_find_kind_impl(VjTypeKind kind) {
    for (uint32_t i = 0; i < g_type_registry.count; i++) {
        if (g_type_registry.types[i].kind == kind) return &g_type_registry.types[i];
    }
    return nullptr;
}

uint32_t type_id_impl(const VjTypeInfo* type) {
    return type ? type->id : 0;
}

const char* type_module_name_impl(const VjTypeInfo* type) {
    return type ? type->module_name : nullptr;
}

uint32_t type_artifact_id_impl(const VjTypeInfo* type) {
    return type ? type->artifact_id : 0;
}

uint64_t type_artifact_identity_impl(const VjTypeInfo* type) {
    return type ? type->artifact_identity : 0;
}

const VjTypeFieldInfo* type_field_impl(const VjTypeInfo* type, size_t index) {
    if (!type || index >= type->field_count || !type->fields) return nullptr;
    return &type->fields[index];
}

const VjTypeFieldInfo* type_find_field_impl(const VjTypeInfo* type,
                                          const char* name) {
    if (!type || !name || !type->fields) return nullptr;
    for (size_t i = 0; i < type->field_count; i++) {
        if (type->fields[i].name && strcmp(type->fields[i].name, name) == 0) {
            return &type->fields[i];
        }
    }
    return nullptr;
}

const VjTypeMethodInfo* type_method_impl(const VjTypeInfo* type, size_t index) {
    if (!type || index >= type->method_count || !type->methods) return nullptr;
    return &type->methods[index];
}

const VjTypeParameterInfo* type_parameter_impl(const VjTypeInfo* type,
                                             size_t index) {
    if (!type || index >= type->parameter_count || !type->parameters) return nullptr;
    return &type->parameters[index];
}

const VjTypeVariantInfo* type_variant_impl(const VjTypeInfo* type, size_t index) {
    if (!type || index >= type->variant_count || !type->variants) return nullptr;
    return &type->variants[index];
}

uint32_t type_variant_payload_type_id_impl(const VjTypeVariantInfo* variant, size_t index) {
    if (!variant || index >= variant->payload_type_count || !variant->payload_type_ids) {
        return 0;
    }
    return variant->payload_type_ids[index];
}

uint32_t function_register_impl(const VjFunctionInfo* info) {
    if (!info || !g_type_registry.initialized ||
        g_type_registry.function_count >= MAX_FUNCTIONS) {
        return 0;
    }
    uint32_t const id = g_type_registry.function_count + 1;
    VjFunctionInfo* destination =
        &g_type_registry.functions[g_type_registry.function_count];
    if (!copy_function_metadata(destination, info, id)) {
        release_function_metadata(destination);
        return 0;
    }
    g_type_registry.function_count++;
    return id;
}

bool function_update_metadata_impl(uint32_t function_id, const VjFunctionInfo* info) {
    if (!info || function_id == 0 || function_id > g_type_registry.function_count) {
        return false;
    }
    VjFunctionInfo replacement{};
    if (!copy_function_metadata(&replacement, info, function_id)) {
        release_function_metadata(&replacement);
        return false;
    }
    release_function_metadata(&g_type_registry.functions[function_id - 1]);
    g_type_registry.functions[function_id - 1] = replacement;
    g_type_registry.metadata_generation++;
    g_type_metadata_generation.fetch_add(1, std::memory_order_release);
    return true;
}

const VjFunctionInfo* function_find_by_module_artifact_impl(const char* module_name,
                                                             uint64_t artifact_identity,
                                                             uint32_t artifact_id) {
    if (!module_name || artifact_identity == 0 || artifact_id == 0) return nullptr;
    for (uint32_t index = 0; index < g_type_registry.function_count; ++index) {
        const VjFunctionInfo* function = &g_type_registry.functions[index];
        if (function->module_name && strcmp(function->module_name, module_name) == 0 &&
            function->artifact_identity == artifact_identity &&
            function->artifact_id == artifact_id) return function;
    }
    return nullptr;
}

const VjFunctionInfo* function_get_impl(uint32_t function_id) {
    if (function_id == 0 || function_id > g_type_registry.function_count) {
        return nullptr;
    }
    return &g_type_registry.functions[function_id - 1];
}

const VjFunctionInfo* function_find_by_artifact_impl(uint64_t artifact_identity,
                                                    uint32_t artifact_id) {
    if (artifact_identity == 0 || artifact_id == 0 || !types_init_impl()) return nullptr;
    for (uint32_t index = 0; index < g_type_registry.function_count; index++) {
        const VjFunctionInfo* function = &g_type_registry.functions[index];
        if (function->artifact_identity == artifact_identity &&
            function->artifact_id == artifact_id) return function;
    }
    return nullptr;
}

const VjFunctionInfo* function_find_runtime_name_impl(const char* name) {
    if (!name || !types_init_impl()) return nullptr;
    for (uint32_t index = 0; index < g_type_registry.function_count; index++) {
        const VjFunctionInfo* function = &g_type_registry.functions[index];
        if (function->name && strcmp(function->name, name) == 0) return function;
    }
    return nullptr;
}

const VjFunctionInfo* function_find_impl(const char* module_name,
                                      const char* name) {
    if (!name) return nullptr;
    for (uint32_t i = 0; i < g_type_registry.function_count; i++) {
        const VjFunctionInfo* info = &g_type_registry.functions[i];
        bool const same_module =
            (!module_name && !info->module_name) ||
            (module_name && info->module_name &&
             strcmp(module_name, info->module_name) == 0);
        if (same_module && info->name && strcmp(info->name, name) == 0) {
            return info;
        }
    }
    return nullptr;
}

static bool function_export_name_matches(const char* requested, const char* exported) {
    if (!requested || !exported) return false;
    if (strcmp(requested, exported) == 0) return true;
    size_t const requested_length = strlen(requested);
    const char* suffix = exported + requested_length;
    if (strncmp(exported, requested, requested_length) != 0 ||
        strncmp(suffix, "$overload", 9) != 0 || suffix[9] == '\0') {
        return false;
    }
    for (const char* cursor = suffix + 9; *cursor; ++cursor) {
        if (*cursor < '0' || *cursor > '9') return false;
    }
    return true;
}

const VjFunctionInfo* function_find_public_impl(const char* name) {
    if (!name) return nullptr;
    // Resolve against the public export spelling first. The canonical
    // function descriptor may retain an internal qualified implementation
    // name, while the module export is the stable public lookup name.
    const VjFunctionInfo* match = nullptr;
    for (uint32_t module_id = 1; module_id <= g_type_registry.module_count; module_id++) {
        const VjModuleInfo* module = module_get_impl(module_id);
        if (!module) continue;
        for (size_t index = 0; index < module->export_count; index++) {
            const VjModuleExportInfo* exported = &module->exports[index];
            if (exported->kind != VJ_MODULE_EXPORT_FUNCTION ||
                exported->visibility != VJ_METADATA_PUBLIC || !exported->name ||
                !function_export_name_matches(name, exported->name)) continue;
            const VjFunctionInfo* function = function_get_impl(exported->function_id);
            if (!function || !function_is_public_impl(function)) continue;
            // A barrel can expose the same descriptor more than once through
            // aliases. That is still one callable. Distinct public
            // descriptors with the same spelling are an overload set, and
            // name-only lookup must not silently choose one of them.
            if (match && match->id != function->id) return nullptr;
            match = function;
        }
    }
    return match;
}

size_t function_public_candidate_count_impl(const char* name) {
    if (!name) return 0;
    size_t count = 0;
    for (uint32_t module_id = 1; module_id <= g_type_registry.module_count; module_id++) {
        const VjModuleInfo* module = module_get_impl(module_id);
        if (!module) continue;
        for (size_t index = 0; index < module->export_count; index++) {
            const VjModuleExportInfo* exported = &module->exports[index];
            if (exported->kind != VJ_MODULE_EXPORT_FUNCTION ||
                exported->visibility != VJ_METADATA_PUBLIC || !exported->name ||
                !function_export_name_matches(name, exported->name)) continue;
            const VjFunctionInfo* function = function_get_impl(exported->function_id);
            if (!function || !function_is_public_impl(function)) continue;
            bool duplicate = false;
            for (uint32_t prior_module_id = 1;
                 prior_module_id <= module_id && !duplicate; prior_module_id++) {
                const VjModuleInfo* prior_module = module_get_impl(prior_module_id);
                if (!prior_module) continue;
                size_t prior_limit = prior_module_id == module_id ? index : prior_module->export_count;
                for (size_t prior_index = 0; prior_index < prior_limit; prior_index++) {
                    const VjModuleExportInfo* prior = &prior_module->exports[prior_index];
                    if (prior->kind == VJ_MODULE_EXPORT_FUNCTION &&
                        prior->visibility == VJ_METADATA_PUBLIC && prior->function_id == function->id) {
                        duplicate = true;
                        break;
                    }
                }
            }
            if (!duplicate) count++;
        }
    }
    return count;
}

const VjFunctionInfo* function_public_candidate_impl(const char* name, size_t index) {
    if (!name) return nullptr;
    size_t ordinal = 0;
    for (uint32_t module_id = 1; module_id <= g_type_registry.module_count; module_id++) {
        const VjModuleInfo* module = module_get_impl(module_id);
        if (!module) continue;
        for (size_t export_index = 0; export_index < module->export_count; export_index++) {
            const VjModuleExportInfo* exported = &module->exports[export_index];
            if (exported->kind != VJ_MODULE_EXPORT_FUNCTION ||
                exported->visibility != VJ_METADATA_PUBLIC || !exported->name ||
                !function_export_name_matches(name, exported->name)) continue;
            const VjFunctionInfo* function = function_get_impl(exported->function_id);
            if (!function || !function_is_public_impl(function)) continue;
            bool duplicate = false;
            for (uint32_t prior_module_id = 1;
                 prior_module_id <= module_id && !duplicate; prior_module_id++) {
                const VjModuleInfo* prior_module = module_get_impl(prior_module_id);
                if (!prior_module) continue;
                size_t prior_limit = prior_module_id == module_id ? export_index : prior_module->export_count;
                for (size_t prior_index = 0; prior_index < prior_limit; prior_index++) {
                    const VjModuleExportInfo* prior = &prior_module->exports[prior_index];
                    if (prior->kind == VJ_MODULE_EXPORT_FUNCTION &&
                        prior->visibility == VJ_METADATA_PUBLIC && prior->function_id == function->id) {
                        duplicate = true;
                        break;
                    }
                }
            }
            if (duplicate) continue;
            if (ordinal++ == index) return function;
        }
    }
    return nullptr;
}

static bool function_parameter_accepts_type(const VjFunctionParameterInfo* parameter,
                                            uint32_t source_type_id,
                                            int* score) {
    if (!parameter || !score || source_type_id == 0 || parameter->type_id == 0) {
        return false;
    }
    const VjTypeInfo* source = type_get_impl(source_type_id);
    const VjTypeInfo* target = type_get_impl(parameter->type_id);
    if (!source || !target) return false;
    if (source->id == target->id) {
        *score = 0;
        return true;
    }
    if (source->kind == VJ_TYPE_INT && target->kind == VJ_TYPE_FLOAT) {
        *score = 30;
        return true;
    }
    if (type_assignable_impl(target, source)) {
        // Keep exact matches ahead of inheritance, nullable, and `any`
        // matches while retaining one deterministic ranking scale.
        *score = target->kind == VJ_TYPE_ANY ? 20 : 10;
        return true;
    }
    return false;
}

static bool function_candidate_score(const VjFunctionInfo* function,
                                     const uint32_t* argument_type_ids,
                                     size_t argument_count,
                                     int* score) {
    if (!function || !score || (argument_count > 0 && !argument_type_ids)) {
        return false;
    }
    if (function->parameter_count > 0 && !function->parameters) return false;
    bool const variadic = (function->flags & VJ_FUNCTION_VARIADIC) != 0;
    size_t const fixed_count = variadic && function->parameter_count > 0
                                   ? function->parameter_count - 1
                                   : function->parameter_count;
    if (!variadic && argument_count > function->parameter_count) return false;

    int total = 0;
    for (size_t index = 0; index < argument_count; ++index) {
        size_t parameter_index = index;
        if (variadic && index >= fixed_count) parameter_index = fixed_count;
        if (parameter_index >= function->parameter_count) return false;
        const VjFunctionParameterInfo* parameter = &function->parameters[parameter_index];
        int parameter_score = 0;
        if (!function_parameter_accepts_type(parameter, argument_type_ids[index],
                                              &parameter_score)) {
            return false;
        }
        total += parameter_score;
        if (variadic && index >= fixed_count) total += 100;
    }

    size_t const required_count = variadic ? fixed_count : function->parameter_count;
    for (size_t index = argument_count; index < required_count; ++index) {
        const VjFunctionParameterInfo* parameter = &function->parameters[index];
        if ((parameter->flags & VJ_FUNCTION_PARAMETER_OPTIONAL) == 0 ||
            parameter->default_kind == VJ_FUNCTION_DEFAULT_NONE ||
            parameter->default_kind == VJ_FUNCTION_DEFAULT_UNSUPPORTED) {
            return false;
        }
        total += 5;
    }
    if (variadic) total += 100;
    *score = total;
    return true;
}

VjFunctionSelectionStatus function_select_public_impl(const char* name,
                                                    const uint32_t* argument_type_ids,
                                                    size_t argument_count,
                                                    uint32_t* out_function_id) {
    if (out_function_id) *out_function_id = 0;
    if (!name || (argument_count > 0 && !argument_type_ids)) {
        return VJ_FUNCTION_SELECTION_INVALID_ARGUMENTS;
    }
    const VjFunctionInfo* selected = nullptr;
    int selected_score = 0;
    size_t const count = function_public_candidate_count_impl(name);
    for (size_t index = 0; index < count; ++index) {
        const VjFunctionInfo* candidate = function_public_candidate_impl(name, index);
        int candidate_score = 0;
        if (!function_candidate_score(candidate, argument_type_ids, argument_count,
                                      &candidate_score)) {
            continue;
        }
        if (!selected || candidate_score < selected_score) {
            selected = candidate;
            selected_score = candidate_score;
            continue;
        }
        if (candidate_score == selected_score && candidate->id != selected->id) {
            if (out_function_id) *out_function_id = 0;
            return VJ_FUNCTION_SELECTION_AMBIGUOUS;
        }
    }
    if (!selected) return VJ_FUNCTION_SELECTION_NONE;
    if (out_function_id) *out_function_id = selected->id;
    return VJ_FUNCTION_SELECTION_SELECTED;
}

bool function_is_public_impl(const VjFunctionInfo* function) {
    if (!function || function->visibility != VJ_METADATA_PUBLIC) return false;
    for (uint32_t module_id = 1; module_id <= g_type_registry.module_count; module_id++) {
        const VjModuleInfo* module = module_get_impl(module_id);
        if (!module) continue;
        for (size_t index = 0; index < module->export_count; index++) {
            const VjModuleExportInfo* exported = &module->exports[index];
            if (exported->kind == VJ_MODULE_EXPORT_FUNCTION &&
                exported->visibility == VJ_METADATA_PUBLIC &&
                exported->function_id == function->id) {
                return true;
            }
        }
    }
    return false;
}

uint32_t function_artifact_id_impl(const VjFunctionInfo* function) {
    return function ? function->artifact_id : 0;
}

uint64_t function_artifact_identity_impl(const VjFunctionInfo* function) {
    return function ? function->artifact_identity : 0;
}

const VjFunctionParameterInfo* function_parameter_impl(const VjFunctionInfo* info,
                                                     size_t index) {
    if (!info || index >= info->parameter_count || !info->parameters) {
        return nullptr;
    }
    return &info->parameters[index];
}

static uint64_t profile_timestamp_ns(void) {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

uint64_t function_profile_enter_impl(uint32_t function_id) {
    if (!function_profile_enabled_impl() ||
        function_id == 0 || function_id > g_type_registry.function_count) return 0;
    std::lock_guard<std::mutex> const lock(function_profile_mutex());
    g_type_registry.function_profiles[function_id - 1].call_count++;
    return profile_timestamp_ns();
}

void function_profile_leave_impl(uint32_t function_id, uint64_t start_time_ns) {
    if (!function_profile_enabled_impl() ||
        function_id == 0 || function_id > g_type_registry.function_count ||
        start_time_ns == 0) return;
    uint64_t const now = profile_timestamp_ns();
    std::lock_guard<std::mutex> const lock(function_profile_mutex());
    VjFunctionProfileInfo* profile = &g_type_registry.function_profiles[function_id - 1];
    if (now >= start_time_ns) profile->total_time_ns += now - start_time_ns;
}

bool function_profile_enabled_impl(void) {
    static const bool enabled = [] {
        const char* const value = std::getenv("VJ_VM_FUNCTION_PROFILE");
        return value && value[0] != '\0' && std::strcmp(value, "0") != 0 &&
               std::strcmp(value, "false") != 0 && std::strcmp(value, "FALSE") != 0;
    }();
    return enabled;
}

void function_profile_record_allocation_impl(uint32_t function_id, uint64_t slots) {
    if (!function_profile_enabled_impl() ||
        function_id == 0 || function_id > g_type_registry.function_count) return;
    std::lock_guard<std::mutex> const lock(function_profile_mutex());
    VjFunctionProfileInfo* profile = &g_type_registry.function_profiles[function_id - 1];
    profile->allocation_count++;
    profile->allocation_slots += slots;
}

bool function_profile_snapshot_impl(uint32_t function_id, VjFunctionProfileInfo* out) {
    if (!out || function_id == 0 || function_id > g_type_registry.function_count) {
        return false;
    }
    std::lock_guard<std::mutex> const lock(function_profile_mutex());
    *out = g_type_registry.function_profiles[function_id - 1];
    return true;
}

uint32_t module_register_impl(const VjModuleInfo* info) {
    if (!info || !g_type_registry.initialized ||
        g_type_registry.module_count >= MAX_MODULES) {
        return 0;
    }
    uint32_t const id = g_type_registry.module_count + 1;
    VjModuleInfo* destination =
        &g_type_registry.modules[g_type_registry.module_count];
    if (!copy_module_metadata(destination, info, id)) {
        release_module_metadata(destination);
        return 0;
    }
    g_type_registry.module_count++;
    g_type_registry.metadata_generation++;
    g_type_metadata_generation.fetch_add(1, std::memory_order_release);
    return id;
}

bool module_update_metadata_impl(uint32_t module_id, const VjModuleInfo* info) {
    if (!info || module_id == 0 || module_id > g_type_registry.module_count) return false;
    VjModuleInfo replacement{};
    if (!copy_module_metadata(&replacement, info, module_id)) {
        release_module_metadata(&replacement);
        return false;
    }
    release_module_metadata(&g_type_registry.modules[module_id - 1]);
    g_type_registry.modules[module_id - 1] = replacement;
    g_type_registry.metadata_generation++;
    g_type_metadata_generation.fetch_add(1, std::memory_order_release);
    return true;
}

uint64_t type_metadata_generation_impl() {
    return g_type_metadata_generation.load(std::memory_order_acquire);
}

const VjModuleInfo* module_get_impl(uint32_t module_id) {
    if (module_id == 0 || module_id > g_type_registry.module_count) {
        return nullptr;
    }
    return &g_type_registry.modules[module_id - 1];
}

const VjModuleInfo* module_find_impl(const char* name) {
    if (!name) return nullptr;
    for (uint32_t i = 0; i < g_type_registry.module_count; i++) {
        const VjModuleInfo* info = &g_type_registry.modules[i];
        if (info->name && strcmp(info->name, name) == 0) return info;
    }
    return nullptr;
}

uint32_t module_artifact_id_impl(const VjModuleInfo* module) {
    return module ? module->artifact_id : 0;
}

uint64_t module_artifact_identity_impl(const VjModuleInfo* module) {
    return module ? module->artifact_identity : 0;
}

const VjModuleExportInfo* module_export_impl(const VjModuleInfo* info,
                                            size_t index) {
    if (!info || index >= info->export_count || !info->exports) return nullptr;
    return &info->exports[index];
}

const VjModuleExportInfo* module_find_export_impl(const VjModuleInfo* info,
                                                const char* name) {
    if (!info || !name || !info->exports) return nullptr;
    for (size_t i = 0; i < info->export_count; i++) {
        if (info->exports[i].name && strcmp(info->exports[i].name, name) == 0) {
            return &info->exports[i];
        }
    }
    return nullptr;
}

// ============================================================================
// Built-in Type Accessors
// ============================================================================

uint32_t type_void_impl(void) { return g_type_void_id; }
uint32_t type_null_impl(void) { return g_type_null_id; }
uint32_t type_bool_impl(void) { return g_type_bool_id; }
uint32_t type_int_impl(void) { return g_type_int_id; }
uint32_t type_float_impl(void) { return g_type_float_id; }
uint32_t type_string_impl(void) { return g_type_string_id; }
uint32_t type_any_impl(void) { return g_type_any_id; }

// ============================================================================
// Type Checking
// ============================================================================

bool type_equals_impl(const VjTypeInfo* a, const VjTypeInfo* b) {
    if (a == b) return true;
    if (!a || !b) return false;
    
    if (a->kind != b->kind) return false;
    
    // For complex types, check nested types
    switch (a->kind) {
        case VJ_TYPE_ARRAY:
            return type_equals_impl(a->element, b->element);
        case VJ_TYPE_MAP:
            return type_equals_impl(a->key, b->key) &&
                   type_equals_impl(a->value, b->value);
        default:
            return true;
    }
}

bool type_assignable_impl(const VjTypeInfo* target, const VjTypeInfo* source) {
    if (!target || !source) return false;
    
    // Same type is always assignable
    if (type_equals_impl(target, source)) return true;
    
    // Anything is assignable to 'any'
    if (target->kind == VJ_TYPE_ANY) return true;
    
    // Null is assignable to nullable types
    if (source->kind == VJ_TYPE_NULL && 
        (target->flags & VJ_TYPEFLAG_NULLABLE)) return true;
    
    // Check inheritance for class types
    if (target->kind == VJ_TYPE_CLASS && source->kind == VJ_TYPE_CLASS) {
        return type_is_subtype_impl(target, source);
    }
    
    return false;
}

bool type_is_subtype_impl(const VjTypeInfo* super, const VjTypeInfo* sub) {
    if (!super || !sub) return false;
    if (super == sub) return true;
    
    // Walk up the inheritance chain
    const VjTypeInfo* current = sub;
    while (current->parent) {
        if (current->parent == super) return true;
        current = current->parent;
    }
    
    return false;
}

bool type_is_primitive_impl(const VjTypeInfo* type) {
    return (type != nullptr) && ((type->flags & VJ_TYPEFLAG_PRIMITIVE) != 0U);
}

bool type_is_reference_impl(const VjTypeInfo* type) {
    return (type != nullptr) && ((type->flags & VJ_TYPEFLAG_REFERENCE) != 0U);
}

// NOLINTEND(misc-use-anonymous-namespace)

}  // namespace vj::runtime
