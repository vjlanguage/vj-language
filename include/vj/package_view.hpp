#pragma once

/**
 * @file package_view.hpp
 * @brief C++20 borrowing views and ownership guards for package APIs.
 */

#include "vj/package.hpp"

#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

class PackageView {
   public:
    explicit PackageView(const VJPackage* package) noexcept : package_(package) {}

    [[nodiscard]] explicit operator bool() const noexcept { return package_ != nullptr; }
    [[nodiscard]] const VJPackage* raw() const noexcept { return package_; }

    [[nodiscard]] std::string_view name() const noexcept {
        return package_ ? std::string_view(package_->name ? package_->name : "",
                                           package_->name ? package_->name_length : 0)
                        : std::string_view{};
    }

    [[nodiscard]] VJVersion version() const noexcept {
        return package_ ? package_->version : VJVersion{};
    }

    [[nodiscard]] bool is_local() const noexcept {
        return package_ != nullptr && package_->is_local;
    }

   private:
    const VJPackage* package_;
};

class PackageGuard {
   public:
    explicit PackageGuard(VJPackage* package = nullptr) noexcept : package_(package) {}
    ~PackageGuard() noexcept { reset(); }

    PackageGuard(const PackageGuard&) = delete;
    PackageGuard& operator=(const PackageGuard&) = delete;

    PackageGuard(PackageGuard&& other) noexcept : package_(other.release()) {}

    PackageGuard& operator=(PackageGuard&& other) noexcept {
        if (this != &other) {
            reset();
            package_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return package_ != nullptr; }
    [[nodiscard]] VJPackage* get() const noexcept { return package_; }
    [[nodiscard]] PackageView view() const noexcept { return PackageView(package_); }
    [[nodiscard]] VJPackage* release() noexcept { return std::exchange(package_, nullptr); }

    void reset(VJPackage* package = nullptr) noexcept {
        if (package_ != nullptr) {
            package_free(package_);
        }
        package_ = package;
    }

   private:
    VJPackage* package_;
};

class PackageManagerView {
   public:
    explicit PackageManagerView(const VJPackageManager* manager) noexcept : manager_(manager) {}

    [[nodiscard]] explicit operator bool() const noexcept { return manager_ != nullptr; }
    [[nodiscard]] const VJPackageManager* raw() const noexcept { return manager_; }

    [[nodiscard]] std::string_view last_error() const noexcept {
        if (!manager_ || !manager_->last_error) {
            return {};
        }
        return manager_->last_error;
    }

    [[nodiscard]] size_t registry_count() const noexcept {
        return manager_ ? manager_->registry_count : 0;
    }

   private:
    const VJPackageManager* manager_;
};

class PackageManagerGuard {
   public:
    explicit PackageManagerGuard(VJPackageManager* manager = nullptr) noexcept : manager_(manager) {}
    ~PackageManagerGuard() noexcept { reset(); }

    PackageManagerGuard(const PackageManagerGuard&) = delete;
    PackageManagerGuard& operator=(const PackageManagerGuard&) = delete;

    PackageManagerGuard(PackageManagerGuard&& other) noexcept : manager_(other.release()) {}

    PackageManagerGuard& operator=(PackageManagerGuard&& other) noexcept {
        if (this != &other) {
            reset();
            manager_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return manager_ != nullptr; }
    [[nodiscard]] VJPackageManager* get() const noexcept { return manager_; }
    [[nodiscard]] PackageManagerView view() const noexcept {
        return PackageManagerView(manager_);
    }
    [[nodiscard]] VJPackageManager* release() noexcept {
        return std::exchange(manager_, nullptr);
    }

    void reset(VJPackageManager* manager = nullptr) noexcept {
        if (manager_ != nullptr) {
            pm_free(manager_);
        }
        manager_ = manager;
    }

   private:
    VJPackageManager* manager_;
};

static_assert(!std::is_copy_constructible_v<PackageGuard>);
static_assert(std::is_move_constructible_v<PackageGuard>);
static_assert(!std::is_copy_constructible_v<PackageManagerGuard>);
static_assert(std::is_move_constructible_v<PackageManagerGuard>);
static_assert(std::is_trivially_copyable_v<PackageView>);
static_assert(std::is_trivially_copyable_v<PackageManagerView>);

}  // namespace vj
