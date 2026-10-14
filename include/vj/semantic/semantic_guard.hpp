#pragma once
/**
 * @file semantic_guard.hpp
 * @brief C++20 RAII ownership for semantic analyzer handles.
 */

#include <type_traits>

struct SemanticAnalyzer;
struct SemanticConfig;
struct TypeContext;
struct Arena;
struct VJModuleLoader;

SemanticAnalyzer* semantic_analyzer_create(const SemanticConfig* config, TypeContext* type_ctx,
                                            Arena* arena, VJModuleLoader* session_loader);
void semantic_analyzer_destroy(SemanticAnalyzer* analyzer);

namespace vj::semantic {

class SemanticAnalyzerGuard final {
   public:
    explicit SemanticAnalyzerGuard(::SemanticAnalyzer* analyzer = nullptr) noexcept
        : analyzer_(analyzer) {}
    ~SemanticAnalyzerGuard() noexcept { reset(); }

    SemanticAnalyzerGuard(const SemanticAnalyzerGuard&) = delete;
    SemanticAnalyzerGuard& operator=(const SemanticAnalyzerGuard&) = delete;
    SemanticAnalyzerGuard(SemanticAnalyzerGuard&& other) noexcept : analyzer_(other.release()) {}
    SemanticAnalyzerGuard& operator=(SemanticAnalyzerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] static SemanticAnalyzerGuard create(const ::SemanticConfig* config,
                                                       ::TypeContext* type_ctx,
                                                       ::Arena* arena) noexcept {
        return SemanticAnalyzerGuard(semantic_analyzer_create(config, type_ctx, arena, nullptr));
    }
    [[nodiscard]] explicit operator bool() const noexcept { return analyzer_ != nullptr; }
    [[nodiscard]] ::SemanticAnalyzer* raw() const noexcept { return analyzer_; }
    [[nodiscard]] ::SemanticAnalyzer* release() noexcept {
        ::SemanticAnalyzer* result = analyzer_;
        analyzer_ = nullptr;
        return result;
    }
    void reset(::SemanticAnalyzer* analyzer = nullptr) noexcept {
        if (analyzer_) semantic_analyzer_destroy(analyzer_);
        analyzer_ = analyzer;
    }

   private:
    ::SemanticAnalyzer* analyzer_;
};

static_assert(!std::is_copy_constructible_v<SemanticAnalyzerGuard>);
static_assert(std::is_move_constructible_v<SemanticAnalyzerGuard>);

}  // namespace vj::semantic
