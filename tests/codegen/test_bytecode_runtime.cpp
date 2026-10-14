#include <cstdio>
#include <cstdlib>

#include "vj/bytecode.hpp"

namespace {

int failures = 0;

void check(bool condition, const char* message) {
    if (condition) {
        std::printf("  %s: PASSED\n", message);
    } else {
        std::printf("  %s: FAILED\n", message);
        ++failures;
    }
}

}  // namespace

int main() {
    std::printf("Running Bytecode Runtime Boundary Test\n");

    BCModule* module = bc_module_create("runtime-boundary");
    check(module != nullptr, "create bytecode module without compiler IR");
    if (!module) return 1;

    check(bc_const_add_int(module, 42) != UINT32_MAX, "add runtime constant");
    check(bc_verify(module), "verify bytecode module");

    size_t bytes_size = 0;
    uint8_t* bytes = bc_serialize(module, &bytes_size);
    check(bytes != nullptr && bytes_size > 0, "serialize linked artifact");

    BCModule* restored = bytes ? bc_deserialize(bytes, bytes_size) : nullptr;
    check(restored != nullptr, "deserialize linked artifact");
    check(restored && bc_verify(restored), "verify deserialized artifact");
    check(restored && restored->retained_ir == nullptr,
          "artifact runtime has no retained compiler IR");

    std::free(bytes);
    bc_module_destroy(restored);
    bc_module_destroy(module);

    std::printf("Tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
