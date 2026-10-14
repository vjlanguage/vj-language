// Type System tests for vjlanguage
#include <cstdint>
#include "../test.h"
#include "vj/types.hpp"
#include "vj/introspection.hpp"
#include "vj/runtime/metadata_registry_impl.hpp"

#include <cstdio>
#include <cstring>
#include <algorithm>
#include <vector>

// ============================================================================
// Initialization Tests
// ============================================================================

static void test_types_init(void) {
    bool result = vj_types_init();
    TEST_ASSERT(result == true, "vj_types_init should succeed");
    
    // Second init should also succeed (idempotent)
    result = vj_types_init();
    TEST_ASSERT(result == true, "second init should succeed");
    
    vj_types_shutdown();
}

// ============================================================================
// Built-in Type Tests
// ============================================================================

static void test_builtin_type_ids(void) {
    vj_types_init();
    
    TEST_ASSERT(vj_type_void() != 0, "void type should have valid ID");
    TEST_ASSERT(vj_type_null() != 0, "null type should have valid ID");
    TEST_ASSERT(vj_type_bool() != 0, "bool type should have valid ID");
    TEST_ASSERT(vj_type_int() != 0, "int type should have valid ID");
    TEST_ASSERT(vj_type_float() != 0, "float type should have valid ID");
    TEST_ASSERT(vj_type_string() != 0, "string type should have valid ID");
    TEST_ASSERT(vj_type_any() != 0, "any type should have valid ID");
    
    vj_types_shutdown();
}

static void test_type_get(void) {
    vj_types_init();
    
    const VjTypeInfo* info = vj_type_get(vj_type_int());
    TEST_ASSERT(info != nullptr, "should get int type info");
    TEST_ASSERT(info->kind == VJ_TYPE_INT, "kind should be INT");
    TEST_ASSERT(strcmp(info->name, "int") == 0, "name should be 'int'");
    TEST_ASSERT(info->size == sizeof(int64_t), "size should match int64");
    
    vj_types_shutdown();
}

static void test_type_get_invalid(void) {
    vj_types_init();
    
    const VjTypeInfo* info = vj_type_get(0);
    TEST_ASSERT(info == nullptr, "type ID 0 should return nullptr");
    
    info = vj_type_get(9999);
    TEST_ASSERT(info == nullptr, "invalid type ID should return nullptr");
    
    vj_types_shutdown();
}

static void test_type_find_by_name(void) {
    vj_types_init();
    
    const VjTypeInfo* info = vj_type_find("bool");
    TEST_ASSERT(info != nullptr, "should find bool type");
    TEST_ASSERT(info->kind == VJ_TYPE_BOOL, "kind should be BOOL");
    
    info = vj_type_find("string");
    TEST_ASSERT(info != nullptr, "should find string type");
    TEST_ASSERT(info->kind == VJ_TYPE_STRING, "kind should be STRING");
    
    info = vj_type_find("nonexistent");
    TEST_ASSERT(info == nullptr, "nonexistent type should return nullptr");
    
    vj_types_shutdown();
}

static void test_public_name_cache_invalidation(void) {
    vj_types_init();
    uint32_t const int_id = vj_type_int();
    TEST_ASSERT(vj_type_find_public("int") != nullptr,
                "public lookup should seed the name cache");

    VjTypeInfo renamed = {.kind = VJ_TYPE_INT,
                          .name = "renamedInt",
                          .size = sizeof(int64_t),
                          .alignment = 8,
                          .flags = VJ_TYPEFLAG_PRIMITIVE | VJ_TYPEFLAG_BUILTIN};
    TEST_ASSERT(vj_type_update_metadata(int_id, &renamed),
                "type metadata update should advance the lookup generation");
    TEST_ASSERT(vj_type_find_public("int") == nullptr,
                "stale cached public names must be invalidated after metadata updates");
    TEST_ASSERT(vj_type_find_public("renamedInt") != nullptr,
                "updated public names must be discoverable after cache invalidation");

    VjTypeInfo restored = {.kind = VJ_TYPE_INT,
                           .name = "int",
                           .size = sizeof(int64_t),
                           .alignment = 8,
                           .flags = VJ_TYPEFLAG_PRIMITIVE | VJ_TYPEFLAG_BUILTIN};
    TEST_ASSERT(vj_type_update_metadata(int_id, &restored),
                "builtin metadata should be restorable after cache test");
    TEST_ASSERT(vj_type_find_public("int") != nullptr,
                "restored public name should resolve after a second invalidation");
    vj_types_shutdown();
}

// ============================================================================
// Type Kind Name Tests
// ============================================================================

static void test_type_kind_names(void) {
    TEST_ASSERT(strcmp(vj_type_kind_name(VJ_TYPE_VOID), "void") == 0, "void name");
    TEST_ASSERT(strcmp(vj_type_kind_name(VJ_TYPE_NULL), "null") == 0, "null name");
    TEST_ASSERT(strcmp(vj_type_kind_name(VJ_TYPE_BOOL), "bool") == 0, "bool name");
    TEST_ASSERT(strcmp(vj_type_kind_name(VJ_TYPE_INT), "int") == 0, "int name");
    TEST_ASSERT(strcmp(vj_type_kind_name(VJ_TYPE_FLOAT), "float") == 0, "float name");
    TEST_ASSERT(strcmp(vj_type_kind_name(VJ_TYPE_STRING), "string") == 0, "string name");
    TEST_ASSERT(strcmp(vj_type_kind_name(VJ_TYPE_ARRAY), "array") == 0, "array name");
    TEST_ASSERT(strcmp(vj_type_kind_name(VJ_TYPE_FUNCTION), "function") == 0, "function name");
    TEST_ASSERT(strcmp(vj_type_kind_name(VJ_TYPE_ANY), "any") == 0, "any name");
}

