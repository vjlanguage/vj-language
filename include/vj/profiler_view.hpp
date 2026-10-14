#pragma once
/**
 * @file profiler_view.hpp
 * @brief C++20 views and RAII ownership for the profiler ABI.
 */

#include "vj/profiler.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

enum class ProfileFormat : int {
    Text = static_cast<int>(VJProfileFormat::VJ_PROFILE_FORMAT_TEXT),
    Csv = static_cast<int>(VJProfileFormat::VJ_PROFILE_FORMAT_CSV),
    Json = static_cast<int>(VJProfileFormat::VJ_PROFILE_FORMAT_JSON),
    Flamegraph = static_cast<int>(VJProfileFormat::VJ_PROFILE_FORMAT_FLAMEGRAPH),
};

enum class ProfileSortOrder : int {
    Name = static_cast<int>(VJProfileSortOrder::VJ_PROFILE_SORT_NAME),
    Calls = static_cast<int>(VJProfileSortOrder::VJ_PROFILE_SORT_CALLS),
    TotalTime = static_cast<int>(VJProfileSortOrder::VJ_PROFILE_SORT_TOTAL_TIME),
    SelfTime = static_cast<int>(VJProfileSortOrder::VJ_PROFILE_SORT_SELF_TIME),
    AverageTime = static_cast<int>(VJProfileSortOrder::VJ_PROFILE_SORT_AVG_TIME),
    MaxTime = static_cast<int>(VJProfileSortOrder::VJ_PROFILE_SORT_MAX_TIME),
};

class ProfileEntryView {
   public:
    explicit ProfileEntryView(const VJProfileEntry* entry) noexcept : entry_(entry) {}

    [[nodiscard]] explicit operator bool() const noexcept { return entry_ != nullptr; }
    [[nodiscard]] const VJProfileEntry* raw() const noexcept { return entry_; }
    [[nodiscard]] std::string_view name() const noexcept {
        return entry_ ? std::string_view(entry_->name) : std::string_view{};
    }
    [[nodiscard]] std::uint64_t call_count() const noexcept { return entry_ ? entry_->call_count : 0; }
    [[nodiscard]] std::uint64_t total_time_ns() const noexcept {
        return entry_ ? entry_->total_time_ns : 0;
    }
    [[nodiscard]] std::uint64_t self_time_ns() const noexcept {
        return entry_ ? entry_->self_time_ns : 0;
    }
    [[nodiscard]] std::size_t memory_allocated() const noexcept {
        return entry_ ? entry_->memory_allocated : 0;
    }
    [[nodiscard]] std::size_t memory_freed() const noexcept {
        return entry_ ? entry_->memory_freed : 0;
    }

   private:
    const VJProfileEntry* entry_;
};

class ProfilerView {
   public:
    explicit ProfilerView(const VJProfiler* profiler) noexcept : profiler_(profiler) {}

    [[nodiscard]] explicit operator bool() const noexcept { return profiler_ != nullptr; }
    [[nodiscard]] const VJProfiler* raw() const noexcept { return profiler_; }
    [[nodiscard]] bool enabled() const noexcept { return profiler_ && profiler_->enabled; }
    [[nodiscard]] bool memory_tracking() const noexcept {
        return profiler_ && profiler_->track_memory;
    }
    [[nodiscard]] std::size_t entry_count() const noexcept {
        return profiler_ ? profiler_->entry_count : 0;
    }
    [[nodiscard]] std::size_t scope_depth() const noexcept {
        return profiler_ ? profiler_->scope_depth : 0;
    }
    [[nodiscard]] ProfileEntryView entry(std::size_t index) const noexcept {
        return ProfileEntryView(profiler_ && index < profiler_->entry_count
                                    ? &profiler_->entries[index]
                                    : nullptr);
    }
    [[nodiscard]] ProfileEntryView find(const char* name) const noexcept {
        return ProfileEntryView(profiler_ ? vj_profiler_get_entry(
                                               const_cast<VJProfiler*>(profiler_), name)
                                           : nullptr);
    }

   private:
    const VJProfiler* profiler_;
};

class ProfilerGuard {
   public:
    explicit ProfilerGuard(VJProfiler* profiler = nullptr) noexcept : profiler_(profiler) {}
    ~ProfilerGuard() noexcept { reset(); }

    ProfilerGuard(const ProfilerGuard&) = delete;
    ProfilerGuard& operator=(const ProfilerGuard&) = delete;
    ProfilerGuard(ProfilerGuard&& other) noexcept : profiler_(other.release()) {}
    ProfilerGuard& operator=(ProfilerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] static ProfilerGuard create() noexcept {
        return ProfilerGuard(vj_profiler_create());
    }
    [[nodiscard]] explicit operator bool() const noexcept { return profiler_ != nullptr; }
    [[nodiscard]] VJProfiler* raw() const noexcept { return profiler_; }
    [[nodiscard]] ProfilerView view() const noexcept { return ProfilerView(profiler_); }
    void start(const char* name) noexcept {
        if (profiler_) vj_profiler_start(profiler_, name);
    }
    void stop(const char* name) noexcept {
        if (profiler_) vj_profiler_stop(profiler_, name);
    }
    void reset_state() noexcept {
        if (profiler_) vj_profiler_reset(profiler_);
    }
    [[nodiscard]] VJProfiler* release() noexcept {
        VJProfiler* result = profiler_;
        profiler_ = nullptr;
        return result;
    }
    void reset(VJProfiler* profiler = nullptr) noexcept {
        if (profiler_) vj_profiler_destroy(profiler_);
        profiler_ = profiler;
    }

   private:
    VJProfiler* profiler_;
};

static_assert(!std::is_copy_constructible_v<ProfilerGuard>);
static_assert(std::is_move_constructible_v<ProfilerGuard>);

}  // namespace vj
