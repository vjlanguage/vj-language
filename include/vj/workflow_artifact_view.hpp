#pragma once
/**
 * @file workflow_artifact_view.hpp
 * @brief C++20 views and RAII ownership for compiled workflow artifacts.
 */

#include "vj/workflow_artifact.hpp"

#include <cstddef>
#include <span>
#include <string_view>
#include <type_traits>

namespace vj {

class WorkflowArtifactIdentityView final {
   public:
    explicit WorkflowArtifactIdentityView(const VjWorkflowArtifactIdentity* identity) noexcept
        : identity_(identity) {}
    [[nodiscard]] explicit operator bool() const noexcept { return identity_ != nullptr; }
    [[nodiscard]] uint32_t artifact_abi_version() const noexcept {
        return identity_ ? identity_->artifact_abi_version : 0;
    }
    [[nodiscard]] uint32_t workflow_ir_abi_version() const noexcept {
        return identity_ ? identity_->workflow_ir_abi_version : 0;
    }
    [[nodiscard]] std::span<const uint8_t> source_hash() const noexcept {
        return identity_ ? std::span<const uint8_t>{identity_->source_hash,
                                                    VJ_WORKFLOW_ARTIFACT_SOURCE_HASH_SIZE}
                         : std::span<const uint8_t>{};
    }
    [[nodiscard]] std::span<const uint8_t> ir_hash() const noexcept {
        return identity_ ? std::span<const uint8_t>{identity_->ir_hash,
                                                    VJ_WORKFLOW_ARTIFACT_IR_HASH_SIZE}
                         : std::span<const uint8_t>{};
    }
    [[nodiscard]] const VjWorkflowArtifactIdentity* raw() const noexcept { return identity_; }

   private:
    const VjWorkflowArtifactIdentity* identity_;
};

class WorkflowArtifactView final {
   public:
    explicit WorkflowArtifactView(const VjWorkflowArtifact* artifact) noexcept
        : artifact_(artifact) {}
    [[nodiscard]] explicit operator bool() const noexcept { return artifact_ != nullptr; }
    [[nodiscard]] WorkflowArtifactIdentityView identity() const noexcept {
        return WorkflowArtifactIdentityView(
            artifact_ ? vj_workflow_artifact_identity(artifact_) : nullptr);
    }
    [[nodiscard]] const VjWorkflowIr* ir() const noexcept {
        return artifact_ ? vj_workflow_artifact_ir(artifact_) : nullptr;
    }
    [[nodiscard]] std::string_view source() const noexcept {
        size_t length = 0;
        const char* value = artifact_ ? vj_workflow_artifact_source(artifact_, &length) : nullptr;
        return value ? std::string_view(value, length) : std::string_view{};
    }
    [[nodiscard]] std::string_view entry_name() const noexcept {
        size_t length = 0;
        const char* value = artifact_ ? vj_workflow_artifact_entry_name(artifact_, &length) : nullptr;
        return value ? std::string_view(value, length) : std::string_view{};
    }
    [[nodiscard]] const VjWorkflowArtifact* raw() const noexcept { return artifact_; }

   private:
    const VjWorkflowArtifact* artifact_;
};

class WorkflowArtifactGuard final {
   public:
    explicit WorkflowArtifactGuard(VjWorkflowArtifact* artifact = nullptr) noexcept
        : artifact_(artifact) {}
    ~WorkflowArtifactGuard() noexcept { reset(); }
    WorkflowArtifactGuard(const WorkflowArtifactGuard&) = delete;
    WorkflowArtifactGuard& operator=(const WorkflowArtifactGuard&) = delete;
    WorkflowArtifactGuard(WorkflowArtifactGuard&& other) noexcept : artifact_(other.release()) {}
    WorkflowArtifactGuard& operator=(WorkflowArtifactGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }
    [[nodiscard]] static WorkflowArtifactGuard compile(const VjWorkflowArtifactInput& input,
                                                       VjWorkflowArtifactResult* result) {
        return WorkflowArtifactGuard(vj_workflow_artifact_compile_source(&input, result));
    }
    [[nodiscard]] explicit operator bool() const noexcept { return artifact_ != nullptr; }
    [[nodiscard]] VjWorkflowArtifact* raw() const noexcept { return artifact_; }
    [[nodiscard]] WorkflowArtifactView view() const noexcept { return WorkflowArtifactView(artifact_); }
    [[nodiscard]] VjWorkflowArtifact* release() noexcept {
        VjWorkflowArtifact* result = artifact_;
        artifact_ = nullptr;
        return result;
    }
    void reset(VjWorkflowArtifact* artifact = nullptr) noexcept {
        if (artifact_) vj_workflow_artifact_destroy(artifact_);
        artifact_ = artifact;
    }

   private:
    VjWorkflowArtifact* artifact_;
};

static_assert(!std::is_copy_constructible_v<WorkflowArtifactGuard>);
static_assert(std::is_move_constructible_v<WorkflowArtifactGuard>);
static_assert(std::is_trivially_copy_constructible_v<WorkflowArtifactView>);
static_assert(std::is_trivially_copy_constructible_v<WorkflowArtifactIdentityView>);

}  // namespace vj
