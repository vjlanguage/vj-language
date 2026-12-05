#pragma once
#include "vj/component_execution_types.hpp"
#include "vj/component_candidate_allocator.hpp"
#include <array>
#include <limits>

namespace vj::engine::cpp {
// Immutable structural snapshot. It owns indices, not body pointers, and is
// shared by analyses only within the lifetime of their complete body input.
class CheckedCfgTopology final {
public:
    static constexpr auto absent = std::numeric_limits<std::uint32_t>::max();
private:
    struct Node {
        std::uint32_t position = absent, kind = 0;
        std::array<std::uint32_t, 3> successors{absent, absent, absent};
    };
    std::uint32_t entry_ = 0;
    std::vector<Node, ComponentCandidateAllocator<Node>> nodes_;
    std::vector<std::uint32_t, ComponentCandidateAllocator<std::uint32_t>> offsets_, predecessors_;
    explicit CheckedCfgTopology(std::shared_ptr<ComponentCandidateMemory> memory = {})
        : nodes_(ComponentCandidateAllocator<Node>{memory}),
          offsets_(ComponentCandidateAllocator<std::uint32_t>{memory}),
          predecessors_(ComponentCandidateAllocator<std::uint32_t>{std::move(memory)}) {}
    template<class Block>
    static std::array<std::uint32_t, 3> targets(const Block& block) noexcept {
        const auto kind = static_cast<std::uint32_t>(block.terminator.kind);
        std::array<std::uint32_t, 3> result{absent, absent, absent};
        if (first_target(kind))
            result[0] = block.terminator.first_block;
        if (second_target(kind) &&
            block.terminator.second_block != result[0]) result[1] = block.terminator.second_block;
        if (block.exception_handler && block.exception_handler - 1 != result[0] &&
            block.exception_handler - 1 != result[1]) result[2] = block.exception_handler - 1;
        return result;
    }
    static bool second_target(std::uint32_t kind) noexcept {
        return kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH || kind == VJ_CPP_TERMINATOR_TRY ||
            kind == VJ_CPP_TERMINATOR_CATCH_MATCH;
    }
    static bool first_target(std::uint32_t kind) noexcept {
        return second_target(kind) || kind == VJ_CPP_TERMINATOR_BRANCH || kind == VJ_CPP_TERMINATOR_SUSPEND;
    }
public:
    CheckedCfgTopology(CheckedCfgTopology&&) noexcept = default;
    CheckedCfgTopology& operator=(CheckedCfgTopology&&) noexcept = default;
    CheckedCfgTopology(const CheckedCfgTopology&) = delete;
    CheckedCfgTopology& operator=(const CheckedCfgTopology&) = delete;
    template<class Block>
    [[nodiscard]] static std::optional<CheckedCfgTopology> build(
        std::span<const Block> blocks, std::uint32_t entry, std::string& error,
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        error.clear();
        const auto count = blocks.size();
        if (!count || count >= absent || entry >= count) {
            error = "checked CFG topology requires a bounded entry block"; return {};
        }
        CheckedCfgTopology result(std::move(memory));
        result.entry_ = entry;
        result.nodes_.resize(count);
        result.offsets_.resize(count + 1, 0);
        for (std::size_t position = 0; position < count; ++position) {
            const auto& block = blocks[position];
            if (block.id >= count || result.nodes_[block.id].position != absent) {
                error = "checked CFG block identity is invalid or duplicated"; return {};
            }
            const auto kind = static_cast<std::uint32_t>(block.terminator.kind);
            if (kind > VJ_CPP_TERMINATOR_RETURN_FROM_CLEANUP) {
                error = "checked CFG terminator is unsupported"; return {};
            }
            const auto next = targets(block);
            // Check declared targets before collapsing an absent-sentinel or
            // duplicate edge; UINT32_MAX must never masquerade as no edge.
            if (first_target(kind) && block.terminator.first_block >= count) {
                error = "checked CFG branch target is missing"; return {};
            }
            if ((second_target(kind) && block.terminator.second_block >= count) ||
                block.exception_handler > count) {
                error = "checked CFG conditional branch target is missing"; return {};
            }
            result.nodes_[block.id] = {static_cast<std::uint32_t>(position), kind, next};
            for (const auto target : next)
                if (target != absent) ++result.offsets_[target + 1];
        }
        std::uint64_t total = 0;
        for (std::size_t index = 1; index <= count; ++index) {
            total += result.offsets_[index];
            if (total >= absent) {
                error = "checked CFG predecessor catalogue exceeds local indices"; return {};
            }
            result.offsets_[index] = static_cast<std::uint32_t>(total);
        }
        result.predecessors_.resize(static_cast<std::size_t>(total));
        auto cursors = result.offsets_;
        // Dense source-ID order gives each reverse row sorted unique IDs.
        for (std::uint32_t source = 0; source < count; ++source)
            for (const auto target : result.nodes_[source].successors)
                if (target != absent) result.predecessors_[cursors[target]++] = source;
        return result;
    }
    [[nodiscard]] std::size_t size() const noexcept { return nodes_.size(); }
    [[nodiscard]] std::uint32_t entry() const noexcept { return entry_; }
    [[nodiscard]] std::uint32_t position(std::uint32_t id) const noexcept {
        return id < nodes_.size() ? nodes_[id].position : absent;
    }
    [[nodiscard]] const std::array<std::uint32_t, 3>& successors(std::uint32_t id) const noexcept {
        static constexpr std::array<std::uint32_t, 3> empty{absent, absent, absent};
        return id < nodes_.size() ? nodes_[id].successors : empty;
    }
    [[nodiscard]] std::span<const std::uint32_t> predecessors(std::uint32_t id) const noexcept {
        if (id >= nodes_.size()) return {};
        return std::span<const std::uint32_t>(predecessors_).subspan(
            offsets_[id], offsets_[id + 1] - offsets_[id]);
    }
    template<class Block>
    [[nodiscard]] bool matches(std::span<const Block> blocks, std::uint32_t entry) const noexcept {
        if (entry != entry_ || blocks.size() != nodes_.size()) return false;
        for (std::size_t index = 0; index < blocks.size(); ++index) {
            const auto& block = blocks[index];
            if (block.id >= nodes_.size()) return false;
            const auto kind = static_cast<std::uint32_t>(block.terminator.kind);
            if (first_target(kind) && block.terminator.first_block >= nodes_.size()) return false;
            if ((second_target(kind) && block.terminator.second_block >= nodes_.size()) ||
                block.exception_handler > nodes_.size()) return false;
            const auto& node = nodes_[block.id];
            if (node.position != index || node.kind != static_cast<std::uint32_t>(block.terminator.kind) ||
                node.successors != targets(block)) return false;
        }
        return true;
    }
};
} // namespace vj::engine::cpp
