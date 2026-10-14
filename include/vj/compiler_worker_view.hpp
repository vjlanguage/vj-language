#pragma once
/**
 * @file compiler_worker_view.hpp
 * @brief C++20 ownership and inspection views for compiler-worker artifacts.
 *
 * The public C declarations in `compiler_worker.hpp` remain ABI-compatible.
 * These wrappers make the ownership transfer explicit for C++ callers:
 * pools and artifacts are move-only, and an artifact is destroyed exactly
 * once unless ownership is explicitly released.
 */

#include "vj/compiler_worker.hpp"
#include "vj/runtime/ownership.hpp"

#include <cstdint>
#include <string_view>
#include <type_traits>

namespace vj {

enum class CompilerWorkerState : int {
    Idle = static_cast<int>(VjCompilerWorkerState::VJ_COMPILER_WORKER_IDLE),
    Running = static_cast<int>(VjCompilerWorkerState::VJ_COMPILER_WORKER_RUNNING),
    Invalid = static_cast<int>(VjCompilerWorkerState::VJ_COMPILER_WORKER_INVALID),
};

[[nodiscard]] inline CompilerWorkerState compiler_worker_state(
    const VjCompilerWorkerPool* pool) noexcept {
    return static_cast<CompilerWorkerState>(vj_compiler_worker_state(pool));
}

enum class CompilerArtifactStatus : int {
    Success = static_cast<int>(VjCompiledModuleStatus::VJ_COMPILED_MODULE_SUCCESS),
    Failed = static_cast<int>(VjCompiledModuleStatus::VJ_COMPILED_MODULE_FAILED),
    Cancelled = static_cast<int>(VjCompiledModuleStatus::VJ_COMPILED_MODULE_CANCELLED),
};

class CompilerArtifactView {
   public:
    explicit CompilerArtifactView(const VjCompiledModuleArtifact* artifact) noexcept
        : artifact_(artifact) {}

    [[nodiscard]] explicit operator bool() const noexcept {
        return artifact_ != nullptr;
    }

    [[nodiscard]] uint64_t generation() const noexcept {
        return artifact_ ? vj_compiled_module_artifact_generation(artifact_) : 0;
    }

    [[nodiscard]] CompilerArtifactStatus status() const noexcept {
        return artifact_ ? static_cast<CompilerArtifactStatus>(
                               vj_compiled_module_artifact_status(artifact_))
                         : CompilerArtifactStatus::Cancelled;
    }

    [[nodiscard]] std::string_view path() const noexcept {
        const char* value = artifact_ ? vj_compiled_module_artifact_path(artifact_) : nullptr;
        return value ? std::string_view(value) : std::string_view{};
    }

    [[nodiscard]] std::string_view error() const noexcept {
        const char* value = artifact_ ? vj_compiled_module_artifact_error(artifact_) : nullptr;
        return value ? std::string_view(value) : std::string_view{};
    }

    [[nodiscard]] const VjCompiledModuleArtifact* raw() const noexcept {
        return artifact_;
    }

   private:
    const VjCompiledModuleArtifact* artifact_;
};

class CompilerArtifactGuard {
   public:
    explicit CompilerArtifactGuard(VjCompiledModuleArtifact* artifact = nullptr) noexcept
        : artifact_(artifact) {}

    ~CompilerArtifactGuard() noexcept {
        reset();
    }

    CompilerArtifactGuard(const CompilerArtifactGuard&) = delete;
    CompilerArtifactGuard& operator=(const CompilerArtifactGuard&) = delete;

    CompilerArtifactGuard(CompilerArtifactGuard&& other) noexcept : artifact_(other.release()) {}

    CompilerArtifactGuard& operator=(CompilerArtifactGuard&& other) noexcept {
        if (this != &other) {
            reset(other.release());
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return artifact_ != nullptr;
    }

    [[nodiscard]] CompilerArtifactView view() const noexcept {
        return CompilerArtifactView(artifact_);
    }

    [[nodiscard]] VjCompiledModuleArtifact* raw() const noexcept {
        return artifact_;
    }

    [[nodiscard]] VjCompiledModuleArtifact* release() noexcept {
        VjCompiledModuleArtifact* result = artifact_;
        artifact_ = nullptr;
        return result;
    }

    void reset(VjCompiledModuleArtifact* artifact = nullptr) noexcept {
        if (artifact_) {
            vj_compiled_module_artifact_destroy(artifact_);
        }
        artifact_ = artifact;
    }

   private:
    VjCompiledModuleArtifact* artifact_;
};

static_assert(runtime::ownership::CompilerWorkerOwnership::submitted_input ==
              runtime::ownership::HandleTransfer::MoveOnly);
static_assert(runtime::ownership::CompilerWorkerOwnership::polled_artifact ==
              runtime::ownership::HandleTransfer::MoveOnly);
static_assert(runtime::ownership::CompilerWorkerOwnership::payload_take_transfers_to_caller);

class CompilerWorkerPoolGuard {
   public:
    explicit CompilerWorkerPoolGuard(VjCompilerWorkerPool* pool = nullptr) noexcept
        : pool_(pool) {}

    ~CompilerWorkerPoolGuard() noexcept {
        reset();
    }

    CompilerWorkerPoolGuard(const CompilerWorkerPoolGuard&) = delete;
    CompilerWorkerPoolGuard& operator=(const CompilerWorkerPoolGuard&) = delete;

    CompilerWorkerPoolGuard(CompilerWorkerPoolGuard&& other) noexcept : pool_(other.release()) {}

    CompilerWorkerPoolGuard& operator=(CompilerWorkerPoolGuard&& other) noexcept {
        if (this != &other) {
            reset(other.release());
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return pool_ != nullptr;
    }

    [[nodiscard]] VjCompilerWorkerPool* raw() const noexcept {
        return pool_;
    }

    [[nodiscard]] VjCompilerWorkerPool* release() noexcept {
        VjCompilerWorkerPool* result = pool_;
        pool_ = nullptr;
        return result;
    }

    void reset(VjCompilerWorkerPool* pool = nullptr) noexcept {
        if (pool_) {
            vj_compiler_worker_pool_destroy(pool_);
        }
        pool_ = pool;
    }

   private:
    VjCompilerWorkerPool* pool_;
};

static_assert(!std::is_copy_constructible_v<CompilerArtifactGuard>);
static_assert(std::is_move_constructible_v<CompilerArtifactGuard>);
static_assert(!std::is_copy_constructible_v<CompilerWorkerPoolGuard>);
static_assert(std::is_move_constructible_v<CompilerWorkerPoolGuard>);

}  // namespace vj
