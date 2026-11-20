#ifndef VJ_CHECKED_CFG_CAPTURE_ADMISSION_HPP
#define VJ_CHECKED_CFG_CAPTURE_ADMISSION_HPP

#include "vj/checked_cfg_admission.hpp"
#include <memory_resource>
#include <unordered_set>

namespace vj::engine::cpp {

// Infer/check closure layouts on a private, structurally admitted catalogue.
// Earlier functions are immutable; new functions may acquire derived captures.
// On failure discard/roll back the construction tail before publishing it.
// Accessors cover function_count and return stable mutable Function references.
template <typename FunctionAt>
[[nodiscard]] bool admit_cfg_capture_layouts(std::size_t function_count,
    std::size_t first_mutable, FunctionAt&& function_at, std::string& error,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    error.clear();
    const auto fail = [&](const char* message) { error = message; return false; };
    if (first_mutable > function_count) return fail("checked capture tail is outside the catalogue");
    for (std::size_t source_index = first_mutable; source_index < function_count; ++source_index) {
        const Function& source_function = function_at(source_index);
        for (const CfgBlock& block : source_function.blocks) {
            for (const Instruction& instruction : block.instructions) {
                if (instruction.opcode != Opcode::MakeClosure) continue;
                if (instruction.target_function >= function_count) {
                    return fail("typed-slot closure code identity is outside the function table");
                }
                Function& closure_function =
                    function_at(instruction.target_function);
                std::pmr::vector<CaptureLayout> layout{scratch};
                std::pmr::unordered_set<std::uint32_t> target_slots{scratch};
                for (const Parameter& parameter : closure_function.parameters) {
                    target_slots.insert(parameter.local_slot);
                }
                for (const CaptureSource& capture : instruction.captures) {
                    if (capture.type == ScalarType::Void ||
                        static_cast<std::uint32_t>(capture.type) > VJ_CPP_SCALAR_NULLABLE_HANDLE ||
                        static_cast<std::uint32_t>(capture.mode) > VJ_CPP_CAPTURE_SHARED_CELL ||
                        capture.source_local_slot >= source_function.local_types.size() ||
                        !source_function.local_types[capture.source_local_slot].has_value() ||
                        *source_function.local_types[capture.source_local_slot] != capture.type ||
                        capture.target_local_slot >= closure_function.local_types.size() ||
                        !closure_function.local_types[capture.target_local_slot].has_value() ||
                        *closure_function.local_types[capture.target_local_slot] != capture.type ||
                        !target_slots.insert(capture.target_local_slot).second) {
                        return fail("typed-slot closure capture slots or types are inconsistent");
                    }
                    layout.push_back(CaptureLayout{
                        .local_slot = capture.target_local_slot,
                        .type = capture.type,
                        .mode = capture.mode,
                    });
                }
                if (!closure_function.closure_code && instruction.target_function >= first_mutable) {
                    closure_function.captures.assign(layout.begin(), layout.end());
                    closure_function.closure_code = true;
                } else if (!closure_function.closure_code || closure_function.captures.size() != layout.size() ||
                           !std::equal(closure_function.captures.begin(),
                                       closure_function.captures.end(), layout.begin(),
                                       [](const CaptureLayout& left,
                                          const CaptureLayout& right) {
                                           return left.local_slot == right.local_slot &&
                                               left.type == right.type &&
                                               left.mode == right.mode;
                                       })) {
                    return fail("typed-slot closure constructors disagree on capture layout");
                }
            }
        }
    }
    return true;
}

} // namespace vj::engine::cpp
#endif