static void test_type_kind_name_invalid(void) {
    const char* name = vj_type_kind_name(VJ_TYPE_INVALID);
    TEST_ASSERT(strcmp(name, "unknown") == 0, "invalid kind should return 'unknown'");
}

// ============================================================================
// Type Flags Tests
// ============================================================================

static void test_type_is_primitive(void) {
    vj_types_init();
    
    const VjTypeInfo* int_info = vj_type_get(vj_type_int());
    TEST_ASSERT(vj_type_is_primitive(int_info) == true, "int should be primitive");
    
    const VjTypeInfo* bool_info = vj_type_get(vj_type_bool());
    TEST_ASSERT(vj_type_is_primitive(bool_info) == true, "bool should be primitive");
    
    const VjTypeInfo* str_info = vj_type_get(vj_type_string());
    TEST_ASSERT(vj_type_is_primitive(str_info) == false, "string should not be primitive");
    
    vj_types_shutdown();
}

static void test_type_is_reference(void) {
    vj_types_init();
    
    const VjTypeInfo* str_info = vj_type_get(vj_type_string());
    TEST_ASSERT(vj_type_is_reference(str_info) == true, "string should be reference");
    
    const VjTypeInfo* int_info = vj_type_get(vj_type_int());
    TEST_ASSERT(vj_type_is_reference(int_info) == false, "int should not be reference");
    
    vj_types_shutdown();
}

// ============================================================================
// Type Comparison Tests
// ============================================================================

static void test_type_equals(void) {
    vj_types_init();
    
    const VjTypeInfo* int1 = vj_type_get(vj_type_int());
    const VjTypeInfo* int2 = vj_type_get(vj_type_int());
    const VjTypeInfo* str = vj_type_get(vj_type_string());
    
    TEST_ASSERT(vj_type_equals(int1, int2) == true, "same types should be equal");
    TEST_ASSERT(vj_type_equals(int1, str) == false, "different types should not be equal");
    TEST_ASSERT(vj_type_equals(nullptr, int1) == false, "nullptr should not equal type");
    TEST_ASSERT(vj_type_equals(int1, nullptr) == false, "type should not equal nullptr");
    
    vj_types_shutdown();
}

static void test_type_assignable(void) {
    vj_types_init();
    
    const VjTypeInfo* int_info = vj_type_get(vj_type_int());
    const VjTypeInfo* any_info = vj_type_get(vj_type_any());
    const VjTypeInfo* null_info = vj_type_get(vj_type_null());
    
    // Same type is assignable
    TEST_ASSERT(vj_type_assignable(int_info, int_info) == true, "same type should be assignable");
    
    // Anything is assignable to 'any'
    TEST_ASSERT(vj_type_assignable(any_info, int_info) == true, "int should be assignable to any");
    
    // Null is assignable to nullable types (any is nullable)
    TEST_ASSERT(vj_type_assignable(any_info, null_info) == true, "null should be assignable to any");
    
    // Int is not assignable to null
    TEST_ASSERT(vj_type_assignable(null_info, int_info) == false, "int should not be assignable to null");
    
    vj_types_shutdown();
}

// ============================================================================
// Type Registration Tests
// ============================================================================

static void test_type_register(void) {
    vj_types_init();

    VjTypeInfo const custom = {.kind = VJ_TYPE_CLASS,
                               .name = "MyClass",
                               .size = 24,
                               .alignment = 8,
                               .element = nullptr,
                               .key = nullptr,
                               .value = nullptr,
                               .parent = nullptr,
                               .flags = VJ_TYPEFLAG_REFERENCE};

    uint32_t const id = vj_type_register(&custom);
    TEST_ASSERT(id != 0, "registration should return valid ID");
    
    const VjTypeInfo* info = vj_type_get(id);
    TEST_ASSERT(info != nullptr, "should retrieve registered type");
    TEST_ASSERT(info->kind == VJ_TYPE_CLASS, "kind should match");
    TEST_ASSERT(strcmp(info->name, "MyClass") == 0, "name should match");
    
    vj_types_shutdown();
}

static void test_value_introspection(void) {
    vj_types_init();

    VjIntrospectionValue result{};
    TEST_ASSERT(vj_introspection_value(vj_value_null(), &result),
                "null should have an introspection descriptor");
    TEST_ASSERT(result.kind == VJ_TYPE_NULL && result.type_id == vj_type_null(),
                "null should resolve to the canonical null type");
    VjValue int_value{};
    int_value.bits = QNAN | ((uint64_t)VJ_TAG_INT << TAG_SHIFT) | 7U;
    TEST_ASSERT(vj_introspection_is(int_value, vj_type_int()),
                "int should match its canonical type ID");
    TEST_ASSERT(vj_introspection_is_assignable(int_value, vj_type_any()),
                "int should be assignable to any");

    vj_types_shutdown();
}

