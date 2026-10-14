/**
 * @file js_promise.h
 * @brief Language-level Promise (Node.js model), distinct from async.h VjPromise.
 *
 * Contract: docs/plan/vj-language-async-await-contract-2026-07-31.md §8.1 / §9.1
 * Reactions schedule onto the microtask queue (event_loop.h).
 */

#ifndef VJ_JS_PROMISE_HPP
#define VJ_JS_PROMISE_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
using VjJsPromiseHandle = int64_t;
#else
typedef int64_t VjJsPromiseHandle;
#endif

enum VjJsPromiseState {
    VJ_JS_PROMISE_PENDING = 0,
    VJ_JS_PROMISE_FULFILLED = 1,
    VJ_JS_PROMISE_REJECTED = 2,
};

/**
 * Host callable invoke for then/catch/finally handlers.
 * Returns true on success (out_bits = return value); false on throw
 * (out_bits = reason). callable_bits == 0 must not be called.
 * `argc` is 0 for finally handlers and 1 for then/catch handlers.
 */
using VjJsPromiseCallFn = bool(void* ctx, uint64_t callable_bits, const uint64_t* args,
                               int argc, uint64_t* out_bits);

/** Install VM or native invoke host (thread-local). */
void vj_js_promise_set_call_host(VjJsPromiseCallFn* fn, void* ctx);

/** Create a pending Promise. Returns 0 on failure. */
VjJsPromiseHandle vj_js_promise_create(void);

/**
 * Box/unbox first-class Promise values (NaN-boxed object bits).
 * Bare integer handles must not travel as VJ `any` values.
 */
uint64_t vj_js_promise_box_handle(VjJsPromiseHandle handle);
VjJsPromiseHandle vj_js_promise_unbox_value_bits(uint64_t value_bits);

/** First settle wins; later calls are no-ops. Returns true if this call settled. */
bool vj_js_promise_resolve(VjJsPromiseHandle handle, uint64_t value_bits);
bool vj_js_promise_reject(VjJsPromiseHandle handle, uint64_t reason_bits);

/**
 * Node `then`: returns a derived Promise. Handler bits 0 mean missing
 * (identity / forward). Reactions run as microtasks.
 */
VjJsPromiseHandle vj_js_promise_then(VjJsPromiseHandle parent, uint64_t on_fulfilled_bits,
                                     uint64_t on_rejected_bits);

/**
 * Node `finally`: run `on_finally` then pass through value/reason.
 * on_finally_bits == 0 is a no-op pass-through then.
 */
VjJsPromiseHandle vj_js_promise_finally(VjJsPromiseHandle parent, uint64_t on_finally_bits);

VjJsPromiseState vj_js_promise_state(VjJsPromiseHandle handle);
uint64_t vj_js_promise_result_bits(VjJsPromiseHandle handle);
bool vj_js_promise_is_handle(VjJsPromiseHandle handle);

void vj_js_promise_retain(VjJsPromiseHandle handle);
void vj_js_promise_release(VjJsPromiseHandle handle);

/**
 * Visit settled result bits and reaction-captured callable bits for GC.
 */
void vj_js_promise_for_each_root(void (*fn)(uint64_t bits, void* ctx), void* ctx);

/**
 * Runtime subscribe for await park bridges. If already settled, `fn` runs
 * synchronously before return; otherwise once when the Promise settles.
 */
using VjJsPromiseSettleFn = void(void* user_data, bool fulfilled, uint64_t bits);
bool vj_js_promise_subscribe_settle(VjJsPromiseHandle handle, VjJsPromiseSettleFn* fn,
                                    void* user_data);

/** Test helper: drop all promises (does not run reactions). */
void vj_js_promise_reset_for_tests(void);

/**
 * Mark a Promise as handled for unhandled-rejection tracking (await /
 * waitSettled / explicit observation).
 */
void vj_js_promise_mark_handled(VjJsPromiseHandle handle);

/**
 * Node-like `process.onUnhandledRejection`. `callable_bits == 0` clears.
 * When set, the host invokes the handler and suppresses the fail-closed exit.
 */
void vj_js_promise_set_unhandled_rejection_handler(uint64_t callable_bits);

/**
 * Host after-main-turn (H2): report rejected Promises with no handlers.
 * Returns true when the default fail-closed policy applies (caller should
 * exit non-zero). Returns false when none, or when a user hook handled them.
 */
bool vj_js_promise_flush_unhandled_rejections(void);

#endif /* VJ_JS_PROMISE_H */
