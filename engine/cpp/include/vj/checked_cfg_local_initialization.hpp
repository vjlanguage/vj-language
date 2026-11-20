#ifndef VJ_CHECKED_CFG_LOCAL_INITIALIZATION_HPP
#define VJ_CHECKED_CFG_LOCAL_INITIALIZATION_HPP

#include "vj/component_execution_types.hpp"
#include <algorithm>
#include <memory_resource>
#include <unordered_set>

namespace vj::engine::cpp {

// Structural CFG admission and capture-layout admission must precede this gate.
// For each read local, search paths carrying its uninitialized state. A store
// kills that state; parameters and admitted captures are initialized on entry.
// No B*L state matrix is allocated. Cost is O(R*(B+I+C)), where R is the number
// of distinct read slots, I instructions and C capture operands; space O(B+L).
// Suspend resumes at its first successor with local initialization preserved.
[[nodiscard]] inline bool validate_cfg_local_initialization(
    const Function& function, std::string& error,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    error.clear();
    if (!function.body_materialized) return true;
    const auto count = function.blocks.size();
    if (function.entry_block >= count) {
        error = "checked local initialization requires a valid entry"; return false;
    }
    std::pmr::vector<const CfgBlock*> blocks(count, nullptr, scratch);
    std::pmr::unordered_set<std::uint32_t> initialized{scratch}, reads{scratch};
    for (const auto& parameter : function.parameters) initialized.insert(parameter.local_slot);
    for (const auto& capture : function.captures) initialized.insert(capture.local_slot);
    for (const auto& block : function.blocks) {
        blocks[block.id] = &block;
        for (const auto& op : block.instructions) {
            if (op.opcode == Opcode::LoadLocal) reads.insert(op.local_slot);
            if (op.opcode == Opcode::MakeClosure)
                for (const auto& capture : op.captures) reads.insert(capture.source_local_slot);
        }
    }
    std::pmr::vector<unsigned char> visited(count, 0, scratch);
    std::pmr::vector<std::uint32_t> pending{scratch};
    for (const auto slot : reads) {
        if (initialized.contains(slot)) continue;
        std::fill(visited.begin(), visited.end(), 0);
        pending.clear(); pending.push_back(function.entry_block);
        while (!pending.empty()) {
            const auto id = pending.back(); pending.pop_back();
            if (visited[id]) continue;
            visited[id] = 1;
            bool stored = false;
            for (const auto& op : blocks[id]->instructions) {
                if (op.opcode == Opcode::StoreLocal && op.local_slot == slot) {
                    stored = true; break;
                }
                bool read = op.opcode == Opcode::LoadLocal && op.local_slot == slot;
                if (op.opcode == Opcode::MakeClosure)
                    for (const auto& capture : op.captures)
                        read = read || capture.source_local_slot == slot;
                if (read) {
                    error = "checked local is read before assignment: slot=" +
                        std::to_string(slot) + " block=" + std::to_string(id);
                    return false;
                }
            }
            if (stored) continue;
            const auto& term = blocks[id]->terminator;
            if (term.kind == TerminatorKind::Branch || term.kind == TerminatorKind::Suspend ||
                term.kind == TerminatorKind::ConditionalBranch) pending.push_back(term.first_block);
            if (term.kind == TerminatorKind::ConditionalBranch) pending.push_back(term.second_block);
        }
    }
    return true;
}

} // namespace vj::engine::cpp
#endif