static void test_type_descriptor_metadata_is_owned(void) {
    vj_types_init();

    VjTypeFieldInfo fields[] = {
        {.name = "name",
         .type_id = vj_type_string(),
         .index = 0,
         .visibility = VJ_METADATA_PUBLIC,
         .flags = VJ_TYPEFIELD_READABLE | VJ_TYPEFIELD_READONLY},
        {.name = "count",
         .type_id = vj_type_int(),
         .index = 1,
         .visibility = VJ_METADATA_PRIVATE,
         .flags = VJ_TYPEFIELD_READABLE},
    };
    VjTypeMethodInfo methods[] = {
        {.name = "format",
         .function_id = 77,
         .visibility = VJ_METADATA_PUBLIC,
         .flags = 0},
    };
    VjTypeParameterInfo parameters[] = {
        {.name = "T",
         .constraint_type_id = vj_type_any(),
         .default_type_id = vj_type_string()},
    };
    VjTypeInfo custom = {.kind = VJ_TYPE_STRUCT,
                         .name = "Record",
                         .size = 16,
                         .alignment = 8,
                         .element = nullptr,
                         .key = nullptr,
                         .value = nullptr,
                         .parent = nullptr,
                         .flags = VJ_TYPEFLAG_REFERENCE,
                         .id = 0,
                         .module_name = "app.records",
                         .fields = fields,
                         .field_count = 2,
                         .methods = methods,
                         .method_count = 1,
                         .parameters = parameters,
                         .parameter_count = 1,
                         .metadata_version = 0};

    uint32_t const id = vj_type_register(&custom);
    TEST_ASSERT(id != 0, "descriptor registration should return an ID");

    // Mutating the input metadata after registration must not mutate the
    // registry. The registry owns its descriptor arrays and strings.
    fields[0].name = "mutated";
    methods[0].name = "mutated";
    parameters[0].name = "mutated";
    custom.name = "mutated";

    const VjTypeInfo* info = vj_type_get(id);
    TEST_ASSERT(info != nullptr, "registered descriptor should be retrievable");
    TEST_ASSERT(vj_type_id(info) == id, "descriptor should expose its registry ID");
    TEST_ASSERT(strcmp(info->name, "Record") == 0, "type name should be owned");
    TEST_ASSERT(strcmp(vj_type_module_name(info), "app.records") == 0,
                "module name should be owned");
    TEST_ASSERT(info->metadata_version == VJ_TYPE_METADATA_VERSION,
                "metadata version should be canonical");
    TEST_ASSERT(info->field_count == 2, "field count should be preserved");
    TEST_ASSERT(strcmp(vj_type_field(info, 0)->name, "name") == 0,
                "field name should be owned");
    TEST_ASSERT(vj_type_find_field(info, "count")->index == 1,
                "field lookup should preserve declaration index");
    TEST_ASSERT(vj_type_field(info, 2) == nullptr,
                "out-of-range field access should return nullptr");
    TEST_ASSERT(vj_type_method(info, 0)->function_id == 77,
                "method edge should preserve function ID");
    TEST_ASSERT(strcmp(vj_type_parameter(info, 0)->name, "T") == 0,
                "generic parameter should be preserved");

    vj_types_shutdown();
}

static void test_definition_module_authority(void) {
    vj_types_init();
    VjTypeFieldInfo fields[] = {
        {.name = "secret", .type_id = vj_type_int(), .index = 0,
         .visibility = VJ_METADATA_PRIVATE, .flags = VJ_TYPEFIELD_READABLE},
    };
    VjTypeInfo secret = {.kind = VJ_TYPE_STRUCT,
                         .name = "PrivateAuthorityType",
                         .size = 8,
                         .alignment = 8,
                         .module_name = "private.authority",
                         .fields = fields,
                         .field_count = 1,
                         .flags = VJ_TYPEFLAG_REFERENCE};
    uint32_t const id = vj_type_register(&secret);
    TEST_ASSERT(id != 0, "private authority descriptor should register");
    TEST_ASSERT(vj_type_find_public("PrivateAuthorityType") == nullptr,
                "private type must remain hidden from ordinary public lookup");
    TEST_ASSERT(vj_introspection_type_id_by_name_authorized(
                    "PrivateAuthorityType", "private.authority") == id,
                "definition module must authorize private name lookup");
    TEST_ASSERT(vj_introspection_type_id_by_name_authorized(
                    "PrivateAuthorityType", "other.module") == 0,
                "different module must not authorize private name lookup");
    TEST_ASSERT(vj_introspection_authorized_field_count(id, "private.authority") == 1,
                "definition module must authorize private field metadata");
    TEST_ASSERT(vj_introspection_authorized_field_count(id, "other.module") == 0,
                "different module must not authorize private field metadata");
    vj_types_shutdown();
}

