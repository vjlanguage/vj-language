#include "host_linker_probe.hpp"

namespace vj::engine::cpp::test {
namespace {
const HostLinkCell* const pointers[]{&host_link_cells[0],&host_link_cells[1],&host_link_cells[2],&host_link_cells[3]};
}
const HostLinkCell* host_link_cell(std::size_t index) noexcept {
    return index<std::size(pointers)?pointers[index]:nullptr;
}
} // namespace vj::engine::cpp::test
