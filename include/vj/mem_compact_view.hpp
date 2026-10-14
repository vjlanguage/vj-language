#pragma once
/**
 * @file mem_compact_view.hpp
 * @brief C++20 views and RAII owners for memory-compaction handles.
 */

#include "vj/mem_compact.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace vj {

enum class CompactMode : int {
    None = static_cast<int>(VjCompactMode::VJ_COMPACT_NONE),
    Incremental = static_cast<int>(VjCompactMode::VJ_COMPACT_INCREMENTAL),
    Full = static_cast<int>(VjCompactMode::VJ_COMPACT_FULL),
    Emergency = static_cast<int>(VjCompactMode::VJ_COMPACT_EMERGENCY),
};

enum class CompactStrategy : int {
    Sliding = static_cast<int>(VjCompactStrategy::VJ_COMPACT_STRATEGY_SLIDING),
    Copying = static_cast<int>(VjCompactStrategy::VJ_COMPACT_STRATEGY_COPYING),
    Lisp2 = static_cast<int>(VjCompactStrategy::VJ_COMPACT_STRATEGY_LISP2),
};

class CompactConfigView {
   public:
    explicit CompactConfigView(VjCompactConfig config) noexcept : config_(config) {}

    [[nodiscard]] static CompactConfigView defaults() noexcept {
        return CompactConfigView(vj_compactor_default_config());
    }
    [[nodiscard]] const VjCompactConfig* raw() const noexcept { return &config_; }
    [[nodiscard]] CompactMode mode() const noexcept {
        return static_cast<CompactMode>(config_.mode);
    }
    [[nodiscard]] CompactStrategy strategy() const noexcept {
        return static_cast<CompactStrategy>(config_.strategy);
    }
    [[nodiscard]] float fragmentation_threshold() const noexcept {
        return config_.fragmentation_threshold;
    }
    [[nodiscard]] std::size_t min_free_space() const noexcept { return config_.min_free_space; }
    [[nodiscard]] std::size_t incremental_batch() const noexcept {
        return config_.incremental_batch;
    }
    [[nodiscard]] bool parallel() const noexcept { return config_.enable_parallel; }
    [[nodiscard]] bool updates_remembered_set() const noexcept {
        return config_.update_remembered_set;
    }

   private:
    VjCompactConfig config_;
};

class CompactStatsView {
   public:
    explicit CompactStatsView(const VjCompactStats* stats) noexcept : stats_(stats) {}

    [[nodiscard]] explicit operator bool() const noexcept { return stats_ != nullptr; }
    [[nodiscard]] const VjCompactStats* raw() const noexcept { return stats_; }
    [[nodiscard]] std::uint64_t total_compactions() const noexcept {
        return stats_ ? stats_->total_compactions : 0;
    }
    [[nodiscard]] std::uint64_t objects_moved() const noexcept {
        return stats_ ? stats_->objects_moved : 0;
    }
    [[nodiscard]] std::uint64_t bytes_moved() const noexcept {
        return stats_ ? stats_->bytes_moved : 0;
    }
    [[nodiscard]] std::uint64_t pointers_updated() const noexcept {
        return stats_ ? stats_->pointers_updated : 0;
    }

   private:
    const VjCompactStats* stats_;
};

class ForwardingTableView {
   public:
    explicit ForwardingTableView(const VjForwardingTable* table) noexcept : table_(table) {}

    [[nodiscard]] explicit operator bool() const noexcept { return table_ != nullptr; }
    [[nodiscard]] const VjForwardingTable* raw() const noexcept { return table_; }
    [[nodiscard]] std::size_t count() const noexcept { return table_ ? table_->count : 0; }
    [[nodiscard]] std::size_t capacity() const noexcept {
        return table_ ? table_->capacity : 0;
    }
    [[nodiscard]] const VjForwardingPtr* entries() const noexcept {
        return table_ ? table_->entries : nullptr;
    }

   private:
    const VjForwardingTable* table_;
};

class CompactorGuard {
   public:
    explicit CompactorGuard(VjCompactor* compactor = nullptr) noexcept : compactor_(compactor) {}
    ~CompactorGuard() noexcept { reset(); }

    CompactorGuard(const CompactorGuard&) = delete;
    CompactorGuard& operator=(const CompactorGuard&) = delete;
    CompactorGuard(CompactorGuard&& other) noexcept : compactor_(other.release()) {}
    CompactorGuard& operator=(CompactorGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] static CompactorGuard create() noexcept {
        return CompactorGuard(vj_compactor_create());
    }
    [[nodiscard]] static CompactorGuard create(CompactConfigView config) noexcept {
        return CompactorGuard(vj_compactor_create_with_config(config.raw()));
    }
    [[nodiscard]] explicit operator bool() const noexcept { return compactor_ != nullptr; }
    [[nodiscard]] VjCompactor* raw() const noexcept { return compactor_; }
    [[nodiscard]] CompactConfigView config() const noexcept {
        return CompactConfigView(compactor_ ? vj_compactor_get_config(compactor_)
                                             : VjCompactConfig{});
    }
    [[nodiscard]] CompactStatsView stats() const noexcept {
        return CompactStatsView(compactor_ ? vj_compactor_get_stats(compactor_) : nullptr);
    }
    [[nodiscard]] VjCompactor* release() noexcept {
        VjCompactor* result = compactor_;
        compactor_ = nullptr;
        return result;
    }
    void reset(VjCompactor* compactor = nullptr) noexcept {
        if (compactor_) vj_compactor_destroy(compactor_);
        compactor_ = compactor;
    }

   private:
    VjCompactor* compactor_;
};

class ForwardingTableGuard {
   public:
    explicit ForwardingTableGuard(VjForwardingTable* table = nullptr) noexcept : table_(table) {}
    ~ForwardingTableGuard() noexcept { reset(); }

    ForwardingTableGuard(const ForwardingTableGuard&) = delete;
    ForwardingTableGuard& operator=(const ForwardingTableGuard&) = delete;
    ForwardingTableGuard(ForwardingTableGuard&& other) noexcept : table_(other.release()) {}
    ForwardingTableGuard& operator=(ForwardingTableGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] static ForwardingTableGuard create(std::size_t capacity) noexcept {
        return ForwardingTableGuard(vj_forwarding_create(capacity));
    }
    [[nodiscard]] explicit operator bool() const noexcept { return table_ != nullptr; }
    [[nodiscard]] VjForwardingTable* raw() const noexcept { return table_; }
    [[nodiscard]] ForwardingTableView view() const noexcept { return ForwardingTableView(table_); }
    [[nodiscard]] VjForwardingTable* release() noexcept {
        VjForwardingTable* result = table_;
        table_ = nullptr;
        return result;
    }
    void reset(VjForwardingTable* table = nullptr) noexcept {
        if (table_) vj_forwarding_destroy(table_);
        table_ = table;
    }

   private:
    VjForwardingTable* table_;
};

static_assert(!std::is_copy_constructible_v<CompactorGuard>);
static_assert(std::is_move_constructible_v<CompactorGuard>);
static_assert(!std::is_copy_constructible_v<ForwardingTableGuard>);
static_assert(std::is_move_constructible_v<ForwardingTableGuard>);

}  // namespace vj
