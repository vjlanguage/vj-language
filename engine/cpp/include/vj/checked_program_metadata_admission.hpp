#ifndef VJ_CHECKED_PROGRAM_METADATA_ADMISSION_HPP
#define VJ_CHECKED_PROGRAM_METADATA_ADMISSION_HPP

#include "vj/checked_program_tables.hpp"
#include "vj/checked_function_signature_admission.hpp"
#include "vj/checked_host_signature_admission.hpp"
#include "vj/checked_capture_type_admission.hpp"
#include <memory_resource>

namespace vj::engine::cpp {

// Coherent owned metadata is a prerequisite, not a complete execution permit.
// The caller still establishes host-anchor provenance, CFG/capture/nominal use
// safety, layout operands, producer compatibility and complete source policy.
[[nodiscard]] inline bool validate_program_metadata(const CheckedProgramTables& tables, std::string& error,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    error.clear();
    const auto reject = [&](const char* message) { error = message; return false; };
    if (tables.functions_.empty() || tables.functions_.size() > UINT32_MAX ||
        tables.globals_.size() > UINT32_MAX || tables.initializers_.size() > UINT32_MAX ||
        tables.captures_.size() > UINT32_MAX || tables.literals_.strings().size() > UINT32_MAX ||
        tables.global_types_.size() != tables.globals_.size() ||
        tables.capture_types_.size() != tables.captures_.size() ||
        (tables.entry_ != UINT32_MAX && tables.entry_ >= tables.functions_.size()) ||
        tables.function_names_.size() != tables.functions_.size())
        return reject("owned program catalogue counts or entry are invalid");
    if (!tables.global_bindings_.empty() && tables.global_bindings_.size() != tables.globals_.size())
        return reject("owned global binding dimensions differ from their type views");
    std::pmr::unordered_set<CheckedGlobalId, CheckedGlobalIdHash> globals{scratch};
    for (const auto& binding : tables.global_bindings_)
        if (binding.role > CheckedGlobalRole::Import || !globals.insert(binding.id).second)
            return reject("owned global bindings have an invalid role or repeated declaration");
    for (const auto& name : tables.function_names_)
        if (name.empty() || name.find('\0') != std::string::npos)
            return reject("owned program callable name is empty or contains a null byte");
    for (const auto& function : tables.functions_) {
        const auto& descriptor = function.descriptor;
        if ((!function.value_type_roots.empty() && function.value_type_roots.size() != descriptor.value_count) ||
            (!function.local_type_roots.empty() && function.local_type_roots.size() != descriptor.local_count))
            return reject("owned function type anchor count is inconsistent");
        for (const auto& anchors : {std::span<const uint32_t>(function.value_type_roots),
                                   std::span<const uint32_t>(function.local_type_roots)})
            for (const auto identity : anchors)
                if (identity && (identity > tables.checked_types_.nodes().size() ||
                    tables.checked_types_.identity(identity - 1) != identity))
                    return reject("owned function type anchor is not a canonical graph identity");
        if (function.parameters.size() > UINT32_MAX || function.blocks.size() > UINT32_MAX ||
            function.instructions.size() > UINT32_MAX || function.phi_inputs.size() > UINT32_MAX ||
            function.call_arguments.size() > UINT32_MAX || descriptor.parameters || descriptor.blocks ||
            descriptor.instructions || descriptor.phi_inputs || descriptor.call_arguments)
            return reject("owned program tables exceed bounds or retain borrowed view pointers");
    }
    for (const auto& global : tables.globals_)
        if (global.scalar_type > VJ_CPP_SCALAR_NULLABLE_HANDLE || global.scalar_type == VJ_CPP_SCALAR_VOID ||
            global.initialized || global.initial_value.tag || global.initial_value.auxiliary || global.initial_value.payload)
            return reject("owned program globals must be typed and uninitialized");
    for (std::size_t index = 0; index < tables.globals_.size(); ++index) {
        const auto identity = tables.global_types_[index];
        if (!identity || identity > tables.checked_types_.nodes().size() ||
            tables.checked_types_.identity(identity - 1) != identity ||
            checked_type_storage(tables.checked_types_, identity - 1) != tables.globals_[index].scalar_type)
            return reject("owned global canonical identity or storage type is inconsistent");
    }
    std::pmr::unordered_set<std::uint32_t> initializers{scratch};
    for (const auto index : tables.initializers_) {
        if (index >= tables.functions_.size() || index == tables.entry_ || !initializers.insert(index).second)
            return reject("owned program initializer identity is invalid or duplicated");
        const auto& function = tables.functions_[index];
        if (!function.parameters.empty() || function.descriptor.asynchronous ||
            function.descriptor.result_type != VJ_CPP_SCALAR_VOID)
            return reject("owned program initializer must be synchronous and return void without parameters");
    }
    for (const auto& capture : tables.captures_)
        if (capture.scalar_type > VJ_CPP_SCALAR_NULLABLE_HANDLE || capture.scalar_type == VJ_CPP_SCALAR_VOID ||
            capture.mode > VJ_CPP_CAPTURE_SHARED_CELL)
            return reject("owned program capture type or mode is invalid");
    for (std::size_t index = 0; index < tables.captures_.size(); ++index) {
        const auto identity = tables.capture_types_[index];
        if (!identity || identity > tables.checked_types_.nodes().size() ||
            tables.checked_types_.identity(identity - 1) != identity ||
            checked_type_storage(tables.checked_types_, identity - 1) != tables.captures_[index].scalar_type)
            return reject("owned capture canonical identity or storage type is inconsistent");
    }
    if (!validate_capture_type_relationships(tables, error, scratch)) return false;
    if (!validate_function_signatures(tables.checked_types_, tables.functions_, tables.function_signatures_,
            tables.function_results_, error, scratch) ||
        !validate_host_signature_metadata(tables.checked_types_, tables.host_signatures_, tables.host_nominals_, error) ||
        !validate_string_literal_references(tables.literals_, tables.functions_, error)) return false;
    return true;
}
} // namespace vj::engine::cpp
#endif
