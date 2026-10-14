#ifndef VJ_CPP_ENVIRONMENT_HOST_HPP
#define VJ_CPP_ENVIRONMENT_HOST_HPP

#include "vj/value_store.hpp"
#include "vj/compiler_host_contract.hpp"

#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>

namespace vj::engine::cpp {

enum class EnvironmentOperation : std::uint32_t { Get, Lookup, Set, Remove, Generation };

// One execution owner supplies both the initial snapshot and its value arena.
// Calls never read or mutate the host process environment. The value owner
// must outlive this object and remain at its original address; both are
// confined to the runtime's owner thread.
class EnvironmentHost final {
public:
    using Entry = std::pair<std::string, std::string>;
    [[nodiscard]] static std::optional<EnvironmentHost> create(
        ValueStore& values, std::span<const Entry> snapshot, std::string& error);

    // Capture at the runtime's selected environment-admission boundary.
    // Callers must serialize process-environment mutation with this read.
    // Subsequent calls use only this owner's copied snapshot.
    [[nodiscard]] static std::optional<EnvironmentHost> capture_process(
        ValueStore& values, std::string& error);

    [[nodiscard]] VjStatus call(EnvironmentOperation operation,
        std::span<const VjValue> arguments, VjValue& result, std::string& error);

private:
    explicit EnvironmentHost(ValueStore& values) : values_(&values) {}
    ValueStore* values_;
    std::unordered_map<std::string, std::string> environment_;
    std::uint64_t generation_ = 1;
};

inline bool environment_host_supported(VJCompilerHostIdentity identity) noexcept {
    switch (identity) {
    case VJCompilerHostIdentity::EnvironmentGet:
    case VJCompilerHostIdentity::EnvironmentLookup:
    case VJCompilerHostIdentity::EnvironmentSet:
    case VJCompilerHostIdentity::EnvironmentRemove: return true;
    case VJCompilerHostIdentity::EnvironmentGeneration: return true;
    default: return false;
    }
}

// Shared by ordinary products and source sessions. The caller authenticates
// owner/arena publication; this boundary validates the compiler ABI contract.
inline VjStatus call_environment_host(EnvironmentHost* host, std::uint32_t module,
    std::uint32_t ordinal, std::uint32_t result_word,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    error.clear();
    const auto identity = static_cast<VJCompilerHostIdentity>(ordinal);
    const auto* contract = vj_compiler_host_contract(identity);
    if (!host || !environment_host_supported(identity) || !contract ||
        module != contract->module || result_word != static_cast<std::uint32_t>(contract->result) ||
        arguments.size() != contract->arity) {
        error = "environment call lacks its owner or exact compiler ABI contract";
        return VJ_STATUS_FAILED;
    }
    EnvironmentOperation operation;
    switch (identity) {
    case VJCompilerHostIdentity::EnvironmentGet: operation = EnvironmentOperation::Get; break;
    case VJCompilerHostIdentity::EnvironmentLookup: operation = EnvironmentOperation::Lookup; break;
    case VJCompilerHostIdentity::EnvironmentSet: operation = EnvironmentOperation::Set; break;
    case VJCompilerHostIdentity::EnvironmentRemove: operation = EnvironmentOperation::Remove; break;
    case VJCompilerHostIdentity::EnvironmentGeneration: operation = EnvironmentOperation::Generation; break;
    default: return VJ_STATUS_FAILED;
    }
    return host->call(operation, arguments, result, error);
}

} // namespace vj::engine::cpp
#endif
