#pragma once

#include "string_accumulation_analysis.hpp"
#include "vj/exceptions.hpp"
#include <initializer_list>

namespace vj::ir::string_accumulation {
namespace lowering_detail {

inline IRBasicBlock* block_after(IRBasicBlock* previous, const char* name) {
    auto* function = previous->parent;
    auto* block = ir_block_create(function, name);
    if (block->prev == previous) return block;
    function->last_block = block->prev;
    block->prev->next = nullptr;
    block->next = previous->next;
    block->next->prev = block;
    block->prev = previous;
    previous->next = block;
    return block;
}

inline void recount(IRBasicBlock* block) {
    block->inst_count = 0;
    for (auto* inst = block->first_inst; inst; inst = inst->next) {
        inst->parent = block;
        ++block->inst_count;
    }
}

// The supported input has no phi/exception payloads. Transfer both directions
// of outgoing CFG edges when moving the suffix, not just its terminator.
inline IRBasicBlock* split_before(IRInstruction* first, const char* name) {
    auto* prefix = first->parent;
    auto* suffix = block_after(prefix, name);
    suffix->first_inst = first;
    suffix->last_inst = prefix->last_inst;
    prefix->last_inst = first->prev;
    if (first->prev) first->prev->next = nullptr;
    else prefix->first_inst = nullptr;
    first->prev = nullptr;
    suffix->successors = prefix->successors;
    suffix->succ_count = prefix->succ_count;
    prefix->successors = nullptr;
    prefix->succ_count = 0;
    for (size_t i = 0; i < suffix->succ_count; ++i) {
        auto* successor = suffix->successors[i];
        for (size_t j = 0; j < successor->pred_count; ++j)
            if (successor->predecessors[j] == prefix) successor->predecessors[j] = suffix;
    }
    recount(prefix);
    recount(suffix);
    return suffix;
}

inline void insert_before(IRInstruction* position, IRInstruction* inst) {
    auto* block = position->parent;
    inst->parent = block;
    inst->prev = position->prev;
    inst->next = position;
    if (position->prev) position->prev->next = inst;
    else block->first_inst = inst;
    position->prev = inst;
    ++block->inst_count;
}

struct Region {
    IRModule* module;
    IRFunction* function;
    IRType* text = ir_type_create_primitive(IR_TYPE_STRING);
    IRType* boolean = ir_type_create_primitive(IR_TYPE_I1);
    IRType* array = ir_type_create_array(text, 0);
    IRValue* parts;
    IRValue* deferred;

