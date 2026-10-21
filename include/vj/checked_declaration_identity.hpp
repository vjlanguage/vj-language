#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace vj {
// Source publication uses the existing generation-key domain. Decoded packages
// retain the admitted producer key; importers do not guess it from a name or
// reassign it from the location where a package happens to be installed.
[[nodiscard]] std::array<std::uint8_t, 32> checked_declaration_identity(
    std::string_view canonical_module, std::string_view checked_context,
    std::uint32_t kind, std::uint64_t source_offset);
}