static void test_authorized_public_type_alias(void) {
    vj_types_init();
    VjTypeInfo private_type = {.kind = VJ_TYPE_STRUCT,
                               .name = "PrivateAliasedType",
                               .size = 8,
                               .alignment = 8,
                               .module_name = "owner.module",
                               .flags = VJ_TYPEFLAG_REFERENCE};
    uint32_t const type_id = vj_type_register(&private_type);
    TEST_ASSERT(type_id != 0, "private aliased type should register");

    VjModuleExportInfo exports[] = {
        {.name = "PublicAlias",
         .kind = VJ_MODULE_EXPORT_TYPE,
         .type_id = type_id,
         .function_id = 0,
         .visibility = VJ_METADATA_PUBLIC},
    };
    VjModuleInfo module = {.name = "public.alias.module",
                           .path = "/project/public/alias.vj",
                           .exports = exports,
                           .export_count = 1};
    uint32_t const module_id = vj_module_register(&module);
    TEST_ASSERT(module_id != 0, "public alias module should register");
    TEST_ASSERT(vj_introspection_type_id_by_name_authorized(
                    "PublicAlias", "unrelated.consumer") == type_id,
                "public aliases must authorize independently of the caller module");
    TEST_ASSERT(vj_introspection_type_id_by_name_authorized(
                    "PrivateAliasedType", "unrelated.consumer") == type_id,
                "a publicly exported type retains its canonical public descriptor name");

    VjModuleExportInfo renamed_exports[] = {
        {.name = "RenamedPublicAlias",
         .kind = VJ_MODULE_EXPORT_TYPE,
         .type_id = type_id,
         .function_id = 0,
         .visibility = VJ_METADATA_PUBLIC},
    };
    VjModuleInfo renamed_module = {.name = "public.alias.module",
                                   .path = "/project/public/alias.vj",
                                   .exports = renamed_exports,
                                   .export_count = 1,
                                   .id = module_id};
    TEST_ASSERT(vj_module_update_metadata(module_id, &renamed_module),
                "public alias metadata update should succeed");
    TEST_ASSERT(vj_introspection_type_id_by_name_authorized(
                    "PublicAlias", "unrelated.consumer") == 0,
                "removed public aliases must not survive metadata invalidation");
    TEST_ASSERT(vj_introspection_type_id_by_name_authorized(
                    "RenamedPublicAlias", "unrelated.consumer") == type_id,
                "replacement public aliases must authorize after metadata invalidation");

    VjTypeInfo private_only = {.kind = VJ_TYPE_STRUCT,
                               .name = "PrivateOnlyType",
                               .size = 8,
                               .alignment = 8,
                               .module_name = "owner.module",
                               .flags = VJ_TYPEFLAG_REFERENCE};
    uint32_t const private_only_id = vj_type_register(&private_only);
    TEST_ASSERT(private_only_id != 0, "unexported private type should register");
    TEST_ASSERT(vj_introspection_type_id_by_name_authorized(
                    "PrivateOnlyType", "owner.module") == private_only_id,
                "definition module must retain private type authority");
    TEST_ASSERT(vj_introspection_type_id_by_name_authorized(
                    "PrivateOnlyType", "unrelated.consumer") == 0,
                "unexported types must reject unrelated modules");
    vj_types_shutdown();
}

static void test_function_and_module_metadata_is_owned(void) {
    vj_types_init();

    VjFunctionParameterInfo parameters[] = {
        {.name = "request", .type_id = vj_type_any(), .flags = 0},
        {.name = "options", .type_id = vj_type_string(),
         .flags = VJ_FUNCTION_PARAMETER_OPTIONAL},
    };
    VjFunctionInfo function = {.name = "handle",
                               .module_name = "app.server",
                               .return_type_id = vj_type_bool(),
                               .parameters = parameters,
                               .parameter_count = 2,
                               .flags = VJ_FUNCTION_REFLECTABLE,
                               .visibility = VJ_METADATA_PUBLIC,
                               .id = 0,
                               .metadata_version = 0};
    uint32_t const function_id = vj_function_register(&function);
    TEST_ASSERT(function_id != 0, "function registration should return an ID");

    VjModuleExportInfo exports[] = {
        {.name = "handle",
         .kind = VJ_MODULE_EXPORT_FUNCTION,
         .type_id = 0,
         .function_id = function_id,
         .visibility = VJ_METADATA_PUBLIC},
        {.name = "Request",
         .kind = VJ_MODULE_EXPORT_TYPE,
         .type_id = vj_type_any(),
         .function_id = 0,
         .visibility = VJ_METADATA_PUBLIC},
    };
    VjModuleInfo module = {.name = "app.server",
                           .path = "/project/app/server.vj",
                           .exports = exports,
                           .export_count = 2,
                           .id = 0,
                           .metadata_version = 0};
    uint32_t const module_id = vj_module_register(&module);
    TEST_ASSERT(module_id != 0, "module registration should return an ID");

    parameters[0].name = "mutated";
    exports[0].name = "mutated";
    function.name = "mutated";
    module.name = "mutated";

    const VjFunctionInfo* registered_function = vj_function_get(function_id);
    TEST_ASSERT(registered_function != nullptr, "function should be retrievable");
    TEST_ASSERT(strcmp(registered_function->name, "handle") == 0,
                "function name should be owned");
    TEST_ASSERT(vj_function_find("app.server", "handle") == registered_function,
                "function lookup should use module and name");
    TEST_ASSERT(vj_function_parameter(registered_function, 1)->flags ==
                    VJ_FUNCTION_PARAMETER_OPTIONAL,
                "parameter flags should be preserved");
    TEST_ASSERT(vj_function_parameter(registered_function, 2) == nullptr,
                "out-of-range parameter access should return nullptr");

    const VjModuleInfo* registered_module = vj_module_get(module_id);
    TEST_ASSERT(registered_module != nullptr, "module should be retrievable");
    TEST_ASSERT(strcmp(registered_module->name, "app.server") == 0,
                "module name should be owned");
    TEST_ASSERT(vj_module_find("app.server") == registered_module,
                "module lookup should use canonical name");
    TEST_ASSERT(vj_module_find_export(registered_module, "handle")->function_id ==
                    function_id,
                "function export should preserve function ID");
    TEST_ASSERT(vj_module_export(registered_module, 2) == nullptr,
                "out-of-range export access should return nullptr");

    vj_types_shutdown();
}

static void append_metadata_u32(std::vector<uint8_t>* data, uint32_t value) {
    data->push_back(static_cast<uint8_t>(value & 0xFFU));
    data->push_back(static_cast<uint8_t>((value >> 8U) & 0xFFU));
    data->push_back(static_cast<uint8_t>((value >> 16U) & 0xFFU));
    data->push_back(static_cast<uint8_t>((value >> 24U) & 0xFFU));
}

