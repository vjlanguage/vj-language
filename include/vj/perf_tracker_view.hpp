#pragma once

/** C++20 ownership wrapper for the performance tracker handle. */

#include "vj/perf_tracker.hpp"

#include <type_traits>

namespace vj {

class PerfTrackerGuard final {
   public:
    explicit PerfTrackerGuard(::VjPerfTracker* tracker = nullptr) noexcept : tracker_(tracker) {}
    ~PerfTrackerGuard() noexcept { reset(); }

    PerfTrackerGuard(const PerfTrackerGuard&) = delete;
    PerfTrackerGuard& operator=(const PerfTrackerGuard&) = delete;
    PerfTrackerGuard(PerfTrackerGuard&& other) noexcept : tracker_(other.release()) {}
    PerfTrackerGuard& operator=(PerfTrackerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::VjPerfTracker* raw() const noexcept { return tracker_; }
    [[nodiscard]] ::VjPerfTracker* release() noexcept {
        ::VjPerfTracker* result = tracker_;
        tracker_ = nullptr;
        return result;
    }
    void reset(::VjPerfTracker* tracker = nullptr) noexcept {
        if (tracker_) vj_perf_tracker_destroy(tracker_);
        tracker_ = tracker;
    }

   private:
    ::VjPerfTracker* tracker_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<PerfTrackerGuard>);
static_assert(std::is_move_constructible_v<PerfTrackerGuard>);

}  // namespace vj
