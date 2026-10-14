#pragma once

/**
 * @file native_codegen_view.hpp
 * @brief C++20 ownership guard for the native compiler ABI.
 */

#include "vj/native_codegen.hpp"

#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

/** Typed native-link result owning the ABI error string when linking fails. */
class NativeLinkResult final {
   public:
    NativeLinkResult(bool success, char* error) noexcept
        : success_(success), error_(error) {}
    ~NativeLinkResult() { native_linker_free_error(error_); }

    NativeLinkResult(const NativeLinkResult&) = delete;
    NativeLinkResult& operator=(const NativeLinkResult&) = delete;
    NativeLinkResult(NativeLinkResult&& other) noexcept
        : success_(other.success_), error_(std::exchange(other.error_, nullptr)) {}
    NativeLinkResult& operator=(NativeLinkResult&& other) noexcept {
        if (this != &other) {
            native_linker_free_error(error_);
            success_ = other.success_;
            error_ = std::exchange(other.error_, nullptr);
        }
        return *this;
    }

    [[nodiscard]] static NativeLinkResult link(NativeLinker* linker) noexcept {
        char* error = nullptr;
        return NativeLinkResult(native_linker_link(linker, &error), error);
    }

    [[nodiscard]] bool success() const noexcept { return success_; }
    [[nodiscard]] bool failed() const noexcept { return !success_; }
    [[nodiscard]] std::string_view error() const noexcept {
        return error_ ? std::string_view(error_) : std::string_view{};
    }

   private:
    bool success_;
    char* error_;
};

static_assert(!std::is_copy_constructible_v<NativeLinkResult>);
static_assert(std::is_move_constructible_v<NativeLinkResult>);

class NativeCompileResultView final {
   public:
    explicit NativeCompileResultView(const NativeCompileResult* result) noexcept
        : result_(result) {}

    [[nodiscard]] explicit operator bool() const noexcept { return result_ != nullptr; }
    [[nodiscard]] bool success() const noexcept { return result_ && result_->success; }
    [[nodiscard]] bool failed() const noexcept { return result_ && !result_->success; }
    [[nodiscard]] std::string_view output_path() const noexcept {
        return result_ && result_->output_path ? std::string_view(result_->output_path)
                                               : std::string_view{};
    }
    [[nodiscard]] std::string_view error() const noexcept {
        return result_ && result_->error_message ? std::string_view(result_->error_message)
                                                 : std::string_view{};
    }
    [[nodiscard]] std::size_t warning_count() const noexcept {
        return result_ ? result_->diagnostics.warnings : 0;
    }
    [[nodiscard]] std::size_t error_count() const noexcept {
        return result_ ? result_->diagnostics.errors : 0;
    }
    [[nodiscard]] const NativeCompileResult* raw() const noexcept { return result_; }

   private:
    const NativeCompileResult* result_;
};

static_assert(std::is_trivially_copyable_v<NativeCompileResultView>);

class NativeCompilerGuard {
public:
    explicit NativeCompilerGuard(NativeCompiler* compiler = nullptr) noexcept
        : compiler_(compiler) {}
    ~NativeCompilerGuard() noexcept { reset(); }

    NativeCompilerGuard(const NativeCompilerGuard&) = delete;
    NativeCompilerGuard& operator=(const NativeCompilerGuard&) = delete;

    NativeCompilerGuard(NativeCompilerGuard&& other) noexcept : compiler_(other.release()) {}

    NativeCompilerGuard& operator=(NativeCompilerGuard&& other) noexcept {
        if (this != &other) {
            reset();
            compiler_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] NativeCompiler* get() const noexcept { return compiler_; }
    [[nodiscard]] NativeCompiler* release() noexcept {
        return std::exchange(compiler_, nullptr);
    }

    void reset(NativeCompiler* compiler = nullptr) noexcept {
        if (compiler_) {
            native_compiler_destroy(compiler_);
        }
        compiler_ = compiler;
    }

private:
    NativeCompiler* compiler_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<NativeCompilerGuard>);
static_assert(std::is_move_constructible_v<NativeCompilerGuard>);

class NativeLinkerGuard {
public:
    explicit NativeLinkerGuard(NativeLinker* linker = nullptr) noexcept
        : linker_(linker) {}
    ~NativeLinkerGuard() noexcept { reset(); }

    NativeLinkerGuard(const NativeLinkerGuard&) = delete;
    NativeLinkerGuard& operator=(const NativeLinkerGuard&) = delete;

    NativeLinkerGuard(NativeLinkerGuard&& other) noexcept : linker_(other.release()) {}

    NativeLinkerGuard& operator=(NativeLinkerGuard&& other) noexcept {
        if (this != &other) {
            reset();
            linker_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] NativeLinker* get() const noexcept { return linker_; }
    [[nodiscard]] NativeLinker* release() noexcept {
        return std::exchange(linker_, nullptr);
    }

    void reset(NativeLinker* linker = nullptr) noexcept {
        if (linker_) {
            native_linker_destroy(linker_);
        }
        linker_ = linker;
    }

private:
    NativeLinker* linker_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<NativeLinkerGuard>);
static_assert(std::is_move_constructible_v<NativeLinkerGuard>);

}  // namespace vj
