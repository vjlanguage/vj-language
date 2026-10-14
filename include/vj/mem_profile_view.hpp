#pragma once
/**
 * @file mem_profile_view.hpp
 * @brief C++20 views and RAII ownership for memory-profiler handles.
 */

#include "vj/mem_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

enum class MemoryEventType : int {
    Allocation = static_cast<int>(VjMemEventType::Alloc),
    Free = static_cast<int>(VjMemEventType::Free),
    Reallocation = static_cast<int>(VjMemEventType::Realloc),
    GcStart = static_cast<int>(VjMemEventType::GcStart),
    GcEnd = static_cast<int>(VjMemEventType::GcEnd),
    Peak = static_cast<int>(VjMemEventType::Peak),
};

class ProfileConfigView {
   public:
    explicit ProfileConfigView(const VjProfileConfig* config) noexcept : config_(config) {}

    [[nodiscard]] explicit operator bool() const noexcept { return config_ != nullptr; }
    [[nodiscard]] const VjProfileConfig* raw() const noexcept { return config_; }
    [[nodiscard]] bool tracks_sites() const noexcept { return config_ && config_->track_sites; }
    [[nodiscard]] bool tracks_timeline() const noexcept {
        return config_ && config_->track_timeline;
    }
    [[nodiscard]] bool tracks_sizes() const noexcept { return config_ && config_->track_sizes; }
    [[nodiscard]] bool tracks_leaks() const noexcept { return config_ && config_->track_leaks; }
    [[nodiscard]] std::size_t timeline_capacity() const noexcept {
        return config_ ? config_->timeline_capacity : 0;
    }
    [[nodiscard]] std::size_t tracker_buckets() const noexcept {
        return config_ ? config_->tracker_buckets : 0;
    }

   private:
    const VjProfileConfig* config_;
};

class ProfileStatsView {
   public:
    explicit ProfileStatsView(const VjProfileStats* stats) noexcept : stats_(stats) {}

    [[nodiscard]] explicit operator bool() const noexcept { return stats_ != nullptr; }
    [[nodiscard]] const VjProfileStats* raw() const noexcept { return stats_; }
    [[nodiscard]] std::size_t total_allocations() const noexcept {
        return stats_ ? stats_->total_allocs : 0;
    }
    [[nodiscard]] std::size_t total_frees() const noexcept { return stats_ ? stats_->total_frees : 0; }
    [[nodiscard]] std::size_t current_bytes() const noexcept {
        return stats_ ? stats_->current_bytes : 0;
    }
    [[nodiscard]] std::size_t peak_bytes() const noexcept {
        return stats_ ? stats_->peak_bytes : 0;
    }
    [[nodiscard]] std::size_t gc_cycles() const noexcept { return stats_ ? stats_->gc_cycles : 0; }
    [[nodiscard]] double fragmentation() const noexcept {
        return stats_ ? stats_->fragmentation : 0.0;
    }

   private:
    const VjProfileStats* stats_;
};

class AllocSiteStatsView {
   public:
    explicit AllocSiteStatsView(const VjAllocSiteStats* stats) noexcept : stats_(stats) {}

    [[nodiscard]] explicit operator bool() const noexcept { return stats_ != nullptr; }
    [[nodiscard]] const VjAllocSiteStats* raw() const noexcept { return stats_; }
    [[nodiscard]] std::string_view file() const noexcept {
        return stats_ && stats_->site.file ? std::string_view(stats_->site.file)
                                           : std::string_view{};
    }
    [[nodiscard]] std::string_view function() const noexcept {
        return stats_ && stats_->site.function ? std::string_view(stats_->site.function)
                                                : std::string_view{};
    }
    [[nodiscard]] int line() const noexcept { return stats_ ? stats_->site.line : 0; }
    [[nodiscard]] std::size_t current_bytes() const noexcept {
        return stats_ ? stats_->current_bytes : 0;
    }
    [[nodiscard]] std::size_t peak_bytes() const noexcept {
        return stats_ ? stats_->peak_bytes : 0;
    }

   private:
    const VjAllocSiteStats* stats_;
};

class MemProfilerView {
   public:
    explicit MemProfilerView(const VjMemProfiler* profiler) noexcept : profiler_(profiler) {}

    [[nodiscard]] explicit operator bool() const noexcept { return profiler_ != nullptr; }
    [[nodiscard]] const VjMemProfiler* raw() const noexcept { return profiler_; }
    [[nodiscard]] ProfileConfigView config() const noexcept {
        return ProfileConfigView(profiler_ ? &profiler_->config : nullptr);
    }
    [[nodiscard]] ProfileStatsView stats() const noexcept {
        return ProfileStatsView(profiler_ ? &profiler_->stats : nullptr);
    }
    [[nodiscard]] bool enabled() const noexcept { return profiler_ && profiler_->enabled; }
    [[nodiscard]] bool paused() const noexcept { return profiler_ && profiler_->paused; }
    [[nodiscard]] std::size_t site_count() const noexcept {
        return profiler_ ? profiler_->site_count : 0;
    }
    [[nodiscard]] AllocSiteStatsView site(std::size_t index) const noexcept {
        return AllocSiteStatsView(profiler_ && index < profiler_->site_count
                                      ? &profiler_->sites[index]
                                      : nullptr);
    }

   private:
    const VjMemProfiler* profiler_;
};

class MemProfilerGuard {
   public:
    explicit MemProfilerGuard(VjMemProfiler* profiler = nullptr) noexcept : profiler_(profiler) {}
    ~MemProfilerGuard() noexcept { reset(); }

    MemProfilerGuard(const MemProfilerGuard&) = delete;
    MemProfilerGuard& operator=(const MemProfilerGuard&) = delete;
    MemProfilerGuard(MemProfilerGuard&& other) noexcept : profiler_(other.release()) {}
    MemProfilerGuard& operator=(MemProfilerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] static MemProfilerGuard create() noexcept {
        return MemProfilerGuard(vj_mem_profiler_create());
    }
    [[nodiscard]] static MemProfilerGuard create(const VjProfileConfig& config) noexcept {
        return MemProfilerGuard(vj_mem_profiler_create_with_config(&config));
    }
    [[nodiscard]] explicit operator bool() const noexcept { return profiler_ != nullptr; }
    [[nodiscard]] VjMemProfiler* raw() const noexcept { return profiler_; }
    [[nodiscard]] MemProfilerView view() const noexcept { return MemProfilerView(profiler_); }
    void enable() noexcept {
        if (profiler_) vj_mem_profiler_enable(profiler_);
    }
    void disable() noexcept {
        if (profiler_) vj_mem_profiler_disable(profiler_);
    }
    void reset_stats() noexcept {
        if (profiler_) vj_mem_profiler_reset(profiler_);
    }
    [[nodiscard]] VjMemProfiler* release() noexcept {
        VjMemProfiler* result = profiler_;
        profiler_ = nullptr;
        return result;
    }
    void reset(VjMemProfiler* profiler = nullptr) noexcept {
        if (profiler_) vj_mem_profiler_destroy(profiler_);
        profiler_ = profiler;
    }

   private:
    VjMemProfiler* profiler_;
};

static_assert(!std::is_copy_constructible_v<MemProfilerGuard>);
static_assert(std::is_move_constructible_v<MemProfilerGuard>);

}  // namespace vj
