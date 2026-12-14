#pragma once

#include "vj/component_scalar_cfg_abi.h"
#include "vj/checked_function_tables.hpp"
#include "vj/component_value_access.hpp"
#include "vj/component_task_store.hpp"
#include "vj/component_operation_plan.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/integer_runtime.hpp"
#include <cstdint>

namespace vj::engine::cpp {

// Result of attempting an authenticated host operation inside the checked job
// loop. Explicit async-submission candidates may publish a Task through their
// existing producer owner; unsupported operations remain scheduler effects.
enum class ComponentInlineHostResult : unsigned { Unsupported, Completed, Failed, Raised };

// This is a capability boundary, not a performance hint: only these modules
// have an inline owner.  Keeping the predicate beside the inline-host contract
// lets native callers reject permanent capability misses before entering the
// virtual executor while preserving retryable (capacity/cancellation)
// Unsupported results from supported modules.
inline constexpr bool component_inline_host_module_supported(std::uint32_t module) noexcept {
    return module == vj_fs_host_module ||
        module == vj_clock_host_module ||
        module == vj_string_host_module ||
        module == vj_bytes_host_module ||
        module == integer_runtime_module ||
        module == vj_crypto_host_module ||
        module == vj_json_host_module ||
        module == vj_http_host_module ||
        module == vj_db_host_module ||
        module == vj_url_host_module ||
        module == vj_gc_host_module ||
        module == vj_http_router_host_module;
}

inline constexpr bool component_inline_host_operation_supported(
    std::uint32_t module, std::uint32_t function, std::uint32_t opcode) noexcept {
    if (module == vj_http_host_module && opcode == VJ_CPP_OPCODE_CALL_HOST &&
        vj_http_coordinator_operation(function)) return false;
    return component_inline_host_module_supported(module) ||
        (module == vj_fs_async_host_module && opcode == VJ_CPP_OPCODE_CALL_HOST &&
         ((function >= static_cast<std::uint32_t>(VJCompilerHostIdentity::FsExistsAsync) &&
           function <= static_cast<std::uint32_t>(VJCompilerHostIdentity::FsCommitFileAsync)) ||
          function == static_cast<std::uint32_t>(VJCompilerHostIdentity::FsWritePrivateBytesAsync) ||
          function == static_cast<std::uint32_t>(VJCompilerHostIdentity::FsTryLockAsync) ||
          function == static_cast<std::uint32_t>(VJCompilerHostIdentity::FsUnlockAsync))) ||
        (module == vj_https_host_module && opcode == VJ_CPP_OPCODE_CALL_HOST &&
         function == static_cast<std::uint32_t>(VJCompilerHostIdentity::HttpsTransfer)) ||
        (module == vj_environment_host_module &&
         function == static_cast<std::uint32_t>(VJCompilerHostIdentity::EnvironmentGet) &&
         opcode == VJ_CPP_OPCODE_CALL_HOST) ||
        (module == vj_stdout_host_module &&
         (function == static_cast<std::uint32_t>(VJCompilerHostIdentity::WriteStdout) ||
          function == static_cast<std::uint32_t>(VJCompilerHostIdentity::WriteStderr)) &&
         opcode == VJ_CPP_OPCODE_CALL_HOST) ||
        (module == vj_markdown_host_module &&
         function == static_cast<std::uint32_t>(VJCompilerHostIdentity::MarkdownRenderHtml) &&
         opcode == VJ_CPP_OPCODE_CALL_HOST) ||
        (module == vj_datetime_host_module &&
         function == static_cast<std::uint32_t>(VJCompilerHostIdentity::DatetimeFormatUtc) &&
         opcode == VJ_CPP_OPCODE_CALL_HOST);
}

class ComponentInlineHost {
public:
    virtual ~ComponentInlineHost() = default;
    // Optional diagnostic context for host operations executed inside the
    // scheduler turn. Product behavior must not depend on this value.
    virtual void set_request_diagnostic_id(std::uint64_t request) noexcept {
        (void)request;
    }
    virtual ComponentInlineHostResult try_execute_inline(
        std::uint32_t function, const VjCppScalarCfgInstruction& instruction,
        const CheckedFunctionTables& body, const ComponentOperationPlan& operation,
        const CheckedComponentProgram::FunctionPlan& plan, ComponentValueAccess& frame,
        std::string& error) = 0;
    // Host effects that completed before cancellation may retain physical
    // resources until their logical execution scope is settled. These hooks
    // are a generic lifecycle boundary; hosts may ignore scopes they do not
    // own. They must run on the scheduler thread before the scope is released.
    virtual bool cancel_scope(const ComponentTaskStore::Scope&, std::string&) { return true; }
    virtual void retire_scope(const ComponentTaskStore::Scope&) noexcept {}
};

} // namespace vj::engine::cpp
