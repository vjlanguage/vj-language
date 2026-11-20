#include "support/host_linker_probe.hpp"
#include "support/isolated_module_runner.hpp"

namespace {

void host_linker_preserves_cross_unit_identity() {
    vj::engine::cpp::test::require_host_linker_identity();
    std::puts("Host linker cross-unit weak interior-pointer identities passed");
}

constexpr vj::test::IsolatedModule modules[]{
    {"host_linker_preserves_cross_unit_identity", host_linker_preserves_cross_unit_identity},
};

} // namespace

int main(int argc, char** argv) {
    return vj::test::run_isolated_modules(argc, argv, modules);
}
