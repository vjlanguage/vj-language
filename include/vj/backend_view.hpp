#pragma once
/**
 * @file backend_view.hpp
 * @brief C++20 views and ownership guards for the backend ABI.
 */

#include "vj/backend.hpp"
#include "vj/backend_impl.hpp"

#include <string_view>
#include <type_traits>

namespace vj {

class BackendResult final {
   public:
    constexpr BackendResult(BackendError error = BACKEND_OK) noexcept : error_(error) {}

    [[nodiscard]] constexpr BackendError raw() const noexcept { return error_; }
    [[nodiscard]] constexpr bool is_ok() const noexcept { return error_ == BACKEND_OK; }
    [[nodiscard]] constexpr bool is_error() const noexcept { return !is_ok(); }

    friend constexpr bool operator==(BackendResult result, BackendError error) noexcept {
        return result.error_ == error;
    }
    friend constexpr bool operator==(BackendError error, BackendResult result) noexcept {
        return result == error;
    }
    friend constexpr bool operator!=(BackendResult result, BackendError error) noexcept {
        return !(result == error);
    }
    friend constexpr bool operator!=(BackendError error, BackendResult result) noexcept {
        return !(result == error);
    }

   private:
    BackendError error_;
};

class BackendGuard {
   public:
    explicit BackendGuard(Backend* backend = nullptr) noexcept : backend_(backend) {}
    ~BackendGuard() noexcept { reset(); }

    BackendGuard(const BackendGuard&) = delete;
    BackendGuard& operator=(const BackendGuard&) = delete;
    BackendGuard(BackendGuard&& other) noexcept : backend_(other.release()) {}
    BackendGuard& operator=(BackendGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] Backend* raw() const noexcept { return backend_; }
    [[nodiscard]] Backend* release() noexcept {
        Backend* result = backend_;
        backend_ = nullptr;
        return result;
    }
    void reset(Backend* backend = nullptr) noexcept {
        if (backend_) backend_destroy(backend_);
        backend_ = backend;
    }

   private:
    Backend* backend_;
};

class BackendContextGuard {
   public:
    explicit BackendContextGuard(BackendContext* context = nullptr) noexcept : context_(context) {}
    ~BackendContextGuard() noexcept { reset(); }

    BackendContextGuard(const BackendContextGuard&) = delete;
    BackendContextGuard& operator=(const BackendContextGuard&) = delete;
    BackendContextGuard(BackendContextGuard&& other) noexcept : context_(other.release()) {}
    BackendContextGuard& operator=(BackendContextGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] BackendContext* raw() const noexcept { return context_; }
    [[nodiscard]] BackendContext* release() noexcept {
        BackendContext* result = context_;
        context_ = nullptr;
        return result;
    }
    void reset(BackendContext* context = nullptr) noexcept {
        if (context_) backend_context_destroy(context_);
        context_ = context;
    }

   private:
    BackendContext* context_;
};

/** Non-owning C++ view over one backend pass descriptor. */
class BackendPassView final {
   public:
    explicit BackendPassView(const BackendPass* pass) noexcept : pass_(pass) {}

    [[nodiscard]] explicit operator bool() const noexcept { return pass_ != nullptr; }
    [[nodiscard]] std::string_view name() const noexcept {
        return pass_ && pass_->name ? pass_->name : std::string_view{};
    }
    [[nodiscard]] BackendPassKind kind() const noexcept {
        return pass_ ? pass_->kind : BACKEND_PASS_CUSTOM;
    }
    [[nodiscard]] bool required() const noexcept {
        return pass_ && pass_->required;
    }
    [[nodiscard]] bool preserves_cfg() const noexcept {
        return pass_ && pass_->preserves_cfg;
    }
    [[nodiscard]] BackendResult run(BackendContext* context,
                                    const IRFunction* function) const {
        if (!pass_) return BackendResult(BACKEND_ERR_INVALID_INPUT);
        return BackendResult(codegen::BackendPassObject{*pass_}.run(context, function));
    }
    void before_function(BackendContext* context, const IRFunction* function) const {
        if (pass_) codegen::BackendPassObject{*pass_}.before_function(context, function);
    }
    void after_function(BackendContext* context, const IRFunction* function) const {
        if (pass_) codegen::BackendPassObject{*pass_}.after_function(context, function);
    }

    [[nodiscard]] const BackendPass* raw() const noexcept { return pass_; }

   private:
    const BackendPass* pass_;
};

class BackendView {
   public:
    explicit BackendView(const Backend* backend) noexcept : backend_(backend) {}

