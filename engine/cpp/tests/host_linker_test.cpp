#include "support/host_linker_probe.hpp"
int main() {
    vj::engine::cpp::test::require_host_linker_identity();
    std::puts("Host linker cross-unit weak interior-pointer identities passed");
}
