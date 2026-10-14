#pragma once

/**
 * @file type_infer_view.hpp
 * @brief C++20 typed, non-owning view for type-inference errors.
 */

#include "vj/type_infer.hpp"

#include <string_view>
#include <type_traits>

namespace vj {

/**
 * Move-only owner for an initialized TypeInferContext stored in caller-
 * provided memory. The guard destroys inference state but never deletes the
 * context or its externally owned TypeContext or Arena.
 */
class TypeInferGuard {
   public:
    explicit TypeInferGuard(::TypeInferContext* context = nullptr) noexcept
        : context_(context) {}
    ~TypeInferGuard() noexcept { reset(); }

    TypeInferGuard(TypeInferGuard const&) = delete;
    TypeInferGuard& operator=(TypeInferGuard const&) = delete;
    TypeInferGuard(TypeInferGuard&& other) noexcept : context_(other.release()) {}
    TypeInferGuard& operator=(TypeInferGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::TypeInferContext* raw() const noexcept { return context_; }
    [[nodiscard]] ::TypeInferContext* release() noexcept {
        ::TypeInferContext* result = context_;
        context_ = nullptr;
        return result;
    }

    void reset(::TypeInferContext* context = nullptr) noexcept {
        if (context_) type_infer_destroy(context_);
        context_ = context;
    }

   private:
    ::TypeInferContext* context_ = nullptr;
};

enum class TypeInferErrorKind : int {
    None = INFER_ERROR_NONE,
    Unification = INFER_ERROR_UNIFICATION,
    OccursCheck = INFER_ERROR_OCCURS_CHECK,
    UnboundVariable = INFER_ERROR_UNBOUND_VAR,
    NotCallable = INFER_ERROR_NOT_CALLABLE,
    NotIndexable = INFER_ERROR_NOT_INDEXABLE,
    NoField = INFER_ERROR_NO_FIELD,
    Arity = INFER_ERROR_ARITY,
    Ambiguous = INFER_ERROR_AMBIGUOUS,
};

class TypeInferErrorView {
   public:
    explicit TypeInferErrorView(const InferError* error) noexcept : error_(error) {}

    [[nodiscard]] explicit operator bool() const noexcept { return error_ != nullptr; }
    [[nodiscard]] TypeInferErrorKind kind() const noexcept {
        return error_ ? static_cast<TypeInferErrorKind>(error_->code)
                      : TypeInferErrorKind::None;
    }
    [[nodiscard]] std::string_view message() const noexcept {
        return error_ && error_->message ? std::string_view(error_->message)
                                         : std::string_view{};
    }
    [[nodiscard]] const Type* expected() const noexcept { return error_ ? error_->expected : nullptr; }
    [[nodiscard]] const Type* actual() const noexcept { return error_ ? error_->actual : nullptr; }
    [[nodiscard]] const Location* location() const noexcept {
        return error_ ? &error_->location : nullptr;
    }
    [[nodiscard]] const InferError* raw() const noexcept { return error_; }

   private:
    const InferError* error_;
};

static_assert(std::is_trivially_copyable_v<TypeInferErrorView>);

/**
 * @brief Read-only view over an Arena-owned type-inference substitution.
 *
 * The linked entries remain owned by the inference context's arena; this
 * wrapper exposes lookup without transferring or implying entry ownership.
 */
class TypeInferSubstitutionView final {
   public:
    explicit TypeInferSubstitutionView(const Substitution* substitution) noexcept
        : substitution_(substitution) {}

    [[nodiscard]] explicit operator bool() const noexcept { return substitution_ != nullptr; }
    [[nodiscard]] std::size_t size() const noexcept {
        return substitution_ ? substitution_->count : 0;
    }
    [[nodiscard]] const Type* lookup(uint32_t var_id) const noexcept {
        if (!substitution_) return nullptr;
        for (const SubstitutionEntry* entry = substitution_->entries; entry;
             entry = entry->next) {
            if (entry->var_id == var_id) return entry->type;
        }
        return nullptr;
    }
    [[nodiscard]] const Substitution* raw() const noexcept { return substitution_; }

   private:
    const Substitution* substitution_;
};

static_assert(std::is_trivially_copy_constructible_v<TypeInferSubstitutionView>);

}  // namespace vj
