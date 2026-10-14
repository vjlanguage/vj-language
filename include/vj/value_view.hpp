/**
 * @file value_view.hpp
 * @brief C++20 type-safe view wrappers for the VJ runtime value system.
 *
 * Phase 7 of the VJ C++20 migration.
 *
 * Thin, header-only C++ wrappers over the NaN-boxed VjValue C API.
 * No heap allocation, no ownership — pure read/inspect interface.
 *
 * @code
 *   extern "C" { VjValue raw = vj_value_int(42); }
 *   vj::ValueView v{raw};
 *   assert(v.tag() == vj::VjValueTagEnum::Int);
 *   assert(v.as_int() == 42);
 * @endcode
 */

// value.h already has proper extern "C" guards
#include "vj/value.hpp"

#include <cassert>
#include <cstdint>
#include <optional>
#include <string_view>

namespace vj {

// ============================================================================
// VjValueTagEnum — strongly-typed mirror of VjValueTag
// ============================================================================

/**
 * @brief C++20 enum class mirroring VjValueTag (NaN-box type tags).
 */
enum class VjValueTagEnum : int {
    Null = VJ_TAG_NULL,
    Bool = VJ_TAG_BOOL,
    Int = VJ_TAG_INT,
    Object = VJ_TAG_OBJECT,
    String = VJ_TAG_STRING,
    Array = VJ_TAG_ARRAY,
    Function = VJ_TAG_FUNCTION,
    Closure = VJ_TAG_CLOSURE,
    Double = 8,  ///< Pseudo-tag for IEEE-754 doubles (no QNAN pattern)
};

// ============================================================================
// VjObjTypeEnum — strongly-typed mirror of VjObjType
// ============================================================================

/**
 * @brief C++20 enum class mirroring VjObjType (heap object kinds).
 */
enum class VjObjTypeEnum : int {
    String = VJ_OBJ_STRING,
    Array = VJ_OBJ_ARRAY,
    Object = VJ_OBJ_OBJECT,
    Function = VJ_OBJ_FUNCTION,
    Closure = VJ_OBJ_CLOSURE,
    Native = VJ_OBJ_NATIVE,
    Upvalue = VJ_OBJ_UPVALUE,
    Interface = VJ_OBJ_INTERFACE,
    Iterator = VJ_OBJ_ITERATOR,
    Bytes = VJ_OBJ_BYTES,
};

// ============================================================================
// ValueView — read-only view over a VjValue
// ============================================================================

/**
 * @brief Non-owning, read-only view over a VjValue.
 *
 * Wraps a *copy* of a VjValue (which is a single uint64_t / double union).
 * Copying is intentional and cheap (8 bytes).
 *
 * Predicates mirror the C inline helpers (vj_is_*, vj_as_*) but are accessed
 * through the C++20-idiomatic enum-class interface.
 */
class ValueView {
   public:
    /// Construct from a raw VjValue.
    explicit constexpr ValueView(VjValue v) noexcept : v_(v) {}

    /// Raw bits accessor (for interop).
    [[nodiscard]] VjValue raw() const noexcept {
        return v_;
    }

    // ------------------------------------------------------------------ tag --

    /**
     * @brief Return the logical type tag of this value.
     *
     * Returns VjValueTagEnum::Double for IEEE-754 doubles (i.e. values that do
     * NOT carry the QNAN pattern used by every other type).
     */
    [[nodiscard]] VjValueTagEnum tag() const noexcept {
        if (vj_is_double(v_)) {
            return VjValueTagEnum::Double;
        }
        uint64_t const t = (v_.bits & TAG_MASK) >> TAG_SHIFT;
        return static_cast<VjValueTagEnum>(static_cast<int>(t));
    }

    // --------------------------------------------------------------- is_* --

    [[nodiscard]] bool is_null() const noexcept {
        return vj_is_null(v_);
    }
    [[nodiscard]] bool is_bool() const noexcept {
        return vj_is_bool(v_);
    }
    [[nodiscard]] bool is_int() const noexcept {
        return vj_is_int(v_);
    }
    [[nodiscard]] bool is_double() const noexcept {
        return vj_is_double(v_);
    }
    [[nodiscard]] bool is_number() const noexcept {
        return vj_is_number(v_);
    }
    [[nodiscard]] bool is_string() const noexcept {
        return vj_is_string(v_);
    }
    [[nodiscard]] bool is_array() const noexcept {
        return vj_is_array(v_);
    }
    [[nodiscard]] bool is_function() const noexcept {
        return vj_is_function(v_);
    }
    [[nodiscard]] bool is_closure() const noexcept {
        return vj_is_closure(v_);
    }
    [[nodiscard]] bool is_object() const noexcept {
        return vj_is_object(v_);
    }
    [[nodiscard]] bool is_obj() const noexcept {
        return vj_is_obj(v_);
    }
    [[nodiscard]] bool is_callable() const noexcept {
        return vj_is_callable(v_);
    }
    [[nodiscard]] bool is_truthy() const noexcept {
        return vj_value_truthy(v_);
    }

