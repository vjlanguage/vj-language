#pragma once
/**
 * @file escape_view.hpp
 * @brief C++20 views for the escape-analysis public ABI.
 */

#include "vj/escape.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace vj {

enum class EscapeStateKind : int {
    Unknown = ESCAPE_UNKNOWN,
    No = ESCAPE_NO,
    Argument = ESCAPE_ARG,
    Return = ESCAPE_RETURN,
    Global = ESCAPE_GLOBAL,
    Heap = ESCAPE_HEAP,
    Yes = ESCAPE_YES,
};

class EscapeConfigView {
   public:
    explicit EscapeConfigView(EscapeConfig config) noexcept : config_(config) {}

    [[nodiscard]] static EscapeConfigView defaults() noexcept {
        return EscapeConfigView(escape_default_config());
    }
    [[nodiscard]] static EscapeConfigView aggressive() noexcept {
        return EscapeConfigView(escape_aggressive_config());
    }
    [[nodiscard]] const EscapeConfig* raw() const noexcept { return &config_; }
    [[nodiscard]] bool analyze_arguments() const noexcept { return config_.analyze_arguments; }
    [[nodiscard]] bool interprocedural() const noexcept { return config_.interprocedural; }
    [[nodiscard]] bool stack_allocation() const noexcept { return config_.enable_stack_alloc; }
    [[nodiscard]] bool scalar_replacement() const noexcept { return config_.enable_scalar_repl; }
    [[nodiscard]] std::uint32_t max_allocation_size() const noexcept {
        return config_.max_alloc_size;
    }
    [[nodiscard]] std::uint32_t max_depth() const noexcept { return config_.max_depth; }

   private:
    EscapeConfig config_;
};

class EscapeStatsView {
   public:
    explicit EscapeStatsView(const EscapeStats* stats) noexcept : stats_(stats) {}

    [[nodiscard]] explicit operator bool() const noexcept { return stats_ != nullptr; }
    [[nodiscard]] const EscapeStats* raw() const noexcept { return stats_; }
    [[nodiscard]] std::uint32_t values_analyzed() const noexcept {
        return stats_ ? stats_->values_analyzed : 0;
    }
    [[nodiscard]] std::uint32_t escaping() const noexcept { return stats_ ? stats_->escaping : 0; }
    [[nodiscard]] std::uint32_t non_escaping() const noexcept {
        return stats_ ? stats_->non_escaping : 0;
    }
    [[nodiscard]] std::uint32_t stack_promoted() const noexcept {
        return stats_ ? stats_->stack_promoted : 0;
    }
    [[nodiscard]] std::uint32_t scalars_replaced() const noexcept {
        return stats_ ? stats_->scalars_replaced : 0;
    }
    [[nodiscard]] std::uint32_t bytes_saved() const noexcept {
        return stats_ ? stats_->bytes_saved : 0;
    }

   private:
    const EscapeStats* stats_;
};

class AllocInfoView {
   public:
    explicit AllocInfoView(const AllocInfo* info) noexcept : info_(info) {}

    [[nodiscard]] explicit operator bool() const noexcept { return info_ != nullptr; }
    [[nodiscard]] const AllocInfo* raw() const noexcept { return info_; }
    [[nodiscard]] EscapeStateKind state() const noexcept {
        return info_ ? static_cast<EscapeStateKind>(info_->state) : EscapeStateKind::Unknown;
    }
    [[nodiscard]] std::uint32_t size() const noexcept { return info_ ? info_->size : 0; }
    [[nodiscard]] bool is_array() const noexcept { return info_ && info_->is_array; }
    [[nodiscard]] bool can_stack_allocate() const noexcept {
        return info_ && info_->can_stack_allocate;
    }
    [[nodiscard]] bool can_scalar_replace() const noexcept {
        return info_ && info_->can_scalar_replace;
    }
    [[nodiscard]] std::uint32_t load_count() const noexcept {
        return info_ ? info_->load_count : 0;
    }
    [[nodiscard]] std::uint32_t store_count() const noexcept {
        return info_ ? info_->store_count : 0;
    }
    [[nodiscard]] std::uint32_t escape_points() const noexcept {
        return info_ ? info_->escape_points : 0;
    }
    [[nodiscard]] AllocInfoView next() const noexcept {
        return AllocInfoView(info_ ? info_->next : nullptr);
    }

   private:
    const AllocInfo* info_;
};

class EscapeContextView {
   public:
    explicit EscapeContextView(const EscapeContext* context) noexcept : context_(context) {}

    [[nodiscard]] explicit operator bool() const noexcept { return context_ != nullptr; }
    [[nodiscard]] const EscapeContext* raw() const noexcept { return context_; }
    [[nodiscard]] std::size_t allocation_count() const noexcept {
        return context_ ? context_->alloc_count : 0;
    }
    [[nodiscard]] EscapeConfigView config() const noexcept {
        return EscapeConfigView(context_ ? context_->config : EscapeConfig{});
    }
    [[nodiscard]] AllocInfoView allocations() const noexcept {
        return AllocInfoView(context_ ? context_->allocations : nullptr);
    }

   private:
    const EscapeContext* context_;
};

static_assert(sizeof(EscapeConfigView) == sizeof(EscapeConfig));
static_assert(std::is_trivially_copyable_v<EscapeConfigView>);

}  // namespace vj
