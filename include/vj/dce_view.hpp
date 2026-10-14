#pragma once
/**
 * @file dce_view.hpp
 * @brief C++20 views and ownership contracts for DCE/liveness analysis.
 */

#include "vj/dce.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace vj {

class DceConfigView {
   public:
    explicit DceConfigView(DCEConfig config) noexcept : config_(config) {}

    [[nodiscard]] static DceConfigView defaults() noexcept {
        return DceConfigView(dce_default_config());
    }
    [[nodiscard]] static DceConfigView aggressive() noexcept {
        return DceConfigView(dce_aggressive_config());
    }
    [[nodiscard]] const DCEConfig* raw() const noexcept { return &config_; }
    [[nodiscard]] bool remove_unreachable_blocks() const noexcept {
        return config_.remove_unreachable_blocks;
    }
    [[nodiscard]] bool remove_dead_stores() const noexcept { return config_.remove_dead_stores; }
    [[nodiscard]] bool remove_dead_branches() const noexcept {
        return config_.remove_dead_branches;
    }
    [[nodiscard]] bool preserve_side_effects() const noexcept {
        return config_.preserve_side_effects;
    }
    [[nodiscard]] bool aggressive_mode() const noexcept { return config_.aggressive_mode; }

   private:
    DCEConfig config_;
};

class DceStatsView {
   public:
    explicit DceStatsView(const DCEStats* stats) noexcept : stats_(stats) {}

    [[nodiscard]] explicit operator bool() const noexcept { return stats_ != nullptr; }
    [[nodiscard]] const DCEStats* raw() const noexcept { return stats_; }
    [[nodiscard]] std::size_t instructions_removed() const noexcept {
        return stats_ ? stats_->instructions_removed : 0;
    }
    [[nodiscard]] std::size_t blocks_removed() const noexcept {
        return stats_ ? stats_->blocks_removed : 0;
    }
    [[nodiscard]] std::size_t branches_simplified() const noexcept {
        return stats_ ? stats_->branches_simplified : 0;
    }
    [[nodiscard]] std::size_t phi_operands_removed() const noexcept {
        return stats_ ? stats_->phi_operands_removed : 0;
    }

   private:
    const DCEStats* stats_;
};

class LivenessInfoView {
   public:
    explicit LivenessInfoView(const LivenessInfo* info) noexcept : info_(info) {}

    [[nodiscard]] explicit operator bool() const noexcept { return info_ != nullptr; }
    [[nodiscard]] const LivenessInfo* raw() const noexcept { return info_; }
    [[nodiscard]] std::size_t live_count() const noexcept { return info_ ? info_->live_count : 0; }
    [[nodiscard]] std::size_t capacity() const noexcept { return info_ ? info_->capacity : 0; }
    [[nodiscard]] std::size_t block_count() const noexcept {
        return info_ ? info_->block_count : 0;
    }
    [[nodiscard]] IRValue* const* live_values() const noexcept {
        return info_ ? info_->live_values : nullptr;
    }
    [[nodiscard]] const bool* block_reachable() const noexcept {
        return info_ ? info_->block_reachable : nullptr;
    }
    [[nodiscard]] bool is_live(IRValue* value) const noexcept {
        return info_ && liveness_is_live(const_cast<LivenessInfo*>(info_), value);
    }
    [[nodiscard]] bool is_reachable(IRBasicBlock* block) const noexcept {
        return info_ && liveness_is_reachable(const_cast<LivenessInfo*>(info_), block);
    }

   private:
    const LivenessInfo* info_;
};

class LivenessInfoGuard {
   public:
    explicit LivenessInfoGuard(LivenessInfo* info = nullptr) noexcept : info_(info) {}
    ~LivenessInfoGuard() noexcept { reset(); }

    LivenessInfoGuard(const LivenessInfoGuard&) = delete;
    LivenessInfoGuard& operator=(const LivenessInfoGuard&) = delete;
    LivenessInfoGuard(LivenessInfoGuard&& other) noexcept : info_(other.release()) {}
    LivenessInfoGuard& operator=(LivenessInfoGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] LivenessInfo* raw() const noexcept { return info_; }
    [[nodiscard]] LivenessInfoView view() const noexcept { return LivenessInfoView(info_); }
    [[nodiscard]] LivenessInfo* release() noexcept {
        LivenessInfo* result = info_;
        info_ = nullptr;
        return result;
    }
    void reset(LivenessInfo* info = nullptr) noexcept {
        if (info_) liveness_destroy(info_);
        info_ = info;
    }

   private:
    LivenessInfo* info_;
};

static_assert(!std::is_copy_constructible_v<LivenessInfoGuard>);
static_assert(std::is_move_constructible_v<LivenessInfoGuard>);

}  // namespace vj
