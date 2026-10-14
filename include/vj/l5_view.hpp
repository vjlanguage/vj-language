#pragma once

/**
 * @file l5_view.hpp
 * @brief C++20 ownership contracts for opaque L5 handles.
 */

#include "vj/l5.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

enum class L5EvaluationMode : int {
    Pure = VJ_L5_EVALUATION_PURE,
    Isolated = VJ_L5_EVALUATION_ISOLATED,
};

enum class L5ExecutionTarget : int {
    BytecodeVm = VJ_L5_TARGET_BYTECODE_VM,
    Native = VJ_L5_TARGET_NATIVE,
};

class L5PolicyView {
   public:
    explicit L5PolicyView(const VjL5Policy* policy) noexcept : policy_(policy) {}

    [[nodiscard]] explicit operator bool() const noexcept { return policy_ != nullptr; }
    [[nodiscard]] std::uint32_t abi_version() const noexcept {
        return policy_ ? policy_->abi_version : 0;
    }
    [[nodiscard]] L5EvaluationMode evaluation_mode() const noexcept {
        return policy_ ? static_cast<L5EvaluationMode>(policy_->evaluation_mode)
                       : L5EvaluationMode::Pure;
    }
    [[nodiscard]] std::size_t max_source_bytes() const noexcept {
        return policy_ ? policy_->max_source_bytes : 0;
    }
    [[nodiscard]] std::size_t max_instructions() const noexcept {
        return policy_ ? policy_->max_instructions : 0;
    }
    [[nodiscard]] std::size_t max_output_bytes() const noexcept {
        return policy_ ? policy_->max_output_bytes : 0;
    }
    [[nodiscard]] std::size_t max_memory_bytes() const noexcept {
        return policy_ ? policy_->max_memory_bytes : 0;
    }
    [[nodiscard]] std::uint64_t max_wall_time_ms() const noexcept {
        return policy_ ? policy_->max_wall_time_ms : 0;
    }
    [[nodiscard]] std::uint64_t max_allocations() const noexcept {
        return policy_ ? policy_->max_allocations : 0;
    }
    [[nodiscard]] bool allow_async() const noexcept { return policy_ && policy_->allow_async; }
    [[nodiscard]] bool allow_io() const noexcept { return policy_ && policy_->allow_io; }
    [[nodiscard]] bool allow_process() const noexcept { return policy_ && policy_->allow_process; }
    [[nodiscard]] bool allow_native() const noexcept { return policy_ && policy_->allow_native; }
    [[nodiscard]] bool require_artifact_signature() const noexcept {
        return policy_ && policy_->require_artifact_signature;
    }
    [[nodiscard]] const VjL5Policy* raw() const noexcept { return policy_; }

   private:
    const VjL5Policy* policy_;
};

enum class L5ErrorCode : int {
    None = VJ_L5_ERROR_NONE,
    InvalidArgument = VJ_L5_ERROR_INVALID_ARGUMENT,
    CapabilityRevoked = VJ_L5_ERROR_CAPABILITY_REVOKED,
    PolicyDenied = VJ_L5_ERROR_POLICY_DENIED,
    SourceTooLarge = VJ_L5_ERROR_SOURCE_TOO_LARGE,
    ForbiddenEffect = VJ_L5_ERROR_FORBIDDEN_EFFECT,
    Parse = VJ_L5_ERROR_PARSE,
    Semantic = VJ_L5_ERROR_SEMANTIC,
    Lowering = VJ_L5_ERROR_LOWERING,
    InvalidArtifact = VJ_L5_ERROR_INVALID_ARTIFACT,
    InstructionLimit = VJ_L5_ERROR_INSTRUCTION_LIMIT,
    OutputLimit = VJ_L5_ERROR_OUTPUT_LIMIT,
    Runtime = VJ_L5_ERROR_RUNTIME,
    OutOfMemory = VJ_L5_ERROR_OUT_OF_MEMORY,
    MemoryLimit = VJ_L5_ERROR_MEMORY_LIMIT,
    TimeLimit = VJ_L5_ERROR_TIME_LIMIT,
    AllocationLimit = VJ_L5_ERROR_ALLOCATION_LIMIT,
    SignatureInvalid = VJ_L5_ERROR_SIGNATURE_INVALID,
    TrustDenied = VJ_L5_ERROR_TRUST_DENIED,
    TrustStore = VJ_L5_ERROR_TRUST_STORE,
    DependencyDenied = VJ_L5_ERROR_DEPENDENCY_DENIED,
};