static void append_metadata_u64(std::vector<uint8_t>* data, uint64_t value) {
    append_metadata_u32(data, static_cast<uint32_t>(value & 0xFFFFFFFFULL));
    append_metadata_u32(data, static_cast<uint32_t>(value >> 32U));
}

static void append_metadata_string(std::vector<uint8_t>* data, const char* value) {
    size_t const length = value ? strlen(value) : 0;
    append_metadata_u32(data, static_cast<uint32_t>(length));
    data->insert(data->end(), value, value + length);
}

static std::vector<uint8_t> make_deferred_public_type_artifact(uint64_t* identity_out) {
    std::vector<uint8_t> artifact;
    append_metadata_u32(&artifact, 0x564A4D44U);
    append_metadata_u32(&artifact, BC_METADATA_VERSION);
    artifact.push_back(1); // BC_METADATA_PROFILE_STANDARD
    artifact.push_back(0);
    artifact.push_back(0);
    artifact.push_back(0);
    append_metadata_u64(&artifact, 0); // filled after the artifact is complete
    append_metadata_u32(&artifact, 1); // types
    append_metadata_u32(&artifact, 0); // functions
    append_metadata_u32(&artifact, 1); // exports
    append_metadata_string(&artifact, "deferred.registry.fixture");

    append_metadata_u32(&artifact, 1); // local type ID
    artifact.push_back(11);            // IR_TYPE_STRUCT
    append_metadata_u32(&artifact, 0);
    append_metadata_string(&artifact, "DeferredWidget");
    append_metadata_string(&artifact, ""); // defining module path
    artifact.push_back(0);                   // no declaration offset
    append_metadata_u64(&artifact, 0);
    append_metadata_u32(&artifact, 0); // element type
    append_metadata_u32(&artifact, 0); // key type
    append_metadata_u32(&artifact, 0); // value type
    append_metadata_u32(&artifact, 0); // parent type
    append_metadata_u32(&artifact, 0); // parent edge count
    append_metadata_u32(&artifact, 0); // fields
    append_metadata_u32(&artifact, 0); // methods
    append_metadata_u32(&artifact, 0); // generic parameters
    append_metadata_u32(&artifact, 0); // applied generic arguments
    append_metadata_u32(&artifact, 0); // enum variants

    append_metadata_string(&artifact, "DeferredWidget");
    artifact.push_back(VJ_MODULE_EXPORT_TYPE);
    append_metadata_u32(&artifact, 1); // exported type ID
    append_metadata_u32(&artifact, 0); // function ID
    append_metadata_string(&artifact, "deferred.registry.fixture");
    append_metadata_string(&artifact, "DeferredWidget");
    append_metadata_string(&artifact, "deferred.registry.fixture");

    uint64_t identity = 1469598103934665603ULL;
    for (size_t index = 0; index < artifact.size(); index++) {
        if (index >= 12 && index < 20) continue;
        identity ^= artifact[index];
        identity *= 1099511628211ULL;
    }
    for (size_t byte = 0; byte < sizeof(identity); byte++) {
        artifact[12 + byte] = static_cast<uint8_t>((identity >> (byte * 8U)) & 0xFFU);
    }
    if (identity_out) *identity_out = identity;
    return artifact;
}

static void test_deferred_metadata_materializes_on_public_type_lookup(void) {
    uint64_t identity = 0;
    std::vector<uint8_t> artifact = make_deferred_public_type_artifact(&identity);

    vj_types_init();
    vj::runtime::metadata_clear_deferred_impl();
    vj::runtime::metadata_defer_artifact_impl(artifact.data(), artifact.size(), identity);
    TEST_ASSERT(vj_type_find("DeferredWidget") == nullptr,
                "deferred metadata must not be visible through ordinary lookup before materialization");

    const VjTypeInfo* type = vj_type_find_public("DeferredWidget");
    TEST_ASSERT(type != nullptr,
                "public type lookup must materialize the matching deferred metadata graph");
    TEST_ASSERT(strcmp(vj_type_module_name(type), "deferred.registry.fixture") == 0,
                "materialized deferred type must retain its module identity");
    TEST_ASSERT(vj_type_artifact_identity(type) == identity,
                "materialized deferred type must retain its artifact identity");
    TEST_ASSERT(vj_module_find_export(
                    vj_module_find("deferred.registry.fixture"), "DeferredWidget") != nullptr,
                "materialized deferred type must retain its public export");

    vj::runtime::metadata_clear_deferred_impl();
    vj_types_shutdown();
}

