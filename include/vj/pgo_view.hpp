#pragma once
/** @file pgo_view.hpp @brief C++20 ownership wrapper for PGO managers. */

#include <type_traits>
#include <utility>

struct VjProfileManager;

#ifdef __cplusplus
extern "C" {
#endif
void vj_profile_manager_destroy(VjProfileManager* manager);
#ifdef __cplusplus
}
#endif

namespace vj {

/** Move-only owner for a VjProfileManager created by vj_profile_manager_create(). */
class ProfileManagerGuard final {
   public:
    explicit ProfileManagerGuard(VjProfileManager* manager = nullptr) noexcept
        : manager_(manager) {}
    ~ProfileManagerGuard() noexcept { reset(); }

    ProfileManagerGuard(const ProfileManagerGuard&) = delete;
    ProfileManagerGuard& operator=(const ProfileManagerGuard&) = delete;
    ProfileManagerGuard(ProfileManagerGuard&& other) noexcept : manager_(other.release()) {}
    ProfileManagerGuard& operator=(ProfileManagerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return manager_ != nullptr; }
    [[nodiscard]] VjProfileManager* raw() const noexcept { return manager_; }
    [[nodiscard]] VjProfileManager* release() noexcept { return std::exchange(manager_, nullptr); }

    void reset(VjProfileManager* manager = nullptr) noexcept {
        if (manager_) vj_profile_manager_destroy(manager_);
        manager_ = manager;
    }

   private:
    VjProfileManager* manager_;
};

static_assert(!std::is_copy_constructible_v<ProfileManagerGuard>);
static_assert(std::is_move_constructible_v<ProfileManagerGuard>);

}  // namespace vj
