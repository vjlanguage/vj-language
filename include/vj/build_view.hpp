#pragma once
/**
 * @file build_view.hpp
 * @brief C++20 views and ownership guards for the build-system API.
 */

#include "vj/build.hpp"

#include <cstddef>
#include <string_view>
#include <type_traits>

namespace vj {

class BuildConfigView {
   public:
    explicit BuildConfigView(const VJBuildConfig* config) noexcept : config_(config) {}

    [[nodiscard]] explicit operator bool() const noexcept { return config_ != nullptr; }
    [[nodiscard]] std::string_view project_name() const noexcept {
        return config_ && config_->project_name ? std::string_view(config_->project_name)
                                                : std::string_view{};
    }
    [[nodiscard]] std::string_view main_file() const noexcept {
        return config_ && config_->main_file ? std::string_view(config_->main_file)
                                             : std::string_view{};
    }
    [[nodiscard]] size_t target_count() const noexcept { return config_ ? config_->target_count : 0; }
    [[nodiscard]] int max_parallel_jobs() const noexcept {
        return config_ ? config_->max_parallel_jobs : 0;
    }
    [[nodiscard]] bool incremental() const noexcept { return config_ && config_->incremental; }
    [[nodiscard]] const VJBuildConfig* raw() const noexcept { return config_; }

   private:
    const VJBuildConfig* config_;
};

class BuildResultView {
   public:
    explicit BuildResultView(const VJBuildResult* result) noexcept : result_(result) {}

    [[nodiscard]] explicit operator bool() const noexcept { return result_ != nullptr; }
    [[nodiscard]] bool success() const noexcept { return result_ && result_->success; }
    [[nodiscard]] int files_compiled() const noexcept { return result_ ? result_->files_compiled : 0; }
    [[nodiscard]] int files_failed() const noexcept { return result_ ? result_->files_failed : 0; }
    [[nodiscard]] std::string_view output_path() const noexcept {
        return result_ && result_->output_path ? std::string_view(result_->output_path)
                                               : std::string_view{};
    }
    [[nodiscard]] size_t error_count() const noexcept { return result_ ? result_->error_count : 0; }
    [[nodiscard]] const VJBuildResult* raw() const noexcept { return result_; }

   private:
    const VJBuildResult* result_;
};

class BuildConfigGuard {
   public:
    explicit BuildConfigGuard(VJBuildConfig* config = nullptr) noexcept : config_(config) {}
    ~BuildConfigGuard() noexcept { reset(); }

    BuildConfigGuard(const BuildConfigGuard&) = delete;
    BuildConfigGuard& operator=(const BuildConfigGuard&) = delete;
    BuildConfigGuard(BuildConfigGuard&& other) noexcept : config_(other.release()) {}
    BuildConfigGuard& operator=(BuildConfigGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] VJBuildConfig* raw() const noexcept { return config_; }
    [[nodiscard]] BuildConfigView view() const noexcept { return BuildConfigView(config_); }
    [[nodiscard]] VJBuildConfig* release() noexcept {
        VJBuildConfig* result = config_;
        config_ = nullptr;
        return result;
    }
    void reset(VJBuildConfig* config = nullptr) noexcept {
        if (config_) build_config_free(config_);
        config_ = config;
    }

   private:
    VJBuildConfig* config_;
};

class BuildSystemGuard {
   public:
    explicit BuildSystemGuard(VJBuildSystem* system = nullptr) noexcept : system_(system) {}
    ~BuildSystemGuard() noexcept { reset(); }

    BuildSystemGuard(const BuildSystemGuard&) = delete;
    BuildSystemGuard& operator=(const BuildSystemGuard&) = delete;
    BuildSystemGuard(BuildSystemGuard&& other) noexcept : system_(other.release()) {}
    BuildSystemGuard& operator=(BuildSystemGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] VJBuildSystem* raw() const noexcept { return system_; }
    [[nodiscard]] VJBuildSystem* release() noexcept {
        VJBuildSystem* result = system_;
        system_ = nullptr;
        return result;
    }
    void reset(VJBuildSystem* system = nullptr) noexcept {
        if (system_) build_system_free(system_);
        system_ = system;
    }

   private:
    VJBuildSystem* system_;
};

static_assert(!std::is_copy_constructible_v<BuildConfigGuard>);
static_assert(std::is_move_constructible_v<BuildConfigGuard>);
static_assert(!std::is_copy_constructible_v<BuildSystemGuard>);
static_assert(std::is_move_constructible_v<BuildSystemGuard>);

}  // namespace vj