static void test_compiler_metadata_artifact_registers_into_runtime(void) {
    std::vector<uint8_t> artifact;
    append_metadata_u32(&artifact, 0x564A4D44U);
    append_metadata_u32(&artifact, BC_METADATA_VERSION);
    artifact.push_back(1); // BC_METADATA_PROFILE_STANDARD
    artifact.push_back(0);
    artifact.push_back(0);
    artifact.push_back(0);
    append_metadata_u64(&artifact, 0); // filled after the artifact is complete
    append_metadata_u32(&artifact, 1); // types
    append_metadata_u32(&artifact, 1); // functions
    append_metadata_u32(&artifact, 1); // exports
    append_metadata_string(&artifact, "artifact.registry.fixture");

    append_metadata_u32(&artifact, 1); // local type ID
    artifact.push_back(11);            // IR_TYPE_STRUCT
    append_metadata_u32(&artifact, 0);
    append_metadata_string(&artifact, "Widget");
    append_metadata_string(&artifact, ""); // defining module path
    artifact.push_back(0);                   // no declaration offset
    append_metadata_u64(&artifact, 0);
    append_metadata_u32(&artifact, 0); // element type
    append_metadata_u32(&artifact, 0); // key type
    append_metadata_u32(&artifact, 0); // value type
    append_metadata_u32(&artifact, 0); // parent type
    append_metadata_u32(&artifact, 0); // parent edge count
    append_metadata_u32(&artifact, 1); // fields
    append_metadata_string(&artifact, "value");
    append_metadata_u32(&artifact, 0); // unresolved primitive reference
    append_metadata_u32(&artifact, VJ_TYPEFIELD_READABLE);
    append_metadata_u32(&artifact, 0); // methods
    append_metadata_u32(&artifact, 0); // generic parameters
    append_metadata_u32(&artifact, 0); // applied generic arguments
    append_metadata_u32(&artifact, 0); // enum variants

    append_metadata_u32(&artifact, 1); // local function ID
    append_metadata_u32(&artifact, VJ_FUNCTION_REFLECTABLE);
    artifact.push_back(VJ_METADATA_PUBLIC);
    append_metadata_string(&artifact, "handle");
    append_metadata_string(&artifact, "void");
    append_metadata_u32(&artifact, 0); // return type
    append_metadata_u32(&artifact, 1); // parameters
    append_metadata_string(&artifact, "input");
    append_metadata_u32(&artifact, 0);
    append_metadata_u32(&artifact, VJ_FUNCTION_PARAMETER_NONE);
    artifact.push_back(VJ_FUNCTION_DEFAULT_NONE);

    append_metadata_string(&artifact, "handle");
    artifact.push_back(VJ_MODULE_EXPORT_FUNCTION);
    append_metadata_u32(&artifact, 0);
    append_metadata_u32(&artifact, 1);
    append_metadata_string(&artifact, "artifact.registry.fixture");
    append_metadata_string(&artifact, "handle");
    append_metadata_string(&artifact, "artifact.registry.fixture");

    uint64_t identity = 1469598103934665603ULL;
    for (size_t index = 0; index < artifact.size(); index++) {
        if (index >= 12 && index < 20) continue;
        identity ^= artifact[index];
        identity *= 1099511628211ULL;
    }
    for (size_t byte = 0; byte < sizeof(identity); byte++) {
        artifact[12 + byte] = static_cast<uint8_t>((identity >> (byte * 8U)) & 0xFFU);
    }

    const char* const sidecar_path = "/tmp/vj-introspection-metadata-sidecar.bin";
    FILE* sidecar = std::fopen(sidecar_path, "wb");
    TEST_ASSERT(sidecar != nullptr, "metadata sidecar should be creatable");
    TEST_ASSERT(std::fwrite(artifact.data(), 1, artifact.size(), sidecar) == artifact.size(),
                "metadata sidecar should contain the complete artifact");
    std::fclose(sidecar);

    vj_types_init();
    TEST_ASSERT(vj_metadata_register_artifact_file(sidecar_path),
                "deployed metadata sidecar should register through the file loader");
    const VjTypeInfo* type = vj_type_find("Widget");
    TEST_ASSERT(type != nullptr, "artifact type should be visible by name");
    TEST_ASSERT(strcmp(vj_type_module_name(type), "artifact.registry.fixture") == 0,
                "artifact type should retain module identity");
    TEST_ASSERT(vj_type_artifact_id(type) == 1 &&
                    vj_type_artifact_identity(type) == identity,
                "artifact type should retain stable artifact identity");
    TEST_ASSERT(strcmp(vj_type_find_field(type, "value")->name, "value") == 0,
                "artifact field should be registered");
    const VjFunctionInfo* function =
        vj_function_find("artifact.registry.fixture", "handle");
    TEST_ASSERT(function != nullptr, "artifact function should be visible by name");
    TEST_ASSERT(vj_function_artifact_id(function) == 1 &&
                    vj_function_artifact_identity(function) == identity,
                "artifact function should retain stable artifact identity");
    TEST_ASSERT(strcmp(vj_function_parameter(function, 0)->name, "input") == 0,
                "artifact parameter should be registered");
    const VjModuleInfo* module = vj_module_find("artifact.registry.fixture");
    TEST_ASSERT(module != nullptr, "artifact module should be registered");
    TEST_ASSERT(vj_module_artifact_id(module) == 1 &&
                    vj_module_artifact_identity(module) == identity,
                "artifact module should retain stable artifact identity");
    TEST_ASSERT(vj_module_find_export(module, "handle") != nullptr,
                "artifact export should be registered");

    // Registration is idempotent for the same artifact identity.
    TEST_ASSERT(vj_metadata_register_artifact(artifact.data(), artifact.size()),
                "re-registering an artifact should succeed");

    // A changed artifact with the same module must replace the existing
    // descriptors without changing their stable registry IDs.
    const uint32_t type_id = type->id;
    const uint32_t function_id = function->id;
    const uint32_t module_id = module->id;
    const char* const old_field = "value";
    const char* const new_field = "shape";
    auto field_position = std::search(artifact.begin(), artifact.end(),
                                      old_field, old_field + strlen(old_field));
    TEST_ASSERT(field_position != artifact.end(),
                "replacement fixture should contain the original field name");
    std::copy(new_field, new_field + strlen(new_field), field_position);
    uint64_t replacement_identity = 1469598103934665603ULL;
    for (size_t index = 0; index < artifact.size(); index++) {
        if (index >= 12 && index < 20) continue;
        replacement_identity ^= artifact[index];
        replacement_identity *= 1099511628211ULL;
    }
    for (size_t byte = 0; byte < sizeof(replacement_identity); byte++) {
        artifact[12 + byte] = static_cast<uint8_t>(
            (replacement_identity >> (byte * 8U)) & 0xFFU);
    }
    TEST_ASSERT(replacement_identity != identity,
                "changed metadata fixture should receive a new identity");
    TEST_ASSERT(vj_metadata_register_artifact(artifact.data(), artifact.size()),
                "changed artifact should replace the existing module metadata");
    TEST_ASSERT(vj_type_find("Widget")->id == type_id &&
                    vj_type_artifact_identity(vj_type_find("Widget")) == replacement_identity &&
                    vj_type_find_field(vj_type_find("Widget"), "shape") != nullptr,
                "type replacement should preserve ID and publish the new shape");
    TEST_ASSERT(vj_function_find("artifact.registry.fixture", "handle")->id == function_id &&
                    vj_function_artifact_identity(
                        vj_function_find("artifact.registry.fixture", "handle")) ==
                        replacement_identity,
                "function replacement should preserve ID and publish the new identity");
    TEST_ASSERT(vj_module_find("artifact.registry.fixture")->id == module_id &&
                    vj_module_artifact_identity(vj_module_find("artifact.registry.fixture")) ==
                        replacement_identity,
                "module replacement should preserve ID and publish the new identity");
    std::remove(sidecar_path);
    vj_types_shutdown();
}

