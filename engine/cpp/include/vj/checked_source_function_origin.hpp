#pragma once

#include "vj/ast.hpp"
#include "vj/symbol_table.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vj::engine::cpp {
struct CheckedSourceFunctionOrigin final {
        enum class Kind : std::uint8_t { Instance, Lambda, Initializer };
        const ASTDecl* declaration = nullptr;
        Kind kind = Kind::Instance;
        const Symbol* definition = nullptr;
        bool parameterized = false;
        std::vector<std::uint32_t> argument_types;
        std::size_t source_offset = SIZE_MAX;
        std::uint32_t parent_instance = UINT32_MAX;
    };
} // namespace vj::engine::cpp
