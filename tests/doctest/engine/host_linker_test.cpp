#include "doctest/doctest.h"
#include "support/host_linker_probe.hpp"
#include "isolated_doctest.hpp"

namespace {

TEST_CASE("host_linker_preserves_cross_unit_identity") {
    vj::engine::cpp::test::require_host_linker_identity();
    std::puts("Host linker cross-unit weak interior-pointer identities passed");
}


} // namespace

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "GA");
}
