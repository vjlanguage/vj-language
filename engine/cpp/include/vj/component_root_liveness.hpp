#pragma once
#include "vj/checked_function_tables.hpp"
#include "vj/root_live_set.hpp"
#include <optional>
#include <span>
#include <deque>
#include <memory>

namespace vj::engine::cpp {
// Compiler-owned backward dataflow over admitted SSA values and local slots.
struct ComponentRootLiveness final {
    struct Block {
        struct Incoming {
            unsigned predecessor;
            RootLiveSet roots;
        };
        std::vector<RootLiveSet> before;
        std::vector<Incoming> incoming;
    };
    std::vector<Block> blocks;
    // All result bitsets borrow this stable arena. Keeping the arena with the
    // immutable analysis result removes one heap allocation per set while
    // preserving RootLiveSet's value-like public behavior.
    std::shared_ptr<std::vector<std::uint64_t>> storage;
    static std::optional<ComponentRootLiveness> build(const CheckedFunctionTables& body,
        std::span<const VjCppScalarCfgCapture> captures,std::string& error){
        const auto values=body.descriptor.value_count,locals=body.descriptor.local_count;
        const std::size_t width=std::size_t(values)+locals,count=body.blocks.size();
        // The current frame protocol uses the complete slot map to clear
        // initialization flags. Keep all slots in the admitted map until that
        // protocol is changed atomically with its collector contract.
        const auto tracked=[&](unsigned slot){
            return slot < width;
        };
        const std::size_t word_width=width / 64 + (width % 64 != 0);
        const std::size_t local_set_count = count * 4 + 4;
        std::vector<std::uint64_t> local_storage(word_width * local_set_count);
        const auto local_slot=[&](std::size_t slot){
            return std::span<std::uint64_t>(local_storage).subspan(slot * word_width, word_width);
        };
        std::vector<std::size_t> indices(count,SIZE_MAX);
        for(std::size_t b=0;b<count;++b)indices[body.blocks[b].id]=b;
        const auto visit_facts=[&](const VjCppScalarCfgInstruction& op,auto&& use,auto&& define){
            const auto value=[&](unsigned id){if(id<values)use(id);};
            const auto local=[&](unsigned id){if(id<locals)use(static_cast<unsigned>(std::size_t(values)+id));};
            switch(op.opcode){
            case VJ_CPP_OPCODE_ADD_INT:case VJ_CPP_OPCODE_SUBTRACT_INT:case VJ_CPP_OPCODE_MULTIPLY_INT:
            case VJ_CPP_OPCODE_LESS_THAN_INT:case VJ_CPP_OPCODE_EQUAL_INT:case VJ_CPP_OPCODE_EQUAL_BOOL:
            case VJ_CPP_OPCODE_ADD_FLOAT:case VJ_CPP_OPCODE_SUBTRACT_FLOAT:case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
            case VJ_CPP_OPCODE_DIVIDE_FLOAT:case VJ_CPP_OPCODE_LESS_THAN_FLOAT:case VJ_CPP_OPCODE_EQUAL_FLOAT:
                value(op.left);value(op.right);break;
            case VJ_CPP_OPCODE_NEGATE_INT:case VJ_CPP_OPCODE_NEGATE_FLOAT:case VJ_CPP_OPCODE_NOT_BOOL:case VJ_CPP_OPCODE_INT_TO_FLOAT:case VJ_CPP_OPCODE_STORE_GLOBAL:value(op.left);break;
            case VJ_CPP_OPCODE_LOAD_LOCAL:local(op.local_slot);break;
            case VJ_CPP_OPCODE_STORE_LOCAL:value(op.left);if(op.local_slot<locals)define(static_cast<unsigned>(std::size_t(values)+op.local_slot));break;
            case VJ_CPP_OPCODE_CALL_DIRECT:case VJ_CPP_OPCODE_CALL_INDIRECT:value(op.left);[[fallthrough]];
            case VJ_CPP_OPCODE_CALL_HOST:case VJ_CPP_OPCODE_RECORD_PRIMITIVE:case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
                for(unsigned a=0;a<op.call_argument_count;++a)value(body.call_arguments[op.first_call_argument+a].value);break;
            case VJ_CPP_OPCODE_MAKE_CLOSURE:
                for(unsigned c=0;c<op.reserved2;++c)local(captures[op.reserved+c].source_local_slot);break;
            case VJ_CPP_OPCODE_BOOL_CONSTANT:case VJ_CPP_OPCODE_INT_CONSTANT:case VJ_CPP_OPCODE_FLOAT_CONSTANT:
            case VJ_CPP_OPCODE_STRING_CONSTANT:
            case VJ_CPP_OPCODE_FUNCTION_ID:case VJ_CPP_OPCODE_HOST_FUNCTION_ID:case VJ_CPP_OPCODE_LOAD_GLOBAL:
            case VJ_CPP_OPCODE_RESUME_VALUE:case VJ_CPP_OPCODE_PHI:break;
            default:error="component root dataflow encountered an unsupported admitted opcode";return false;
            }
            if(op.result!=UINT32_MAX && op.result<values)define(op.result);
            return true;
        };
        const auto terminal=[&](const VjCppScalarCfgTerminator& term,auto&& use){
            if((term.kind==VJ_CPP_TERMINATOR_RETURN || term.kind==VJ_CPP_TERMINATOR_FAILURE || term.kind==VJ_CPP_TERMINATOR_SUSPEND ||
                term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) && term.value<values)use(term.value);
        };
        std::vector<RootLiveSet> uses,defs,in,out;
        uses.reserve(count); defs.reserve(count); in.reserve(count); out.reserve(count);
        for (std::size_t b = 0; b < count; ++b) {
            uses.emplace_back(width, local_slot(b));
            defs.emplace_back(width, local_slot(count + b));
            in.emplace_back(width, local_slot(count * 2 + b));
            out.emplace_back(width, local_slot(count * 3 + b));
        }
        bool precise = false;
        for (const auto& block : body.blocks) {
            if (block.terminator.kind == VJ_CPP_TERMINATOR_SUSPEND) precise = true;
            for (unsigned i = 0; i < block.instruction_count; ++i) {
                switch (body.instructions[block.first_instruction + i].opcode) {
                case VJ_CPP_OPCODE_CALL_DIRECT:
                case VJ_CPP_OPCODE_CALL_INDIRECT:
                case VJ_CPP_OPCODE_CALL_HOST:
                case VJ_CPP_OPCODE_RECORD_PRIMITIVE:
                case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
                case VJ_CPP_OPCODE_MAKE_CLOSURE:
                case VJ_CPP_OPCODE_RESUME_VALUE:
                    precise = true;
                    break;
                default:
                    break;
                }
            }
        }
        if (precise) for(std::size_t b=0;b<count;++b){
            const auto& block=body.blocks[b];
            for(unsigned i=0;i<block.instruction_count;++i){
                const auto record_use=[&](unsigned slot){if(tracked(slot) && !defs[b][slot])uses[b][slot]=true;};
                const auto record_definition=[&](unsigned slot){if(tracked(slot))defs[b][slot]=true;};
                if(!visit_facts(body.instructions[block.first_instruction+i],record_use,record_definition))return {};
            }
            const auto record_terminal_use=[&](unsigned slot){if(tracked(slot) && !defs[b][slot])uses[b][slot]=true;};
            terminal(block.terminator,record_terminal_use);
        }
        const auto edge=[&](std::size_t predecessor,unsigned successor,RootLiveSet& live){
            live.reset();
            live.assign_from(in[indices[successor]]);
            const auto& block=body.blocks[indices[successor]];
            for(unsigned i=0;i<block.instruction_count;++i){
                const auto& phi=body.instructions[block.first_instruction+i];if(phi.opcode!=VJ_CPP_OPCODE_PHI)break;
                live[phi.result]=false;
            }
            // Phi definitions are simultaneous: kill all destinations before
            // adding any predecessor uses, including cyclic swaps.
            for(unsigned i=0;i<block.instruction_count;++i){
                const auto& phi=body.instructions[block.first_instruction+i];if(phi.opcode!=VJ_CPP_OPCODE_PHI)break;
                for(unsigned p=0;p<phi.phi_input_count;++p){const auto input=body.phi_inputs[phi.first_phi_input+p];
                    if(input.predecessor==body.blocks[predecessor].id)live[input.value]=true;}
            }
        };
        const auto successors=[&](std::size_t b,auto&& visit){
            const auto& term=body.blocks[b].terminator;
            if(term.kind==VJ_CPP_TERMINATOR_BRANCH || term.kind==VJ_CPP_TERMINATOR_SUSPEND || term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH)visit(term.first_block);
            if(term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH)visit(term.second_block);
        };
        std::vector<std::vector<std::size_t>> predecessors(count);
        for (std::size_t b = 0; b < count; ++b)
            successors(b, [&](unsigned target) {
                if (target < indices.size() && indices[target] != SIZE_MAX)
                    predecessors[indices[target]].push_back(b);
            });
        std::deque<std::size_t> work;
        std::vector<std::uint8_t> queued(count, 0);
        for (std::size_t b = 0; b < count; ++b) {
            work.push_back(b);
            queued[b] = 1;
        }
        while (precise && !work.empty()) {
            const auto b = work.front();
            work.pop_front();
            queued[b] = 0;
            RootLiveSet next(width,local_slot(count * 4));
            successors(b, [&](unsigned target){
                RootLiveSet edge_live(width,local_slot(count * 4 + 1));
                edge(b,target,edge_live);
                next.merge(edge_live);
            });
            RootLiveSet input(width,local_slot(count * 4 + 2));
            input.transfer(uses[b],next,defs[b]);
            if(input==in[b] && next==out[b]) continue;
            in[b].assign_from(input);
            out[b].assign_from(next);
            for (const auto predecessor : predecessors[b])
                if (!queued[predecessor]) {
                    work.push_back(predecessor);
                    queued[predecessor] = 1;
                }
        }
        ComponentRootLiveness result;
        result.blocks.resize(count);
        std::vector<std::size_t> before_offsets(count), incoming_offsets(count);
        std::size_t result_set_count = 0;
        for (std::size_t b = 0; b < count; ++b) {
            before_offsets[b] = result_set_count;
            result_set_count += static_cast<std::size_t>(body.blocks[b].instruction_count) + 1;
        }
        for (std::size_t b = 0; b < count; ++b) {
            incoming_offsets[b] = result_set_count;
            successors(b, [&](unsigned target){ if (target < indices.size() && indices[target] != SIZE_MAX) ++result_set_count; });
        }
        result.storage = std::make_shared<std::vector<std::uint64_t>>(result_set_count * word_width);
        const auto result_slot=[&](std::size_t index){
            return std::span<std::uint64_t>(*result.storage).subspan(index * word_width, word_width);
        };
        for(std::size_t b=0;b<count;++b){
            const auto& block=body.blocks[b];auto& points=result.blocks[b].before;
            points.reserve(std::size_t(block.instruction_count)+1);
            for (std::size_t point = 0; point <= block.instruction_count; ++point)
                points.emplace_back(width, result_slot(before_offsets[b] + point));
            RootLiveSet live(width,local_slot(count * 4 + 3));
            live.assign_from(out[b]);
            if (!precise) live.set_all();
            terminal(block.terminator,[&](unsigned slot){if(tracked(slot))live[slot]=true;});
            points.back().assign_from(live);
            for(unsigned i=block.instruction_count;i-->0;){
                const auto define=[&](unsigned slot){if(tracked(slot))live[slot]=false;};
                const auto use=[&](unsigned slot){if(tracked(slot))live[slot]=true;};
                if (precise && !visit_facts(body.instructions[block.first_instruction+i],use,define)) return {};
                if (!precise) live.set_all();
                points[i].assign_from(live);
            }
            std::size_t incoming_index = incoming_offsets[b];
            successors(b,[&](unsigned target){
                RootLiveSet edge_live(width,result_slot(incoming_index++));
                edge(b,target,edge_live);
                if (!precise) edge_live.set_all();
                result.blocks[indices[target]].incoming.push_back({block.id,std::move(edge_live)});
            });
        }
        return result;
    }
};
}
