#pragma once

/**
 * @file leak_detect_view.hpp
 * @brief C++20 borrowing view and ownership guard for leak detectors.
 */

#include "vj/leak_detect.hpp"

#include <type_traits>
#include <utility>

namespace vj {

class LeakDetectorView {
   public:
    explicit LeakDetectorView(const VjLeakDetector* detector) noexcept
        : detector_(detector) {}

    [[nodiscard]] explicit operator bool() const noexcept {
        return detector_ != nullptr;
    }
    [[nodiscard]] const VjLeakDetector* raw() const noexcept { return detector_; }

   private:
    const VjLeakDetector* detector_;
};

class LeakDetectorGuard {
   public:
    explicit LeakDetectorGuard(VjLeakDetector* detector = nullptr) noexcept
        : detector_(detector) {}
    ~LeakDetectorGuard() noexcept { reset(); }

    LeakDetectorGuard(const LeakDetectorGuard&) = delete;
    LeakDetectorGuard& operator=(const LeakDetectorGuard&) = delete;

    LeakDetectorGuard(LeakDetectorGuard&& other) noexcept
        : detector_(other.release()) {}

    LeakDetectorGuard& operator=(LeakDetectorGuard&& other) noexcept {
        if (this != &other) {
            reset();
            detector_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return detector_ != nullptr;
    }
    [[nodiscard]] VjLeakDetector* get() const noexcept { return detector_; }
    [[nodiscard]] LeakDetectorView view() const noexcept {
        return LeakDetectorView(detector_);
    }
    [[nodiscard]] VjLeakDetector* release() noexcept {
        return std::exchange(detector_, nullptr);
    }

    void reset(VjLeakDetector* detector = nullptr) noexcept {
        if (detector_ != nullptr) {
            vj_leak_destroy(detector_);
        }
        detector_ = detector;
    }

   private:
    VjLeakDetector* detector_;
};

static_assert(!std::is_copy_constructible_v<LeakDetectorGuard>);
static_assert(std::is_move_constructible_v<LeakDetectorGuard>);
static_assert(std::is_trivially_copyable_v<LeakDetectorView>);

}  // namespace vj
