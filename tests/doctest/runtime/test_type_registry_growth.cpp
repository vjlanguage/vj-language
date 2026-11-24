#include "doctest/doctest.h"
#include <cstdio>
#include <cstring>
#include "vj/types.hpp"
#include <vector>

TEST_CASE("type_registry_growth_preserves_descriptors") {
    for (int lifecycle = 0; lifecycle < 2; ++lifecycle) {
        REQUIRE(vj_types_init());
        const VjTypeInfo* builtin = vj_type_get(vj_type_int());
        const VjTypeInfo* previous = builtin;
        std::vector<const VjTypeInfo*> descriptors;
        for (uint32_t index = 0; index < 10000; ++index) {
            char name[64];
            snprintf(name, sizeof(name), "RegistryGrowthType%u", index);
            VjTypeInfo info{};
            info.kind = VJ_TYPE_CLASS;
            info.name = name;
            info.parent = const_cast<VjTypeInfo*>(previous);
            uint32_t const id = vj_type_register(&info);
            REQUIRE(id != 0);
            previous = vj_type_get(id);
            REQUIRE(previous != nullptr);
            descriptors.push_back(previous);
        }
        REQUIRE(vj_type_get(vj_type_int()) == builtin);
        for (size_t index = 0; index < descriptors.size(); ++index) {
            const VjTypeInfo* descriptor = descriptors[index];
            char name[64];
            snprintf(name, sizeof(name), "RegistryGrowthType%zu", index);
            REQUIRE(vj_type_get(descriptor->id) == descriptor);
            REQUIRE(strcmp(descriptor->name, name) == 0);
            REQUIRE(descriptor->parent == (index == 0 ? builtin : descriptors[index - 1]));
        }
        REQUIRE(vj_type_register(nullptr) == 0);
        vj_types_shutdown();
    }
}

