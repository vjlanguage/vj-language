#pragma once
#include "vj/checked_function_tables.hpp"
#include "vj/root_live_set.hpp"
#include "vj/checked_cfg_topology.hpp"
#include <optional>
#include <span>
#include <deque>
#include <memory>

namespace vj::engine::cpp {
// Compiler-owned backward dataflow over admitted SSA values and local slots.
struct ComponentRootLiveness final {
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    template<class T> using CandidateDeque = std::deque<T, ComponentCandidateAllocator<T>>;
    struct Block {
        struct Incoming {
            unsigned predecessor;
            RootLiveSet roots;
        };
        CandidateVector<RootLiveSet> before;
        CandidateVector<Incoming> incoming;
        explicit Block(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : before(ComponentCandidateAllocator<RootLiveSet>{memory}),
              incoming(ComponentCandidateAllocator<Incoming>{std::move(memory)}) {}
    };
    std::shared_ptr<ComponentCandidateMemory> memory_owner;
    CandidateVector<Block> blocks;
    // Conservative-at-entry dependency sets for authenticated cleanup
    // regions.  Each set contains the values and local slots read by the
    // cleanup body reachable from that region's entry block.  Cleanup may
    // suspend and restore its ordinary cursor, so these dependencies remain
    // rooted for the whole joined unwind rather than only at one instruction.
    CandidateVector<RootLiveSet> cleanup_entry;
    // Runtime maps pin the exact complete body used to compute these points.
    std::shared_ptr<const CheckedFunctionTables> body_owner;
    // All result bitsets borrow this stable arena. Keeping the arena with the
    // immutable analysis result removes one heap allocation per set while
    // preserving RootLiveSet's value-like public behavior.
    std::shared_ptr<CandidateVector<std::uint64_t>> storage;
    explicit ComponentRootLiveness(std::shared_ptr<ComponentCandidateMemory> memory = {})
        : memory_owner(memory), blocks(ComponentCandidateAllocator<Block>{memory}),
          cleanup_entry(ComponentCandidateAllocator<RootLiveSet>{std::move(memory)}) {}
    static std::optional<ComponentRootLiveness> build(const CheckedFunctionTables& body,
        std::span<const VjCppScalarCfgCapture> captures,std::string& error,
        std::shared_ptr<ComponentCandidateMemory> memory = {}){
        if(body.descriptor.entry_block==VJ_CPP_LAZY_FUNCTION_ENTRY || body.blocks.empty()){
            error="component root map requires a complete checked body";return {};
        }
        const auto values=body.descriptor.value_count,locals=body.descriptor.local_count;
        const std::size_t width=std::size_t(values)+locals,count=body.blocks.size();
        // Track every SSA/local slot so the collection boundary can clear
        // precisely the initialization flags outside this complete live set.
        const auto tracked=[&](unsigned slot){
            return slot < width;
        };
        const std::size_t word_width=width / 64 + (width % 64 != 0);
        const std::size_t local_set_count = count * 4 + 4;
        CandidateVector<std::uint64_t> local_storage(
            ComponentCandidateAllocator<std::uint64_t>{memory});
        local_storage.resize(word_width * local_set_count);
        const auto local_slot=[&](std::size_t slot){
            return std::span<std::uint64_t>(local_storage).subspan(slot * word_width, word_width);
        };
        auto topology = CheckedCfgTopology::build(
            std::span<const VjCppScalarCfgBlock>(body.blocks), body.descriptor.entry_block, error, memory);
        if (!topology) return {};
        const auto visit_facts=[&](const VjCppScalarCfgInstruction& op,auto&& use,auto&& define){
            const auto value=[&](unsigned id){if(id<values)use(id);};
            const auto local=[&](unsigned id){if(id<locals)use(static_cast<unsigned>(std::size_t(values)+id));};
            switch(op.opcode){
            case VJ_CPP_OPCODE_ADD_INT:case VJ_CPP_OPCODE_SUBTRACT_INT:case VJ_CPP_OPCODE_MULTIPLY_INT:
            case VJ_CPP_OPCODE_LESS_THAN_INT:case VJ_CPP_OPCODE_EQUAL_INT:case VJ_CPP_OPCODE_EQUAL_BOOL:
            case VJ_CPP_OPCODE_ADD_FLOAT:case VJ_CPP_OPCODE_SUBTRACT_FLOAT:case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
            case VJ_CPP_OPCODE_DIVIDE_FLOAT:case VJ_CPP_OPCODE_LESS_THAN_FLOAT:case VJ_CPP_OPCODE_EQUAL_FLOAT:
                value(op.left);value(op.right);break;
            case VJ_CPP_OPCODE_NEGATE_INT:case VJ_CPP_OPCODE_NEGATE_FLOAT:case VJ_CPP_OPCODE_NOT_BOOL:case VJ_CPP_OPCODE_INT_TO_FLOAT:case VJ_CPP_OPCODE_STORE_GLOBAL:case VJ_CPP_OPCODE_TASK_CLOSE:case VJ_CPP_OPCODE_TASK_IS_READY:value(op.left);break;
            case VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK:
            case VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK_AWAIT:
            case VJ_CPP_OPCODE_EVENT_LOOP_EXTERNAL_CALLBACK:value(op.left);break;
            case VJ_CPP_OPCODE_LOAD_LOCAL:local(op.local_slot);break;
            case VJ_CPP_OPCODE_STORE_LOCAL:value(op.left);if(op.local_slot<locals)define(static_cast<unsigned>(std::size_t(values)+op.local_slot));break;
            case VJ_CPP_OPCODE_CALL_DIRECT:value(op.left);[[fallthrough]];
            case VJ_CPP_OPCODE_CALL_INDIRECT:
                value(op.left);
                if (op.immediate > 0) value(op.right);
                [[fallthrough]];
            case VJ_CPP_OPCODE_CALL_HOST:case VJ_CPP_OPCODE_RECORD_PRIMITIVE:case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
                for(unsigned a=0;a<op.call_argument_count;++a)value(body.call_arguments[op.first_call_argument+a].value);break;
            case VJ_CPP_OPCODE_MAKE_CLOSURE:
                for(unsigned c=0;c<op.reserved2;++c)local(captures[op.reserved+c].source_local_slot);break;
            case VJ_CPP_OPCODE_BOOL_CONSTANT:case VJ_CPP_OPCODE_INT_CONSTANT:case VJ_CPP_OPCODE_FLOAT_CONSTANT:
            case VJ_CPP_OPCODE_STRING_CONSTANT:
            case VJ_CPP_OPCODE_FUNCTION_ID:case VJ_CPP_OPCODE_HOST_FUNCTION_ID:case VJ_CPP_OPCODE_LOAD_GLOBAL:
            case VJ_CPP_OPCODE_RESUME_VALUE:case VJ_CPP_OPCODE_PHI:
            case VJ_CPP_OPCODE_REGISTER_CLEANUP:case VJ_CPP_OPCODE_REGISTER_SCOPE_CLEANUP:
            case VJ_CPP_OPCODE_RUN_CLEANUP:
            case VJ_CPP_OPCODE_CATCH_VALUE:
                break;
            default:error="component root dataflow encountered an unsupported admitted opcode";return false;
            }
            if(op.result!=UINT32_MAX && op.result<values)define(op.result);
            return true;
        };
        const auto terminal=[&](const VjCppScalarCfgTerminator& term,auto&& use){
            if((term.kind==VJ_CPP_TERMINATOR_RETURN || term.kind==VJ_CPP_TERMINATOR_RETURN_FROM_CLEANUP ||
                term.kind==VJ_CPP_TERMINATOR_FAILURE || term.kind==VJ_CPP_TERMINATOR_SUSPEND ||
                term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) && term.value<values)use(term.value);
        };
        CandidateVector<RootLiveSet> uses{ComponentCandidateAllocator<RootLiveSet>{memory}},
            defs{ComponentCandidateAllocator<RootLiveSet>{memory}},
            in{ComponentCandidateAllocator<RootLiveSet>{memory}},
            out{ComponentCandidateAllocator<RootLiveSet>{memory}};
        uses.reserve(count); defs.reserve(count); in.reserve(count); out.reserve(count);
        for (std::size_t b = 0; b < count; ++b) {
            uses.emplace_back(width, local_slot(b), memory);
            defs.emplace_back(width, local_slot(count + b), memory);
            in.emplace_back(width, local_slot(count * 2 + b), memory);
            out.emplace_back(width, local_slot(count * 3 + b), memory);
        }
        for(std::size_t b=0;b<count;++b){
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
            live.assign_from(in[topology->position(successor)]);
            const auto& block=body.blocks[topology->position(successor)];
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
            for (const auto target : topology->successors(body.blocks[b].id))
                if (target != CheckedCfgTopology::absent) visit(target);
        };
        const auto exceptional_roots = [&](std::size_t block) -> const RootLiveSet* {
            const auto target = body.blocks[block].exception_handler;
            return target ? &in[topology->position(target - 1)] : nullptr;
        };
        CandidateDeque<std::size_t> work{ComponentCandidateAllocator<std::size_t>{memory}};
        CandidateVector<std::uint8_t> queued(count, 0,
            ComponentCandidateAllocator<std::uint8_t>{memory});
        for (std::size_t b = 0; b < count; ++b) {
            work.push_back(b);
            queued[b] = 1;
        }
        while (!work.empty()) {
            const auto b = work.front();
            work.pop_front();
            queued[b] = 0;
            RootLiveSet next(width,local_slot(count * 4), memory);
            successors(b, [&](unsigned target){
                RootLiveSet edge_live(width,local_slot(count * 4 + 1), memory);
                edge(b,target,edge_live);
                next.merge(edge_live);
            });
            RootLiveSet input(width,local_slot(count * 4 + 2), memory);
            input.transfer(uses[b],next,defs[b]);
            if (const auto* exceptional = exceptional_roots(b)) input.merge(*exceptional);
            if(input==in[b] && next==out[b]) continue;
            in[b].assign_from(input);
            out[b].assign_from(next);
            for (const auto predecessor_id : topology->predecessors(body.blocks[b].id)) {
                const auto predecessor = topology->position(predecessor_id);
                if (!queued[predecessor]) {
                    work.push_back(predecessor);
                    queued[predecessor] = 1;
                }
            }
        }
        ComponentRootLiveness result(memory);
        result.blocks.reserve(count);
        for (std::size_t block = 0; block < count; ++block)
            result.blocks.emplace_back(memory);
        // Packed artifacts intentionally omit redundant cleanup-region rows;
        // reconstruct the same authenticated rows from their checked
        // REGISTER_CLEANUP instructions before deriving root liveness.
        CandidateVector<VjCppScalarCfgCleanupRegion> derived_cleanup_regions{
            ComponentCandidateAllocator<VjCppScalarCfgCleanupRegion>{memory}};
        if (body.cleanup_regions.empty()) {
            std::size_t required = 0;
            for (const auto& block : body.blocks) {
                for (std::uint32_t offset = 0; offset < block.instruction_count; ++offset) {
                    const auto& instruction = body.instructions[block.first_instruction + offset];
                    if (registers_checked_cleanup(instruction.opcode))
                        required = std::max(required, static_cast<std::size_t>(instruction.reserved) + 1);
                }
            }
            derived_cleanup_regions.assign(required,
                VjCppScalarCfgCleanupRegion{UINT32_MAX, UINT32_MAX, UINT32_MAX});
            for (const auto& block : body.blocks) {
                for (std::uint32_t offset = 0; offset < block.instruction_count; ++offset) {
                    const auto& instruction = body.instructions[block.first_instruction + offset];
                    if (!registers_checked_cleanup(instruction.opcode) ||
                        instruction.reserved >= derived_cleanup_regions.size()) continue;
                    derived_cleanup_regions[instruction.reserved] = {
                        instruction.reserved, static_cast<std::uint32_t>(instruction.immediate),
                        instruction.reserved2};
                }
            }
        }
        const std::span<const VjCppScalarCfgCleanupRegion> cleanup_regions = body.cleanup_regions.empty()
            ? std::span<const VjCppScalarCfgCleanupRegion>{derived_cleanup_regions}
            : std::span<const VjCppScalarCfgCleanupRegion>{body.cleanup_regions};
        result.cleanup_entry.reserve(cleanup_regions.size());
        for (std::size_t region_index = 0; region_index < cleanup_regions.size(); ++region_index) {
            const auto& region = cleanup_regions[region_index];
            RootLiveSet cleanup(width, 0, memory);
            if (region.site_identity == UINT32_MAX) {
                result.cleanup_entry.push_back(std::move(cleanup));
                continue;
            }
            if (region.site_identity != region_index) {
                error = "component cleanup root map site identity is not indexed";
                return {};
            }
            if (region.body_block == UINT32_MAX) {
                error = "component cleanup root map has no admitted body block";
                return {};
            }
            const auto entry = topology->position(region.body_block);
            if (entry == CheckedCfgTopology::absent || entry >= count) {
                error = "component cleanup root map body block is outside the admitted CFG";
                return {};
            }
            CandidateDeque<std::size_t> cleanup_work{
                ComponentCandidateAllocator<std::size_t>{memory}};
            cleanup_work.push_back(entry);
            CandidateVector<std::uint8_t> cleanup_seen(count, 0,
                ComponentCandidateAllocator<std::uint8_t>{memory});
            cleanup_seen[entry] = 1;
            while (!cleanup_work.empty()) {
                const auto block_index = cleanup_work.front();
                cleanup_work.pop_front();
                const auto& block = body.blocks[block_index];
                for (unsigned i = 0; i < block.instruction_count; ++i) {
                    const auto& instruction = body.instructions[block.first_instruction + i];
                    if (!visit_facts(instruction,
                        [&](unsigned slot){ if (tracked(slot)) cleanup[slot] = true; },
                        [&](unsigned){})) return {};
                }
                terminal(block.terminator,[&](unsigned slot){if(tracked(slot)) cleanup[slot] = true;});
                for (const auto successor : topology->successors(block.id)) {
                    if (successor == CheckedCfgTopology::absent) continue;
                    const auto successor_index = topology->position(successor);
                    if (!cleanup_seen[successor_index]) {
                        cleanup_seen[successor_index] = 1;
                        cleanup_work.push_back(successor_index);
                    }
                }
            }
            result.cleanup_entry.push_back(std::move(cleanup));
        }
        CandidateVector<std::size_t> before_offsets(count, 0,
            ComponentCandidateAllocator<std::size_t>{memory});
        CandidateVector<std::size_t> incoming_offsets(count, 0,
            ComponentCandidateAllocator<std::size_t>{memory});
        std::size_t result_set_count = 0;
        for (std::size_t b = 0; b < count; ++b) {
            before_offsets[b] = result_set_count;
            result_set_count += static_cast<std::size_t>(body.blocks[b].instruction_count) + 1;
        }
        for (std::size_t b = 0; b < count; ++b) {
            incoming_offsets[b] = result_set_count;
            successors(b, [&](unsigned){ ++result_set_count; });
        }
        result.storage = component_candidate_make_shared<CandidateVector<std::uint64_t>>(
            memory, ComponentCandidateAllocator<std::uint64_t>{memory});
        result.storage->resize(result_set_count * word_width);
        const auto result_slot=[&](std::size_t index){
            return std::span<std::uint64_t>(*result.storage).subspan(index * word_width, word_width);
        };
        for(std::size_t b=0;b<count;++b){
            const auto& block=body.blocks[b];auto& points=result.blocks[b].before;
            points.reserve(std::size_t(block.instruction_count)+1);
            for (std::size_t point = 0; point <= block.instruction_count; ++point)
                points.emplace_back(width, result_slot(before_offsets[b] + point));
            RootLiveSet live(width,local_slot(count * 4 + 3), memory);
            live.assign_from(out[b]);
            terminal(block.terminator,[&](unsigned slot){if(tracked(slot))live[slot]=true;});
            points.back().assign_from(live);
            const auto* exceptional = exceptional_roots(b);
            for(unsigned i=block.instruction_count;i-->0;){
                const auto define=[&](unsigned slot){if(tracked(slot))live[slot]=false;};
                const auto use=[&](unsigned slot){if(tracked(slot))live[slot]=true;};
                if (!visit_facts(body.instructions[block.first_instruction+i],use,define)) return {};
                points[i].assign_from(live);
                if (exceptional) points[i].merge(*exceptional);
            }
            std::size_t incoming_index = incoming_offsets[b];
            successors(b,[&](unsigned target){
                RootLiveSet edge_live(width,result_slot(incoming_index++), memory);
                edge(b,target,edge_live);
                result.blocks[topology->position(target)].incoming.push_back({block.id,std::move(edge_live)});
            });
        }
        return result;
    }
    [[nodiscard]] const RootLiveSet* cleanup_roots(std::uint32_t site_identity) const noexcept {
        return site_identity < cleanup_entry.size() ? &cleanup_entry[site_identity] : nullptr;
    }
};
}