static void test_public_function_lookup_rejects_ambiguous_overloads(void) {
    vj_types_init();

    VjFunctionInfo first{};
    first.name = "sameName";
    first.module_name = "overload.one";
    first.return_type_id = vj_type_int();
    first.flags = VJ_FUNCTION_REFLECTABLE;
    first.visibility = VJ_METADATA_PUBLIC;
    uint32_t const first_id = vj_function_register(&first);

    VjFunctionInfo second{};
    second.name = "sameName";
    second.module_name = "overload.two";
    second.return_type_id = vj_type_string();
    second.flags = VJ_FUNCTION_REFLECTABLE;
    second.visibility = VJ_METADATA_PUBLIC;
    uint32_t const second_id = vj_function_register(&second);

    VjModuleExportInfo first_export{};
    first_export.name = "sameName";
    first_export.kind = VJ_MODULE_EXPORT_FUNCTION;
    first_export.function_id = first_id;
    first_export.visibility = VJ_METADATA_PUBLIC;
    VjModuleInfo first_module{};
    first_module.name = "overload.one";
    first_module.exports = &first_export;
    first_module.export_count = 1;
    TEST_ASSERT(vj_module_register(&first_module) != 0,
                "first overload module should register");

    VjModuleExportInfo second_export{};
    second_export.name = "sameName";
    second_export.kind = VJ_MODULE_EXPORT_FUNCTION;
    second_export.function_id = second_id;
    second_export.visibility = VJ_METADATA_PUBLIC;
    VjModuleInfo second_module{};
    second_module.name = "overload.two";
    second_module.exports = &second_export;
    second_module.export_count = 1;
    TEST_ASSERT(vj_module_register(&second_module) != 0,
                "second overload module should register");

    TEST_ASSERT(vj_function_find_public("sameName") == nullptr,
                "ambiguous public function name must not select an overload");
    TEST_ASSERT(vj_introspection_function_by_name("sameName") == 0,
                "reflection name lookup must reject ambiguous overloads");
    TEST_ASSERT(vj_function_public_candidate_count("sameName") == 2,
                "overload candidate query must retain both public descriptors");
    TEST_ASSERT(vj_function_public_candidate("sameName", 0) != nullptr &&
                    vj_function_public_candidate("sameName", 1) != nullptr &&
                    vj_function_public_candidate("sameName", 2) == nullptr,
                "overload candidate query must be ordered and bounds checked");
    TEST_ASSERT(vj_introspection_function_candidate_count("sameName") == 2 &&
                    vj_introspection_function_candidate_id("sameName", 0) == first_id &&
                    vj_introspection_function_candidate_id("sameName", 1) == second_id,
                "introspection candidate IDs must preserve registry export order");
    uint32_t selected_id = 0;
    TEST_ASSERT(vj_function_select_public("sameName", nullptr, 0, &selected_id) ==
                    VJ_FUNCTION_SELECTION_AMBIGUOUS && selected_id == 0,
                "equally ranked public candidates must remain ambiguous");

    vj_types_shutdown();
}

