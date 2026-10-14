#pragma once
/**
 * @file event_loop_impl.hpp
 * @brief C++20 event-loop implementation hooks.
 *
 * Backing implementation in `src/runtime/event_loop.cpp`; C callers use
 * `event_loop_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdbool.h>

#include "vj/event_loop.hpp"

struct VjVM;
namespace vj::runtime {

class VjHttpResponseSink;
extern thread_local VjHttpResponseSink* g_vj_http_response_sink;

void event_loop_set_host_pump_impl(VjEventLoopHostPumpFn fn);
bool next_tick_enqueue_impl(VjNextTickFn fn, void* user_data);
bool next_tick_enqueue_owned_impl(VjNextTickFn fn, void* user_data,
                                  VjEventLoopDiscardFn discard_fn);
bool microtask_enqueue_impl(VjMicrotaskFn fn, void* user_data);
bool microtask_enqueue_for_vm_impl(VjVM* owner_vm, VjMicrotaskFn fn, void* user_data);
bool microtask_enqueue_for_vm_owned_impl(VjVM* owner_vm, VjMicrotaskFn fn,
                                         void* user_data,
                                         VjEventLoopDiscardFn discard_fn);
bool microtask_enqueue_for_vm_owned_no_wakeup_impl(
    VjVM* owner_vm, VjMicrotaskFn fn, void* user_data);
size_t event_loop_drain_next_ticks_impl(void);
size_t event_loop_drain_microtasks_impl(void);
size_t event_loop_drain_once_impl(void);
size_t event_loop_pump_owner_once_impl(void);
size_t event_loop_drain_until_idle_impl(void);
size_t event_loop_next_tick_pending_impl(void);
size_t event_loop_microtask_pending_impl(void);
void event_loop_reset_for_tests_impl(void);
void event_loop_release_vm_impl(VjVM* owner_vm);
void event_loop_register_vm_impl(VjVM* owner_vm);

}  // namespace vj::runtime
