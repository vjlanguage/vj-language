#pragma once

#include "vj/ir.hpp"
#include <algorithm>
#include <vector>

namespace vj::ir::string_accumulation {

// Structural evidence only. A consumer must independently establish callee
// identity, runtime operand representation, and recovery/ownership legality.
struct Candidate {
    IRInstruction* initialization = nullptr;
    std::vector<IRInstruction*> appends;
    std::vector<IRInstruction*> returns;
    std::vector<IRValue*> operands_requiring_guards;
    bool structurally_valid = false;
};

namespace detail {
struct Use {
    IRInstruction* instruction;
    size_t index;
    bool argument;
};

inline bool supported(IRFunction* function) {
    if (!function || !function->entry_block || function->is_external ||
        function->is_declaration || function->is_closure || function->capture_count ||
        function->is_async || function->has_async_calls || function->exception_table)
        return false;
    // Unknown opcodes are rejected before scanning uses. No capture, phi,
    // interface payload, deferred cleanup, or secondary-result use is inferred.
    for (auto* block = function->first_block; block; block = block->next) {
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->secondary_result) return false;
            switch (inst->opcode) {
                case IR_ALLOCA: case IR_LOAD: case IR_STORE: case IR_CALL:
                case IR_RET: case IR_JUMP: case IR_BRANCH: case IR_ADD:
                case IR_SUB: case IR_MUL: case IR_CMP_LT: case IR_CMP_LE:
                case IR_CMP_GT: case IR_CMP_GE: case IR_CMP_EQ: case IR_CMP_NE:
                case IR_NOP: case IR_DEBUG_LOC: case IR_COMMENT: break;
                default: return false;
            }
        }
    }
    return true;
}

inline std::vector<Use> uses(IRFunction* function, IRValue* value) {
    std::vector<Use> result;
    for (auto* block = function->first_block; block; block = block->next) {
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            for (size_t i = 0; i < inst->operand_count; ++i)
                if (inst->operands[i] == value) result.push_back({inst, i, false});
            if (inst->opcode == IR_CALL) {
                if (inst->call.function == value) result.push_back({inst, SIZE_MAX, false});
                for (size_t i = 0; i < inst->call.arg_count; ++i)
                    if (inst->call.args[i] == value) result.push_back({inst, i, true});
            }
            if (inst->opcode == IR_BRANCH && inst->branch.condition == value)
                result.push_back({inst, SIZE_MAX, false});
        }
    }
    return result;
}

inline bool concat(IRInstruction* inst, const std::vector<const IRValue*>& targets) {
    return inst && inst->opcode == IR_CALL && inst->result &&
        inst->call.arg_count == 2 && inst->call.args && inst->call.function &&
        inst->call.function->kind == IR_VALUE_FUNCTION &&
        std::find(targets.begin(), targets.end(), inst->call.function) != targets.end();
}

inline bool empty_literal(IRValue* value) {
    return value && value->kind == IR_VALUE_CONSTANT && value->type &&
        value->type->kind == IR_TYPE_STRING && value->constant.str_len == 0;
}

inline std::vector<IRBasicBlock*> outgoing(IRBasicBlock* block) {
    // Builder IR has authoritative branch targets before cached CFG adjacency
    // is populated. Follow the same edges the code emitter will execute.
    auto* last = block->last_inst;
    if (!last) return {};
    if (last->opcode == IR_JUMP) return {last->branch.true_block};
    if (last->opcode == IR_BRANCH) return {last->branch.true_block, last->branch.false_block};
    return {};
}

inline std::vector<IRBasicBlock*> reachable(IRBasicBlock* start, IRBasicBlock* cut = nullptr) {
    std::vector<IRBasicBlock*> result;
    std::vector<IRBasicBlock*> pending{start};
    while (!pending.empty()) {
        auto* block = pending.back();
        pending.pop_back();
        if (!block || block == cut ||
            std::find(result.begin(), result.end(), block) != result.end()) continue;
        result.push_back(block);
        for (auto* next : outgoing(block)) pending.push_back(next);
    }
    return result;
}

inline bool initialization_dominates(IRFunction* function, IRInstruction* initialization,
                                     const std::vector<IRInstruction*>& loads,
                                     const std::vector<IRInstruction*>& appends) {
    auto* owner = initialization->parent;
    const auto all = reachable(function->entry_block);
    if (std::find(all.begin(), all.end(), owner) == all.end()) return false;
    // Reexecuting initialization would reset deferred storage and needs a
    // separate region-lifetime proof. Do not admit it as append-only state.
    for (auto* successor : outgoing(owner)) {
        const auto next = reachable(successor);
        if (std::find(next.begin(), next.end(), owner) != next.end()) return false;
    }
    const auto bypass = reachable(function->entry_block, owner);
    for (const auto* list : {&loads, &appends}) {
        for (auto* use : *list) {
            if (std::find(all.begin(), all.end(), use->parent) == all.end() ||
                std::find(bypass.begin(), bypass.end(), use->parent) != bypass.end()) return false;
            if (use->parent == owner) {
                auto* after = initialization->next;
                while (after && after != use) after = after->next;
                if (!after) return false;
            }
        }
    }
    return true;
}
} // namespace detail