static void test_public_function_selection_ranks_types(void) {
    vj_types_init();

    VjFunctionParameterInfo int_parameter{};
    int_parameter.name = "value";
    int_parameter.type_id = vj_type_int();
    VjFunctionInfo int_function{};
    int_function.name = "pickInt";
    int_function.module_name = "selection.int";
    int_function.parameters = &int_parameter;
    int_function.parameter_count = 1;
    int_function.return_type_id = vj_type_int();
    int_function.flags = VJ_FUNCTION_REFLECTABLE;
    int_function.visibility = VJ_METADATA_PUBLIC;
    uint32_t const int_id = vj_function_register(&int_function);

    VjFunctionParameterInfo float_parameter{};
    float_parameter.name = "value";
    float_parameter.type_id = vj_type_float();
    VjFunctionInfo float_function{};
    float_function.name = "pickFloat";
    float_function.module_name = "selection.float";
    float_function.parameters = &float_parameter;
    float_function.parameter_count = 1;
    float_function.return_type_id = vj_type_float();
    float_function.flags = VJ_FUNCTION_REFLECTABLE;
    float_function.visibility = VJ_METADATA_PUBLIC;
    uint32_t const float_id = vj_function_register(&float_function);

    VjModuleExportInfo int_export{};
    int_export.name = "pick";
    int_export.kind = VJ_MODULE_EXPORT_FUNCTION;
    int_export.function_id = int_id;
    int_export.visibility = VJ_METADATA_PUBLIC;
    VjModuleInfo int_module{};
    int_module.name = "selection.int";
    int_module.exports = &int_export;
    int_module.export_count = 1;
    TEST_ASSERT(vj_module_register(&int_module) != 0,
                "int selection module should register");

    VjModuleExportInfo float_export{};
    float_export.name = "pick";
    float_export.kind = VJ_MODULE_EXPORT_FUNCTION;
    float_export.function_id = float_id;
    float_export.visibility = VJ_METADATA_PUBLIC;
    VjModuleInfo float_module{};
    float_module.name = "selection.float";
    float_module.exports = &float_export;
    float_module.export_count = 1;
    TEST_ASSERT(vj_module_register(&float_module) != 0,
                "float selection module should register");

    uint32_t selected_id = 0;
    uint32_t const int_types[] = {vj_type_int()};
    TEST_ASSERT(vj_function_select_public("pick", int_types, 1, &selected_id) ==
                    VJ_FUNCTION_SELECTION_SELECTED && selected_id == int_id,
                "exact type must outrank numeric widening");

    uint32_t const float_types[] = {vj_type_float()};
    selected_id = 0;
    TEST_ASSERT(vj_introspection_function_select("pick", float_types, 1, &selected_id) ==
                    VJ_FUNCTION_SELECTION_SELECTED && selected_id == float_id,
                "exact float type must select the float candidate");

    selected_id = 0;
    TEST_ASSERT(vj_function_select_public("pick", nullptr, 0, &selected_id) ==
                    VJ_FUNCTION_SELECTION_NONE,
                "missing required arguments must reject every candidate");

    vj_types_shutdown();
}

static void test_full_profile_function_counters(void) {
    vj_types_init();

    VjFunctionInfo function{};
    function.name = "profiled";
    function.module_name = "profile.fixture";
    function.metadata_profile = 2;
    uint32_t const function_id = vj_function_register(&function);
    TEST_ASSERT(function_id != 0, "full-profile function should register");

    uint64_t const start = vj_function_profile_enter(function_id);
    vj_function_profile_record_allocation(function_id, 3);
    vj_function_profile_leave(function_id, start);

    VjFunctionProfileInfo profile{};
    TEST_ASSERT(vj_function_profile_snapshot(function_id, &profile),
                "function profile should be readable from the registry");
    TEST_ASSERT(profile.call_count == 1, "function profile should count entries");
    TEST_ASSERT(profile.total_time_ns >= 0, "function profile time should be non-negative");
    TEST_ASSERT(profile.allocation_count == 1,
                "function profile should count native allocation events");
    TEST_ASSERT(profile.allocation_slots == 3,
                "function profile should retain native allocation slots");
    TEST_ASSERT(vj_introspection_function_profile(function_id, &profile),
                "introspection profile should expose full-profile counters");

    vj_types_shutdown();
}

// ============================================================================
// Main
// ============================================================================

static void run_type_initialization_tests(void) {
    TEST_RUN(test_types_init);
}

static void run_builtin_type_tests(void) {
    // Built-in types
    TEST_RUN(test_builtin_type_ids);
    TEST_RUN(test_type_get);
    TEST_RUN(test_type_get_invalid);
    TEST_RUN(test_type_find_by_name);
    TEST_RUN(test_public_name_cache_invalidation);
}

static void run_type_kind_tests(void) {
    // Type kind names
    TEST_RUN(test_type_kind_names);
    TEST_RUN(test_type_kind_name_invalid);
}

static void run_type_flag_tests(void) {
    // Type flags
    TEST_RUN(test_type_is_primitive);
    TEST_RUN(test_type_is_reference);
}

static void run_type_comparison_tests(void) {
    // Type comparison
    TEST_RUN(test_type_equals);
    TEST_RUN(test_type_assignable);
}

static void run_type_registration_tests(void) {
    // Registration
    TEST_RUN(test_type_register);
    TEST_RUN(test_type_descriptor_metadata_is_owned);
    TEST_RUN(test_definition_module_authority);
    TEST_RUN(test_authorized_public_type_alias);
    TEST_RUN(test_function_and_module_metadata_is_owned);
    TEST_RUN(test_deferred_metadata_materializes_on_public_type_lookup);
    TEST_RUN(test_compiler_metadata_artifact_registers_into_runtime);
    TEST_RUN(test_public_function_lookup_rejects_ambiguous_overloads);
    TEST_RUN(test_public_function_selection_ranks_types);
    TEST_RUN(test_full_profile_function_counters);
    TEST_RUN(test_value_introspection);
}

int main(void) {
    printf("\n=== Type System Tests ===\n\n");
    TEST_BEGIN();
    run_type_initialization_tests();
    run_builtin_type_tests();
    run_type_kind_tests();
    run_type_flag_tests();
    run_type_comparison_tests();
    run_type_registration_tests();
    
    TEST_END();
}
