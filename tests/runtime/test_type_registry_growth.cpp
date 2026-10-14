#include "../test.h"
#include "vj/types.hpp"
#include <vector>

static void test_type_registry_growth_preserves_descriptors(void) {
    for (int lifecycle = 0; lifecycle < 2; ++lifecycle) {
        TEST_ASSERT(vj_types_init(), "registry initialization should succeed");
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
            TEST_ASSERT(id != 0, "valid large type graphs must not exhaust a fixed registry");
            previous = vj_type_get(id);
            TEST_ASSERT(previous != nullptr, "new descriptor must be retrievable");
            descriptors.push_back(previous);
        }
        TEST_ASSERT(vj_type_get(vj_type_int()) == builtin,
                    "growth must preserve builtin descriptor addresses");
        for (size_t index = 0; index < descriptors.size(); ++index) {
            const VjTypeInfo* descriptor = descriptors[index];
            char name[64];
            snprintf(name, sizeof(name), "RegistryGrowthType%zu", index);
            TEST_ASSERT(vj_type_get(descriptor->id) == descriptor,
                        "growth must preserve published descriptor addresses");
            TEST_ASSERT(strcmp(descriptor->name, name) == 0,
                        "growth must retain owned names");
            TEST_ASSERT(descriptor->parent == (index == 0 ? builtin : descriptors[index - 1]),
                        "growth must preserve existing type graph edges");
        }
        TEST_ASSERT(vj_type_register(nullptr) == 0, "invalid registrations remain rejected");
        vj_types_shutdown();
    }
}

int main() {
    TEST_BEGIN();
    TEST_RUN(test_type_registry_growth_preserves_descriptors);
    TEST_END();
}
