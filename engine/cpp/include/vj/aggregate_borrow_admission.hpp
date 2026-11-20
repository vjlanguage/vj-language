#ifndef VJ_CPP_AGGREGATE_BORROW_ADMISSION_HPP
#define VJ_CPP_AGGREGATE_BORROW_ADMISSION_HPP

#include "vj/aggregate_admission.hpp"
#include <memory_resource>

namespace vj::engine::cpp {

[[nodiscard]] inline bool is_mutable_borrow(const Instruction& op) noexcept {
    return (op.result_type == ScalarType::Handle || op.result_type == ScalarType::NullableHandle) &&
        ((op.opcode == Opcode::RecordPrimitive && op.immediate == 5) ||
         (op.opcode == Opcode::ArrayPrimitive && op.immediate == 7));
}

[[nodiscard]] inline bool preserves_aggregate_borrows(const Instruction& op) noexcept {
    if (is_aggregate_primitive(op.opcode)) {
        return op.immediate == 2 || op.immediate == 4 ||
            (op.opcode == Opcode::RecordPrimitive && op.immediate == 5) ||
            (op.opcode == Opcode::ArrayPrimitive && (op.immediate == 5 || op.immediate == 7));
    }
    switch (op.opcode) {
    case Opcode::BoolConstant: case Opcode::IntConstant: case Opcode::FloatConstant:
    case Opcode::StringConstant:
    case Opcode::FunctionId: case Opcode::HostFunctionId: case Opcode::LoadLocal:
    case Opcode::LoadGlobal: case Opcode::AddInt: case Opcode::SubtractInt:
    case Opcode::MultiplyInt: case Opcode::NegateInt: case Opcode::LessThanInt:
    case Opcode::EqualInt: case Opcode::EqualBool: case Opcode::NotBool:
    case Opcode::IntToFloat:
    case Opcode::Phi: return true;
    default: return false;
    }
}

// Call only after ordinary CFG type/identity validation. This conservative
// initial scope forbids mutable borrows across a CFG edge or publication.
[[nodiscard]] inline bool validate_aggregate_borrows(const Function& function, std::string& error,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    bool has_borrows = false;
    for (const auto& block : function.blocks)
        for (const auto& op : block.instructions) has_borrows |= is_mutable_borrow(op);
    if (!has_borrows) return true;
    struct Origin { std::uint32_t block; std::size_t position, epoch; };
    std::pmr::vector<std::optional<Origin>> origins{scratch};
    origins.resize(function.value_count);
    const auto fail = [&] {
        error = "checked aggregate borrow escapes its receiver scope";
        return false;
    };
    for (const auto& block : function.blocks) {
        std::size_t epoch = 0;
        for (std::size_t position = 0; position < block.instructions.size(); ++position) {
            const auto& op = block.instructions[position];
            if (is_mutable_borrow(op)) {
                if (op.result >= origins.size() || origins[op.result]) return fail();
                origins[op.result] = Origin{block.id, position, epoch};
            }
            if (!preserves_aggregate_borrows(op)) ++epoch;
        }
    }
    for (const auto& block : function.blocks) {
        std::size_t epoch = 0;
        for (std::size_t position = 0; position < block.instructions.size(); ++position) {
            const auto& op = block.instructions[position];
            const auto use = [&](std::uint32_t value, bool receiver) {
                if (value >= origins.size()) return false;
                if (!origins[value]) return true;
                const auto& origin = *origins[value];
                return receiver && origin.block == block.id && origin.position < position && origin.epoch == epoch;
            };
            if (is_aggregate_primitive(op.opcode)) {
                const bool receiver_allowed = preserves_aggregate_borrows(op);
                for (std::size_t index = 0; index < op.call_arguments.size(); ++index)
                    if (!use(op.call_arguments[index], index == 0 && receiver_allowed)) return fail();
            } else {
                switch (op.opcode) {
                case Opcode::Phi:
                    for (const auto& input : op.incoming) if (!use(input.value, false)) return fail();
                    break;
                case Opcode::CallDirect: case Opcode::CallIndirect:
                    if (!use(op.left, false)) return fail();
                    for (const auto value : op.call_arguments) if (!use(value, false)) return fail();
                    break;
                case Opcode::CallHost:
                    for (const auto value : op.call_arguments) if (!use(value, false)) return fail();
                    break;
                case Opcode::StoreLocal: case Opcode::StoreGlobal:
                case Opcode::NegateInt: case Opcode::NotBool:
                    if (!use(op.left, false)) return fail();
                    break;
                case Opcode::AddInt: case Opcode::SubtractInt: case Opcode::MultiplyInt:
                case Opcode::LessThanInt: case Opcode::EqualInt: case Opcode::EqualBool:
                    if (!use(op.left, false) || !use(op.right, false)) return fail();
                    break;
                default: break;
                }
            }
            if (!preserves_aggregate_borrows(op)) ++epoch;
        }
        const auto& term = block.terminator;
        if ((term.kind == TerminatorKind::Return && function.result_type != ScalarType::Void) ||
            term.kind == TerminatorKind::ConditionalBranch || term.kind == TerminatorKind::Suspend) {
            if (term.value >= origins.size() || origins[term.value]) return fail();
        }
    }
    return true;
}

} // namespace vj::engine::cpp
#endif
