#pragma once
#include "require.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace vj::engine::cpp::test {
struct HostLinkCell { std::uint64_t first, second; };
// Default visibility intentionally exercises C++ weak-definition binding. A
// visibility or optimization change must not hide a broken host toolchain.
inline constexpr std::array<HostLinkCell,4> host_link_cells{{{17,19},{29,31},{43,47},{61,67}}};
const HostLinkCell* host_link_cell(std::size_t index) noexcept;
inline void require_host_linker_identity() {
    for(std::size_t i=0;i<host_link_cells.size();++i) {
        const auto* observed=host_link_cell(i);
        if(observed!=&host_link_cells[i])
            std::fprintf(stderr,"host linker interior weak pointer differs at index %zu\n",i);
        VJ_TEST_REQUIRE(observed==&host_link_cells[i]);
        VJ_TEST_REQUIRE(observed->first==host_link_cells[i].first && observed->second==host_link_cells[i].second);
    }
    VJ_TEST_REQUIRE(!host_link_cell(host_link_cells.size()));
}
} // namespace vj::engine::cpp::test
