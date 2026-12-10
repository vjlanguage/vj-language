#ifndef VJ_CHECKED_CFG_DOMINANCE_HPP
#define VJ_CHECKED_CFG_DOMINANCE_HPP

#include "vj/checked_cfg_topology.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <memory_resource>

namespace vj::engine::cpp {

// Call after structural admission. Compute reachable dominators with the
// Lengauer-Tarjan algorithm, iterative DFS/path compression, and local IDs.
// Unreachable bodies retain structural checking but cannot affect entry execution.
[[nodiscard]] inline bool validate_cfg_dominance(const Function& function, const CheckedCfgTopology& topology, std::string& error,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    if (!function.body_materialized) return true;
    if (!topology.matches(std::span<const CfgBlock>(function.blocks), function.entry_block)) {
        error = "checked CFG dominance topology differs from its body"; return false;
    }
    constexpr auto absent = std::numeric_limits<std::uint32_t>::max();
    const auto count = function.blocks.size();
    if (count >= absent || function.entry_block >= count) {
        error = "checked CFG dominance requires a bounded entry block"; return false;
    }
    for (const auto& block : function.blocks)
        if (block.id == function.entry_block)
            for (const auto& op : block.instructions)
                if (op.opcode == Opcode::Phi) {
                    error = "checked CFG entry block cannot contain phi instructions";
                    return false;
                }
    std::pmr::vector<std::uint32_t> semi(count, 0, scratch), label(count, 0, scratch),
        parent(count, absent, scratch), ancestor(count, absent, scratch),
        bucket_head(count, absent, scratch), bucket_next(count, absent, scratch),
        idom(count, absent, scratch), vertex{scratch};
    vertex.reserve(count);
    std::pmr::vector<std::pair<std::uint32_t, unsigned>> pending{scratch};
    const auto enter = [&](std::uint32_t block) {
        vertex.push_back(block); semi[block] = static_cast<std::uint32_t>(vertex.size());
        label[block] = block; pending.emplace_back(block, 0);
    };
    enter(function.entry_block);
    while (!pending.empty()) {
        auto& frame = pending.back();
        if (frame.second == topology.successors(frame.first).size()) { pending.pop_back(); continue; }
        const auto next = topology.successors(frame.first)[frame.second++];
        if (next == absent || semi[next]) continue;
        parent[next] = frame.first; enter(next);
    }
    std::pmr::vector<std::uint32_t> path{scratch};
    const auto evaluate = [&](std::uint32_t block) {
        if (ancestor[block] == absent) return label[block];
        path.clear();
        auto cursor = block;
        while (ancestor[cursor] != absent && ancestor[ancestor[cursor]] != absent) {
            path.push_back(cursor); cursor = ancestor[cursor];
        }
        for (auto it = path.rbegin(); it != path.rend(); ++it) {
            const auto node = *it, above = ancestor[node];
            if (semi[label[above]] < semi[label[node]]) label[node] = label[above];
            ancestor[node] = ancestor[above];
        }
        return label[block];
    };
    for (std::size_t offset = vertex.size(); offset > 1; --offset) {
        const auto block = vertex[offset - 1];
        for (const auto predecessor : topology.predecessors(block)) {
            if (!semi[predecessor]) continue;
            semi[block] = std::min(semi[block], semi[evaluate(predecessor)]);
        }
        const auto owner = vertex[semi[block] - 1];
        bucket_next[block] = bucket_head[owner]; bucket_head[owner] = block;
        ancestor[block] = parent[block];
        auto member = bucket_head[parent[block]];
        bucket_head[parent[block]] = absent;
        while (member != absent) {
            const auto evaluated = evaluate(member);
            idom[member] = semi[evaluated] < semi[member] ? evaluated : parent[block];
            member = bucket_next[member];
        }
    }
    for (std::size_t offset = 1; offset < vertex.size(); ++offset) {
        const auto block = vertex[offset];
        if (idom[block] != vertex[semi[block] - 1]) idom[block] = idom[idom[block]];
    }
    // Euler intervals make every later block dominance query constant-time.
    std::pmr::vector<std::uint32_t> first_child(count, absent, scratch),
        next_child(count, absent, scratch), start(count, 0, scratch), end(count, 0, scratch);
    for (std::size_t offset = 1; offset < vertex.size(); ++offset) {
        const auto block = vertex[offset], owner = idom[block];
        next_child[block] = first_child[owner]; first_child[owner] = block;
    }
    std::uint32_t clock = 0;
    std::pmr::vector<std::pair<std::uint32_t, std::uint32_t>> tree{scratch};
    start[function.entry_block] = clock++;
    tree.emplace_back(function.entry_block, first_child[function.entry_block]);
    while (!tree.empty()) {
        auto& frame = tree.back();
        if (frame.second == absent) { end[frame.first] = clock; tree.pop_back(); continue; }
        const auto child = frame.second; frame.second = next_child[child];
        start[child] = clock++; tree.emplace_back(child, first_child[child]);
    }
    struct Definition { std::uint32_t block = absent; std::size_t position = 0; bool parameter = false; };
    std::pmr::vector<Definition> definitions(function.value_count, Definition{}, scratch);
    for (const auto& parameter : function.parameters)
        if (parameter.value != absent) definitions[parameter.value].parameter = true;
    for (const auto& block : function.blocks)
        for (std::size_t position = 0; position < block.instructions.size(); ++position) {
            const auto result = block.instructions[position].result;
            if (result != absent) definitions[result] = {block.id, position, false};
        }
    const auto available = [&](std::uint32_t value, std::uint32_t block, std::size_t position) {
        if (value >= definitions.size()) return false;
        const auto& definition = definitions[value];
        if (definition.parameter) return true;
        if (definition.block == absent || !semi[definition.block]) return false;
        if (definition.block == block) return definition.position < position;
        return start[definition.block] <= start[block] && end[block] <= end[definition.block];
    };
    const auto reject = [&] { error = "checked CFG value definition does not dominate its use"; return false; };
    const auto reject_call_argument = [&](std::size_t index, std::uint32_t value) {
        error = "checked CFG call argument " + std::to_string(index) +
            " value " + std::to_string(value) +
            " does not dominate its use";
        return false;
    };
    for (const auto& block : function.blocks) {
        if (!semi[block.id]) continue;
        for (std::size_t position = 0; position < block.instructions.size(); ++position) {
            const auto& op = block.instructions[position];
            const auto use = [&](std::uint32_t value) { return available(value, block.id, position); };
            switch (op.opcode) {
                case Opcode::Phi:
                    for (const auto& input : op.incoming)
                        if (semi[input.predecessor] &&
                            !available(input.value, input.predecessor, function.blocks[topology.position(input.predecessor)].instructions.size()))
                            return reject();
                    break;
                case Opcode::AddInt: case Opcode::SubtractInt: case Opcode::MultiplyInt:
                case Opcode::LessThanInt: case Opcode::EqualInt: case Opcode::EqualBool:
                case Opcode::AddFloat: case Opcode::SubtractFloat: case Opcode::MultiplyFloat:
                case Opcode::DivideFloat: case Opcode::LessThanFloat: case Opcode::EqualFloat:
                    if (!use(op.left) || !use(op.right)) return reject();
                    break;
                case Opcode::NegateInt: case Opcode::NotBool: case Opcode::TaskClose: case Opcode::TaskIsReady:
                case Opcode::NegateFloat: case Opcode::IntToFloat:
                case Opcode::StoreLocal: case Opcode::StoreGlobal:
                    if (!use(op.left)) return reject();
                    break;
                case Opcode::EventLoopNextTick:
                case Opcode::EventLoopNextTickAwait:
                case Opcode::EventLoopExternalCallback:
                    if (!use(op.left)) return reject();
                    break;
                case Opcode::CallDirect: case Opcode::CallIndirect:
                    if (!use(op.left)) return reject();
                    for (std::size_t index = 0; index < op.call_arguments.size(); ++index)
                        if (!use(op.call_arguments[index])) return reject_call_argument(index, op.call_arguments[index]);
                    break;
                case Opcode::CallHost: case Opcode::RecordPrimitive: case Opcode::ArrayPrimitive:
                    for (std::size_t index = 0; index < op.call_arguments.size(); ++index)
                        if (!use(op.call_arguments[index])) return reject_call_argument(index, op.call_arguments[index]);
                    break;
                case Opcode::BoolConstant: case Opcode::IntConstant: case Opcode::FloatConstant:
                case Opcode::StringConstant:
                case Opcode::FunctionId: case Opcode::HostFunctionId: case Opcode::LoadLocal:
                case Opcode::LoadGlobal: case Opcode::ResumeValue: case Opcode::MakeClosure:
                case Opcode::RegisterCleanup: case Opcode::RegisterScopeCleanup:
                case Opcode::CatchValue: case Opcode::RunCleanup: break;
                default: return reject();
            }
        }
        const auto& term = block.terminator;
        if ((term.kind == TerminatorKind::ConditionalBranch || term.kind == TerminatorKind::Suspend ||
             term.kind == TerminatorKind::Failure || term.kind == TerminatorKind::ReturnFromCleanup ||
             (term.kind == TerminatorKind::Return && function.result_type != ScalarType::Void)) &&
            !available(term.value, block.id, block.instructions.size())) return reject();
    }
    return true;
}
} // namespace vj::engine::cpp
#endif
