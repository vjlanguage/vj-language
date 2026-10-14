#pragma once

#include "vj/component_scalar_cfg_abi.h"
#include "vj/checked_function_tables.hpp"
#include "vj/component_value_access.hpp"

namespace vj::engine::cpp {

// Result of attempting a synchronous host operation inside the checked job
// loop. Unsupported operations remain scheduler effects; completed operations
// never create a Task or cross the producer boundary.
enum class ComponentInlineHostResult : unsigned { Unsupported, Completed, Failed };

class ComponentInlineHost {
public:
    virtual ~ComponentInlineHost() = default;
    virtual ComponentInlineHostResult try_execute_inline(
        std::uint32_t function, const VjCppScalarCfgInstruction& instruction,
        const CheckedFunctionTables& body, ComponentValueAccess& frame,
        std::string& error) = 0;
};

} // namespace vj::engine::cpp