    IRInstruction* instruction(IROpcode opcode, IRType* type = nullptr,
                               std::initializer_list<IRValue*> operands = {}) {
        auto* inst = ir_inst_create(opcode, type);
        if (type) {
            inst->result = ir_value_create_register(type, nullptr);
            inst->result->id = module->next_value_id++;
            inst->result->reg.def = inst;
        }
        for (auto* value : operands) ir_inst_add_operand(inst, value);
        return inst;
    }
    IRValue* emit(IRBasicBlock* block, IRInstruction* inst) {
        ir_block_append_inst(block, inst);
        return inst->result;
    }
    IRValue* load(IRBasicBlock* block, IRValue* address, IRType* type) {
        return emit(block, instruction(IR_LOAD, type, {address}));
    }
    void store(IRBasicBlock* block, IRValue* value, IRValue* address) {
        emit(block, instruction(IR_STORE, nullptr, {value, address}));
    }
    void jump(IRBasicBlock* block, IRBasicBlock* target) {
        auto* inst = instruction(IR_JUMP);
        inst->branch.true_block = target;
        emit(block, inst);
        ir_block_add_successor(block, target);
    }
    void branch(IRBasicBlock* block, IRValue* value, IRBasicBlock* yes, IRBasicBlock* no) {
        auto* inst = instruction(IR_BRANCH);
        inst->branch.condition = value;
        inst->branch.true_block = yes;
        inst->branch.false_block = no;
        emit(block, inst);
        ir_block_add_successor(block, yes);
        ir_block_add_successor(block, no);
    }
    IRValue* materialize(IRBasicBlock* block) {
        return emit(block, instruction(IR_STRING_CONCAT_PARTS, text, {load(block, parts, array)}));
    }
    Region(IRModule* owner, IRFunction* fn, IRInstruction* initialization)
        : module(owner), function(fn) {
        auto* storage = instruction(IR_ALLOCA, ir_type_create_pointer(array));
        parts = storage->result;
        ir_block_prepend_inst(fn->entry_block, storage);
        auto* mode = instruction(IR_ALLOCA, ir_type_create_pointer(boolean));
        deferred = mode->result;
        ir_block_prepend_inst(fn->entry_block, mode);
        auto* initial_parts = instruction(IR_ARRAY_NEW, array,
            {ir_value_create_const_int(0, IR_TYPE_I64)});
        insert_before(initialization, initial_parts);
        insert_before(initialization, instruction(IR_STORE, nullptr, {initial_parts->result, parts}));
        insert_before(initialization, instruction(IR_STORE, nullptr,
            {ir_value_create_const_int(1, IR_TYPE_I1), deferred}));
    }
    void append(IRInstruction* original, IRValue* accumulator) {
        auto* original_store = original->next;
        auto* prefix = original->parent;
        auto* join = split_before(original_store->next, "accumulation.next");
        auto* cold = split_before(original, "accumulation.original");
        auto* check = block_after(prefix, "accumulation.guard");
        auto* target_check = block_after(prefix, "accumulation.target");
        auto* hot = block_after(check, "accumulation.append");
        auto* exit = block_after(hot, "accumulation.exit");
        auto* fragment = original->call.args[1];
        branch(prefix, load(prefix, deferred, boolean), target_check, cold);
        branch(target_check, emit(target_check, instruction(IR_STRING_CONCAT_GUARD, boolean)),
               check, exit);
        IRValue* valid = nullptr;
        if (fragment->kind == IR_VALUE_CONSTANT && fragment->type &&
            fragment->type->kind == IR_TYPE_STRING) {
            valid = ir_value_create_const_int(1, IR_TYPE_I1);
        } else {
            valid = emit(check, instruction(IR_TYPE_IS, boolean,
                {fragment, ir_value_create_const_int(VJ_THROWN_VALUE_STRING, IR_TYPE_I64)}));
        }
        branch(check, valid, hot, exit);
        emit(hot, instruction(IR_ARRAY_PUSH, array, {load(hot, parts, array), fragment}));
        jump(hot, join);

        // Guard failure reconstructs the old local once. All later appends
        // execute the untouched operation, including its failures and effects.
        store(exit, materialize(exit), accumulator);
        store(exit, ir_value_create_const_int(0, IR_TYPE_I1), deferred);
        jump(exit, cold);
        auto* current = instruction(IR_LOAD, text, {accumulator});
        insert_before(original, current);
        original->call.args[0] = current->result;
        jump(cold, join);
    }
    void finish(IRInstruction* ret, IRValue* accumulator) {
        auto* prefix = ret->parent;
        auto* join = split_before(ret, "accumulation.return");
        auto* flatten = block_after(prefix, "accumulation.finish");
        branch(prefix, load(prefix, deferred, boolean), flatten, join);
        store(flatten, materialize(flatten), accumulator);
        jump(flatten, join);
        auto* current = instruction(IR_LOAD, text, {accumulator});
        insert_before(ret, current);
        ret->operands[0] = current->result;
    }
};
} // namespace lowering_detail

inline size_t lower_module(IRModule* module) {
    if (!module) return 0;
    size_t lowered = 0;
    for (auto* function = module->first_function; function; function = function->next) {
        if (!detail::supported(function)) continue;
        std::vector<std::pair<IRInstruction*, Candidate>> candidates;
        for (auto* inst = function->entry_block->first_inst; inst; inst = inst->next) {
            if (inst->opcode != IR_ALLOCA) continue;
            auto candidate = analyze(function, inst);
            if (candidate.structurally_valid) candidates.emplace_back(inst, std::move(candidate));
        }
        for (const auto& [allocation, candidate] : candidates) {
            lowering_detail::Region region(module, function, candidate.initialization);
            for (auto* append : candidate.appends) region.append(append, allocation->result);
            for (auto* ret : candidate.returns) region.finish(ret, allocation->result);
            ++lowered;
        }
    }
    return lowered;
}
}
