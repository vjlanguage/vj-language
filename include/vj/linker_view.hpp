#pragma once

/**
 * @file linker_view.hpp
 * @brief C++20 enum mappings for linker symbols.
 */

#include "vj/linker.hpp"

#include <type_traits>

namespace vj {

enum class LinkerSymbolType : int {
    Function = SYM_FUNCTION,
    Global = SYM_GLOBAL,
    Constant = SYM_CONSTANT,
    External = SYM_EXTERNAL,
};

enum class LinkerSymbolVisibility : int {
    Private = SYM_PRIVATE,
    Public = SYM_PUBLIC,
    ExternalReference = SYM_EXTERNAL_REF,
};

static_assert(static_cast<int>(LinkerSymbolType::Function) == SYM_FUNCTION);
static_assert(static_cast<int>(LinkerSymbolVisibility::Public) == SYM_PUBLIC);
static_assert(std::is_trivially_copyable_v<LinkerSymbolType>);
static_assert(std::is_trivially_copyable_v<LinkerSymbolVisibility>);

}  // namespace vj
