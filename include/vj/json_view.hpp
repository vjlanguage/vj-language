#pragma once

/**
 * @file json_view.hpp
 * @brief C++20 views and ownership contracts for the JSON ABI.
 */

#include "vj/json.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace vj {

enum class JsonType : int {
    null_value = VJ_JSON_NULL,
    boolean = VJ_JSON_BOOL,
    number = VJ_JSON_NUMBER,
    string = VJ_JSON_STRING,
    array = VJ_JSON_ARRAY,
    object = VJ_JSON_OBJECT,
};

template <typename T, void (*Destroy)(T*)>
class JsonHandleGuard {
   public:
    explicit JsonHandleGuard(T* handle = nullptr) noexcept : handle_(handle) {}
    ~JsonHandleGuard() noexcept { reset(); }

    JsonHandleGuard(const JsonHandleGuard&) = delete;
    JsonHandleGuard& operator=(const JsonHandleGuard&) = delete;
    JsonHandleGuard(JsonHandleGuard&& other) noexcept : handle_(other.release()) {}

    JsonHandleGuard& operator=(JsonHandleGuard&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }
    [[nodiscard]] T* get() const noexcept { return handle_; }
    [[nodiscard]] T* release() noexcept { return std::exchange(handle_, nullptr); }

    void reset(T* handle = nullptr) noexcept {
        if (handle_ != nullptr) {
            Destroy(handle_);
        }
        handle_ = handle;
    }

   private:
    T* handle_;
};

class JsonValueView {
   public:
    explicit JsonValueView(const VjJsonValue* value) noexcept : value_(value) {}

    [[nodiscard]] explicit operator bool() const noexcept { return value_ != nullptr; }
    [[nodiscard]] const VjJsonValue* get() const noexcept { return value_; }
    [[nodiscard]] JsonType type() const noexcept {
        return static_cast<JsonType>(vj_json_type(value_));
    }
    [[nodiscard]] bool is_null() const noexcept { return vj_json_is_null(value_); }
    [[nodiscard]] bool is_bool() const noexcept { return vj_json_is_bool(value_); }
    [[nodiscard]] bool is_number() const noexcept { return vj_json_is_number(value_); }
    [[nodiscard]] bool is_string() const noexcept { return vj_json_is_string(value_); }
    [[nodiscard]] bool is_array() const noexcept { return vj_json_is_array(value_); }
    [[nodiscard]] bool is_object() const noexcept { return vj_json_is_object(value_); }
    [[nodiscard]] bool boolean() const noexcept { return vj_json_get_bool(value_); }
    [[nodiscard]] double number() const noexcept { return vj_json_get_number(value_); }
    [[nodiscard]] const char* string() const noexcept { return vj_json_get_string(value_); }
    [[nodiscard]] std::size_t string_length() const noexcept {
        return vj_json_get_string_length(value_);
    }

   private:
    const VjJsonValue* value_;
};

class JsonResultGuard {
   public:
    explicit JsonResultGuard(VjJsonResult result) noexcept : result_(result) {}
    ~JsonResultGuard() noexcept { reset(); }

    JsonResultGuard(const JsonResultGuard&) = delete;
    JsonResultGuard& operator=(const JsonResultGuard&) = delete;
    JsonResultGuard(JsonResultGuard&& other) noexcept : result_(other.result_) {
        other.result_ = {};
    }

    JsonResultGuard& operator=(JsonResultGuard&& other) noexcept {
        if (this != &other) {
            reset();
            result_ = other.result_;
            other.result_ = {};
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return result_.value != nullptr; }
    [[nodiscard]] VjJsonResult* raw() noexcept { return &result_; }
    [[nodiscard]] const VjJsonResult* raw() const noexcept { return &result_; }
    [[nodiscard]] VjJsonValue* value() const noexcept { return result_.value; }
    [[nodiscard]] const char* error() const noexcept { return result_.error; }
    [[nodiscard]] std::size_t error_position() const noexcept { return result_.error_pos; }
    [[nodiscard]] JsonValueView view() const noexcept { return JsonValueView(result_.value); }

    void reset(VjJsonResult result = {}) noexcept {
        vj_json_result_free(&result_);
        result_ = result;
    }

   private:
    VjJsonResult result_;
};

using JsonValueGuard = JsonHandleGuard<VjJsonValue, &vj_json_free>;

static_assert(!std::is_copy_constructible_v<JsonValueGuard>);
static_assert(std::is_move_constructible_v<JsonValueGuard>);
static_assert(!std::is_copy_constructible_v<JsonResultGuard>);
static_assert(std::is_move_constructible_v<JsonResultGuard>);
static_assert(std::is_trivially_copyable_v<JsonValueView>);

}  // namespace vj