    // --------------------------------------------------------------- as_* --

    /**
     * @brief Extract bool. Asserts is_bool().
     */
    [[nodiscard]] bool as_bool() const noexcept {
        assert(is_bool() && "ValueView::as_bool() called on non-bool value");
        return vj_as_bool(v_);
    }

    /**
     * @brief Extract 48-bit signed integer. Asserts is_int().
     */
    [[nodiscard]] int64_t as_int() const noexcept {
        assert(is_int() && "ValueView::as_int() called on non-int value");
        return vj_as_int(v_);
    }

    /**
     * @brief Extract IEEE-754 double. Asserts is_double().
     */
    [[nodiscard]] double as_double() const noexcept {
        assert(is_double() && "ValueView::as_double() called on non-double value");
        return vj_as_double(v_);
    }

    /**
     * @brief Extract numeric value as double (works for both int and double).
     *        Asserts is_number().
     */
    [[nodiscard]] double as_number() const noexcept {
        assert(is_number() && "ValueView::as_number() called on non-number value");
        return vj_as_number(v_);
    }

    /**
     * @brief Extract string pointer. Asserts is_string().
     */
    [[nodiscard]] const VjString* as_string() const noexcept {
        assert(is_string() && "ValueView::as_string() called on non-string value");
        return vj_as_string(v_);
    }

    /**
     * @brief Convenience: get string_view for string value.
     *        Returns empty string_view for non-string values.
     */
    [[nodiscard]] std::string_view string_view() const noexcept {
        if (!is_string()) {
            return {};
        }
        const VjString* s = vj_as_string(v_);
        if (!s) {
            return {};
        }
        return {s->chars, s->length};
    }

    /**
     * @brief Extract array pointer. Asserts is_array().
     */
    [[nodiscard]] const VjArray* as_array() const noexcept {
        assert(is_array() && "ValueView::as_array() called on non-array value");
        return vj_as_array(v_);
    }

    /**
     * @brief Extract function pointer. Asserts is_function().
     */
    [[nodiscard]] const VjFunction* as_function() const noexcept {
        assert(is_function() && "ValueView::as_function() called on non-function value");
        return vj_as_function(v_);
    }

    /**
     * @brief Extract closure pointer. Asserts is_closure().
     */
    [[nodiscard]] const VjClosure* as_closure() const noexcept {
        assert(is_closure() && "ValueView::as_closure() called on non-closure value");
        return vj_as_closure(v_);
    }

    /**
     * @brief Extract generic object (struct instance). Asserts is_object().
     */
    [[nodiscard]] const VjObject* as_object() const noexcept {
        assert(is_object() && "ValueView::as_object() called on non-object value");
        return vj_as_object(v_);
    }

    /**
     * @brief Extract base object header pointer. Asserts is_obj().
     */
    [[nodiscard]] const VjObj* as_obj() const noexcept {
        assert(is_obj() && "ValueView::as_obj() called on non-heap value");
        return vj_as_obj(v_);
    }

    // ----------------------------------------------------------- optional --

    [[nodiscard]] std::optional<bool> opt_bool() const noexcept {
        if (is_bool()) {
            return vj_as_bool(v_);
        }
        return std::nullopt;
    }
    [[nodiscard]] std::optional<int64_t> opt_int() const noexcept {
        if (is_int()) {
            return vj_as_int(v_);
        }
        return std::nullopt;
    }
    [[nodiscard]] std::optional<double> opt_double() const noexcept {
        if (is_double()) {
            return vj_as_double(v_);
        }
        return std::nullopt;
    }
    [[nodiscard]] std::optional<double> opt_number() const noexcept {
        if (is_number()) {
            return vj_as_number(v_);
        }
        return std::nullopt;
    }

    // ------------------------------------------------------- equality/cmp --

    [[nodiscard]] bool equals(ValueView other) const noexcept {
        return vj_value_equal(v_, other.v_);
    }

    bool operator==(ValueView other) const noexcept {
        return equals(other);
    }
    bool operator!=(ValueView other) const noexcept {
        return !equals(other);
    }

    // --------------------------------------------------- type name string --

    /**
     * @brief Return C-string type name (e.g. "int", "bool", "string", ...).
     */
    [[nodiscard]] const char* type_name() const noexcept {
        return vj_value_type_name(v_);
    }

   private:
    VjValue v_;
};

// ============================================================================
// Convenience factory functions
// ============================================================================

[[nodiscard]] inline ValueView make_null() noexcept {
    return ValueView{vj_value_null()};
}
[[nodiscard]] inline ValueView make_bool(bool b) noexcept {
    return ValueView{vj_value_bool(b)};
}
[[nodiscard]] inline ValueView make_int(int64_t i) noexcept {
    return ValueView{vj_value_int(i)};
}
[[nodiscard]] inline ValueView make_double(double d) noexcept {
    return ValueView{vj_value_double(d)};
}

}  // namespace vj
