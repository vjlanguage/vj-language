#ifndef VJ_CHECKED_CAPTURE_TYPE_ADMISSION_HPP
#define VJ_CHECKED_CAPTURE_TYPE_ADMISSION_HPP

#include "vj/checked_program_tables.hpp"
#include <memory_resource>

namespace vj::engine::cpp {

// Call after canonical capture metadata admission. Compare every constructor's
// ordered environment against the same closure code identity, including nominal
// type words. Scalar capture-layout admission and source-local value flow remain
// separate requirements. No input mutation or executable publication occurs.
[[nodiscard]] inline bool validate_capture_type_relationships(
    const CheckedProgramTables& tables, std::string& error,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    error.clear();
    const auto fail = [&](const char* message) { error = message; return false; };
    if (tables.capture_types_.size() != tables.captures_.size())
        return fail("checked capture identity table count differs from capture rows");
    struct Field {
        std::uint32_t slot, type, mode;
        bool operator==(const Field&) const = default;
    };
    using Fields = std::pmr::vector<Field>;
    std::pmr::vector<std::optional<Fields>> environments(tables.functions_.size(), std::nullopt, scratch);
    for (std::size_t source_index = 0; source_index < tables.functions_.size(); ++source_index) {
        const auto& source = tables.functions_[source_index];
        for (const auto& op : source.instructions) {
            if (op.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE) continue;
            if (op.target_function >= tables.functions_.size() || op.reserved > tables.captures_.size() ||
                op.reserved2 > tables.captures_.size() - op.reserved)
                return fail("checked closure type relationship has an invalid target or capture slice");
            const auto& target = tables.functions_[op.target_function];
            Fields fields{scratch}; fields.reserve(op.reserved2);
            for (std::uint32_t i = 0; i < op.reserved2; ++i) {
                const auto at = static_cast<std::size_t>(op.reserved) + i;
                const auto& capture = tables.captures_[at];
                if (capture.source_local_slot >= source.descriptor.local_count ||
                    capture.target_local_slot >= target.descriptor.local_count) {
                    error = "checked closure type relationship has an invalid local slot (source=" +
                        std::to_string(source_index) + ", target=" + std::to_string(op.target_function) +
                        ", sourceSlot=" + std::to_string(capture.source_local_slot) + "/" +
                        std::to_string(source.descriptor.local_count) + ", targetSlot=" +
                        std::to_string(capture.target_local_slot) + "/" +
                        std::to_string(target.descriptor.local_count) + ")";
                    return false;
                }
                fields.push_back({capture.target_local_slot, tables.capture_types_[at], capture.mode});
            }
            auto& environment = environments[op.target_function];
            if (!environment) environment = std::move(fields);
            else if (*environment != fields)
                return fail("checked closure constructors disagree on nominal capture types");
        }
    }
    return true;
}
} // namespace vj::engine::cpp
#endif