class L5ErrorView {
   public:
    explicit L5ErrorView(const VjL5Error* error) noexcept : error_(error) {}

    [[nodiscard]] explicit operator bool() const noexcept { return error_ != nullptr; }
    [[nodiscard]] L5ErrorCode code() const noexcept {
        return error_ ? static_cast<L5ErrorCode>(error_->code) : L5ErrorCode::None;
    }
    [[nodiscard]] std::uint32_t phase() const noexcept { return error_ ? error_->phase : 0; }
    [[nodiscard]] std::uint64_t instruction_count() const noexcept {
        return error_ ? error_->instruction_count : 0;
    }
    [[nodiscard]] std::string_view message() const noexcept {
        return error_ ? std::string_view(error_->message) : std::string_view{};
    }
    [[nodiscard]] const VjL5Error* raw() const noexcept { return error_; }

   private:
    const VjL5Error* error_;
};

class L5ExecutionResultView {
   public:
    explicit L5ExecutionResultView(const VjL5ExecutionResult* result) noexcept
        : result_(result) {}

    [[nodiscard]] explicit operator bool() const noexcept { return result_ != nullptr; }
    [[nodiscard]] L5ErrorCode code() const noexcept {
        return result_ ? static_cast<L5ErrorCode>(result_->code) : L5ErrorCode::None;
    }
    [[nodiscard]] VjValue value() const noexcept { return result_ ? result_->value : VjValue{}; }
    [[nodiscard]] std::uint64_t instructions_executed() const noexcept {
        return result_ ? result_->instructions_executed : 0;
    }
    [[nodiscard]] std::uint64_t artifact_identity() const noexcept {
        return result_ ? result_->artifact_identity : 0;
    }
    [[nodiscard]] bool has_owned_value() const noexcept {
        return result_ != nullptr && result_->owner != nullptr;
    }
    [[nodiscard]] std::string_view message() const noexcept {
        return result_ ? std::string_view(result_->message) : std::string_view{};
    }
    [[nodiscard]] const VjL5ExecutionResult* raw() const noexcept { return result_; }

   private:
    const VjL5ExecutionResult* result_;
};

template <typename Handle, void (*Destroy)(Handle*)>
class L5HandleGuard {
   public:
    explicit L5HandleGuard(Handle* handle = nullptr) noexcept : handle_(handle) {}
    ~L5HandleGuard() noexcept { reset(); }

    L5HandleGuard(const L5HandleGuard&) = delete;
    L5HandleGuard& operator=(const L5HandleGuard&) = delete;
    L5HandleGuard(L5HandleGuard&& other) noexcept : handle_(other.release()) {}

    L5HandleGuard& operator=(L5HandleGuard&& other) noexcept {
        if (this != &other) {
            reset(other.release());
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }
    [[nodiscard]] Handle* get() const noexcept { return handle_; }
    [[nodiscard]] Handle* release() noexcept { return std::exchange(handle_, nullptr); }

    void reset(Handle* handle = nullptr) noexcept {
        if (handle_ != nullptr) {
            Destroy(handle_);
        }
        handle_ = handle;
    }

   private:
    Handle* handle_;
};

using L5CapabilityGuard = L5HandleGuard<VjL5Capability, vj_l5_capability_destroy>;
using L5TrustStoreGuard = L5HandleGuard<VjL5TrustStore, vj_l5_trust_store_destroy>;
using L5ArtifactGuard = L5HandleGuard<VjL5Artifact, vj_l5_artifact_destroy>;
using L5ArtifactStoreGuard = L5HandleGuard<VjL5ArtifactStore, vj_l5_artifact_store_destroy>;

static_assert(!std::is_copy_constructible_v<L5CapabilityGuard>);
static_assert(std::is_move_constructible_v<L5CapabilityGuard>);
static_assert(!std::is_copy_constructible_v<L5TrustStoreGuard>);
static_assert(!std::is_copy_constructible_v<L5ArtifactGuard>);
static_assert(!std::is_copy_constructible_v<L5ArtifactStoreGuard>);
static_assert(std::is_trivially_copyable_v<L5ErrorView>);
static_assert(std::is_trivially_copyable_v<L5ExecutionResultView>);
static_assert(std::is_trivially_copyable_v<L5PolicyView>);

}  // namespace vj