    [[nodiscard]] explicit operator bool() const noexcept { return backend_ != nullptr; }
    [[nodiscard]] std::string_view name() const noexcept {
        return backend_ && backend_->name ? backend_->name : std::string_view{};
    }
    [[nodiscard]] std::string_view description() const noexcept {
        return backend_ && backend_->description ? backend_->description : std::string_view{};
    }
    [[nodiscard]] TargetArch target_arch() const noexcept {
        return backend_ ? backend_->target_arch : TARGET_ARCH_GENERIC;
    }
    [[nodiscard]] BackendCapability capabilities() const noexcept {
        return backend_ ? backend_->capabilities : BACKEND_CAP_NONE;
    }
    [[nodiscard]] size_t format_count() const noexcept {
        return backend_ ? backend_->format_count : 0;
    }
    /** Invoke backend initialization through the typed C++ adapter. */
    [[nodiscard]] bool initialize() const {
        return backend_ ? codegen::BackendObject{*backend_}.initialize() : false;
    }

    /** Invoke backend cleanup through the typed C++ adapter. */
    void cleanup() const {
        if (backend_) {
            codegen::BackendObject{*backend_}.cleanup();
        }
    }

    /** Compile a module without exposing the backend function table. */
    [[nodiscard]] BackendResult compile_module(BackendContext* context,
                                                const IRModule* module) const {
        if (!backend_ || !context || !module) {
            return BackendResult(BACKEND_ERR_INVALID_INPUT);
        }
        return BackendResult(codegen::BackendObject{*backend_}.compile_module(context, module));
    }

    /** Compile one function without exposing the backend function table. */
    [[nodiscard]] BackendResult compile_function(BackendContext* context,
                                                  const IRFunction* function) const {
        if (!backend_ || !context || !function) {
            return BackendResult(BACKEND_ERR_INVALID_INPUT);
        }
        return BackendResult(codegen::BackendObject{*backend_}.compile_function(context, function));
    }

    [[nodiscard]] BackendResult emit_instruction(BackendContext* context,
                                                  const IRInstruction* instruction) const {
        return backend_ ? BackendResult(codegen::BackendObject{*backend_}.emit_instruction(
                                           context, instruction))
                        : BackendResult(BACKEND_ERR_INVALID_INPUT);
    }

    [[nodiscard]] BackendResult lower_to_machine(BackendContext* context,
                                                 const IRFunction* function) const {
        return backend_ ? BackendResult(codegen::BackendObject{*backend_}.lower_to_machine(
                                           context, function))
                        : BackendResult(BACKEND_ERR_INVALID_INPUT);
    }

    [[nodiscard]] BackendResult register_allocate(BackendContext* context,
                                                   const IRFunction* function) const {
        return backend_ ? BackendResult(codegen::BackendObject{*backend_}.register_allocate(
                                           context, function))
                        : BackendResult(BACKEND_ERR_INVALID_INPUT);
    }

    [[nodiscard]] BackendResult finalize_code(BackendContext* context) const {
        return backend_ ? BackendResult(codegen::BackendObject{*backend_}.finalize_code(context))
                        : BackendResult(BACKEND_ERR_INVALID_INPUT);
    }

    [[nodiscard]] BackendResult emit_prologue(BackendContext* context,
                                               const IRFunction* function) const {
        return backend_ ? BackendResult(codegen::BackendObject{*backend_}.emit_prologue(
                                           context, function))
                        : BackendResult(BACKEND_ERR_INVALID_INPUT);
    }

    [[nodiscard]] BackendResult emit_epilogue(BackendContext* context,
                                               const IRFunction* function) const {
        return backend_ ? BackendResult(codegen::BackendObject{*backend_}.emit_epilogue(
                                           context, function))
                        : BackendResult(BACKEND_ERR_INVALID_INPUT);
    }

    [[nodiscard]] BackendResult emit_call(BackendContext* context,
                                          const IRInstruction* call) const {
        return backend_ ? BackendResult(codegen::BackendObject{*backend_}.emit_call(context, call))
                        : BackendResult(BACKEND_ERR_INVALID_INPUT);
    }

    [[nodiscard]] BackendResult emit_return(BackendContext* context,
                                            const IRInstruction* ret) const {
        return backend_ ? BackendResult(codegen::BackendObject{*backend_}.emit_return(context, ret))
                        : BackendResult(BACKEND_ERR_INVALID_INPUT);
    }

    void print_instruction(const IRInstruction* instruction, FILE* out) const {
        if (backend_) codegen::BackendObject{*backend_}.print_instruction(instruction, out);
    }

    void print_function(const IRFunction* function, FILE* out) const {
        if (backend_) codegen::BackendObject{*backend_}.print_function(function, out);
    }
    [[nodiscard]] const Backend* raw() const noexcept { return backend_; }

   private:
    const Backend* backend_;
};

static_assert(!std::is_copy_constructible_v<BackendGuard>);
static_assert(std::is_move_constructible_v<BackendGuard>);
static_assert(!std::is_copy_constructible_v<BackendContextGuard>);
static_assert(std::is_move_constructible_v<BackendContextGuard>);
static_assert(std::is_trivially_copyable_v<BackendResult>);
static_assert(std::is_trivially_copyable_v<BackendPassView>);

}  // namespace vj
