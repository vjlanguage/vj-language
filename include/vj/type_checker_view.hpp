#pragma once

/**
 * @file type_checker_view.hpp
 * @brief C++20 typed overloads for semantic operator queries.
 *
 * This header is separate from type_checker.hpp because legacy parser and
 * semantic fixtures may include the C ABI header inside extern "C".
 */

#include "vj/type_checker.hpp"
#include "vj/parser/token_view.hpp"

#include <cstddef>
#include <span>
#include <string_view>
#include <type_traits>

namespace vj {

/**
 * Move-only owner for an initialized TypeChecker stored in caller-provided
 * memory. The guard destroys checker state but never deletes the TypeChecker
 * or its externally owned TypeContext, SymbolTable, or Arena.
 */
class TypeCheckerGuard {
   public:
    explicit TypeCheckerGuard(::TypeChecker* checker = nullptr) noexcept : checker_(checker) {}
    ~TypeCheckerGuard() noexcept { reset(); }

    TypeCheckerGuard(TypeCheckerGuard const&) = delete;
    TypeCheckerGuard& operator=(TypeCheckerGuard const&) = delete;
    TypeCheckerGuard(TypeCheckerGuard&& other) noexcept : checker_(other.release()) {}
    TypeCheckerGuard& operator=(TypeCheckerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::TypeChecker* raw() const noexcept { return checker_; }
    [[nodiscard]] ::TypeChecker* release() noexcept {
        ::TypeChecker* result = checker_;
        checker_ = nullptr;
        return result;
    }

    void reset(::TypeChecker* checker = nullptr) noexcept {
        if (checker_) type_checker_destroy(checker_);
        checker_ = checker;
    }

   private:
    ::TypeChecker* checker_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<TypeCheckerGuard>);
static_assert(std::is_move_constructible_v<TypeCheckerGuard>);

/**
 * Read-only view over the checker state.  The checker retains the error
 * storage; this view never transfers or extends that lifetime.
 */
class TypeCheckerView final {
   public:
    explicit constexpr TypeCheckerView(const ::TypeChecker* checker = nullptr) noexcept
        : checker_(checker) {}

    [[nodiscard]] constexpr explicit operator bool() const noexcept {
        return checker_ != nullptr;
    }
    [[nodiscard]] constexpr const ::TypeChecker* raw() const noexcept { return checker_; }
    [[nodiscard]] std::span<const ::TypeError> errors() const noexcept {
        if (!checker_ || !checker_->errors || checker_->error_count == 0) return {};
        return {checker_->errors, checker_->error_count};
    }
    [[nodiscard]] const ::TypeError* error(std::size_t index) const noexcept {
        auto const view = errors();
        return index < view.size() ? &view[index] : nullptr;
    }
    [[nodiscard]] std::span<const ::TypeCacheEntry> type_cache() const noexcept {
        if (!checker_ || !checker_->type_cache || checker_->type_cache_size == 0) return {};
        return {checker_->type_cache, checker_->type_cache_size};
    }

    [[nodiscard]] std::span<const ::VarInitCacheEntry> variable_initializers() const noexcept {
        if (!checker_ || !checker_->var_init_cache || checker_->var_init_cache_size == 0)
            return {};
        return {checker_->var_init_cache, checker_->var_init_cache_size};
    }

   private:
    const ::TypeChecker* checker_ = nullptr;
};

static_assert(std::is_trivially_copy_constructible_v<TypeCheckerView>);

/** Read-only indexed view over a checker-owned generic context frame. */
class GenericContextView final {
   public:
    explicit constexpr GenericContextView(const ::GenericContext* context = nullptr) noexcept
        : context_(context) {}

    [[nodiscard]] constexpr explicit operator bool() const noexcept {
        return context_ != nullptr;
    }
    [[nodiscard]] constexpr std::size_t size() const noexcept {
        return context_ ? context_->param_count : 0;
    }
    [[nodiscard]] std::string_view name(std::size_t index) const noexcept {
        if (!context_ || index >= context_->param_count || !context_->param_names ||
            !context_->param_names[index])
            return {};
        if (context_->param_name_lengths)
            return {context_->param_names[index], context_->param_name_lengths[index]};
        return context_->param_names[index];
    }
    [[nodiscard]] const ::Type* type(std::size_t index) const noexcept {
        return context_ && index < context_->param_count && context_->param_types
                   ? context_->param_types[index]
                   : nullptr;
    }
    [[nodiscard]] const ::Type* constraint(std::size_t index) const noexcept {
        return context_ && index < context_->param_count && context_->param_constraints
                   ? context_->param_constraints[index]
                   : nullptr;
    }
    [[nodiscard]] GenericContextView parent() const noexcept {
        return context_ ? GenericContextView{context_->parent} : GenericContextView{};
    }
    [[nodiscard]] constexpr const ::GenericContext* raw() const noexcept { return context_; }

   private:
    const ::GenericContext* context_ = nullptr;
};

static_assert(std::is_trivially_copy_constructible_v<GenericContextView>);

}  // namespace vj

Type* type_binary_result(TypeChecker* checker, ASTTokenKind op,
                         const Type* left, const Type* right);
Type* type_unary_result(TypeChecker* checker, ASTTokenKind op, const Type* operand);

bool type_check_var_decl(TypeChecker* checker, const ASTVarDecl* decl,
                         vj::parser::ParserTokenLocation location);
bool type_check_func_decl(TypeChecker* checker, const ASTFuncDecl* decl,
                          vj::parser::ParserTokenLocation location);
bool type_check_destruct_decl(TypeChecker* checker, const ASTDestructDecl* decl,
                              vj::parser::ParserTokenLocation location);

void type_checker_add_error(TypeChecker* checker, TypeErrorSeverity severity,
                            TypeErrorCode code, const char* message,
                            vj::parser::ParserTokenLocation location,
                            const Type* expected, const Type* actual);
void type_checker_add_error_fmt(TypeChecker* checker, TypeErrorSeverity severity,
                                TypeErrorCode code,
                                vj::parser::ParserTokenLocation location,
                                const Type* expected, const Type* actual,
                                const char* fmt, ...);
void type_checker_generic_error(TypeChecker* checker, TypeErrorCode code,
                                vj::parser::ParserTokenLocation location,
                                const char* message, ...);