// targets must be resolved immutable concat callable identities, not names
// guessed by this analysis. The returned pointers are borrowed from function;
// a consumer must discard/recompute the candidate after any IR mutation.
inline Candidate analyze(IRFunction* function, IRInstruction* allocation,
                         const std::vector<const IRValue*>& targets) {
    if (!detail::supported(function) || !allocation || allocation->opcode != IR_ALLOCA ||
        allocation->parent != function->entry_block || !allocation->result) return {};
    auto* local = allocation->result;
    if (!local->type || local->type->kind != IR_TYPE_PTR ||
        !local->type->pointer.pointee_type ||
        local->type->pointer.pointee_type->kind != IR_TYPE_STRING) return {};

    Candidate candidate;
    std::vector<IRInstruction*> loads;
    for (const auto use : detail::uses(function, local)) {
        auto* inst = use.instruction;
        if (!use.argument && use.index == 0 && inst->opcode == IR_LOAD &&
            inst->operand_count == 1 && inst->result) {
            loads.push_back(inst);
        } else if (!use.argument && use.index == 1 && inst->opcode == IR_STORE &&
                   inst->operand_count == 2) {
            auto* source = inst->operands[0];
            if (detail::empty_literal(source)) {
                if (candidate.initialization) return {};
                candidate.initialization = inst;
            } else {
                if (!source || source->kind != IR_VALUE_REGISTER ||
                    !detail::concat(source->reg.def, targets) || source->reg.def->next != inst)
                    return {};
                const auto consumers = detail::uses(function, source);
                if (consumers.size() != 1 || consumers[0].instruction != inst) return {};
                candidate.appends.push_back(source->reg.def);
            }
        } else return {};
    }
    if (!candidate.initialization || loads.empty() || candidate.appends.empty()) return {};
    if (candidate.initialization->parent == function->entry_block) {
        auto* after = allocation->next;
        while (after && after != candidate.initialization) after = after->next;
        if (!after) return {};
    }
    if (!detail::initialization_dominates(function, candidate.initialization,
                                         loads, candidate.appends)) return {};
    for (auto* load : loads) {
        const auto consumers = detail::uses(function, load->result);
        if (consumers.size() != 1) return {};
        const auto use = consumers[0];
        auto* consumer = use.instruction;
        if (!use.argument && use.index == 0 && consumer->opcode == IR_RET) {
            candidate.returns.push_back(consumer);
        } else if (!use.argument || use.index != 0 ||
                   std::find(candidate.appends.begin(), candidate.appends.end(), consumer) ==
                       candidate.appends.end()) return {};
        // A retained snapshot cannot become a mutable parts-array alias.
        // Cross-block snapshots need a separate dominance/liveness proof.
        if (load->parent != consumer->parent) return {};
        auto* between = load->next;
        for (; between && between != consumer; between = between->next) {
            if (between->opcode == IR_STORE && between->operand_count == 2 &&
                between->operands[1] == local) return {};
        }
        if (between != consumer) return {};
    }
    for (auto* append : candidate.appends) {
        const auto from_local = std::find_if(loads.begin(), loads.end(), [&](const auto* load) {
            return load->result == append->call.args[0];
        });
        if (from_local == loads.end() || !append->call.args[1]) return {};
        auto* fragment = append->call.args[1];
        if (fragment->kind != IR_VALUE_CONSTANT || !fragment->type ||
            fragment->type->kind != IR_TYPE_STRING) {
            if (std::find(candidate.operands_requiring_guards.begin(),
                          candidate.operands_requiring_guards.end(), fragment) ==
                candidate.operands_requiring_guards.end())
                candidate.operands_requiring_guards.push_back(fragment);
        }
    }
    if (candidate.returns.empty()) return {};
    candidate.structurally_valid = true;
    return candidate;
}

// Product entry: only compiler-proven immutable callable identities may enter
// structural analysis. This does not discharge fragment representation guards.
inline Candidate analyze(IRFunction* function, IRInstruction* allocation) {
    if (!function) return {};
    std::vector<const IRValue*> targets;
    for (auto* block = function->first_block; block; block = block->next) {
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode != IR_CALL || !inst->call.function) continue;
            const auto* target = inst->call.function;
            if (target->kind == IR_VALUE_FUNCTION &&
                target->function_effect == IR_CALL_EFFECT_STRING_CONCAT &&
                std::find(targets.begin(), targets.end(), target) == targets.end())
                targets.push_back(target);
        }
    }
    return analyze(function, allocation, targets);
}

} // namespace vj::ir::string_accumulation
