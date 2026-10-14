#include "../test.h"
#include "vj/types.hpp"
#include "vj/runtime/types_impl.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static uint32_t legacy_name_id(const char* name) {
    uint32_t hash = 2166136261u;
    for (const unsigned char* cursor = reinterpret_cast<const unsigned char*>(name);
         *cursor; ++cursor) {
        hash = (hash ^ *cursor) * 16777619u;
    }
    return 0x80000000u | (hash & 0x7fffffffu);
}

static void test_legacy_type_id_metadata_lifecycle(void) {
    vj_types_init();
    uint32_t const original = legacy_name_id("LegacyOriginal");
    uint32_t const renamed = legacy_name_id("LegacyRenamed");
    TEST_ASSERT(vj_type_resolve_legacy_id(0) == 0, "zero remains zero");
    TEST_ASSERT(vj_type_resolve_legacy_id(9999) == 9999, "ordinary IDs remain unchanged");
    TEST_ASSERT(vj_type_resolve_legacy_id(legacy_name_id("int")) == vj_type_int(),
                "builtin names resolve through legacy IDs");
    TEST_ASSERT(vj_type_resolve_legacy_id(original) == original, "missing legacy ID remains unchanged");
    VjTypeInfo info{};
    info.kind = VJ_TYPE_CLASS;
    info.name = "LegacyOriginal";
    uint32_t const first = vj_type_register(&info);
    uint32_t const second = vj_type_register(&info);
    TEST_ASSERT(first != 0 && second != 0 && first != second, "duplicate names retain distinct IDs");
    TEST_ASSERT(vj_type_resolve_legacy_id(original) == first, "first matching registration wins");
    info.name = "LegacyRenamed";
    TEST_ASSERT(vj_type_update_metadata(first, &info), "rename succeeds");
    TEST_ASSERT(vj_type_resolve_legacy_id(original) == second, "rename exposes the next matching entry");
    TEST_ASSERT(vj_type_resolve_legacy_id(renamed) == first, "new name resolves immediately");
    info.name = "InvalidReplacement";
    info.field_count = 1;
    info.fields = nullptr;
    TEST_ASSERT(!vj_type_update_metadata(first, &info), "invalid metadata cannot replace a type");
    TEST_ASSERT(vj_type_resolve_legacy_id(renamed) == first, "failed update preserves the prior mapping");
    info = {};
    info.kind = VJ_TYPE_CLASS;
    info.name = "";
    TEST_ASSERT(vj_type_update_metadata(second, &info), "empty name update succeeds");
    TEST_ASSERT(vj_type_resolve_legacy_id(original) == original, "empty names are not legacy candidates");
    vj_types_shutdown();
    vj_types_init();
    TEST_ASSERT(vj_type_resolve_legacy_id(renamed) == renamed, "reinitialization drops stale mappings");
    info.name = "LegacyOriginal";
    uint32_t const fresh = vj_type_register(&info);
    TEST_ASSERT(vj_type_resolve_legacy_id(original) == fresh, "new registry registrations resolve");
    vj_types_shutdown();
}

static void test_legacy_type_id_hash_collision(void) {
    vj_types_init();
    // Distinct names with the same independently computed 31-bit FNV ID.
    constexpr uint32_t collision = 3534251612u;
    VjTypeInfo info{};
    info.kind = VJ_TYPE_CLASS;
    info.name = "Legacybenqvx";
    uint32_t const first = vj_type_register(&info);
    info.name = "Legacyw17rqz";
    uint32_t const second = vj_type_register(&info);
    TEST_ASSERT(first != 0 && second != 0, "colliding types register");
    TEST_ASSERT(vj_type_resolve_legacy_id(collision) == first, "hash collision retains first-match semantics");
    info.name = nullptr;
    TEST_ASSERT(vj_type_update_metadata(first, &info), "unnamed replacement succeeds");
    TEST_ASSERT(vj_type_resolve_legacy_id(collision) == second, "unnaming the first exposes the collision successor");
    vj_types_shutdown();
}

static void test_type_artifact_identity_lookup(void) {
    TEST_ASSERT(vj_types_init(), "type registry should initialize");
    VjTypeInfo source = {.kind = VJ_TYPE_STRUCT,
                         .name = "Response",
                         .artifact_id = 7,
                         .artifact_identity = 0x12345};
    uint32_t const first = vj_type_register(&source);
    source.artifact_identity = 0x67890;
    uint32_t const other = vj_type_register(&source);
    TEST_ASSERT(first != 0 && other != 0 && first != other,
                "same-name declarations from separate graphs need separate runtime IDs");
    TEST_ASSERT(vj_type_find_by_artifact_identity(0x12345, 7) == vj_type_get(first),
                "graph and local type ID should resolve the first declaration");
    TEST_ASSERT(vj_type_find_by_artifact_identity(0x67890, 7) == vj_type_get(other),
                "graph and local type ID should resolve the second declaration");
    TEST_ASSERT(vj_type_find_by_artifact_identity(0, 7) == nullptr &&
                vj_type_find_by_artifact_identity(0x12345, 0) == nullptr &&
                vj_type_find_by_artifact_identity(0x12345, 8) == nullptr,
                "missing or invalid graph/type references must not resolve");
    TEST_ASSERT(vj_type_register(&source) != 0,
                "duplicate graph/type registration should be observable");
    TEST_ASSERT(vj_type_find_by_artifact_identity(0x67890, 7) == nullptr,
                "ambiguous graph/type references must fail closed");
    vj_types_shutdown();
}

