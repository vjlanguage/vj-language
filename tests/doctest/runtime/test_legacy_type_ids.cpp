#include "doctest/doctest.h"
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

TEST_CASE("legacy_type_id_metadata_lifecycle") {
    vj_types_init();
    uint32_t const original = legacy_name_id("LegacyOriginal");
    uint32_t const renamed = legacy_name_id("LegacyRenamed");
    REQUIRE(vj_type_resolve_legacy_id(0) == 0);
    REQUIRE(vj_type_resolve_legacy_id(9999) == 9999);
    REQUIRE(vj_type_resolve_legacy_id(legacy_name_id("int")) == vj_type_int());
    REQUIRE(vj_type_resolve_legacy_id(original) == original);
    VjTypeInfo info{};
    info.kind = VJ_TYPE_CLASS;
    info.name = "LegacyOriginal";
    uint32_t const first = vj_type_register(&info);
    uint32_t const second = vj_type_register(&info);
    REQUIRE(static_cast<bool>(first != 0 && second != 0 && first != second));
    REQUIRE(vj_type_resolve_legacy_id(original) == first);
    info.name = "LegacyRenamed";
    REQUIRE(vj_type_update_metadata(first, &info));
    REQUIRE(vj_type_resolve_legacy_id(original) == second);
    REQUIRE(vj_type_resolve_legacy_id(renamed) == first);
    info.name = "InvalidReplacement";
    info.field_count = 1;
    info.fields = nullptr;
    REQUIRE(!vj_type_update_metadata(first, &info));
    REQUIRE(vj_type_resolve_legacy_id(renamed) == first);
    info = {};
    info.kind = VJ_TYPE_CLASS;
    info.name = "";
    REQUIRE(vj_type_update_metadata(second, &info));
    REQUIRE(vj_type_resolve_legacy_id(original) == original);
    vj_types_shutdown();
    vj_types_init();
    REQUIRE(vj_type_resolve_legacy_id(renamed) == renamed);
    info.name = "LegacyOriginal";
    uint32_t const fresh = vj_type_register(&info);
    REQUIRE(vj_type_resolve_legacy_id(original) == fresh);
    vj_types_shutdown();
}

TEST_CASE("legacy_type_id_hash_collision") {
    vj_types_init();
    // Distinct names with the same independently computed 31-bit FNV ID.
    constexpr uint32_t collision = 3534251612u;
    VjTypeInfo info{};
    info.kind = VJ_TYPE_CLASS;
    info.name = "Legacybenqvx";
    uint32_t const first = vj_type_register(&info);
    info.name = "Legacyw17rqz";
    uint32_t const second = vj_type_register(&info);
    REQUIRE(static_cast<bool>(first != 0 && second != 0));
    REQUIRE(vj_type_resolve_legacy_id(collision) == first);
    info.name = nullptr;
    REQUIRE(vj_type_update_metadata(first, &info));
    REQUIRE(vj_type_resolve_legacy_id(collision) == second);
    vj_types_shutdown();
}

TEST_CASE("type_artifact_identity_lookup") {
    REQUIRE(vj_types_init());
    VjTypeInfo source = {.kind = VJ_TYPE_STRUCT,
                         .name = "Response",
                         .artifact_id = 7,
                         .artifact_identity = 0x12345};
    uint32_t const first = vj_type_register(&source);
    source.artifact_identity = 0x67890;
    uint32_t const other = vj_type_register(&source);
    REQUIRE(static_cast<bool>(first != 0 && other != 0 && first != other));
    REQUIRE(vj_type_find_by_artifact_identity(0x12345, 7) == vj_type_get(first));
    REQUIRE(vj_type_find_by_artifact_identity(0x67890, 7) == vj_type_get(other));
    REQUIRE(static_cast<bool>(vj_type_find_by_artifact_identity(0, 7) == nullptr &&
                vj_type_find_by_artifact_identity(0x12345, 0) == nullptr &&
                vj_type_find_by_artifact_identity(0x12345, 8) == nullptr));
    REQUIRE(vj_type_register(&source) != 0);
    REQUIRE(vj_type_find_by_artifact_identity(0x67890, 7) == nullptr);
    vj_types_shutdown();
}

TEST_CASE("module_local_ids_are_graph_scoped") {
    REQUIRE(vj_types_init());
    VjTypeInfo type = {.kind = VJ_TYPE_STRUCT,
                       .name = "GraphScopedType",
                       .module_name = "same/module.vj",
                       .artifact_id = 4,
                       .artifact_identity = 0x1111};
    const uint32_t first_type = vj_type_register(&type);
    type.artifact_identity = 0x2222;
    const uint32_t second_type = vj_type_register(&type);
    REQUIRE(static_cast<bool>(first_type != 0 && second_type != 0 && first_type != second_type));
    REQUIRE(vj::runtime::type_find_by_module_artifact_impl(
                    "same/module.vj", 0x1111, 4) == vj_type_get(first_type));
    REQUIRE(vj::runtime::type_find_by_module_artifact_impl(
                    "same/module.vj", 0x2222, 4) == vj_type_get(second_type));

    VjFunctionInfo function = {.name = "graphScopedFunction",
                               .module_name = "same/module.vj",
                               .artifact_id = 5,
                               .artifact_identity = 0x1111};
    const uint32_t first_function = vj_function_register(&function);
    function.artifact_identity = 0x2222;
    const uint32_t second_function = vj_function_register(&function);
    REQUIRE(static_cast<bool>(first_function != 0 && second_function != 0 &&
                    first_function != second_function));
    REQUIRE(vj::runtime::function_find_by_module_artifact_impl(
                    "same/module.vj", 0x1111, 5) == vj_function_get(first_function));
    REQUIRE(vj::runtime::function_find_by_module_artifact_impl(
                    "same/module.vj", 0x2222, 5) == vj_function_get(second_function));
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

#ifdef VJ_DOCTEST_LEGACY_LOOKUP_SCALING
TEST_CASE("legacy_lookup_name_length_scaling") {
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
    REQUIRE(static_cast<bool>(short_names[0] > 0 && long_names[0] > 0));
    printf("Legacy lookup median: short=%.3f ms long=%.3f ms ratio=%.3f\n",
           short_names[1], long_names[1], long_names[1] / short_names[1]);
    REQUIRE(long_names[1] < short_names[1] * 8.0);
}
#endif

