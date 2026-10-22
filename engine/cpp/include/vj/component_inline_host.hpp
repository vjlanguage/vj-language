#pragma once

#include "vj/component_scalar_cfg_abi.h"
#include "vj/checked_function_tables.hpp"
#include "vj/component_value_access.hpp"
#include "vj/component_task_store.hpp"

namespace vj::engine::cpp {

// Result of attempting a synchronous host operation inside the checked job
// loop. Unsupported operations remain scheduler effects; completed operations
// never create a Task or cross the producer boundary.
enum class ComponentInlineHostResult : unsigned { Unsupported, Completed, Failed };

class ComponentInlineHost {
public:
    virtual ~ComponentInlineHost() = default;
    // Static capability for native admission. A true result means the host
    // owner has an authenticated inline implementation; runtime capacity or
    // effect checks may still return Unsupported and hand the checked cursor
    // back to the scheduler.
    virtual bool may_execute_inline(std::uint32_t module,
        std::uint32_t function) const noexcept { (void)module; (void)function; return false; }
    virtual ComponentInlineHostResult try_execute_inline(
        std::uint32_t function, const VjCppScalarCfgInstruction& instruction,
        const CheckedFunctionTables& body, ComponentValueAccess& frame,
        std::string& error) = 0;
    // Host effects that completed before cancellation may retain physical
    // resources until their logical execution scope is settled. These hooks
    // are a generic lifecycle boundary; hosts may ignore scopes they do not
    // own. They must run on the scheduler thread before the scope is released.
    virtual bool cancel_scope(const ComponentTaskStore::Scope&, std::string&) { return true; }
    virtual void retire_scope(const ComponentTaskStore::Scope&) noexcept {}
};

} // namespace vj::engine::cpp