static void test_module_local_ids_are_graph_scoped(void) {
    TEST_ASSERT(vj_types_init(), "type registry should initialize");
    VjTypeInfo type = {.kind = VJ_TYPE_STRUCT,
                       .name = "GraphScopedType",
                       .module_name = "same/module.vj",
                       .artifact_id = 4,
                       .artifact_identity = 0x1111};
    const uint32_t first_type = vj_type_register(&type);
    type.artifact_identity = 0x2222;
    const uint32_t second_type = vj_type_register(&type);
    TEST_ASSERT(first_type != 0 && second_type != 0 && first_type != second_type,
                "distinct graphs should retain separate descriptors");
    TEST_ASSERT(vj::runtime::type_find_by_module_artifact_impl(
                    "same/module.vj", 0x1111, 4) == vj_type_get(first_type),
                "first graph resolves its own local type ID");
    TEST_ASSERT(vj::runtime::type_find_by_module_artifact_impl(
                    "same/module.vj", 0x2222, 4) == vj_type_get(second_type),
                "second graph resolves its own local type ID");

    VjFunctionInfo function = {.name = "graphScopedFunction",
                               .module_name = "same/module.vj",
                               .artifact_id = 5,
                               .artifact_identity = 0x1111};
    const uint32_t first_function = vj_function_register(&function);
    function.artifact_identity = 0x2222;
    const uint32_t second_function = vj_function_register(&function);
    TEST_ASSERT(first_function != 0 && second_function != 0 &&
                    first_function != second_function,
                "distinct graphs should retain separate function descriptors");
    TEST_ASSERT(vj::runtime::function_find_by_module_artifact_impl(
                    "same/module.vj", 0x1111, 5) == vj_function_get(first_function),
                "first graph resolves its own local function ID");
    TEST_ASSERT(vj::runtime::function_find_by_module_artifact_impl(
                    "same/module.vj", 0x2222, 5) == vj_function_get(second_function),
                "second graph resolves its own local function ID");
    vj_types_shutdown();
}

static double legacy_lookup_sample(size_t name_length) {
    vj_types_init();
    uint32_t id = 0;
    std::string name;
    for (int index = 0; index < 256; ++index) {
        name = std::string(name_length, 'x') + std::to_string(index);
        VjTypeInfo info{};
        info.kind = VJ_TYPE_CLASS;
        info.name = name.c_str();
        id = vj_type_register(&info);
    }
    uint32_t const legacy = legacy_name_id(name.c_str());
    uint32_t sum = 0;
    auto const start = std::chrono::steady_clock::now();
    for (int iteration = 0; iteration < 10000; ++iteration) {
        sum += vj_type_resolve_legacy_id(legacy);
    }
    double const elapsed = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
    bool const correct = id != 0 && sum == id * 10000;
    vj_types_shutdown();
    return correct ? elapsed : -1.0;
}

static void test_legacy_lookup_name_length_scaling(void) {
    // Opt-in relative performance check: setup is excluded and no absolute
    // machine-speed deadline is imposed. Median pairs reduce scheduler noise.
    std::vector<double> short_names;
    std::vector<double> long_names;
    for (int round = 0; round < 3; ++round) {
        short_names.push_back(legacy_lookup_sample(16));
        long_names.push_back(legacy_lookup_sample(1024));
    }
    std::sort(short_names.begin(), short_names.end());
    std::sort(long_names.begin(), long_names.end());
    TEST_ASSERT(short_names[0] > 0 && long_names[0] > 0, "timed lookups resolve the last registered type");
    printf("Legacy lookup median: short=%.3f ms long=%.3f ms ratio=%.3f\n",
           short_names[1], long_names[1], long_names[1] / short_names[1]);
    TEST_ASSERT(long_names[1] < short_names[1] * 8.0,
                "resolved ID lookup must not scale with registered name length");
}

int main(int argc, char** argv) {
    TEST_BEGIN();
    if (argc == 2 && strcmp(argv[1], "--legacy-lookup-scaling") == 0) {
        TEST_RUN(test_legacy_lookup_name_length_scaling);
    } else {
        TEST_RUN(test_legacy_type_id_metadata_lifecycle);
        TEST_RUN(test_legacy_type_id_hash_collision);
        TEST_RUN(test_type_artifact_identity_lookup);
        TEST_RUN(test_module_local_ids_are_graph_scoped);
    }
    TEST_END();
}
