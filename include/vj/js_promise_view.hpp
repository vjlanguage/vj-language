#pragma once
/**
 * @file js_promise_view.hpp
 * @brief C++20 state and callable adapters for the public JS Promise ABI.
 */

#include "vj/js_promise.hpp"

#include <cstdint>
#include <functional>

namespace vj {

enum class JsPromiseState : int {
    Pending = VJ_JS_PROMISE_PENDING,
    Fulfilled = VJ_JS_PROMISE_FULFILLED,
    Rejected = VJ_JS_PROMISE_REJECTED,
};

class JsPromiseStateView {
   public:
    explicit JsPromiseStateView(VjJsPromiseHandle handle) noexcept : handle_(handle) {}

    [[nodiscard]] VjJsPromiseHandle raw() const noexcept { return handle_; }
    [[nodiscard]] JsPromiseState state() const noexcept {
        return static_cast<JsPromiseState>(vj_js_promise_state(handle_));
    }
    [[nodiscard]] bool valid() const noexcept { return vj_js_promise_is_handle(handle_); }
    [[nodiscard]] bool pending() const noexcept { return state() == JsPromiseState::Pending; }
    [[nodiscard]] bool fulfilled() const noexcept { return state() == JsPromiseState::Fulfilled; }
    [[nodiscard]] bool rejected() const noexcept { return state() == JsPromiseState::Rejected; }

   private:
    VjJsPromiseHandle handle_;
};

class JsPromiseCallHost {
   public:
    using Function = std::function<bool(uint64_t, const uint64_t*, int, uint64_t&)>;

    explicit JsPromiseCallHost(Function function) : function_(std::move(function)) {}

    void install() noexcept { vj_js_promise_set_call_host(&bridge, this); }
    [[nodiscard]] explicit operator bool() const noexcept { return static_cast<bool>(function_); }

   private:
    static bool bridge(void* context, uint64_t callable_bits, const uint64_t* args, int argc,
                       uint64_t* out_bits) {
        auto* host = static_cast<JsPromiseCallHost*>(context);
        return host->function_(callable_bits, args, argc, *out_bits);
    }

    Function function_;
};

class JsPromiseSettleCallback {
   public:
    using Function = std::function<void(bool, uint64_t)>;

    explicit JsPromiseSettleCallback(Function function) : function_(std::move(function)) {}

    [[nodiscard]] VjJsPromiseSettleFn* c_function() const noexcept { return &bridge; }
    [[nodiscard]] void* user_data() const noexcept {
        return const_cast<JsPromiseSettleCallback*>(this);
    }
    [[nodiscard]] explicit operator bool() const noexcept { return static_cast<bool>(function_); }

   private:
    static void bridge(void* user_data, bool fulfilled, uint64_t bits) {
        auto* callback = static_cast<JsPromiseSettleCallback*>(user_data);
        callback->function_(fulfilled, bits);
    }

    Function function_;
};

}  // namespace vj
